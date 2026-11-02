/* S4 PPC: the frame profiler (see s4_prof.h), taken over from JA2
   PPC's ja2_prof.c with Mana's zones; a frame ends at every picture
   shown instead of at the end of a main-loop iteration. */

#include "s4_prof.h"

#if defined(S4_PROFILE) && defined(macintosh)

#include "s4_platform.h"

#include <Gestalt.h>
#include <Memory.h>
#include <Timer.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Timing uses the PowerPC time base (mftb), which costs a few cycles and
   does not trap into the Toolbox. Its frequency is bus-dependent, so it is
   calibrated once against Microseconds(). The 601 has no time base; it
   falls back to Microseconds() for every sample. */

#define S4_PROF_COLUMNS (S4_PROF_ZONE_COUNT + 1)
#define S4_PROF_FRAME_COLUMN S4_PROF_ZONE_COUNT
#define S4_PROF_HISTORY 16384
#define S4_PROF_BUCKET_US 250
#define S4_PROF_BUCKETS 400
#define S4_PROF_MARKERS 64
#define S4_PROF_MEMORY_INTERVAL 30
#define S4_PROF_CALIBRATION_US 200000UL

typedef unsigned long long S4ProfTicks;

typedef struct {
    unsigned long frames;
    unsigned long calls;
    S4ProfTicks sumUs;
    unsigned long maxUs;
    unsigned long buckets[S4_PROF_BUCKETS + 1];
} S4ProfStats;

typedef struct {
    unsigned long frame;
    char label[32];
} S4ProfMarker;

static const char *gZoneNames[S4_PROF_COLUMNS] = {
    "events", "logic", "audio", "video", "render", "blit", "present",
    "decode", "file", "idle", "movie", "bands", "output", "pointer", "gui",
    "landscape", "objects", "compose", "lsc_hw", "readback", "yield", "frame"
};

static int gProfActive;
static int gProfUseTimeBase;
static unsigned long gProfTimeBaseHz;
static S4ProfTicks gProfUsScale; /* microseconds per tick, 16.16 */
static S4ProfTicks gProfFrameStart;
static S4ProfTicks gProfZoneStart[S4_PROF_ZONE_COUNT];
static short gProfZoneDepth[S4_PROF_ZONE_COUNT];
static S4ProfTicks gProfZoneTicks[S4_PROF_ZONE_COUNT];
static unsigned long gProfZoneCalls[S4_PROF_ZONE_COUNT];
static unsigned long gProfFrameCount;
static unsigned long gProfFrameLimit;
static unsigned long *gProfHistory;
static unsigned long *gProfHistoryFreeKB;
static S4ProfStats *gProfStats;
static S4ProfMarker gProfMarkers[S4_PROF_MARKERS];
static short gProfMarkerCount;
static unsigned long gProfFreeKB;
static unsigned long gProfMinFreeKB = 0xffffffffUL;
static char gProfLabel[32];

static S4ProfTicks ReadMicroseconds(void)
{
    UnsignedWide now;

    Microseconds(&now);
    return ((S4ProfTicks)now.hi << 32) | now.lo;
}

static S4ProfTicks ReadTimeBase(void)
{
    unsigned long upper;
    unsigned long lower;
    unsigned long upperCheck;

    do {
        __asm__ volatile("mftbu %0" : "=r"(upper));
        __asm__ volatile("mftb %0" : "=r"(lower));
        __asm__ volatile("mftbu %0" : "=r"(upperCheck));
    } while (upper != upperCheck);
    return ((S4ProfTicks)upper << 32) | lower;
}

static S4ProfTicks ReadTicks(void)
{
    return gProfUseTimeBase ? ReadTimeBase() : ReadMicroseconds();
}

static unsigned long TicksToUs(S4ProfTicks ticks)
{
    return (unsigned long)((ticks * gProfUsScale) >> 16);
}

static void CalibrateTimeBase(void)
{
    long cpuType = 0;
    S4ProfTicks startUs;
    S4ProfTicks endUs;
    S4ProfTicks startTb;
    S4ProfTicks endTb;

    if (Gestalt(gestaltNativeCPUtype, &cpuType) == noErr &&
        cpuType == gestaltCPU601) {
        gProfUseTimeBase = 0;
        gProfTimeBaseHz = 1000000UL;
        gProfUsScale = 1ULL << 16;
        S4Log("Profiler: PPC 601 detected; using Microseconds()");
        return;
    }
    startUs = ReadMicroseconds();
    startTb = ReadTimeBase();
    do {
        endUs = ReadMicroseconds();
    } while (endUs - startUs < S4_PROF_CALIBRATION_US);
    endTb = ReadTimeBase();
    gProfTimeBaseHz = (unsigned long)(((endTb - startTb) * 1000000ULL) /
                                      (endUs - startUs));
    gProfUseTimeBase = gProfTimeBaseHz != 0;
    if (!gProfUseTimeBase) {
        gProfTimeBaseHz = 1000000UL;
    }
    gProfUsScale = (1000000ULL << 16) / gProfTimeBaseHz;
    S4Log("Profiler: cpu=0x%lx timebase=%lu Hz", cpuType, gProfTimeBaseHz);
}

