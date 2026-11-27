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

// What the game's object callback returns for an entity (S4_Main.exe fills
// one static 0x2D0-byte buffer, 0x00732C98; the engine reads the fields
// below). The image and palette point into the Gfx files as they are on
// disk; the engine clears image after drawing it.
struct SGfxObjectPart {                // an image drawn at an offset
    const unsigned char *image;        // +0x00
    const unsigned char *palette;      // +0x04
    int x, y;                          // +0x08, +0x0C: from the building's place
};

struct SGfxObjectInfo {
    const unsigned char *image;        // +0x00
    const unsigned char *palette;      // +0x04: 16-bit colours, little-endian
    unsigned char icon[3];             // +0x14-0x16 (not drawn yet)
    // the buildings (0x18C17350)
    int flagX, flagY;                  // +0x18, +0x1C: the flag pole from the building's place
    const unsigned char *parts[10];    // +0x20-0x44: the patches, same place and palette
    const unsigned char *banner;       // +0x48: the player's banner at the pole
    const unsigned char *bannerPalette;  // +0x4C
    const unsigned char *flag;         // +0x50: the pole
    const unsigned char *flagPalette;  // +0x54
    const unsigned char *image2;       // +0x58: drawn under the building (not used by the game yet)
    unsigned short building;           // +0x5C: construction progress, 0 finished
    SGfxObjectPart heads[6];           // +0x68
    SGfxObjectPart settlers[0x15];     // +0xC8: settler images (byte header), player colours
    SGfxObjectPart extras[10];         // +0x218
    // the effects (IGfxEffects, S4_Main.exe's 0x00789968)
    float effectX, effectY;            // +0x2B8, +0x2BC: the world position (pixels)
    int effectTileX, effectTileY;      // +0x2C0, +0x2C4: the tile
    unsigned char kind;                // +0x2C8: 1 settler, 8 building, 0x10/0x20 objects, 0x80 effect
    unsigned char effectMode;          // +0x2C9: effects >= 0xC0 are drawn after all objects
    unsigned char visible;             // +0x2CA
    unsigned char colour;              // +0x2CB: the player colour
    unsigned char progress;            // +0x2CC: the way to the next tile, 0-255
    unsigned char direction;           // +0x2CD: 0-5 (the tile it comes from), 0xFF none
};

// The game's effect system as the object pass sees it (IGfxEffects,
// S4_Main.exe's CEffects at its vtable 0x005D6F74, set by
// SetEffectSystemInterfacePtr 0x18C22F20). The engine calls Begin once per
// picture with the visible area, FirstInRow for each map row and Next until
// it returns NULL; each effect comes as a filled object picture.
class IGfxEffects {
public:
    virtual void Begin(int left, int top, int right, int bottom, int extra) = 0;  // +0x00
    virtual SGfxObjectInfo *FirstInRow(int row) = 0;                              // +0x04
    virtual SGfxObjectInfo *Next() = 0;                                           // +0x08
protected:
    ~IGfxEffects() {}
};

// SetObjectLayerAccess's function (__fastcall in the original): an entity
// id from the layers -> its picture, or NULL (0x00476D00 in the game; the
// engine passes -1 as the second argument).
typedef SGfxObjectInfo *(*GfxObjectCallback)(unsigned int id, int);

// SetGfxObject's object: a picture the engine draws over the objects at a
// tile (the building under the pointer while placing; S4_Main.exe's
// 0x00794C20, 0x2E0 bytes). enable < 0: none.
struct SGfxObject {
    int enable;                        // +0x00
    int x, y;                          // +0x04, +0x08: the tile
    SGfxObjectInfo info;               // +0x0C
    bool visible;                      // +0x2DC
};

// SetIconCallbacks' functions (__fastcall in the original): the engine
// asks per map row first the row, then the row's tiles from left to right
// for their icon (0 none, 0xFF none further in this row).
typedef void (*GfxIconRowCallback)(int row);
typedef unsigned char (*GfxIconCallback)(int x);

// A player colour, 8 bits per channel in ints (GetPlayerColor).
struct SGfxColor {
    int red, green, blue;
};

