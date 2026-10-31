/* S4 PPC: Windows mouse pointers in software. GfxEngine.dll shows the
 * game's pointers as Windows cursors (32x32 monochrome RT_CURSOR
 * resources; LoadCursorA, SetCursor, SetClassLong, ShowCursor). Mac OS 9
 * cursors are 16x16, so the shell draws the pointer into the picture it
 * presents instead: before a picture goes to the screen the pointer is
 * drawn into it, the pixels under it are kept and put back afterwards,
 * so the game's surfaces never see it. Mouse moves between pictures
 * present only the pointer's old and new 32x32 squares (sdl.c).
 *
 * The images come from the user's own GfxEngine.dll, extracted at bundle
 * time into S4Cursors.dat (tools/make_cursors.py). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"

int S4DDrawIsRGB555(void);

typedef struct S4Cursor {
    unsigned int id;          /* the cursor group's resource id */
    int hotX, hotY;
    unsigned long mask[32];   /* AND rows, bit 31 = leftmost pixel */
    unsigned long image[32];  /* XOR rows: white */
} S4Cursor;

static S4Cursor *gCursors;
static unsigned int gCursorTotal;
static int gLoaded;
static S4Cursor *gCurrent;    /* SetCursor */
static S4Cursor *gClassCursor;  /* SetClassLong(GCL_HCURSOR) */
static int gShowCount;        /* ShowCursor: shown while >= 0 */
static int gChanged;          /* shape or visibility changed */

/* What the pointer covers while it is drawn into a picture. */
static unsigned short gUnder[32 * 32];
static RECT gUnderRect;
static int gDrawn;

static void LoadCursors(void)
{
    unsigned char header[10], entry[8 + 256];
    unsigned int index, row;
    FILE *file;

    gLoaded = 1;
    if ((file = S4FOpen("S4Cursors.dat", "rb")) == NULL) {
        S4LogAlways("cursor: S4Cursors.dat missing (tools/make_cursors.py); no mouse pointer");
        return;
    }
    if (fread(header, 1, sizeof(header), file) != sizeof(header) || memcmp(header, "S4CU", 4) != 0 ||
        S4ReadLE32(header + 4) != 1) {
        S4LogAlways("cursor: S4Cursors.dat has an unknown format");
        fclose(file);
        return;
    }
    gCursorTotal = S4ReadLE16(header + 8);
    gCursors = (S4Cursor *)calloc(gCursorTotal, sizeof(S4Cursor));
    for (index = 0; gCursors != NULL && index < gCursorTotal; ++index) {
        S4Cursor *cursor = &gCursors[index];

        if (fread(entry, 1, sizeof(entry), file) != sizeof(entry)) {
            gCursorTotal = index;
            break;
        }
        cursor->id = S4ReadLE16(entry);
        cursor->hotX = S4ReadLE16(entry + 2);
        cursor->hotY = S4ReadLE16(entry + 4);
        for (row = 0; row < 32; ++row) {
            cursor->mask[row] = S4ReadLE32(entry + 8 + row * 4);
            cursor->image[row] = S4ReadLE32(entry + 8 + 128 + row * 4);
        }
    }
    fclose(file);
    S4Log("cursor: %u pointers loaded", gCursorTotal);
}

/* A resource id (MAKEINTRESOURCE) of the game's cursors; the system
   cursors (no instance) are not drawn. */
HCURSOR LoadCursorA(HINSTANCE instance, LPCSTR name)
{
    unsigned long id = (unsigned long)name;
    unsigned int index;

    if (!gLoaded)
        LoadCursors();
    if (instance == NULL || id > 0xFFFF) {
        S4Log("cursor: system cursor %lu not available", id);
        return NULL;
    }
    for (index = 0; index < gCursorTotal; ++index)
        if (gCursors[index].id == id)
            return (HCURSOR)&gCursors[index];
    S4Log("cursor: no pointer %lu in S4Cursors.dat", id);
    return NULL;
}

