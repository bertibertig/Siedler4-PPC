// GfxEngine.dll's exported interface IGfxEngine (names and signatures from
// the export table), as far as the game uses it so far. The engine itself
// is not reconstructed yet: GfxEngine.cpp is a logged stand-in for the
// GUI-only mode of the front end (DirectDraw 7 surfaces, one per GUI
// layer), replaced by the reconstruction in Phase 2.
#ifndef GFXENGINE_H
#define GFXENGINE_H

#include "win32.h"

// CreateGuiSurface's description: the layer's rectangle on the screen and
// whether colour 0x001F is transparent (+0x10; GuiEngine2 always sets it).
struct GFX_ENGINE_GUI_SURFACE_DESCRIPTION {
    int left, top, right, bottom;
    bool keyed;
};

class IGfxEngine {
public:
    // GfxEngine.dll 0x18C06B60 ConvertRgbToHicol (static): 8-bit channels to
    // the screen's 16-bit format, each rounded to nearest.
    static unsigned short ConvertRgbToHicol(int red, int green, int blue);

    // Stand-in for InitEngine in "GUI only mode" (the front end runs at
    // 800x600, trace "GFX ENGINE: GUI only mode: 1").
    bool InitGuiMode(int width, int height);
    void Shutdown();

    // 0x18C080B0: in the GUI-only mode a layer's surface is made once; a
    // later dialog on the same layer keeps its size and place (-1).
    int CreateGuiSurface(int layer, GFX_ENGINE_GUI_SURFACE_DESCRIPTION *description);
    bool DestroyGuiSurface(int layer);                           // 0x18C08270
    bool SetVisibilityOfGuiSurface(int layer, bool visible);     // 0x18C08430
    bool SetGuiSurfacePosition(int layer, int x, int y);         // 0x18C08470
    bool GetGuiSurfacePosition(int layer, RECT &rect);           // 0x18C08500
    bool SolidColorFillGuiSurface(int layer, unsigned char red, unsigned char green,
                                  unsigned char blue);
    // The layer's pixels (16 bit) for writing; pitch gets the row length
    // in bytes.
    unsigned short *BeginWriteToSurface(int layer, unsigned int &pitch);
    bool EndWriteToSurface(int layer);
    // A GDI DC on the layer for text output.
    bool GetGuiSurfaceDC(int layer, HDC *dc);
    bool ReleaseGuiSurfaceDC(int layer, HDC dc);
    // Puts the visible GUI layers on the back buffer; ShowFrame flips.
    bool RenderFrame(bool, bool);
    bool ShowFrame();
    bool IsGuiMode();
    // 0x18C05E00: 1 for RGB555, 2 for RGB565 (0x18C39024).
    int GetGfxMode();
    // The mouse pointer: one of 36 Windows cursors (0x18C0F9A0, 0x18C0FA30,
    // 0x18C0FA50); the port draws it in software (Platform/cursor.c).
    void SetCursorShape(bool visible, int shape);
    int GetCursorShape();
    bool IsCursorVisible();
    int GetOutputWidth();
    int GetOutputHeight();
};

#endif
