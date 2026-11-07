// GfxEngine.dll: logged stand-in for the GUI-only mode (see GfxEngine.h).
// Not game behaviour beyond what the interface promises: the reconstructed
// engine replaces this file. It sets the screen up the way the original
// does (IDirectDraw7, exclusive full screen, a primary with one back
// buffer) and keeps each GUI layer as an off-screen surface. The GUI
// surfaces, their placing, clipping and colour key are reconstructed
// (0x18C080B0-0x18C08920); unlike the original, which composes and flips
// the whole screen every frame, RenderFrame composes only the screen
// areas that changed and ShowFrame copies only those to the primary
// surface (same picture, a fraction of the copying on the Mac).

#include <string.h>

#include "win32.h"
#include "ddraw.h"
#include "s4_platform.h"
#include "s4_prof.h"
#include "GfxEngine/GfxEngine.h"
#include "GfxEngine/Landscape.h"
#include "BB_Support/BBSupport.h"

extern HWND g_hMainWindow;
extern HINSTANCE g_hInstance;

namespace {

enum { kLayers = 14 };

// A GUI layer: its surface (0x18C664F4 +0x110), place (0x18C40A68,
// 0x14 bytes with the colour key flag), the part on the screen and the
// matching part of the surface (0x18C40B88, 0x18C40D60) and visibility
// (0x18C40D50).
struct SGuiLayer {
    IDirectDrawSurface7 *surface;
    RECT rect;
    bool keyed;
    RECT target, source;
    bool visible;
};

IDirectDraw7 *gDirectDraw;
IDirectDrawSurface7 *gPrimary;
IDirectDrawSurface7 *gBack;
IDirectDrawSurface7 *gLandscape;       // port: the landscape picture (Landscape.cpp)
IDirectDrawSurface7 *gMiniMap;         // +0x108: the minimap (MiniMap.cpp)
IDirectDrawSurface7 *gMiniFrame;       // +0x10C: its frame of the visible part
SGuiLayer gLayer[kLayers];
int gWidth, gHeight;
// The screen areas changed since the last RenderFrame, and the ones it
// composed for ShowFrame (port: dirty rectangles).
enum { kMaxDirty = 16 };
RECT gDirty[kMaxDirty];
int gDirtyCount;
RECT gComposed[kMaxDirty];
int gComposedCount;
bool gRendered;                        // RenderFrame drew, ShowFrame flips
bool gBackStale;                       // port: a Flip left the previous picture in the back buffer

// The mouse pointers (resource groups 101-147, one per shape).
enum { kCursorShapes = 36 };
const unsigned short kCursorId[kCursorShapes] = {
    0x65, 0x66, 0x6D, 0x6E, 0x6F, 0x70, 0x71, 0x72, 0x77, 0x78, 0x79, 0x7A,
    0x7B, 0x7C, 0x7D, 0x7E, 0x7F, 0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86,
    0x87, 0x88, 0x89, 0x8B, 0x8C, 0x8D, 0x8E, 0x8F, 0x90, 0x91, 0x92, 0x93,
};
HCURSOR gCursor[kCursorShapes];        // 0x18C65DCC
HCURSOR gPreviousCursor;               // 0x18C665A8: the window's cursor before
bool gCursorVisible;                   // 0x18C38FA8
bool gCursorFixed;                     // 0x18C665B0
int gCursorShape = -1;                 // 0x18C38FAC

// GfxEngine.dll 0x18C0C60F (in InitEngine): the window's own cursor is
// restored if the engine set one before, then the pointers are loaded.
void LoadCursors()
{
    if (gPreviousCursor != NULL) {
        SetClassLongA(g_hMainWindow, GCL_HCURSOR, (LONG)gPreviousCursor);
        SetCursor(gPreviousCursor);
        gPreviousCursor = NULL;
    }
    gCursorVisible = true;
    gCursorFixed = false;
    gCursorShape = -1;
    for (int i = 0; i < kCursorShapes; ++i)
        gCursor[i] = LoadCursorA(g_hInstance, MAKEINTRESOURCE(kCursorId[i]));
}

bool Intersect(const RECT &a, const RECT &b, RECT &out)
{
    out.left = a.left > b.left ? a.left : b.left;
    out.top = a.top > b.top ? a.top : b.top;
    out.right = a.right < b.right ? a.right : b.right;
    out.bottom = a.bottom < b.bottom ? a.bottom : b.bottom;
    return out.left < out.right && out.top < out.bottom;
}

void Unite(RECT &a, const RECT &b)
{
    if (b.left < a.left)
        a.left = b.left;
    if (b.top < a.top)
        a.top = b.top;
    if (b.right > a.right)
        a.right = b.right;
    if (b.bottom > a.bottom)
        a.bottom = b.bottom;
}

// A changed screen area; overlapping areas are merged, too many become
// their bounding box.
void AddDirty(const RECT &area)
{
    RECT rect, screen = {0, 0, gWidth, gHeight}, common;

    if (!Intersect(area, screen, rect))
        return;
    for (int i = 0; i < gDirtyCount; ++i) {
        RECT grown = gDirty[i];

        // Touching or overlapping areas merge (and the merged one may
        // now overlap others: start over).
        grown.left--; grown.top--; grown.right++; grown.bottom++;
        if (Intersect(grown, rect, common)) {
            Unite(rect, gDirty[i]);
            gDirty[i] = gDirty[--gDirtyCount];
            i = -1;
        }
    }
    if (gDirtyCount == kMaxDirty) {
        for (int i = 1; i < gDirtyCount; ++i)
            Unite(gDirty[0], gDirty[i]);
        gDirtyCount = 1;
        Unite(gDirty[0], rect);
        return;
    }
    gDirty[gDirtyCount++] = rect;
}

SGuiLayer *Layer(int layer)
{
    if (layer < 0 || layer >= kLayers || gLayer[layer].surface == NULL)
        return NULL;
    return &gLayer[layer];
}

}  // namespace

