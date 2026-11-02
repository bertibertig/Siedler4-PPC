// S4_Main.exe: CGameStateHandler (Main\GameStateHandler.cpp), reconstructed
// in part: data loading, the state queue and the state loop. The rest of
// the class is still in S4Main/Unported.cpp.

#include <stdio.h>

#include <list>
#include <string>

#include "win32.h"
#include "S4Main.h"
#include "Main/GameState.h"
#include "s4_platform.h"
#include "StringEngineEx.h"
#include "BaseLib/LibManager.h"
#include "BaseLib/ConfigManager/ConfigManager.h"

// 0x004EC100: the archives overlay the data tree, game.lib first.
bool OpenGameLibs()
{
    LibOpen("game.lib", 0);
    LibOpen("gfx.lib", 0);
    return true;
}

// 0x004EBEC0: Config\<name>.cfg, all sections or only one.
static void LoadConfig(const char *name, const char *section)
{
    char path[1024];

    if (name == NULL)
        return;
    _snprintf(path, sizeof(path) - 1, "Config\\%s.cfg", name);
    path[sizeof(path) - 1] = 0;
    CConfigManager::Instance()->Load(path, section);
}

// 0x004EBF70: the game's configuration (game.lib Config\*.cfg, the files
// the game writes in Config\, the installer's MiscData1.cfg).
void LoadConfigs()
{
    LoadConfig("AINames", NULL);
    LoadConfig("Animals", NULL);
    LoadConfig("Balancing", NULL);
    LoadConfig("Magic", NULL);
    LoadConfig("MainConfig", NULL);
    LoadConfig("Network", NULL);
    LoadConfig("SoundFX", NULL);
    LoadConfig("Soundtracks", NULL);
    LoadConfig("Transport", NULL);
    LoadConfig("WarningTypes", NULL);
    LoadConfig("Web", NULL);
    LoadConfig("GameSettings", "GAMESETTINGS");
    LoadConfig("MiscData2", "MISCDATA2");
    LoadConfig("Video", "ADVGAMESETTINGS");
    // The original looks the file up through its file finder first
    // (0x0065380C, flags 0x100002).
    CConfigManager::Instance()->Load("Config\\MiscData1.cfg", "MISCDATA1");
}

// 0x004E7C10
int GetLanguage()
{
    return CConfigManager::Instance()->GetInt("MISCDATA1", "Language", 0);
}

// 0x004EC0D0
bool InitStrings()
{
    g_pStringEngine = CreateStringEngine(GetLanguage());
    return true;
}

// ---------------------------------------------------------------------
// The player's name and the AI names.

namespace {

std::string gPlayerName;               // 0x007B8D00 (a wide string)
std::string gAINames[9];               // 0x007B8BA8: "(AI) " and AINAMES PlayerN

}  // namespace

// 0x004BDAE0
const char *GetPlayerName()
{
    return gPlayerName.c_str();
}

// 0x004E90A0. The original also stores it as GAMESETTINGS PlayerName
// (written with GameSettings.cfg, 0x004BF870).
void SetPlayerName(const std::string &name)
{
    gPlayerName = name;
}

// 0x004E9220: Player1-Player9 of AINAMES, "AI Player" when missing.
void LoadAINames()
{
    for (int i = 0; i < 9; ++i) {
        char key[64];
        const char *name;

        sprintf(key, "Player%d", i + 1);
        name = CConfigManager::Instance()->GetString("AINAMES", key);
        gAINames[i] = std::string("(AI) ") + (name[0] != 0 ? name : "AI Player");
    }
}

// 0x004CEDA0
std::string GetAIName(int slot)
{
    return gAINames[slot];
}

