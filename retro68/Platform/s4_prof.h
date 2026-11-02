#ifndef S4_PROF_H
#define S4_PROF_H

/* PPC-only frame profiler, taken over from JA2 PPC (ja2_prof.c). There is
   no original counterpart. Everything compiles to nothing unless
   S4_PROFILE is defined (cmake -DS4_PROFILE=ON, Mac build only), so
   the zone calls stay in the code. A frame is the time between two
   pictures shown (sdl.c Present). Zones are inclusive: a nested zone's
   time also counts in its caller. Results: S4PROF.csv beside the app,
   read by tools/manaprof_report.py. */

#ifdef __cplusplus
extern "C" {
#endif

enum {
    S4_PROF_EVENTS,   /* SDL event pump (sdl.c) */
    S4_PROF_LOGIC,    /* free for game code */
    S4_PROF_AUDIO,    /* movie sound fed to the Sound Manager */
    S4_PROF_VIDEO,    /* movie YUV -> RGB565 */
    S4_PROF_RENDER,   /* scaling the picture into the window surface */
    S4_PROF_BLIT,     /* DirectDraw Blt/BltFast (ddraw.cpp) */
    S4_PROF_PRESENT,  /* whole present: render + SDL update (CopyBits) */
    S4_PROF_DECODE,   /* Indeo 4, JPEG, sprites */
    S4_PROF_FILE,     /* data reads */
    S4_PROF_IDLE,     /* waiting for the next movie frame / timers */
    S4_PROF_MOVIE,    /* a whole movie frame (amstream.cpp) */
    S4_PROF_BANDS,    /* Indeo 4: bitstream, blocks, transforms, motion */
    S4_PROF_OUTPUT,   /* Indeo 4: frame buffer, recomposition, plane output */
    S4_PROF_POINTER,  /* software mouse pointer moved between pictures (sdl.c) */
    S4_PROF_GUI,      /* GuiEngine2 RenderGui in the game */
    S4_PROF_LANDSCAPE,/* GfxEngine software landscape (Landscape.cpp) */
    S4_PROF_OBJECTS,  /* GfxEngine object pass (Objects.cpp) */
    S4_PROF_COMPOSE,  /* GfxEngine RenderFrame: landscape copy, minimap, GUI layers */
    S4_PROF_LANDSCAPE_HW, /* GfxEngine hardware landscape: walker and RAVE calls */
    S4_PROF_READBACK, /* GfxEngine hardware landscape: sync and draw buffer read back */
    S4_PROF_YIELD,    /* WaitNextEvent that hands the CPU to other processes (SDL hook) */
    S4_PROF_ZONE_COUNT
};

#if defined(S4_PROFILE) && defined(macintosh)

void S4ProfBegin(int zone);
void S4ProfEnd(int zone);
void S4ProfInit(unsigned long frameLimit, const char *label);
void S4ProfShutdown(void);
void S4ProfFrame(void);
void S4ProfMark(const char *label);
int S4ProfShouldQuit(void);

#define S4_PROF_BEGIN(zone) S4ProfBegin(zone)
#define S4_PROF_END(zone) S4ProfEnd(zone)
#define S4_PROF_MARK(label) S4ProfMark(label)

#else

#define S4ProfInit(frameLimit, label) ((void)0)
#define S4ProfShutdown() ((void)0)
#define S4ProfFrame() ((void)0)
#define S4ProfShouldQuit() 0
#define S4_PROF_BEGIN(zone) ((void)0)
#define S4_PROF_END(zone) ((void)0)
#define S4_PROF_MARK(label) ((void)0)

#endif

#ifdef __cplusplus
}

/* C++: a zone for the rest of the scope. */
struct S4ProfScope {
    int m_nZone;
    explicit S4ProfScope(int zone) : m_nZone(zone) { S4_PROF_BEGIN(zone); }
    ~S4ProfScope() { S4_PROF_END(m_nZone); }
};
#endif

#endif