unsigned short IGfxEngine::ConvertRgbToHicol(int red, int green, int blue)
{
    // 565 as measured in the oracle (tools/x86oracle/test_modules.py);
    // 555 assumed to round the same way until GfxEngine's 555 path is
    // reconstructed.
    if (S4DDrawIsRGB555())
        return (unsigned short)((((red * 31 + 127) / 255) << 10) | (((green * 31 + 127) / 255) << 5) |
                                ((blue * 31 + 127) / 255));
    return (unsigned short)((((red * 31 + 127) / 255) << 11) | (((green * 63 + 127) / 255) << 5) |
                            ((blue * 31 + 127) / 255));
}

bool IGfxEngine::InitGuiMode(int width, int height)
{
    IDirectDraw *directDraw = NULL;
    DDSURFACEDESC2 desc;
    DDSCAPS2 caps;

    S4Log("unported: IGfxEngine::InitEngine (GUI-only stand-in, %dx%d)", width, height);
    BBSupportTracePrintF(1, "GFX ENGINE: GUI only mode: 1");
    if (DirectDrawCreate(NULL, &directDraw, NULL) != DD_OK ||
        directDraw->QueryInterface(&IID_IDirectDraw7, (void **)&gDirectDraw) != DD_OK)
        return false;
    directDraw->Release();
    gDirectDraw->SetCooperativeLevel(g_hMainWindow, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN);
    if (gDirectDraw->SetDisplayMode(width, height, 16, 0, 0) != DD_OK)
        return false;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT;
    desc.ddsCaps.dwCaps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX;
    desc.dwBackBufferCount = 1;
    if (gDirectDraw->CreateSurface(&desc, &gPrimary, NULL) != DD_OK)
        return false;
    memset(&caps, 0, sizeof(caps));
    caps.dwCaps = DDSCAPS_BACKBUFFER;
    if (gPrimary->GetAttachedSurface(&caps, &gBack) != DD_OK)
        return false;
    gWidth = width;
    gHeight = height;
    LoadCursors();
    BBSupportTracePrintF(1, "GFX ENGINE: Size of render surface: %d x %d", width, height);
    return true;
}

void IGfxEngine::Shutdown()
{
    for (int i = 0; i < kLayers; ++i)
        DestroyGuiSurface(i);
    if (gLandscape)
        gLandscape->Release();
    gLandscape = NULL;
    if (gMiniMap)
        gMiniMap->Release();
    if (gMiniFrame)
        gMiniFrame->Release();
    gMiniMap = gMiniFrame = NULL;
    if (gBack)
        gBack->Release();
    if (gPrimary)
        gPrimary->Release();
    if (gDirectDraw)
        gDirectDraw->Release();
    gBack = gPrimary = NULL;
    gDirectDraw = NULL;
}