HCURSOR SetCursor(HCURSOR cursor)
{
    S4Cursor *previous = gCurrent;

    if (cursor != (HCURSOR)previous)
        gChanged = 1;
    gCurrent = (S4Cursor *)cursor;
    return (HCURSOR)previous;
}

HCURSOR GetCursor(void)
{
    return (HCURSOR)gCurrent;
}

/* The display counter as Windows keeps it: shown while it is >= 0. */
int ShowCursor(BOOL show)
{
    int before = gShowCount >= 0;

    gShowCount += show ? 1 : -1;
    if ((gShowCount >= 0) != before)
        gChanged = 1;
    return gShowCount;
}

/* Only the class cursor is kept; Windows shows it when the pointer
   enters the window, the game sets the same one with SetCursor. */
DWORD SetClassLongA(HWND window, int index, LONG value)
{
    DWORD previous = 0;

    (void)window;
    if (index == GCL_HCURSOR) {
        previous = (DWORD)gClassCursor;
        gClassCursor = (S4Cursor *)value;
    } else {
        S4Log("cursor: SetClassLongA index %d ignored", index);
    }
    return previous;
}

int S4CursorVisible(void)
{
    return gCurrent != NULL && gShowCount >= 0;
}

int S4CursorTakeChange(void)
{
    int changed = gChanged;

    gChanged = 0;
    return changed;
}

/* The square the pointer covers with its hot spot at x, y, clipped to the
   picture; 0 when nothing of it is inside or it is hidden. */
int S4CursorBounds(int x, int y, int width, int height, RECT *area)
{
    if (!S4CursorVisible())
        return 0;
    area->left = x - gCurrent->hotX;
    area->top = y - gCurrent->hotY;
    area->right = area->left + 32;
    area->bottom = area->top + 32;
    if (area->left < 0)
        area->left = 0;
    if (area->top < 0)
        area->top = 0;
    if (area->right > width)
        area->right = width;
    if (area->bottom > height)
        area->bottom = height;
    return area->left < area->right && area->top < area->bottom;
}

/* Draws the pointer into a 16-bit picture as Windows does (screen AND
   mask XOR image), keeping what it covers for S4CursorUndraw. */
int S4CursorDraw(unsigned short *pixels, unsigned int pitch, int width, int height, int x, int y,
                 RECT *area)
{
    unsigned short white = S4DDrawIsRGB555() ? 0x7FFF : 0xFFFF;
    int row, column, left, top;

    gDrawn = 0;
    if (pixels == NULL || !S4CursorBounds(x, y, width, height, area))
        return 0;
    left = x - gCurrent->hotX;
    top = y - gCurrent->hotY;
    for (row = area->top; row < area->bottom; ++row) {
        unsigned short *line = (unsigned short *)((unsigned char *)pixels + row * pitch);
        unsigned short *under = gUnder + (row - area->top) * 32;
        unsigned long mask = gCurrent->mask[row - top], image = gCurrent->image[row - top];

        for (column = area->left; column < area->right; ++column) {
            unsigned long bit = 0x80000000UL >> (column - left);
            unsigned short pixel = line[column];

            *under++ = pixel;
            if (!(mask & bit))
                pixel = 0;
            if (image & bit)
                pixel ^= white;
            line[column] = pixel;
        }
    }
    gUnderRect = *area;
    gDrawn = 1;
    return 1;
}

void S4CursorUndraw(unsigned short *pixels, unsigned int pitch)
{
    int row;

    if (!gDrawn || pixels == NULL)
        return;
    for (row = gUnderRect.top; row < gUnderRect.bottom; ++row)
        memcpy((unsigned char *)pixels + row * pitch + gUnderRect.left * 2,
               gUnder + (row - gUnderRect.top) * 32,
               (size_t)(gUnderRect.right - gUnderRect.left) * 2);
    gDrawn = 0;
}