// The minimap's game callbacks (__fastcall in the original), asked per
// map tile: the colour of what stands there (NULL: nothing to show), and
// for a border tile the index of its owner's colour (1-8: player colours
// 0-7, 0 black).
typedef SGfxColor *(*GfxMiniMapColorCallback)(unsigned int tile);
typedef int (*GfxOwnerIdCallback)(int tile);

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
    // 0x18C07EE0: the same on the first free layer (0-13); its number or -1.
    int CreateGuiSurface(GFX_ENGINE_GUI_SURFACE_DESCRIPTION *description);
    bool DestroyGuiSurface(int layer);                           // 0x18C08270
    bool SetVisibilityOfGuiSurface(int layer, bool visible);     // 0x18C08430
    bool SetGuiSurfacePosition(int layer, int x, int y);         // 0x18C08470
    bool GetGuiSurfacePosition(int layer, RECT &rect);           // 0x18C08500
    bool SolidColorFillGuiSurface(int layer, unsigned char red, unsigned char green,
                                  unsigned char blue);
    // 0x18C10800: the same in a rectangle of the layer (right and bottom
    // exclusive).
    bool SolidColorFillGuiSurface(int layer, unsigned char red, unsigned char green,
                                  unsigned char blue, RECT rect);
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
    void FixCursor(bool fixed);                                      // 0x18C0FA60
    int GetCursorShape();
    bool IsCursorVisible();
    int GetOutputWidth();
    int GetOutputHeight();

    // The landscape (Landscape.cpp; software or hardware renderer).
    void SetReloadCallback(GfxReloadCallback callback);              // 0x18C06E10
    void SetGfxLayerAccess(int size, T_GFX_MAP_ELEMENT *elements);   // 0x18C05020
    // 0x18C07A40 (0x18C02070): tile (x, y) may become terrain type: each
    // of its six neighbours is the same type or one type may border.
    bool CanChangeGround(int x, int y, int type);
    // 0x18C06C10: tile (x, y) changed; its shading and the one above
    // again (0x18C02590), the landscape drawn again.
    void UpdateWorldPosition(int x, int y);
    void SetCameraMode(int mode);                                    // 0x18C05120
    // The fog (the tiles' light indices: bits 0-2 the old level, 3-5 the
    // new one, 7 black): the fading step 0-15 between them, the row above
    // which the old levels show (fading step 15 below), and the rows
    // whose levels changed (last < 0: none).
    void SetFoggingFadingStep(int step);                             // 0x18C07C40
    void SetFoggingUpdateMode(int row);                              // 0x18C07CA0
    void SetFoggingRange(int first, int last);                       // 0x18C07CC0
    void SetTriangleSize(int size);                                  // 0x18C05160
    void SetScrollOffsets(int x, int y);                             // 0x18C050B0
    // 0x18C06910: the screen position of tile (x, y) at the current
    // scroll; 3 when it is on the screen, 0 outside the map or the screen.
    static int GetScreenOffsetsByMapIndices(int x, int y, int &screenX, int &screenY);
    // 0x18C05E60 GetClosestMapPoint: the tile whose point is nearest to
    // the screen position (y << 16 | x in result); false outside the map.
    // Port: the original estimates the tile, corrects for its height and
    // takes the nearest of 7; the port searches the rows the heights can
    // move to that point.
    static bool GetClosestMapPoint(int screenX, int screenY, unsigned int &result);
    // 0x18C05090: the object layers, one u16 entity id per tile: the
    // moving ones (settlers, animals) and the fixed ones (objects,
    // buildings, piles).
    void SetObjectLayerAccess(GfxObjectCallback callback, const unsigned short *moving,
                              const unsigned short *fixed);
    // Port: the landscape's area of the screen (left of it the GUI) and
    // switching the landscape on before the first frame, in hardware
    // (GameSettings LandscapeHardware; software when not available) and
    // with 256x256 hardware textures (TextureQuality) (InitEngine's game
    // mode, 0x18C05220, is not reconstructed yet).
    bool InitLandscape(int guiWidth, bool hardware, bool highTextures);
    void ShutdownLandscape();

    // The minimap (MiniMap.cpp): 240 x 160 at (x, y) on the screen.
    bool EnableMiniMap(bool on, int x, int y, HWND window);         // 0x18C06AA0
    void ForceMiniMapRefresh();                                      // 0x18C06C00
    void SetMiniMapColorCallback(GfxMiniMapColorCallback callback);  // 0x18C06B50
    void SetOwnerIDCallback(GfxOwnerIdCallback callback);            // 0x18C06E20

    // The icon layer over the objects (Objects.cpp): icons 0-255 (an image
    // of the objects' format; the palette of the last icon put is the
    // palette of all), asked per tile through the callbacks while on.
    void SetIconCallbacks(GfxIconRowCallback row, GfxIconCallback icon);  // 0x18C06D00
    void SetEffectSystemInterfacePtr(IGfxEffects *effects);               // 0x18C22F20
    // The landscape objects (Objects.cpp): the border stones are the ids
    // first..first+count-1 (one per player, 8), put image by image with
    // PutLandscapeObject; the waves' ids (SetIndexWave1-16) not yet.
    void SetIndexBorderstone(int first, int count);                  // 0x18C07080
    bool PutLandscapeObject(int id, const void *image, const void *palette);  // 0x18C070A0
    void EnableIconLayer(bool on);                                   // 0x18C06D20
    bool PutAccessoryIcon(int index, const void *image, const void *palette);  // 0x18C06DE0
    // 0x18C076E0: the object is copied (NULL: none).
    void SetGfxObject(const SGfxObject *object);

    // Player colours 0-7 (Objects.cpp): the defaults of 0x18C337C0 (the
    // game never calls SetPlayerColor 0x18C069F0); false outside 0-7.
    bool GetPlayerColor(int player, SGfxColor &colour);              // 0x18C06A60
};

#endif
