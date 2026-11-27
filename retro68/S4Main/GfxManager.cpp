// S4_Main.exe: CGfxManager (S4_MAIN\GfxManager.cpp), reconstructed in part
// (see GfxManager.h). The original relocates the little-endian offsets of
// the index files in place into pointers; the port keeps the index files
// as they are and builds native pointer tables beside them.

#include <stdio.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "GfxManager.h"
#include "BB_Support/BBSupport.h"
#include "BaseLib/FileEx.h"
#include "ExeData.h"
#include "GfxEngine/GfxEngine.h"
#include "S4Main.h"

namespace {

const char kGfxPath[] = "Gfx";

// The index files (type 0x8003, re/formats/container.md): u32 offsets
// from +0x14 into the data file; 0 stands for the first entry (0x14).
const unsigned char **RelocateIndex(const unsigned char *index, unsigned int size,
                                    const unsigned char *base, unsigned int *count)
{
    unsigned int n = size >= 0x14 ? (size - 0x14) >> 2 : 0;
    const unsigned char **table = new const unsigned char *[n ? n : 1];

    for (unsigned int i = 0; i < n; ++i) {
        unsigned int offset = S4ReadLE32(index + 0x14 + i * 4);

        table[i] = base + (offset ? offset : 0x14);
    }
    *count = n;
    return table;
}

}  // namespace

CGfxManager::CGfxManager()
    : m_b565(false), m_bHighTextures(false), m_nGuiFile(0)
{
    memset(m_gfx, 0, sizeof(m_gfx));
    memset(m_palettes, 0, sizeof(m_palettes));
    memset(m_imageIndex, 0, sizeof(m_imageIndex));
    memset(m_imageCount, 0, sizeof(m_imageCount));
    memset(m_paletteIndex, 0, sizeof(m_paletteIndex));
    memset(m_paletteCount, 0, sizeof(m_paletteCount));
    memset(m_jobIndex, 0, sizeof(m_jobIndex));
    memset(m_jobIndexSize, 0, sizeof(m_jobIndexSize));
    memset(m_directionIndex, 0, sizeof(m_directionIndex));
    memset(m_directionIndexSize, 0, sizeof(m_directionIndexSize));
    memset(m_typeIndex, 0, sizeof(m_typeIndex));
    memset(m_typeIndexSize, 0, sizeof(m_typeIndexSize));
    memset(m_pendingType, -1, sizeof(m_pendingType));
    memset(m_bMissingReported, 0, sizeof(m_bMissingReported));
}

CGfxManager::~CGfxManager()
{
    for (int i = 0; i < kFiles; ++i) {
        CloseDataFile(m_gfx[i]);
        CloseDataFile(m_palettes[i]);
        delete[] m_imageIndex[i];
        delete[] m_paletteIndex[i];
        delete[] m_jobIndex[i];
        delete[] m_directionIndex[i];
        delete[] m_typeIndex[i];
    }
}

// 0x00585E30. The original's range check lets id == count through and
// reads past the index; the port treats it as out of range.
void CGfxManager::GetGuiImage(SGfxGuiImage *out, unsigned int id)
{
    int file = m_nGuiFile;

    if (file < 0 || id >= m_imageCount[file] || id >= m_paletteCount[file] || m_imageIndex[file] == NULL ||
        m_paletteIndex[file] == NULL) {
        out->image = NULL;
        out->palette = NULL;
        return;
    }
    out->image = m_imageIndex[file][id];
    out->palette = m_paletteIndex[file][id];
}

// 0x005873B0. Port: entries past the file's indexes are left empty.
bool CGfxManager::PutIcons()
{
    const int file = 7;

    if (g_pGfxEngine == NULL || m_imageIndex[file] == NULL || m_paletteIndex[file] == NULL)
        return true;
    for (unsigned int i = 0; i < 0x60; ++i) {
        if (i < m_imageCount[file] && i < m_paletteCount[file])
            g_pGfxEngine->PutAccessoryIcon((int)i, m_imageIndex[file][i], m_paletteIndex[file][i]);
    }
    return true;
}

