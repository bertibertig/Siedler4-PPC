#ifndef S4_TRACE_H
#define S4_TRACE_H

#ifdef __cplusplus
extern "C" {
#endif

/* The logic trace: the same lines as the original's trace ring (0x0065D588,
   tools/s4ref-peek/s4trace.c), written to S4TRACE.txt after the script's
   "trace" command. tools/compare_trace.py compares the two. */
extern int g_nS4Trace;
void S4TraceOpen(void);
void S4TracePrint(const char *format, ...);
/* Takes back the last line (0x004767E0 overwrites the ring's last entry). */
void S4TraceDropLast(void);
/* The lines so far (to know whether a line is still the last one). */
unsigned int S4TraceLines(void);
void S4TraceFlush(void);
#define S4TRACE(...) \
    do { \
        if (g_nS4Trace) \
            S4TracePrint(__VA_ARGS__); \
    } while (0)
/* The logic tick the script's "tick" command waits for; the game sets it. */
extern unsigned int g_nS4LogicTick;
/* The entity table as text, the lines of tools/s4ref-peek/s4entities.c
   (MapObjectMgr.cpp; the script's "entities" command). */
void S4DumpEntities(const char *path);
// The camera on the index-th entity of kind (StateGame.cpp).
void S4ViewEntity(int kind, int index);
/* Autotest "camera X Y" and "tile X Y [right]" (StateGame.cpp). */
void S4CameraTo(int x, int y);
int S4TileOnScreen(int x, int y, int *screenX, int *screenY);
/* A network message from the local player (InputProcessor.cpp; the
   script's "net MESSAGE WPARAM LPARAM", numbers in C syntax). */
void S4SendNetMessage(unsigned int message, unsigned int wParam, unsigned int lParam);


#ifdef __cplusplus
}
#endif

#endif