static void SampleFreeMemory(void)
{
    gProfFreeKB = (unsigned long)FreeMem() / 1024UL;
    if (gProfFreeKB < gProfMinFreeKB) {
        gProfMinFreeKB = gProfFreeKB;
    }
}

void S4ProfInit(unsigned long frameLimit, const char *label)
{
    gProfHistory = (unsigned long *)calloc(
        (size_t)S4_PROF_HISTORY * S4_PROF_COLUMNS, sizeof(unsigned long));
    gProfHistoryFreeKB = (unsigned long *)calloc(S4_PROF_HISTORY,
                                                 sizeof(unsigned long));
    gProfStats = (S4ProfStats *)calloc(S4_PROF_COLUMNS, sizeof(S4ProfStats));
    if (gProfHistory == NULL || gProfHistoryFreeKB == NULL || gProfStats == NULL) {
        S4Log("Profiler: allocation failed; profiling disabled");
        free(gProfHistory);
        free(gProfHistoryFreeKB);
        free(gProfStats);
        gProfHistory = NULL;
        gProfHistoryFreeKB = NULL;
        gProfStats = NULL;
        return;
    }
    CalibrateTimeBase();
    gProfFrameLimit = frameLimit;
    strncpy(gProfLabel, label, sizeof(gProfLabel) - 1);
    gProfLabel[sizeof(gProfLabel) - 1] = 0;
    SampleFreeMemory();
    gProfActive = 1;
    gProfFrameStart = ReadTicks();
    S4Log("Profiler: active label=%s frames=%lu", gProfLabel, gProfFrameLimit);
}

void S4ProfBegin(int zone)
{
    if (!gProfActive || zone < 0 || zone >= S4_PROF_ZONE_COUNT) {
        return;
    }
    if (gProfZoneDepth[zone]++ == 0) {
        gProfZoneStart[zone] = ReadTicks();
    }
    ++gProfZoneCalls[zone];
}

void S4ProfEnd(int zone)
{
    if (!gProfActive || zone < 0 || zone >= S4_PROF_ZONE_COUNT ||
        gProfZoneDepth[zone] == 0) {
        return;
    }
    if (--gProfZoneDepth[zone] == 0) {
        gProfZoneTicks[zone] += ReadTicks() - gProfZoneStart[zone];
    }
}

static void AddSample(int column, unsigned long us, unsigned long calls)
{
    S4ProfStats *stats = &gProfStats[column];
    unsigned long bucket = us / S4_PROF_BUCKET_US;

    if (calls == 0) {
        return;
    }
    ++stats->frames;
    stats->calls += calls;
    stats->sumUs += us;
    if (us > stats->maxUs) {
        stats->maxUs = us;
    }
    if (bucket > S4_PROF_BUCKETS) {
        bucket = S4_PROF_BUCKETS;
    }
    ++stats->buckets[bucket];
}

/* Ends the current frame and starts the next (at every picture shown). */
void S4ProfFrame(void)
{
    S4ProfTicks now;

    unsigned long *row;
    unsigned long frameUs;
    int zone;

    if (!gProfActive) {
        return;
    }
    now = ReadTicks();
    frameUs = TicksToUs(now - gProfFrameStart);
    gProfFrameStart = now;
    if (gProfFrameCount % S4_PROF_MEMORY_INTERVAL == 0) {
        SampleFreeMemory();
    }
    row = &gProfHistory[(gProfFrameCount % S4_PROF_HISTORY) * S4_PROF_COLUMNS];
    for (zone = 0; zone < S4_PROF_ZONE_COUNT; ++zone) {
        unsigned long us = TicksToUs(gProfZoneTicks[zone]);
        row[zone] = us;
        AddSample(zone, us, gProfZoneCalls[zone]);
        gProfZoneTicks[zone] = 0;
        gProfZoneCalls[zone] = 0;
    }
    row[S4_PROF_FRAME_COLUMN] = frameUs;
    AddSample(S4_PROF_FRAME_COLUMN, frameUs, 1);
    gProfHistoryFreeKB[gProfFrameCount % S4_PROF_HISTORY] = gProfFreeKB;
    ++gProfFrameCount;
}