// 0x00585E80
void CGfxManager::GetUserLogoImage(SGfxGuiImage *out, int id)
{
    unsigned int at = (unsigned int)(id - 1) * 2;

    if (at >= m_imageCount[1] || at >= m_paletteCount[1] || m_imageIndex[1] == NULL ||
        m_paletteIndex[1] == NULL) {
        out->image = NULL;
        out->palette = NULL;
        return;
    }
    out->image = m_imageIndex[1][at];
    out->palette = m_paletteIndex[1][at];
}

// The original resolves three relocated pointers (job -> direction ->
// image). The port follows the offsets: an index entry 0 stands for the
// first entry (+0x14), as RelocateIndex has it.
void CGfxManager::GetJobImage(SGfxGuiImage *out, unsigned int id)
{
    const int file = 7;                // 0x006662A8
    unsigned int job, direction, image;

    out->image = NULL;
    out->palette = NULL;
    if (id >= 0x60)
        id = 0;
    if (m_jobIndex[file] == NULL || m_directionIndex[file] == NULL || m_imageIndex[file] == NULL ||
        0x14 + id * 4 + 4 > m_jobIndexSize[file])
        return;
    job = S4ReadLE32(m_jobIndex[file] + 0x14 + id * 4);
    if (job == 0)
        job = 0x14;
    if (job + 4 > m_directionIndexSize[file])
        return;
    direction = S4ReadLE32(m_directionIndex[file] + job);
    if (direction < 0x14 || (direction - 0x14) / 4 >= m_imageCount[file])
        direction = 0x14;
    image = (direction - 0x14) / 4;
    out->image = m_imageIndex[file][image];
    // Port: Gfx file 7 has no palette index (.pi2) in the data; its images
    // use the first palette of 7.p25/.p26 (0x14), which gives the white
    // numbers of the reference.
    if (m_paletteIndex[file] != NULL && id < m_paletteCount[file])
        out->palette = m_paletteIndex[file][id];
    else if (m_palettes[file].data != NULL && m_palettes[file].size >= 0x14 + 0x200)
        out->palette = m_palettes[file].data + 0x14;
}

// 0x00583F40
bool CGfxManager::EnableGfxFile(int file, int type, bool mapped)
{
    BBSupportTracePrintF(2, "GfxManager.cpp: Enabling GfxFile %d", file);
    if (file < 0 || file >= kFiles)
        return false;
    m_pendingType[file] = -1;
    switch (type) {
    case 9:
        if (!LoadGfx(file, mapped) || !LoadImageIndex(file) || !LoadPalettes(file, mapped, true) ||
            !LoadPaletteIndex(file, true))
            return false;
        m_nGuiFile = file;
        return true;
    // Settlers, objects (0x00583F6E): images, directions, jobs, the type
    // index (.sil; not type 2) and the palettes. Port: a missing palette
    // index is not fatal (Gfx file 7 has none).
    case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7:
        if (!LoadGfx(file, mapped) || !LoadImageIndex(file) || !LoadDirectionIndex(file) ||
            !LoadJobIndex(file) || (type != 2 && !LoadTypeIndex(file)) ||
            !LoadPalettes(file, mapped, false))
            return false;
        if (!LoadPaletteIndex(file, false))
            S4Log("CGfxManager: no palette index for Gfx file %d", file);
        return true;
    // The user logos (Gfx file 1): images with their palettes.
    case 8:
        return LoadGfx(file, mapped) && LoadImageIndex(file) && LoadPalettes(file, mapped, false) &&
               LoadPaletteIndex(file, false);
    case 10:
        return LoadGfx(file, mapped);
    default:
        S4Log("unported: CGfxManager::EnableGfxFile type %d (file %d)", type, file);
        return false;
    }
}