namespace {

// 0x18C08920: the layer's rectangle clipped to the screen, and the same
// cut from its surface.
void ClipLayer(SGuiLayer *gui)
{
    gui->target = gui->rect;
    gui->source.left = gui->source.top = 0;
    gui->source.right = gui->rect.right - gui->rect.left;
    gui->source.bottom = gui->rect.bottom - gui->rect.top;
    if (gui->target.bottom > gHeight) {
        gui->source.bottom -= gui->target.bottom - gHeight;
        gui->target.bottom = gHeight;
    }
    if (gui->target.right > gWidth) {
        gui->source.right -= gui->target.right - gWidth;
        gui->target.right = gWidth;
    }
    if (gui->target.top < 0) {
        gui->source.top -= gui->target.top;
        gui->target.top = 0;
    }
    if (gui->target.left < 0) {
        gui->source.left -= gui->target.left;
        gui->target.left = 0;
    }
}

}  // namespace

int IGfxEngine::CreateGuiSurface(int layer, GFX_ENGINE_GUI_SURFACE_DESCRIPTION *description)
{
    DDSURFACEDESC2 desc;
    DDCOLORKEY key;
    SGuiLayer *gui;

    if (layer < 0 || layer >= kLayers || gDirectDraw == NULL)
        return -1;
    gui = &gLayer[layer];
    if (gui->surface != NULL) {
        // Port: the original refuses a used layer (-1) with separate GUI
        // surfaces (render configuration +2, 0x18C38FCA) and only moves it
        // without (S4_Main clears +2 with a game running, 0x004EC2D4).
        // In s4ref a bigger dialog on the layer shows whole (the military
        // window, dialog 0x10, after the build menu on layer 2), so the
        // port moves a layer of the same size and makes a new surface for
        // another size (the old one would be drawn past its end).
        if (gui->rect.right - gui->rect.left == description->right - description->left &&
            gui->rect.bottom - gui->rect.top == description->bottom - description->top) {
            SetGuiSurfacePosition(layer, description->left, description->top);
            return layer;
        }
        DestroyGuiSurface(layer);
    }
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    desc.dwWidth = (DWORD)(description->right - description->left);
    desc.dwHeight = (DWORD)(description->bottom - description->top);
    if (gDirectDraw->CreateSurface(&desc, &gui->surface, NULL) != DD_OK) {
        BBSupportTracePrintF(0, "GFX ENGINE: Not enough memory to create surface object!");
        gui->surface = NULL;
        return -1;
    }
    // The colour key 0x18C38FC0: 0x001F.
    key.dwColorSpaceLowValue = key.dwColorSpaceHighValue = 0x1F;
    gui->surface->SetColorKey(DDCKEY_SRCBLT, &key);
    gui->rect.left = description->left;
    gui->rect.top = description->top;
    gui->rect.right = description->right;
    gui->rect.bottom = description->bottom;
    gui->keyed = description->keyed;
    gui->visible = false;
    ClipLayer(gui);
    return layer;
}

// 0x18C07EE0
int IGfxEngine::CreateGuiSurface(GFX_ENGINE_GUI_SURFACE_DESCRIPTION *description)
{
    for (int layer = 0; layer < kLayers; ++layer) {
        if (gLayer[layer].surface == NULL)
            return CreateGuiSurface(layer, description);
    }
    return -1;
}

// 0x18C08470: moved, same size.
bool IGfxEngine::SetGuiSurfacePosition(int layer, int x, int y)
{
    SGuiLayer *gui = Layer(layer);

    if (gui == NULL)
        return false;
    gui->rect.right += x - gui->rect.left;
    gui->rect.bottom += y - gui->rect.top;
    gui->rect.left = x;
    gui->rect.top = y;
    if (gui->visible)
        AddDirty(gui->target);
    ClipLayer(gui);
    if (gui->visible)
        AddDirty(gui->target);
    return true;
}

bool IGfxEngine::GetGuiSurfacePosition(int layer, RECT &rect)
{
    SGuiLayer *gui = Layer(layer);

    if (gui == NULL)
        return false;
    rect = gui->rect;
    return true;
}

bool IGfxEngine::DestroyGuiSurface(int layer)
{
    SGuiLayer *gui = Layer(layer);

    if (gui == NULL)
        return false;
    if (gui->visible)
        AddDirty(gui->target);
    gui->surface->Release();
    gui->surface = NULL;
    return true;
}

bool IGfxEngine::SetVisibilityOfGuiSurface(int layer, bool visible)
{
    SGuiLayer *gui = Layer(layer);

    if (gui == NULL)
        return false;
    if (gui->visible != visible)
        AddDirty(gui->target);
    gui->visible = visible;
    return true;
}

