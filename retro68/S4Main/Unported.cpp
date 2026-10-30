// S4_Main.exe: logged stand-ins for what is not reconstructed yet. Each
// names the original function(s) it replaces; it disappears when those are
// reconstructed. Not game behaviour: the state loop shows the Phase 1 test
// screen (milestones m1.1/m1.2, docs/plan.md "Visible results") until the
// real game states exist.

#include <stdio.h>
#include <string.h>

#include "win32.h"
#include "ddraw.h"
#include "miles.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "BB_Support/BBSupport.h"

int g_nLanguage = 1;          // German until GameSettings is read (Phase 2)
int g_nWindowWidth = 1024;    // GameSettings.cfg WindowWidth (reference default)
int g_nWindowHeight = 768;    // GameSettings.cfg WindowHeight
int g_bWindowedLobby;

namespace {

bool gQuit;
IDirectDraw7 *gDirectDraw;
IDirectDrawSurface7 *gPrimary;
IDirectDrawSurface7 *gBack;
HDIGDRIVER gSoundDriver;
HSTREAM gMusic;

void StandIn(const char *what)
{
    S4Log("unported: %s (stand-in)", what);
}

LRESULT CALLBACK MainWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE)
            gQuit = true;
        return 0;
    case WM_CLOSE:
    case WM_DESTROY:
        gQuit = true;
        return 0;
    }
    return DefWindowProcA(window, message, wParam, lParam);
}

// Text the way GuiEngine2 draws it: a DC on the surface, an Arial font
// from its templates (20 px bold, ANTIALIASED_QUALITY), the string first
// in black shifted by the shadow offset, then in its colour.
void DrawTestCaption()
{
    static const char kLine1[] = "S4 PPC \x96 Testbild Phase 1";
    static const char kLine2[] = "Arial \xfc" "ber GDI auf DirectDraw 7 (\xe4\xf6\xfc \xc4\xd6\xdc \xdf)";
    HDC dc;
    HFONT big, small, previous;
    RECT box = {0, 690, 1024, 730};

    if (gBack == NULL || gBack->GetDC(&dc) != DD_OK)
        return;
    big = CreateFontA(29, 0, 0, 0, 700, 0, 0, 0, 0, 0, 0, 4, 0, "Arial");
    small = CreateFontA(18, 0, 0, 0, 500, 0, 0, 0, 0, 0, 0, 4, 0, "Arial");
    previous = (HFONT)SelectObject(dc, big);
    SetBkMode(dc, TRANSPARENT);
    OffsetRect(&box, 2, 2);
    SetTextColor(dc, RGB(0, 0, 0));
    DrawTextA(dc, kLine1, -1, &box, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    OffsetRect(&box, -2, -2);
    SetTextColor(dc, RGB(255, 240, 160));
    DrawTextA(dc, kLine1, -1, &box, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc, small);
    box.top = 730;
    box.bottom = 760;
    SetTextColor(dc, RGB(255, 255, 255));
    DrawTextA(dc, kLine2, -1, &box, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc, previous);
    DeleteObject(big);
    DeleteObject(small);
    gBack->ReleaseDC(dc);
}

// The test screen of m1.1: the 8192 entries of Gfx/1.p25 (RGB555) or
// 1.p26 (RGB565), whichever matches the screen, in file order, 256 per
// row (each 4 x 24 pixels at 1024 x 768). The file's real structure is
// open (Phase 2); the picture proves file access through the Windows path
// layer, little-endian reading and the DirectDraw present.
void DrawPaletteTestScreen()
{
    const bool rgb555 = S4DDrawIsRGB555() != 0;
    const char *path = rgb555 ? "Gfx\\1.p25" : "Gfx\\1.p26";
    const unsigned char *palette = NULL;
    DDSURFACEDESC2 desc;
    HANDLE file, mapping = NULL;
    size_t got = 0;
    int x, y;

    // Read the way CFile::MapFile (0x0058A4D0) reads data files: a
    // read-only view of the whole file.
    file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        got = GetFileSize(file, NULL);
        mapping = CreateFileMappingA(file, NULL, PAGE_READONLY, 0, 0, NULL);
        if (mapping)
            palette = (const unsigned char *)MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0);
        CloseHandle(file);
    }
    if (palette == NULL)
        got = 0;
    S4Log("test screen: %s, %lu bytes, header type 0x%04x", path, (unsigned long)got,
          got >= 4 ? S4ReadLE32(palette) & 0xFFFF : 0);
    memset(&desc, 0, sizeof(desc));
    desc.dwSize = sizeof(desc);
    if (gBack == NULL || gBack->Lock(NULL, &desc, DDLOCK_WAIT, NULL) != DD_OK)
        return;
    for (y = 0; y < g_nWindowHeight; ++y) {
        unsigned short *row = (unsigned short *)((unsigned char *)desc.lpSurface + y * desc.lPitch);
        int shade = y * 32 / g_nWindowHeight;

        for (x = 0; x < g_nWindowWidth; ++x) {
            int colour = x * 256 / g_nWindowWidth;
            size_t at = 20 + (size_t)(shade * 256 + colour) * 2;

            row[x] = got >= at + 2 ? S4ReadLE16(palette + at) : 0;
        }
    }
    gBack->Unlock(NULL);
    if (palette)
        UnmapViewOfFile(palette);
    if (mapping)
        CloseHandle(mapping);
    DrawTestCaption();
    gPrimary->Flip(NULL, DDFLIP_WAIT);
    BBSupportTracePrintF(1, "Test screen: %s", path);
}