// 0x00583D80. Not yet: file 0x19 (0x00A329F5), the 4444 palettes of
// file 4 (IGfxEngine::Use4444Palettes) and file 0x24/0x25 (+0xCA4,
// +0xCA5); the landscape textures (0x00587BE0) come with GfxEngine's
// reload callback.
bool CGfxManager::EnableGameFiles()
{
    static const signed char kGameFiles[][2] = {
        {0x14, 0}, {0x16, 0}, {0x15, 0}, {0x17, 0}, {0x18, 0},
        {10, 1}, {12, 1}, {11, 1}, {13, 1}, {14, 1},
        {3, 2}, {5, 3}, {7, 6}, {8, 5}, {6, 7},
        {0x1E, 4}, {0x20, 4}, {0x1F, 4}, {0x22, 4},
    };

    for (unsigned int i = 0; i < sizeof(kGameFiles) / sizeof(kGameFiles[0]); ++i) {
        int file = kGameFiles[i][0];

        if (m_gfx[file].data == NULL || m_typeIndex[file] == NULL)
            m_pendingType[file] = kGameFiles[i][1];
    }
    return true;
}

bool CGfxManager::Ready(int file)
{
    if (file < 0 || file >= kFiles)
        return false;
    if (m_pendingType[file] >= 0) {
        DWORD start = timeGetTime();
        int type = m_pendingType[file];

        if (!EnableGfxFile(file, type, true))
            BBSupportTracePrintF(3, "GfxManager.cpp: Gfx file %d not loaded", file);
        BBSupportTracePrintF(1, "GfxManager.cpp: Gfx file %d loaded (%lu ms)", file,
                             (unsigned long)(timeGetTime() - start));
    }
    return m_jobIndex[file] != NULL && m_directionIndex[file] != NULL && m_imageIndex[file] != NULL;
}

namespace {

// An index entry: 0 stands for the first entry (0x14), as in RelocateIndex.
unsigned int Entry(const unsigned char *index, unsigned int size, unsigned int at)
{
    unsigned int value;

    if (index == NULL || at + 4 > size)
        return 0x14;
    value = S4ReadLE32(index + at);
    return value ? value : 0x14;
}

}  // namespace

unsigned int CGfxManager::DirectionEntry(int file, unsigned int job, unsigned int direction)
{
    unsigned int at = Entry(m_jobIndex[file], m_jobIndexSize[file], 0x14 + job * 4) + direction * 4;

    return Entry(m_directionIndex[file], m_directionIndexSize[file], at);
}

const unsigned char *CGfxManager::Image(int file, unsigned int entry, unsigned int frame)
{
    unsigned int image = (entry - 0x14) / 4 + frame;

    if (m_imageIndex[file] == NULL || image >= m_imageCount[file])
        return NULL;
    return m_imageIndex[file][image];
}

const unsigned char *CGfxManager::JobPalette(int file, unsigned int job)
{
    if (m_paletteIndex[file] == NULL || job >= m_paletteCount[file])
        return NULL;
    return m_paletteIndex[file][job];
}

// 0x00586030
int CGfxManager::GetObjectJob(int type)
{
    const int file = 5;

    if (!Ready(file) || m_typeIndex[file] == NULL || 0x18 + (unsigned int)type * 4 > m_typeIndexSize[file])
        return 0;
    return (int)((Entry(m_typeIndex[file], m_typeIndexSize[file], 0x14 + type * 4) - 0x14) >> 2);
}

// 0x00586090
int CGfxManager::GetBuildingFirstDirection(int tribe, int type)
{
    int file = tribe + 10;

    if (!Ready(file) || m_jobIndex[file] == NULL)
        return 0;
    return (int)((Entry(m_jobIndex[file], m_jobIndexSize[file], 0x14 + type * 4) - 0x14) >> 2);
}

