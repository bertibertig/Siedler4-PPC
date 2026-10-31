// S4_Main.exe: logged stand-ins for what is not reconstructed yet. Each
// names the original function(s) it replaces; it disappears when those are
// reconstructed. Not game behaviour: the state loop opens the main menu's
// dialog the way CStateMainMenu does (0x004D59C0, 0x004D6050), with the
// reconstructed archives, CGfxManager and GuiEngine2 on the GfxEngine
// stand-in (milestones m2.1/m2.2, docs/plan.md "Visible results"), and plays the
// Phase 1 test music.

#include <stdio.h>
#include <string.h>

#include "win32.h"
#include "ddraw.h"
#include "miles.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "GfxManager.h"
#include "ExtraCD.h"
#include "StringEngineEx.h"
#include "BaseLib/FileEx.h"
#include "BaseLib/LibManager.h"
#include "BB_Support/BBSupport.h"
#include "GfxEngine/GfxEngine.h"
#include "GuiEngine2/GuiEngine.h"

int g_nLanguage = 1;          // Config\MiscData1.cfg Language (InitGameData)
int g_nWindowWidth = 1024;    // GameSettings.cfg WindowWidth (reference default)
int g_nWindowHeight = 768;    // GameSettings.cfg WindowHeight
int g_bWindowedLobby;
IGuiEngine g_GuiEngine;       // 0x00A32A0C

namespace {

bool gQuit;
IGfxEngine gGfxEngine;              // 0x00A32A08
CGfxManager gGfxManager;            // 0x00A32A1C
unsigned char *gGuiSet;             // the start screens' GUI set (0x007B875C)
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
    // EventEngine (not reconstructed yet) turns the mouse messages into
    // events for GuiEngine2.
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP: {
        SEventStruct event;

        event.type = message == WM_MOUSEMOVE ? 5 : message == WM_LBUTTONDOWN ? 7 : 8;
        event.flags = (int)(wParam & (MK_SHIFT | MK_CONTROL));
        event.position = (unsigned int)lParam;
        GuiEngine2_EventProc(event);
        return 0;
    }
    case WM_CLOSE:
    case WM_DESTROY:
        gQuit = true;
        return 0;
    }
    return DefWindowProcA(window, message, wParam, lParam);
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

// 0x005825A0, 0x004F5650; the archives are reconstructed (0x004EC100).
void InitGameData()
{
    StandIn("InitGameData 0x005825A0");
    OpenGameLibs();
    LoadConfigs();
    g_nLanguage = GetLanguage();
    InitStrings();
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
// main menu, and the test music.
bool StartGameStates()
{
    unsigned int size;

    StandIn("StartGameStates 0x004EADF0 (main menu, m2.2)");
    CreateExtraCDs();
    // The front end runs in GfxEngine's GUI-only mode at 800x600.
    if (!gGfxEngine.InitGuiMode(800, 600))
        return false;
    gGfxManager.m_b565 = S4DDrawIsRGB555() == 0;
    if (!gGfxManager.EnableGfxFile(0, 9, true))
        S4LogAlways("main menu: GUI graphics Gfx\\0.gfx not loaded");
    // CStateMainMenu (0x004D59C0): the start screens' GUI set, then the GUI
    // engine with dialog 0 (0x004D6050).
    gGuiSet = FileExLoad("Menu\\GUISetStartscreens.dat", &size);
    if (gGuiSet == NULL) {
        MessageBoxA(g_hMainWindow, "Error initializing User Interface!", "Error", MB_ICONWARNING);
        return false;
    }
    if (GetGuiInterfaceVersion() != 0x78 ||
        !g_GuiEngine.Init(&gGfxEngine, &gGfxManager, gGuiSet, 0, MainMenuCallback, g_nLanguage))
        return false;
    gGfxEngine.RenderFrame(false, false);
    BBSupportTracePrintF(1, "Main menu");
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
    g_GuiEngine.RenderGui();
    gGfxEngine.RenderFrame(false, false);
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
    gGfxEngine.Shutdown();
    delete[] gGuiSet;
    gGuiSet = NULL;
    delete g_pStringEngine;
    g_pStringEngine = NULL;
    LibCloseAll();
}

void ShutdownFramework()
{
    StandIn("ShutdownFramework 0x00583440");
    BBSupportTracePrint(1, "Game finished.");
    BBSupportCloseTraceFile();
}