void S4ProfMark(const char *label)
{
    S4ProfMarker *marker;

    if (!gProfActive || gProfMarkerCount >= S4_PROF_MARKERS) {
        return;
    }
    marker = &gProfMarkers[gProfMarkerCount++];
    marker->frame = gProfFrameCount;
    strncpy(marker->label, label, sizeof(marker->label) - 1);
    marker->label[sizeof(marker->label) - 1] = 0;
}

int S4ProfShouldQuit(void)
{
    return gProfActive && gProfFrameLimit != 0 &&
           gProfFrameCount >= gProfFrameLimit;
}

static unsigned long Percentile(const S4ProfStats *stats, unsigned long permille)
{
    unsigned long target;
    unsigned long seen = 0;
    int bucket;

    if (stats->frames == 0) {
        return 0;
    }
    target = (stats->frames * permille + 999) / 1000;
    for (bucket = 0; bucket <= S4_PROF_BUCKETS; ++bucket) {
        seen += stats->buckets[bucket];
        if (seen >= target) {
            /* Report the upper edge of the bucket; the overflow bucket
               reports the observed maximum. */
            if (bucket == S4_PROF_BUCKETS) {
                return stats->maxUs;
            }
            return (unsigned long)(bucket + 1) * S4_PROF_BUCKET_US;
        }
    }
    return stats->maxUs;
}

static FILE *OpenProfileFile(void)
{
    FILE *file = fopen("S4PROF.csv", "w");

    if (file == NULL) {
        file = fopen(":S4PROF.csv", "w");
    }
    return file;
}

void S4ProfShutdown(void)
{
    FILE *file;
    unsigned long first;
    unsigned long index;
    int column;

    if (!gProfActive) {
        return;
    }
    gProfActive = 0;
    file = OpenProfileFile();
    if (file == NULL) {
        S4Log("Profiler: cannot write S4PROF.csv");
    } else {
        fprintf(file, "meta,version,1\n");
        fprintf(file, "meta,label,%s\n", gProfLabel);
        fprintf(file, "meta,timebase_hz,%lu\n", gProfTimeBaseHz);
        fprintf(file, "meta,uses_timebase,%d\n", gProfUseTimeBase);
        fprintf(file, "meta,frames,%lu\n", gProfFrameCount);
        fprintf(file, "meta,min_free_kb,%lu\n", gProfMinFreeKB);
        fprintf(file, "summary,zone,frames,calls,mean_us,p50_us,p95_us,p99_us,max_us\n");
        for (column = 0; column < S4_PROF_COLUMNS; ++column) {
            const S4ProfStats *stats = &gProfStats[column];
            fprintf(file, "summary,%s,%lu,%lu,%lu,%lu,%lu,%lu,%lu\n",
                    gZoneNames[column], stats->frames, stats->calls,
                    stats->frames ? (unsigned long)(stats->sumUs / stats->frames) : 0,
                    Percentile(stats, 500), Percentile(stats, 950),
                    Percentile(stats, 990), stats->maxUs);
        }
        for (index = 0; index < (unsigned long)gProfMarkerCount; ++index) {
            fprintf(file, "marker,%lu,%s\n", gProfMarkers[index].frame,
                    gProfMarkers[index].label);
        }
        fprintf(file, "frame,index,free_kb");
        for (column = 0; column < S4_PROF_COLUMNS; ++column) {
            fprintf(file, ",%s_us", gZoneNames[column]);
        }
        fprintf(file, "\n");
        first = gProfFrameCount > S4_PROF_HISTORY ?
                gProfFrameCount - S4_PROF_HISTORY : 0;
        for (index = first; index < gProfFrameCount; ++index) {
            const unsigned long *row =
                &gProfHistory[(index % S4_PROF_HISTORY) * S4_PROF_COLUMNS];
            fprintf(file, "frame,%lu,%lu", index,
                    gProfHistoryFreeKB[index % S4_PROF_HISTORY]);
            for (column = 0; column < S4_PROF_COLUMNS; ++column) {
                fprintf(file, ",%lu", row[column]);
            }
            fprintf(file, "\n");
        }
        fclose(file);
        S4Log("Profiler: wrote S4PROF.csv frames=%lu", gProfFrameCount);
    }
    free(gProfHistory);
    free(gProfHistoryFreeKB);
    free(gProfStats);
    gProfHistory = NULL;
    gProfHistoryFreeKB = NULL;
    gProfStats = NULL;
}

#endif