// 0x00585FC0
int CGfxManager::GetSettlerFirstJob(int tribe, int type)
{
    int file = tribe + 0x14;

    if (!Ready(file) || m_typeIndex[file] == NULL) {
        if (!m_bMissingReported[file]) {
            BBSupportTracePrintF(2, "GfxManager.cpp: !!! GetSettlerFirstJob() for unloaded gfx %d file called !!",
                                 file);
            m_bMissingReported[file] = true;
        }
        return 1;
    }
    unsigned int job = (Entry(m_typeIndex[file], m_typeIndexSize[file], 0x14 + type * 4) - 0x14) >> 2;
    if (Entry(m_jobIndex[file], m_jobIndexSize[file], 0x14 + job * 4) == 0x14)
        return 0;
    return (int)job;
}

// 0x00586160. The original follows the relocated pointers; the port the
// offsets they come from (an empty job or direction is the first entry).
int CGfxManager::GetAnimalFirstJob(int type)
{
    const int file = 8;

    if (!Ready(file) || m_typeIndex[file] == NULL)
        return 0;
    return (int)((Entry(m_typeIndex[file], m_typeIndexSize[file], 0x14 + type * 4) - 0x14) >> 2);
}

void CGfxManager::GetAnimalImage(SGfxGuiImage *out, unsigned int job, int direction, unsigned int frame)
{
    const int file = 8;

    out->image = NULL;
    out->palette = NULL;
    if (!Ready(file))
        return;
    if (frame >= GetJobFrameCount(file, job, 2))
        frame = 0;
    out->image = Image(file, DirectionEntry(file, job, (unsigned int)direction), frame);
    out->palette = JobPalette(file, job);
}

// 0x00586810. Port: no 4444 palettes (IGfxEngine::Use4444Palettes is
// false for the 16-bit software renderer).
unsigned int CGfxManager::GetEffectFrameCount(unsigned int type)
{
    return type < 100 ? GetJobFrameCount(6, type, 0) : GetJobFrameCount(0x25, type - 100, 0);
}

// 0x00586770: the frame count is taken for types below 0x56 (file 6) or
// 0x74 (file 0x25), else for type 0.
void CGfxManager::GetEffectImage(SGfxGuiImage *out, unsigned int type, int direction, unsigned int frame)
{
    int file = type < 100 ? 6 : 0x25;
    unsigned int job = type < 100 ? type : type - 100;
    unsigned int count = GetEffectFrameCount(type < (type < 100 ? 0x56u : 0x74u) ? type : 0);

    out->image = NULL;
    out->palette = NULL;
    if (!Ready(file))
        return;
    if (frame >= count)
        frame = 0;
    out->image = Image(file, DirectionEntry(file, job, (unsigned int)direction), frame);
    out->palette = JobPalette(file, job);
}

