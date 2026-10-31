// GfxEngine.dll: logged stand-in for the GUI-only mode (see GfxEngine.h).
// Not game behaviour beyond what the interface promises: the reconstructed
// engine replaces this file. It sets the screen up the way the original
// does (IDirectDraw7, exclusive full screen, a primary with one back
// buffer) and keeps each GUI layer as an off-screen surface that
// RenderFrame copies onto the back buffer when something changed.

#include <string.h>

#include "win32.h"
#include "ddraw.h"
#include "s4_platform.h"
#include "GfxEngine/GfxEngine.h"
#include "BB_Support/BBSupport.h"

extern HWND g_hMainWindow;

namespace {

enum { kLayers = 14 };

struct SGuiLayer {
    IDirectDrawSurface7 *surface;
    RECT rect;
    bool visible;
};

IDirectDraw7 *gDirectDraw;
IDirectDrawSurface7 *gPrimary;
IDirectDrawSurface7 *gBack;
SGuiLayer gLayer[kLayers];
int gWidth, gHeight;
bool gChanged;
bool gRendered;                        // RenderFrame drew, ShowFrame flips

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
    BBSupportTracePrintF(1, "GFX ENGINE: Size of render surface: %d x %d", width, height);
    return true;
}

void IGfxEngine::Shutdown()
{
    for (int i = 0; i < kLayers; ++i)
        DestroyGuiSurface(i);
    if (gBack)
        gBack->Release();
    if (gPrimary)
        gPrimary->Release();
    if (gDirectDraw)
        gDirectDraw->Release();
    gBack = gPrimary = NULL;
    gDirectDraw = NULL;
}

int IGfxEngine::CreateGuiSurface(int layer, GFX_ENGINE_GUI_SURFACE_DESCRIPTION *description)
{
    DDSURFACEDESC2 desc;

    if (layer < 0 || layer >= kLayers || gDirectDraw == NULL)
        return 0;
    DestroyGuiSurface(layer);
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
    desc.ddsCaps.dwCaps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
    desc.dwWidth = (DWORD)(description->right - description->left);
    desc.dwHeight = (DWORD)(description->bottom - description->top);
    if (gDirectDraw->CreateSurface(&desc, &gLayer[layer].surface, NULL) != DD_OK)
        return 0;
    gLayer[layer].rect.left = description->left;
    gLayer[layer].rect.top = description->top;
    gLayer[layer].rect.right = description->right;
    gLayer[layer].rect.bottom = description->bottom;
    gLayer[layer].visible = false;
    return 1;
}

bool IGfxEngine::DestroyGuiSurface(int layer)
{
    SGuiLayer *gui = Layer(layer);

    if (gui == NULL)
        return false;
    gui->surface->Release();
    gui->surface = NULL;
    gChanged = true;
    return true;
}

bool IGfxEngine::SetVisibilityOfGuiSurface(int layer, bool visible)
{
    SGuiLayer *gui = Layer(layer);

    if (gui == NULL)
        return false;
    gui->visible = visible;
    gChanged = true;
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
    gChanged = true;
    return gui->surface->Blt(NULL, NULL, NULL, DDBLT_COLORFILL | DDBLT_WAIT, &fx) == DD_OK;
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
    gChanged = true;
    return gui->surface->ReleaseDC(dc) == DD_OK;
}

bool IGfxEngine::EndWriteToSurface(int layer)
{
    SGuiLayer *gui = Layer(layer);

    if (gui == NULL)
        return false;
    gChanged = true;
    return gui->surface->Unlock(NULL) == DD_OK;
}

// RenderFrame puts the visible layers on the back buffer when something
// changed; ShowFrame flips. Unchanged pictures are presented again five
// times a second (autotest shots wait for a picture shown), without
// copying the layers.
bool IGfxEngine::RenderFrame(bool, bool)
{
    if (gBack == NULL || !gChanged)
        return true;
    for (int i = 0; i < kLayers; ++i)
        if (gLayer[i].surface && gLayer[i].visible)
            gBack->BltFast((DWORD)gLayer[i].rect.left, (DWORD)gLayer[i].rect.top, gLayer[i].surface,
                           NULL, DDBLTFAST_WAIT);
    gChanged = false;
    gRendered = true;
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
    return gPrimary->Flip(NULL, DDFLIP_WAIT) == DD_OK;
}

bool IGfxEngine::IsGuiMode()
{
    return gPrimary != NULL;
}

// The Windows cursor of the given shape (GfxEngine.dll's RT_CURSOR
// resources); the port's software pointer comes with milestone m3.2.
void IGfxEngine::SetCursorShape(bool, int shape)
{
    S4Log("unported: IGfxEngine::SetCursorShape(%d) (mouse pointer, m3.2)", shape);
}

int IGfxEngine::GetOutputWidth()
{
    return gWidth;
}

int IGfxEngine::GetOutputHeight()
{
    return gHeight;
}
