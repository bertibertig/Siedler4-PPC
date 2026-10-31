// S4_Main.exe: logged stand-ins for what is not reconstructed yet. Each
// names the original function(s) it replaces; it disappears when those are
// reconstructed. Not game behaviour: the first state is the main menu
// (the original shows the logo videos first), the sound manager is the
// Phase 1 test music on the Miles layer, and the states behind the menus
// that are not reconstructed yet log their name and return to the main
// menu.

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
#include "Main/GameState.h"
#include "GfxEngine/GfxEngine.h"
#include "GuiEngine2/GuiEngine.h"

int g_nLanguage = 1;          // Config\MiscData1.cfg Language (InitGameData)
int g_nWindowWidth = 1024;    // GameSettings.cfg WindowWidth (reference default)
int g_nWindowHeight = 768;    // GameSettings.cfg WindowHeight
int g_bWindowedLobby;
int g_nDifficulty;            // GameSettings.cfg (CGameSettings, 0x004BF870 saves it)
int g_bCampaignVideos = 1;    // 0x007B8E28: GameSettings.cfg; videos before missions (inferred)
IGfxEngine *g_pGfxEngine;
IGuiEngine *g_pGuiEngine;
CGfxManager *g_pGfxManager;

namespace {

HDIGDRIVER gSoundDriver;
HSTREAM gMusic;
IEvn_Handle *gStateEventHandle;     // 0x007B8EC8

void StandIn(const char *what)
{
    S4Log("unported: %s (stand-in)", what);
}

// A state that is not reconstructed yet: logged, then the main menu; the
// states queued after it (a video before a briefing) are dropped.
CGameState *UnportedState(const char *name, int argument)
{
    S4Log("unported: %s(0x%x) (stand-in: back to the main menu)", name, argument);
    ClearGameStateRequests();
    return CreateStateMainMenu(0);
}

}  // namespace

CGameState *CreateStateLoadType(int argument)
{
    return UnportedState("CStateLoadType 0x004CB930", argument);
}

CGameState *CreateStateTutorial(int argument)
{
    return UnportedState("CStateTutorial 0x004DD060", argument);
}

CGameState *CreateStateCredits(int argument)
{
    return UnportedState("CStateCredits 0x004C3270", argument);
}

CGameState *CreateStateBriefing(int argument)
{
    return UnportedState("CStateBriefing 0x004C0EB0", argument);
}

CGameState *CreateStateVideo(int argument)
{
    return UnportedState("CStateVideo 0x004DDE70", argument);
}

CGameState *CreateStateLobbyMapSettings(int argument)
{
    return UnportedState("CStateLobbyMapSettings 0x004D18F0", argument);
}

// 0x004DC8E0: "Beenden" shows the closing slideshow, then the game ends;
// without it the state loop ends the game at once (no state).
CGameState *CreateStateSlideshow(int argument)
{
    S4Log("unported: CStateSlideshow 0x004DC8E0(%d) (stand-in: the game ends)", argument);
    return NULL;
}

// 0x005723D0: the GUI's button sounds (SoundEngine, Phase 6).
void PlayGuiSound(int sound)
{
    static bool logged;

    if (!logged) {
        logged = true;
        S4Log("unported: GUI sound %d 0x005723D0 (logged once)", sound);
    }
}

// CStateMainMenu's menu music (0x00A32A20, a random Snd\Romans*.mp3): the
// Phase 1 test music through the Miles layer.
void StartMenuMusic()
{
    static const char *const kTitles[] = {"Snd\\romans_settle_01.MP3", "Snd\\Trojans_settle_01.mp3"};
    unsigned int index;

    if (gMusic != NULL)
        return;
    StandIn("menu music 0x004F43D0");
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

// ISoundEngine::Perform (the state loop, 0x00A32A14): here the music loops.
void SoundEnginePerform()
{
    if (gMusic && AIL_stream_status(gMusic) == SMP_DONE) {
        AIL_set_stream_position(gMusic, 0);
        AIL_start_stream(gMusic);
    }
}

// 0x004BF870: GameSettings.cfg is written (CGameSettings, Phase 3).
void SaveGameSettings()
{
    StandIn("SaveGameSettings 0x004BF870");
}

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

// 0x00583060 (trace file copies) is a stand-in; 0x00583170 creates the
// event engine (Main/Framework.cpp).
bool CreateGameStateHandler()
{
    StandIn("CreateGameStateHandler 0x00583060");
    return CreateEventEngine();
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

// 0x004EBD70, 0x004E8490, 0x004E8FF0, 0x00581C00: window class "S4" with
// the event engine's window procedure.
void RegisterWindowClass()
{
    WNDCLASSEXA windowClass;

    StandIn("RegisterWindowClass 0x004EBD70/0x004E8490/0x004E8FF0");
    memset(&windowClass, 0, sizeof(windowClass));
    windowClass.cbSize = sizeof(windowClass);
    windowClass.style = CS_HREDRAW | CS_VREDRAW;
    windowClass.lpfnWndProc = g_pEventEngine->GetEventFunction();
    windowClass.hInstance = g_hInstance;
    windowClass.lpszClassName = "S4";
    RegisterClassExA(&windowClass);
}

// 0x004EADF0: the state loop's event handle, then the first state - here
// the main menu (the original starts with the logo videos).
bool StartGameStates()
{
    static IGfxEngine gfxEngine;
    static CGfxManager gfxManager;

    StandIn("StartGameStates 0x004EADF0 (main menu)");
    CreateExtraCDs();
    // The front end runs in GfxEngine's GUI-only mode at 800x600.
    g_pGfxEngine = &gfxEngine;
    if (!g_pGfxEngine->InitGuiMode(800, 600))
        return false;
    g_pGfxManager = &gfxManager;
    g_pGfxManager->m_b565 = S4DDrawIsRGB555() == 0;
    if (!g_pGfxManager->EnableGfxFile(0, 9, true))
        S4LogAlways("main menu: GUI graphics Gfx\\0.gfx not loaded");
    gStateEventHandle = CreateGameStateEventHandle();
    g_pEventEngine->RegisterHandle(gStateEventHandle);
    RequestGameState(CreateStateMainMenu, 0);
    BBSupportTracePrintF(1, "Main menu");
    return true;
}

void ShutdownGameStates()
{
    StandIn("ShutdownGameStates 0x004EB4C0");
    ShutdownGameStateLoop();
    if (gMusic)
        AIL_close_stream(gMusic);
    gMusic = NULL;
    if (g_pGfxEngine)
        g_pGfxEngine->Shutdown();
    delete g_pGuiEngine;
    g_pGuiEngine = NULL;
    delete[] g_pStartScreensGuiSet;
    g_pStartScreensGuiSet = NULL;
    delete g_pStringEngine;
    g_pStringEngine = NULL;
    g_pEventEngine->UnRegisterHandle(gStateEventHandle);
    delete gStateEventHandle;
    gStateEventHandle = NULL;
    LibCloseAll();
}

void ShutdownFramework()
{
    StandIn("ShutdownFramework 0x00583440");
    BBSupportTracePrint(1, "Game finished.");
    BBSupportCloseTraceFile();
}