unsigned int CGfxManager::GetJobFrameCount(int file, unsigned int job, unsigned int direction)
{
    if (file == m_nGuiFile || file < 0 || file >= kFiles)
        return 1;
    if (!Ready(file)) {
        if (!m_bMissingReported[file]) {
            BBSupportTracePrintF(2, "GfxManager.cpp: !!! GetJobFrameCount() for unloaded gfx %d file called !!",
                                 file);
            m_bMissingReported[file] = true;
        }
        return 1;
    }
    const unsigned char *jobs = m_jobIndex[file], *directions = m_directionIndex[file];
    unsigned int jobsSize = m_jobIndexSize[file], directionsSize = m_directionIndexSize[file];
    if (file > 9 && file < 0x14) {
        // one direction entry per job
        unsigned int count = directionsSize >= 0x14 ? (directionsSize - 0x14) / 4 : 0;
        if (job >= count) {
            BBSupportTracePrintF(2, "GfxManager: Invalid Job %d for GfxFile %d (Dir %d)", job, file, direction);
            job = 0;
        }
        unsigned int first = Entry(directions, directionsSize, 0x14 + job * 4);
        for (unsigned int next = job + 1; next < count; ++next) {
            unsigned int value = Entry(directions, directionsSize, 0x14 + next * 4);
            if (value != 0x14)
                return (value - first) >> 2;
        }
        return m_imageCount[file] - ((first - 0x14) >> 2);
    }
    unsigned int jobCount = jobsSize >= 0x14 ? (jobsSize - 0x14) / 4 : 0;
    if (job >= jobCount) {
        BBSupportTracePrintF(2, "GfxManager: Invalid Job %d for GfxFile %d (Dir %d)", job, file, direction);
        job = 0;
    }
    unsigned int firstJob = Entry(jobs, jobsSize, 0x14), firstDirection = Entry(directions, directionsSize, 0x14);
    unsigned int current = Entry(jobs, jobsSize, 0x14 + job * 4);
    if (current == firstJob)
        return 1;
    unsigned int at = current + direction * 4;
    unsigned int start = Entry(directions, directionsSize, at);
    if (start == firstDirection)
        return 1;
    unsigned int directionsPerJob = 1, size;
    const unsigned char *table = GetExeTable("gfxdirections", &size);
    if (table != NULL && (unsigned int)file * 4 + 4 <= size && S4ReadLE32(table + file * 4) != 0)
        directionsPerJob = S4ReadLE32(table + file * 4);
    int k = (int)direction;
    unsigned int value;
    do {
        ++k;
        if (k == (int)directionsPerJob) {
            if (++job >= jobCount)
                return m_imageCount[file] - ((start - 0x14) >> 2);
            k = 0;
        }
        unsigned int jobEntry = Entry(jobs, jobsSize, 0x14 + job * 4);
        if (jobEntry == firstJob) {
            k = -1;
            if (++job >= jobCount)
                return m_imageCount[file] - ((start - 0x14) >> 2);
        } else {
            at = jobEntry + (unsigned int)k * 4;
        }
        value = Entry(directions, directionsSize, at);
    } while (value == firstDirection || value == start);
    unsigned int count = (value - start) >> 2;
    return count != 0 ? count : 1;
}

// 0x005864E0
void CGfxManager::GetObjectImage(SGfxGuiImage *out, unsigned int job, unsigned int frame, int direction)
{
    const int file = 5;                // 0x0066629C

    out->image = NULL;
    out->palette = NULL;
    if (job >= 0x228)
        job = 0;
    if (!Ready(file))
        return;
    if (frame >= GetJobFrameCount(file, job, 0))
        frame = 0;
    out->image = Image(file, DirectionEntry(file, job, (unsigned int)(direction - 1)), frame);
    out->palette = JobPalette(file, job);
}

// 0x00586540
void CGfxManager::GetPileImage(SGfxGuiImage *out, int good, int count, unsigned int frame)
{
    const int file = 3;                // 0x006662A0

    out->image = NULL;
    out->palette = NULL;
    if (!Ready(file))
        return;
    // 0x005860E0
    if (frame >= GetJobFrameCount(file, (unsigned int)good, 0))
        frame = 0;
    out->image = Image(file, DirectionEntry(file, (unsigned int)good, (unsigned int)(count - 1) & 0xF), frame);
    out->palette = JobPalette(file, (unsigned int)good);
}

// 0x00585EB0
void CGfxManager::GetSettlerImage(SGfxGuiImage *out, int tribe, unsigned int job, unsigned int frame,
                                  int direction)
{
    int file = tribe + 0x14;

    out->image = NULL;
    out->palette = NULL;
    if (job >= 0x16F)
        job = 0;
    if (!Ready(file))
        return;
    // 0x00585FA0: the frames of direction 2
    if (frame >= GetJobFrameCount(file, job, 2))
        frame = 0;
    out->image = Image(file, DirectionEntry(file, job, (unsigned int)direction), frame);
    out->palette = JobPalette(file, job);
}

// 0x00585F20
void CGfxManager::GetSettlerFrame(SGfxGuiImage *out, int tribe, unsigned int job, unsigned int frame,
                                  int direction)
{
    int file = tribe + 0x14;

    out->image = NULL;
    out->palette = NULL;
    if (job >= 0x16F) {
        BBSupportTracePrintF(2, "GfxManager: Invalid Job %d for Settler (Tribe %d, Frame %d, Dir %d)", job, tribe,
                             frame, direction);
        job = 0;
    }
    if (!Ready(file))
        return;
    out->image = Image(file, DirectionEntry(file, job, (unsigned int)direction), frame);
    out->palette = JobPalette(file, job);
}

