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

// A landscape tile as the game keeps it (the map's chunk 0xD as is):
// height, terrain type, flags (0x40: the second texture set; bits 0-3 the
// light class when bit 7 is clear) and the light indices (bits 0-2, 3-5).
struct T_GFX_MAP_ELEMENT {
    unsigned char height, type, flags, light;
};

// SetReloadCallback's function: (1 load, 0 release; high-quality
// textures; 555) -> the landscape texture file after its 0x14-byte header.
typedef void *(*GfxReloadCallback)(int request, bool high, bool rgb555);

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

    // The landscape (Landscape.cpp; software renderer only so far).
    void SetReloadCallback(GfxReloadCallback callback);              // 0x18C06E10
    void SetGfxLayerAccess(int size, T_GFX_MAP_ELEMENT *elements);   // 0x18C05020
    void SetCameraMode(int mode);                                    // 0x18C05120
    void SetTriangleSize(int size);                                  // 0x18C05160
    void SetScrollOffsets(int x, int y);                             // 0x18C050B0
    // 0x18C06910: the screen position of tile (x, y) at the current
    // scroll; 3 when it is on the screen, 0 outside the map or the screen.
    static int GetScreenOffsetsByMapIndices(int x, int y, int &screenX, int &screenY);
    // Port: the landscape's area of the screen (left of it the GUI) and
    // switching the software landscape on before the first frame
    // (InitEngine's game mode, 0x18C05220, is not reconstructed yet).
    bool InitLandscape(int guiWidth);
    void ShutdownLandscape();

    // The minimap (MiniMap.cpp): 240 x 160 at (x, y) on the screen.
    bool EnableMiniMap(bool on, int x, int y, HWND window);         // 0x18C06AA0
    void ForceMiniMapRefresh();                                      // 0x18C06C00
};

#endif
