// S4_Main.exe: CGameStateHandler (Main\GameStateHandler.cpp), reconstructed
// in part. The rest of the class is still in S4Main/Unported.cpp.

#include <stdio.h>

#include "S4Main.h"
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