// 0x00586600 (its first part)
void CGfxManager::GetVehicleImage(SGfxGuiImage *out, int tribe, unsigned int job, int direction, unsigned int frame)
{
    int file = tribe + 0x1E;

    out->image = NULL;
    out->palette = NULL;
    if (!Ready(file))
        return;
    // +0x6E0 + file * 8: the file's jobs
    if (m_jobIndex[file] == NULL || job >= (m_jobIndexSize[file] - 0x14) / 4)
        job = 0;
    if (frame >= GetVehicleFrameCount(tribe, job))
        frame = 0;
    out->image = Image(file, DirectionEntry(file, job, (unsigned int)direction), frame);
    out->palette = JobPalette(file, job);
}

// 0x00586070
int CGfxManager::GetVehicleFirstJob(int tribe, int type)
{
    int file = tribe + 0x1E;

    if (!Ready(file) || m_typeIndex[file] == NULL)
        return 0;
    return (int)((Entry(m_typeIndex[file], m_typeIndexSize[file], 0x14 + type * 4) - 0x14) >> 2);
}

// 0x00586100
unsigned int CGfxManager::GetVehicleFrameCount(int tribe, unsigned int job)
{
    return GetJobFrameCount(tribe + 0x1E, job, 2);
}

// 0x00586370
void CGfxManager::GetBuildingImage(SGfxObjectInfo *info, int tribe, unsigned int type, unsigned int parts,
                                   unsigned int *patches)
{
    int file = tribe + 10;

    if (!Ready(file))
        return;
    unsigned int jobs = m_jobIndexSize[file] >= 0x14 ? (m_jobIndexSize[file] - 0x14) / 4 : 0;
    unsigned int directions = m_directionIndexSize[file] >= 0x14 ? (m_directionIndexSize[file] - 0x14) / 4 : 0;
    if (type >= jobs)
        type = 0;
    if ((parts & 1) != 0 && (parts & 2) != 0) {
        info->image = Image(file, DirectionEntry(file, type, 1), 0);
        info->image2 = Image(file, DirectionEntry(file, type, 0), 0);
    } else if ((parts & 1) != 0) {
        info->image = Image(file, DirectionEntry(file, type, 1), 0);
    } else if ((parts & 2) != 0) {
        info->image = Image(file, DirectionEntry(file, type, 0), 0);
    }
    if (patches != NULL) {
        for (int i = 0; i < 10; ++i) {
            unsigned int *patch = patches + i * 2;

            if (patch[0] == 0)
                continue;
            if (patch[0] >= directions)
                patch[0] = 0;
            // 0x00586140
            if (patch[1] >= GetJobFrameCount(file, patch[0], 0))
                patch[1] = 0;
            info->parts[i] = Image(file, Entry(m_directionIndex[file], m_directionIndexSize[file],
                                               0x14 + patch[0] * 4), patch[1]);
        }
    }
    if ((parts & 8) != 0)
        info->parts[5] = Image(file, DirectionEntry(file, type, 2), 0);
    info->palette = JobPalette(file, type);
}

extern CGfxManager *g_pGfxManager;