bool IGfxEngine::SolidColorFillGuiSurface(int layer, unsigned char red, unsigned char green,
                                          unsigned char blue)
{
    SGuiLayer *gui = Layer(layer);
    DDBLTFX fx;

    if (gui == NULL)
        return false;
    memset(&fx, 0, sizeof(fx));
    fx.dwSize = sizeof(fx);
    fx.dwFillColor = ConvertRgbToHicol(red, green, blue);
    if (gui->visible)
        AddDirty(gui->target);
    return gui->surface->Blt(NULL, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx) == DD_OK;
}

// 0x18C10800
bool IGfxEngine::SolidColorFillGuiSurface(int layer, unsigned char red, unsigned char green,
                                          unsigned char blue, RECT rect)
{
    SGuiLayer *gui = Layer(layer);
    DDBLTFX fx;

    if (gui == NULL)
        return false;
    memset(&fx, 0, sizeof(fx));
    fx.dwSize = sizeof(fx);
    fx.dwFillColor = ConvertRgbToHicol(red, green, blue);
    if (gui->visible)
        AddDirty(gui->target);
    return gui->surface->Blt(&rect, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx) == DD_OK;
}

unsigned short *IGfxEngine::BeginWriteToSurface(int layer, unsigned int &pitch)
{
    SGuiLayer *gui = Layer(layer);
    DDSURFACEDESC2 desc;

    if (gui == NULL)
        return NULL;
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    if (gui->surface->Lock(NULL, &desc, DDLOCK_WAIT, NULL) != DD_OK)
        return NULL;
    pitch = (unsigned int)desc.lPitch;
    return (unsigned short *)desc.lpSurface;
}

bool IGfxEngine::GetGuiSurfaceDC(int layer, HDC *dc)
{
    SGuiLayer *gui = Layer(layer);

    return gui != NULL && gui->surface->GetDC(dc) == DD_OK;
}

bool IGfxEngine::ReleaseGuiSurfaceDC(int layer, HDC dc)
{
    SGuiLayer *gui = Layer(layer);

    if (gui == NULL)
        return false;
    if (gui->visible)
        AddDirty(gui->target);
    return gui->surface->ReleaseDC(dc) == DD_OK;
}

bool IGfxEngine::EndWriteToSurface(int layer)
{
    SGuiLayer *gui = Layer(layer);

    if (gui == NULL)
        return false;
    if (gui->visible)
        AddDirty(gui->target);
    return gui->surface->Unlock(NULL) == DD_OK;
}

namespace {

// Port: the minimap's two surfaces, cleared to their colour key 0 (the
// original keys them with 0x18C38FC0 as the GUI layers; no minimap pixel
// is 0 either).
IDirectDrawSurface7 *MiniMapSurface()
{
    DDSURFACEDESC2 desc;
    DDCOLORKEY key;
    IDirectDrawSurface7 *surface;

    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    desc.dwWidth = 240;
    desc.dwHeight = 160;
    if (gDirectDraw->CreateSurface(&desc, &surface, NULL) != DD_OK)
        return NULL;
    key.dwColorSpaceLowValue = key.dwColorSpaceHighValue = 0;
    surface->SetColorKey(DDCKEY_SRCBLT, &key);
    return surface;
}

// RenderFrame's minimap part: draws what changed (0x18C05A0A-0x18C05A9E)
// and marks its area.
void UpdateMiniMap()
{
    DDSURFACEDESC2 map, frame;
    RECT rect;

    if (!MiniMapRect(rect))
        return;
    if (gMiniMap == NULL && (gMiniMap = MiniMapSurface()) == NULL)
        return;
    if (gMiniFrame == NULL && (gMiniFrame = MiniMapSurface()) == NULL)
        return;
    memset(&map, 0, sizeof(map));
    map.dwSize = sizeof(map);
    frame = map;
    if (gMiniMap->Lock(NULL, &map, DDLOCK_WAIT, NULL) != DD_OK)
        return;
    if (gMiniFrame->Lock(NULL, &frame, DDLOCK_WAIT, NULL) != DD_OK) {
        gMiniMap->Unlock(NULL);
        return;
    }
    bool changed = MiniMapUpdate((unsigned short *)map.lpSurface, (int)map.lPitch,
                                 (unsigned short *)frame.lpSurface, (int)frame.lPitch, S4DDrawIsRGB555());
    gMiniFrame->Unlock(NULL);
    gMiniMap->Unlock(NULL);
    if (changed)
        AddDirty(rect);
}

}  // namespace