void StartTestMusic()
{
    static const char *const kTitles[] = {"Snd\\romans_settle_01.MP3", "Snd\\Trojans_settle_01.mp3"};
    unsigned int index;

    AIL_startup();
    if (AIL_waveOutOpen(&gSoundDriver, NULL, -1, NULL) != 0)
        return;
    for (index = 0; index < sizeof(kTitles) / sizeof(kTitles[0]) && gMusic == NULL; ++index)
        gMusic = AIL_open_stream(gSoundDriver, kTitles[index], 0);
    if (gMusic) {
        AIL_set_stream_volume(gMusic, 100);
        AIL_start_stream(gMusic);
        BBSupportTracePrint(1, "Test music started");
    }
}

}  // namespace

// 0x00582300: trace configuration (Config files, levels).
void InitTraceSettings()
{
    StandIn("InitTraceSettings 0x00582300");
}

// 0x00583480, 0x00583280, 0x004E2A70: configuration manager, settings.
bool InitFramework()
{
    StandIn("InitFramework 0x00583480/0x00583280/0x004E2A70");
    return true;
}

// 0x00583060, 0x00583170: CGameStateHandler (global 0x00A32A10).
bool CreateGameStateHandler()
{
    StandIn("CreateGameStateHandler 0x00583060/0x00583170");
    return true;
}

// 0x005825A0, 0x004EC100 (game.lib/gfx.lib), 0x004F5650.
void InitGameData()
{
    StandIn("InitGameData 0x005825A0/0x004EC100/0x004F5650");
}

// The engine interfaces and the display mode list (0x00581C00).
bool InitEngines()
{
    StandIn("InitEngines 0x00581C00");
    return true;
}

// 0x004EBD70, 0x004E8490, 0x004E8FF0: window class "S4".
void RegisterWindowClass()
{
    WNDCLASSEXA windowClass;

    StandIn("RegisterWindowClass 0x004EBD70/0x004E8490/0x004E8FF0");
    memset(&windowClass, 0, sizeof(windowClass));
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = MainWindowProc;
    windowClass.hInstance = g_hInstance;
    windowClass.lpszClassName = "S4";
    RegisterClassExA(&windowClass);
}

// 0x004EADF0: the first game state (logo videos, main menu) - here the
// Phase 1 test screen and music.
bool StartGameStates()
{
    IDirectDraw *directDraw = NULL;
    DDSURFACEDESC2 desc;
    DDSCAPS2 caps;

    // The way GfxEngine.dll sets up its screen: IDirectDraw7, exclusive
    // full screen, a primary with one back buffer, drawing into the back
    // buffer and Flip.
    StandIn("StartGameStates 0x004EADF0 (Phase 1 test screen)");
    if (DirectDrawCreate(NULL, &directDraw, NULL) != DD_OK ||
        directDraw->QueryInterface(&IID_IDirectDraw7, (void **)&gDirectDraw) != DD_OK)
        return false;
    directDraw->Release();
    gDirectDraw->SetCooperativeLevel(g_hMainWindow, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN);
    gDirectDraw->SetDisplayMode(g_nWindowWidth, g_nWindowHeight, 16, 0, 0);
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
    DrawPaletteTestScreen();
    StartTestMusic();
    return true;
}

// 0x004EAB90: one pass of the state loop; false ends the game.
bool RunGameStateStep()
{
    MSG message;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        if (message.message == WM_QUIT)
            gQuit = true;
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    // The real states redraw every frame; the static test screen is
    // presented again five times a second (autotest shots wait for a
    // picture shown).
    static DWORD lastPresent;
    if (gPrimary && GetTickCount() - lastPresent >= 200) {
        DDSURFACEDESC2 desc;

        memset(&desc, 0, sizeof(desc));
        desc.dwSize = sizeof(desc);
        if (gPrimary->Lock(NULL, &desc, DDLOCK_WAIT, NULL) == DD_OK)
            gPrimary->Unlock(NULL);
        lastPresent = GetTickCount();
    }
    if (gMusic && AIL_stream_status(gMusic) == SMP_DONE) {
        AIL_set_stream_position(gMusic, 0);
        AIL_start_stream(gMusic);
    }
    return !gQuit;
}

void ShutdownGameStates()
{
    StandIn("ShutdownGameStates 0x004EB4C0");
    if (gMusic)
        AIL_close_stream(gMusic);
    gMusic = NULL;
    if (gBack)
        gBack->Release();
    if (gPrimary)
        gPrimary->Release();
    if (gDirectDraw)
        gDirectDraw->Release();
}

void ShutdownFramework()
{
    StandIn("ShutdownFramework 0x00583440");
    BBSupportTracePrint(1, "Game finished.");
    BBSupportCloseTraceFile();
}
