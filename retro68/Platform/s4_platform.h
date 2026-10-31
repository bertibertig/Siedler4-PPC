#ifndef S4_PLATFORM_H
#define S4_PLATFORM_H

/* S4 PPC: port helpers shared by the platform layer and the
 * reconstructed game code: the debug log, little-endian field access for
 * on-disk formats, the MSVC runtime functions whose exact behaviour the
 * game depends on, and the shell entry points (sdl.c on the Mac, host.c
 * on the Linux host build). */

#include <stdio.h>
#include <stddef.h>

#include "win32.h"

#ifdef __cplusplus
extern "C" {
#endif

/* S4PPC-Debug.log next to the application (stderr on the host). Only
   written in S4_DEBUG_BUILD builds, except S4LogAlways. */
void S4Log(const char *format, ...);
void S4LogAlways(const char *format, ...);

/* Little-endian fields of the game's data files and save games. */
static inline unsigned short S4ReadLE16(const void *source)
{
    const unsigned char *bytes = (const unsigned char *)source;

    return (unsigned short)(bytes[0] | (bytes[1] << 8));
}

static inline unsigned int S4ReadLE32(const void *source)
{
    const unsigned char *bytes = (const unsigned char *)source;

    return (unsigned int)bytes[0] | ((unsigned int)bytes[1] << 8) |
           ((unsigned int)bytes[2] << 16) | ((unsigned int)bytes[3] << 24);
}

static inline void S4WriteLE16(void *destination, unsigned short value)
{
    unsigned char *bytes = (unsigned char *)destination;

    bytes[0] = (unsigned char)value;
    bytes[1] = (unsigned char)(value >> 8);
}

static inline void S4WriteLE32(void *destination, unsigned int value)
{
    unsigned char *bytes = (unsigned char *)destination;

    bytes[0] = (unsigned char)value;
    bytes[1] = (unsigned char)(value >> 8);
    bytes[2] = (unsigned char)(value >> 16);
    bytes[3] = (unsigned char)(value >> 24);
}

/* MSVC 6 runtime rand() (LCG, RAND_MAX 0x7fff) and qsort() (not stable;
   equal keys must end up in the order Windows produced). */
int S4Rand(void);
void S4Srand(unsigned int seed);
void S4Qsort(void *base, size_t count, size_t width,
               int (*compare)(const void *, const void *));

/* fopen with a Windows path, mapped like CreateFileA. */
FILE *S4FOpen(const char *windowsPath, const char *mode);
/* Size of the file at a Windows path, -1 when it does not exist (the
   game's _access/_stat checks). */
long S4FileSize(const char *windowsPath);

/* Audio teardown for the shell's shutdown (dsound.cpp, miles.c): Sound
   Manager channels must not outlive the application. */
void S4DSoundShutdown(void);
void S4MilesShutdown(void);

/* The switches GetCommandLineA returns after "S4_Main.exe" (win32_file.c). */
void S4SetCommandLine(const char *arguments);

/* CloseHandle on a file mapping (win32_mapping.c); 0 if it is none. */
int S4CloseMapping(void *handle);

/* Shell (sdl.c / host.c). */
int S4PlatformInitialize(void);
void S4PlatformShutdown(void);
/* Game picture coordinates to window coordinates (the autotest's mouse). */
void S4ShellGameToWindow(int *x, int *y);

/* The software mouse pointer (cursor.c): the game's Windows cursor drawn
   into the picture while it is presented, then taken out again. */
int S4CursorVisible(void);
/* 1 once after the shape or the visibility changed. */
int S4CursorTakeChange(void);
/* The square the pointer covers with its hot spot at x, y (clipped). */
int S4CursorBounds(int x, int y, int width, int height, RECT *area);
int S4CursorDraw(unsigned short *pixels, unsigned int pitch, int width, int height, int x, int y,
                 RECT *area);
void S4CursorUndraw(unsigned short *pixels, unsigned int pitch);

#ifdef __cplusplus
}
#endif

#endif