// 0x004E8490 (the names part): GAMESETTINGS PlayerName ("Player1" by
// default) or, while it is "Player1", the system's user name; the command
// line's playername wins. Then the AI names.
void LoadPlayerNames()
{
    std::string name = CConfigManager::Instance()->GetString("GAMESETTINGS", "PlayerName");
    const char *commandLine = CConfigManager::Instance()->GetString("COMMANDLINE", "playername");

    if (name.empty())
        name = "Player1";
    if (name == "Player1") {
        char user[0x100] = {0};
        DWORD size = sizeof(user);

        if (GetUserNameA(user, &size) && user[0] != 0)
            name = user;
    }
    if (commandLine[0] != 0)
        name = commandLine;
    SetPlayerName(name);
    LoadAINames();
}

// ---------------------------------------------------------------------
// The state loop (CGameStateHandler).

namespace {

struct SStateRequest {
    GameStateFactory factory;
    int argument;
};

std::list<SStateRequest> gStateQueue;  // 0x007B93C8
bool gStateChange;                     // 0x007B93DC
DWORD gLastTimerEvent;                 // 0x007B93D8
bool gScreenshotSeries;                // 0x007B93E4: toggled by shift + Print

}  // namespace

IEventEngine *g_pEventEngine;
CGameState *g_pGameState;
bool g_bQuitGame;

void RequestGameState(GameStateFactory factory, int argument)
{
    SStateRequest request;

    request.factory = factory;
    request.argument = argument;
    gStateQueue.push_back(request);
    gStateChange = true;
}

void RequestGameStateChange()
{
    gStateChange = true;
}

// Called from a stand-in factory: the request being served stays at the
// front (the loop removes it after the factory returns).
void ClearGameStateRequests()
{
    if (!gStateQueue.empty())
        gStateQueue.erase(++gStateQueue.begin(), gStateQueue.end());
}

// 0x004EAB90: one pass of the state loop; false ends the game. Every
// 100 ms the timer event 0x15 carries the mouse position (GuiEngine2's
// tooltips count it). A requested change deletes the current state and
// creates the next one from the queue, with the event engine locked; an
// empty queue or a failed factory ends the game.
bool RunGameStateStep()
{
    if (gScreenshotSeries)
        S4Log("unported: screenshot series 0x004E0660");
    if (gLastTimerEvent == 0) {
        gLastTimerEvent = timeGetTime();
    } else {
        DWORD now = timeGetTime();

        if (now - gLastTimerEvent >= 100) {
            POINT cursor;

            GetCursorPos(&cursor);
            ScreenToClient(g_hMainWindow, &cursor);
            CEvn_Event timer(kEvnTimer, 0, ((unsigned int)cursor.y << 16) + (unsigned int)cursor.x, 0);

            g_pEventEngine->SendAMessage(timer);
            // Catch up in steps of 100 ms unless more than 10 ms behind.
            if (now - gLastTimerEvent - 100 < 10)
                gLastTimerEvent += 100;
            else
                gLastTimerEvent = now - 10;
        }
    }
    if (gStateChange) {
        gStateChange = false;
        g_pEventEngine->LockEventEngine(true);
        if (g_pGameState != NULL) {
            delete g_pGameState;
            g_pGameState = NULL;
        }
        if (gStateQueue.empty())
            return false;
        SStateRequest request = gStateQueue.front();

        g_pGameState = request.factory(request.argument);
        gStateQueue.pop_front();
        if (g_pGameState == NULL)
            return false;
        g_pEventEngine->LockEventEngine(false);
    }
    if (!g_pEventEngine->DispatchSystemMessages())
        return false;
    if (g_bQuitGame)
        return false;
    SoundEnginePerform();
    if (g_pGameState == NULL)
        return true;
    // Not yet: a rebuilt GfxEngine (IsGfxEngineRebuilded) resizes the GUI.
    return g_pGameState->Update();
}

// 0x004EB4C0 (in part): the state queue and the current state.
void ShutdownGameStateLoop()
{
    delete g_pGameState;
    g_pGameState = NULL;
    gStateQueue.clear();
}