// The add-on's own textures (+0xCA6, file 0x29) are not used yet.
// 0x00587400. The waves' jobs in the order of SetIndexWave1-16 (0x208
// twice, as the original).
void CGfxManager::LoadLandscapeObjects()
{
    static const unsigned int kWaves[16] = {0x20D, 0x20C, 0x211, 0x210, 0x20F, 0x20E, 0x212, 0x213,
                                            0x214, 0x205, 0x206, 0x207, 0x208, 0x208, 0x20A, 0x20B};
    const int file = 5;
    int first = 0x1000;

    if (g_pGfxEngine == NULL || !Ready(file))
        return;

    for (int i = 0; i < 16; ++i)
        first += (int)GetJobFrameCount(file, kWaves[i], 0);
    int count = (int)GetJobFrameCount(file, 0x215, 0);
    if (count != 8)
        BBSupportTracePrintF(2, "GfxManager.cpp: Number of boundary stones != 8 !!!!");
    g_pGfxEngine->SetIndexBorderstone(first, count);
    for (int i = 0; i < count; ++i) {
        SGfxGuiImage image;
        GetObjectImage(&image, 0x215, (unsigned int)i, 1);
        g_pGfxEngine->PutLandscapeObject(first + i, image.image, image.palette);
    }
}

void *CGfxManager::ReloadLandscape(int request, bool high, bool rgb555)
{
    CGfxManager *manager = g_pGfxManager;

    if (manager == NULL)
        return NULL;
    manager->m_b565 = !rgb555;
    manager->m_bHighTextures = high;
    if (manager->Ready(5))
        manager->LoadLandscapeObjects();
    if (request == 1) {
        if (!manager->EnableGfxFile(2, 10, true))
            BBSupportTracePrintF(3, "GfxManager.cpp: landscape textures (Gfx file 2) not loaded");
        if (manager->m_gfx[2].data == NULL)
            return NULL;
        return (void *)(manager->m_gfx[2].data + 0x14);
    }
    if (request == 0)
        manager->DisableGfxFile(2);
    return NULL;
}

// 0x00587EA0 calls 0x00585C80: file (all with -1) closed with its
// palettes and indexes; the GUI file is forgotten.
bool CGfxManager::DisableGfxFile(int file)
{
    int first = file == -1 ? 0 : file;
    int end = file == -1 ? 0x2A : file + 1;

    if (file != -1)
        BBSupportTracePrintF(2, "GfxManager.cpp: Disabling GfxFile %d", file);
    if (first < 0 || end > kFiles)
        return true;
    for (int i = first; i < end; ++i) {
        CloseDataFile(m_gfx[i]);
        CloseDataFile(m_palettes[i]);
        delete[] m_paletteIndex[i];
        m_paletteIndex[i] = NULL;
        m_paletteCount[i] = 0;
        delete[] m_directionIndex[i];
        m_directionIndex[i] = NULL;
        m_directionIndexSize[i] = 0;
        delete[] m_imageIndex[i];
        m_imageIndex[i] = NULL;
        m_imageCount[i] = 0;
        delete[] m_jobIndex[i];
        m_jobIndex[i] = NULL;
        m_jobIndexSize[i] = 0;
        delete[] m_typeIndex[i];
        m_typeIndex[i] = NULL;
        m_typeIndexSize[i] = 0;
    }
    if (file != -1 && file == m_nGuiFile)
        m_nGuiFile = -1;
    return true;
}

// 0x00586FA0 (mapped: a read-only view) or 0x00586B10 (CGfxManager::
// LoadFile: read whole). A file only in the archives (Gfx\0.pa5) is read
// whole either way.
bool CGfxManager::OpenDataFile(SDataFile &data, const char *path, bool mapped)
{
    CloseDataFile(data);
    if (mapped) {
        HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);

        if (file != INVALID_HANDLE_VALUE) {
            data.size = GetFileSize(file, NULL);
            data.mapping = CreateFileMappingA(file, NULL, PAGE_READONLY, 0, 0, NULL);
            CloseHandle(file);
            if (data.mapping)
                data.data = (const unsigned char *)MapViewOfFile(data.mapping, FILE_MAP_READ, 0, 0, 0);
            if (data.data)
                return true;
            BBSupportTracePrintF(2, "Unable map view of file %s", path);
            CloseDataFile(data);
            return false;
        }
    }
    data.loaded = FileExLoad(path, &data.size);
    data.data = data.loaded;
    if (data.data == NULL) {
        BBSupportTracePrintF(2, "CGfxManager::LoadFile : Couldn't get size of : %s", path);
        return false;
    }
    return true;
}