// RenderFrame composes the changed screen areas on the back buffer, each
// from the layers that reach into it (0x18C08560: layer 0 to 13, clipped,
// through the colour key); ShowFrame copies them to the primary surface,
// which presents only those. Unchanged pictures are presented again five
// times a second (autotest shots wait for a picture shown) without
// composing.
bool IGfxEngine::RenderFrame(bool, bool)
{
    // Port: the landscape has its own surface, drawn again only when it
    // changed, under the GUI layers of every changed area.
    if (gBack != NULL && LandscapeChanged()) {
        DDSURFACEDESC2 desc;
        RECT screen = {0, 0, gWidth, gHeight};

        memset(&desc, 0, sizeof(desc));
        desc.dwSize = sizeof(desc);
        if (gLandscape == NULL) {
            desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
            desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN;
            desc.dwWidth = gWidth;
            desc.dwHeight = gHeight;
            if (gDirectDraw->CreateSurface(&desc, &gLandscape, NULL) != DD_OK)
                gLandscape = NULL;
            memset(&desc, 0, sizeof(desc));
            desc.dwSize = sizeof(desc);
        }
        if (gLandscape != NULL && gLandscape->Lock(NULL, &desc, DDLOCK_WAIT, NULL) == DD_OK) {
            S4_PROF_BEGIN(S4_PROF_LANDSCAPE);
            LandscapeRender((unsigned short *)desc.lpSurface, (int)desc.lPitch, gWidth, gHeight,
                            S4DDrawIsRGB555());
            S4_PROF_END(S4_PROF_LANDSCAPE);
            gLandscape->Unlock(NULL);
        }
        gDirtyCount = 0;
        AddDirty(screen);
    }
    // The objects move every frame: the whole picture is composed again
    // (the original draws everything every frame).
    bool objects = gBack != NULL && gLandscape != NULL && ObjectsOn();
    if (objects) {
        RECT screen = {0, 0, gWidth, gHeight};

        gDirtyCount = 0;
        AddDirty(screen);
    }
    if (gBack != NULL)
        UpdateMiniMap();
    if (gBack == NULL || gDirtyCount == 0)
        return true;
    // After a Flip the back buffer holds the picture before the last one;
    // a partial picture needs the shown one under it (once, when the
    // whole pictures stop).
    if (gBackStale) {
        gBackStale = false;
        if (!objects)
            gBack->BltFast(0, 0, gPrimary, NULL, DDBLTFAST_WAIT);
    }
    S4_PROF_BEGIN(S4_PROF_COMPOSE);
    if (objects) {
        DDSURFACEDESC2 desc;

        gBack->Blt(&gDirty[0], gLandscape, &gDirty[0], 0, NULL);
        memset(&desc, 0, sizeof(desc));
        desc.dwSize = sizeof(desc);
        if (gBack->Lock(NULL, &desc, DDLOCK_WAIT, NULL) == DD_OK) {
            S4_PROF_BEGIN(S4_PROF_OBJECTS);
            ObjectsRender((unsigned short *)desc.lpSurface, (int)desc.lPitch, gWidth, gHeight,
                          S4DDrawIsRGB555());
            S4_PROF_END(S4_PROF_OBJECTS);
            gBack->Unlock(NULL);
        }
    }
    for (int d = 0; d < gDirtyCount; ++d) {
        if (gLandscape != NULL && !objects)
            gBack->Blt(&gDirty[d], gLandscape, &gDirty[d], 0, NULL);
        // The minimap over the landscape, under the GUI (0x18C05AB9; the
        // layers follow in 0x18C08560).
        RECT mini, cut;
        if (gMiniMap != NULL && MiniMapRect(mini) && Intersect(mini, gDirty[d], cut)) {
            RECT source = {cut.left - mini.left, cut.top - mini.top, cut.right - mini.left,
                           cut.bottom - mini.top};

            gBack->Blt(&cut, gMiniMap, &source, DDBLT_KEYSRC, NULL);
            gBack->Blt(&cut, gMiniFrame, &source, DDBLT_KEYSRC, NULL);
        }
        for (int i = 0; i < kLayers; ++i) {
            SGuiLayer *gui = &gLayer[i];
            RECT target, source;

            if (gui->surface == NULL || !gui->visible || gui->rect.top >= gHeight ||
                gui->rect.left >= gWidth || !Intersect(gui->target, gDirty[d], target))
                continue;
            source.left = gui->source.left + target.left - gui->target.left;
            source.top = gui->source.top + target.top - gui->target.top;
            source.right = source.left + (target.right - target.left);
            source.bottom = source.top + (target.bottom - target.top);
            gBack->Blt(&target, gui->surface, &source, gui->keyed ? DDBLT_KEYSRC : 0, NULL);
        }
        // Several frames may be composed before one is shown.
        if (gComposedCount < kMaxDirty) {
            gComposed[gComposedCount++] = gDirty[d];
        } else {
            for (int c = 1; c < gComposedCount; ++c)
                Unite(gComposed[0], gComposed[c]);
            gComposedCount = 1;
            Unite(gComposed[0], gDirty[d]);
        }
    }
    gDirtyCount = 0;
    gRendered = true;
    S4_PROF_END(S4_PROF_COMPOSE);
    return true;
}

bool IGfxEngine::ShowFrame()
{
    static DWORD lastPresent;

    if (gPrimary == NULL)
        return true;
    if (!gRendered) {
        if (GetTickCount() - lastPresent >= 200) {
            DDSURFACEDESC2 desc;

            memset(&desc, 0, sizeof(desc));
            desc.dwSize = sizeof(desc);
            if (gPrimary->Lock(NULL, &desc, DDLOCK_WAIT, NULL) == DD_OK)
                gPrimary->Unlock(NULL);
            lastPresent = GetTickCount();
        }
        return true;
    }
    lastPresent = GetTickCount();
    gRendered = false;
    // Port: a whole new picture (the game's objects) is flipped instead of
    // copied, as DirectDraw's flip chain does (one 1.5 MB copy less).
    if (gComposedCount == 1 && gComposed[0].left == 0 && gComposed[0].top == 0 &&
        gComposed[0].right == gWidth && gComposed[0].bottom == gHeight &&
        gPrimary->Flip(NULL, DDFLIP_WAIT) == DD_OK) {
        gComposedCount = 0;
        gBackStale = true;
        return true;
    }
    for (int c = 0; c < gComposedCount; ++c)
        gPrimary->BltFast((DWORD)gComposed[c].left, (DWORD)gComposed[c].top, gBack, &gComposed[c],
                          DDBLTFAST_WAIT);
    gComposedCount = 0;
    return true;
}

bool IGfxEngine::IsGuiMode()
{
    return gPrimary != NULL;
}

// GfxEngine.dll 0x18C0FA60: while the game scrolls by dragging (it puts
// the system pointer back in the middle on every move), the pointer stays
// drawn where it was. Port: the shell draws the pointer (s4_platform's
// software cursor), so the shell keeps it in place.
void IGfxEngine::FixCursor(bool fixed)
{
    if (gpS4FixPointer)
        gpS4FixPointer(fixed ? 1 : 0);
}

// GfxEngine.dll 0x18C0F9A0: shape 0-35 becomes the window's cursor
// (SetCursor and the class cursor); the pointer is shown or hidden once
// per change. The first SetCursor keeps the window's previous cursor.
void IGfxEngine::SetCursorShape(bool visible, int shape)
{
    if (shape < 0 || shape >= kCursorShapes)
        return;
    if (visible) {
        if (!gCursorVisible) {
            ShowCursor(TRUE);
            gCursorVisible = true;
        }
    } else if (gCursorVisible) {
        ShowCursor(FALSE);
        gCursorVisible = false;
    }
    if (gPreviousCursor == NULL)
        gPreviousCursor = SetCursor(gCursor[shape]);
    else
        SetCursor(gCursor[shape]);
    SetClassLongA(g_hMainWindow, GCL_HCURSOR, (LONG)gCursor[shape]);
    gCursorShape = shape;
}

// GfxEngine.dll 0x18C0FA30
int IGfxEngine::GetCursorShape()
{
    if (gCursorShape == -1)
        gCursorShape = 0;
    return gCursorShape;
}

// GfxEngine.dll 0x18C0FA50
bool IGfxEngine::IsCursorVisible()
{
    return gCursorVisible;
}

int IGfxEngine::GetOutputWidth()
{
    return gWidth;
}

int IGfxEngine::GetOutputHeight()
{
    return gHeight;
}

int IGfxEngine::GetGfxMode()
{
    return S4DDrawIsRGB555() ? 1 : 2;
}