void CGfxManager::CloseDataFile(SDataFile &data)
{
    if (data.mapping) {
        if (data.data)
            UnmapViewOfFile(data.data);
        CloseHandle(data.mapping);
    }
    delete[] data.loaded;
    memset(&data, 0, sizeof(data));
}

// 0x005840F0: types 2 and 0x29 are the landscape textures (.gl5/.gl6,
// .gh5/.gh6 by m_bHighTextures and the pixel format), all others .gfx.
bool CGfxManager::LoadGfx(int file, bool mapped)
{
    char path[260];

    if (file == 2 || file == 0x29)
        sprintf(path, m_bHighTextures ? (m_b565 ? "%s\\%d.gh6" : "%s\\%d.gh5")
                                      : (m_b565 ? "%s\\%d.gl6" : "%s\\%d.gl5"), kGfxPath, file);
    else
        sprintf(path, "%s\\%d.gfx", kGfxPath, file);
    return OpenDataFile(m_gfx[file], path, mapped);
}

// 0x00584990
bool CGfxManager::LoadImageIndex(int file)
{
    char path[260];
    unsigned int size;
    unsigned char *index;

    sprintf(path, "%s\\%d.gil", kGfxPath, file);
    index = FileExLoad(path, &size);
    if (index == NULL)
        return false;
    delete[] m_imageIndex[file];
    m_imageIndex[file] = RelocateIndex(index, size, m_gfx[file].data, &m_imageCount[file]);
    delete[] index;
    return true;
}

// 0x00585530: the GUI file's palettes are .pa5/.pa6; the others .p25/.p26
// (or the 4444 .p24 when the engine asks for them, Phase 4).
bool CGfxManager::LoadPalettes(int file, bool mapped, bool gui)
{
    char path[260];

    if (gui)
        sprintf(path, m_b565 ? "%s\\%d.pa6" : "%s\\%d.pa5", kGfxPath, file);
    else
        sprintf(path, m_b565 ? "%s\\%d.p26" : "%s\\%d.p25", kGfxPath, file);
    return OpenDataFile(m_palettes[file], path, mapped);
}

// 0x00585980
bool CGfxManager::LoadPaletteIndex(int file, bool gui)
{
    char path[260];
    unsigned int size;
    unsigned char *index;

    sprintf(path, gui ? "%s\\%d.pil" : "%s\\%d.pi2", kGfxPath, file);
    index = FileExLoad(path, &size);
    if (index == NULL)
        return false;
    delete[] m_paletteIndex[file];
    m_paletteIndex[file] = RelocateIndex(index, size, m_palettes[file].data, &m_paletteCount[file]);
    delete[] index;
    return true;
}

namespace {

unsigned char *LoadIndexFile(const char *format, int file, unsigned int *size)
{
    char path[260];

    sprintf(path, format, kGfxPath, file);
    return FileExLoad(path, size);
}

}  // namespace

// 0x00584C90
bool CGfxManager::LoadDirectionIndex(int file)
{
    unsigned char *index = LoadIndexFile("%s\\%d.dil", file, &m_directionIndexSize[file]);

    if (index == NULL)
        return false;
    delete[] m_directionIndex[file];
    m_directionIndex[file] = index;
    return true;
}

// 0x00585270
bool CGfxManager::LoadTypeIndex(int file)
{
    unsigned char *index = LoadIndexFile("%s\\%d.sil", file, &m_typeIndexSize[file]);

    if (index == NULL)
        return false;
    delete[] m_typeIndex[file];
    m_typeIndex[file] = index;
    return true;
}

// 0x00584F80
bool CGfxManager::LoadJobIndex(int file)
{
    unsigned char *index = LoadIndexFile("%s\\%d.jil", file, &m_jobIndexSize[file]);

    if (index == NULL)
        return false;
    delete[] m_jobIndex[file];
    m_jobIndex[file] = index;
    return true;
}
