// The player's settings in Config\GameSettings.cfg (GameSettings.cpp in
// the original's trace strings). The original binds each setting to a
// static CStaticConfigVarInt (section GAMESETTINGS, key, default; built by
// 0x004498C0 in the static initializers 0x004E7xxx, the value at +8)
// that the config manager fills when it loads the file. The port reads
// them once after the configs are loaded and hands them back before the
// section is written.

#include "s4_platform.h"
#include "S4Main.h"
#include "BaseLib/ConfigManager/ConfigManager.h"

int g_nWindowWidth = 1024;    // 0x007B8DC8
int g_nWindowHeight = 768;    // 0x007B8CB0
int g_nDifficulty;            // 0x007B8DF8: AILevel
int g_bCampaignVideos = 1;    // 0x007B8E28: ADVGAMESETTINGS ShowVideos (Config\Video.cfg)
int g_nMusicVolume = 100;     // 0x007B8E48
int g_bMusicEnabled = 1;      // 0x007B8CC8
int g_bMP3UserFolder;         // 0x007B8BA0

namespace {

// The settings the port does not use yet keep their value here, so that
// writing the file keeps them.
int gFullscreen = 1;          // 0x007B8D98 (see todo.md: g_bWindowedLobby)
int gScreenmode = 1;          // 0x007B8D88
int gLandscapeHardware;       // 0x007B8D28; the original's default is 1
int gObjectHardware;          // 0x007B8DB8
int gTextureQuality;          // 0x007B8B80
int gFiltering;               // 0x007B8E68
int gMsgLevelMask = -1;       // 0x007B8C90
int gMsgHistory = 100;        // 0x007B8CE8
int gBorderScroll;            // 0x007B8E38
int gExtendedTooltip = 1;     // 0x007B8C80
int gScrollStepValue = 10;    // 0x007B8D78
int gChatMessageFilter = -1;  // 0x007B8C70
int gWebHelpMode = 1;         // 0x007B8D58
int gPopupAllMsgs;            // 0x007B8DE8
int gSoundFXVolume = 100;     // 0x007B8CD8
int gSoundFXEnabled = 1;      // 0x007B8C50
int gVoiceChatEnabled = 1;    // 0x007B8DA8
int gVoiceChatVolume = 100;   // 0x007B8DD8
int gVoiceChatMicro = 100;    // 0x007B8D38
int gTutorial;                // 0x007B8C60

struct SSetting {
    const char *key;
    int *value;
};

// In the order of the static initializers; the defaults are the
// variables' initial values above.
const SSetting kSettings[] = {
    {"Fullscreen", &gFullscreen},
    {"Screenmode", &gScreenmode},
    {"LandscapeHardware", &gLandscapeHardware},
    {"ObjectHardware", &gObjectHardware},
    {"TextureQuality", &gTextureQuality},
    {"Filtering", &gFiltering},
    {"WindowWidth", &g_nWindowWidth},
    {"WindowHeight", &g_nWindowHeight},
    {"MsgLevelMask", &gMsgLevelMask},
    {"MsgHistory", &gMsgHistory},
    {"BorderScroll", &gBorderScroll},
    {"ExtendedTooltip", &gExtendedTooltip},
    {"ScrollStepValue", &gScrollStepValue},
    {"ChatMessageFilter", &gChatMessageFilter},
    {"WebHelpMode", &gWebHelpMode},
    {"AILevel", &g_nDifficulty},
    {"PopupAllMsgs", &gPopupAllMsgs},
    {"MusicVolume", &g_nMusicVolume},
    {"MusicEnabled", &g_bMusicEnabled},
    {"SoundFXVolume", &gSoundFXVolume},
    {"SoundFXEnabled", &gSoundFXEnabled},
    {"VoiceChatEnabled", &gVoiceChatEnabled},
    {"VoiceChatVolume", &gVoiceChatVolume},
    {"VoiceChatMicro", &gVoiceChatMicro},
    {"MP3UserFolder", &g_bMP3UserFolder},
    {"Tutorial", &gTutorial},
};

const char kSection[] = "GAMESETTINGS";

}  // namespace

// The binding objects' load: each setting from the loaded section, created
// with its default when missing (0x00598270).
void LoadGameSettings()
{
    CConfigManager *config = CConfigManager::Instance();

    for (unsigned int i = 0; i < sizeof(kSettings) / sizeof(kSettings[0]); ++i)
        *kSettings[i].value = config->GetInt(kSection, kSettings[i].key, *kSettings[i].value);
    g_bCampaignVideos = config->GetInt("ADVGAMESETTINGS", "ShowVideos", 1);
}

// 0x004E8490 (the command line part): gfxwidth, gfxheight, gfxmode,
// borderscroll and scrollstepvalue override the settings (gfxfullscreen
// sets 0x007B8D98, see g_bWindowedLobby). The names follow
// (LoadPlayerNames), the web settings are read in InitGameData, and the
// file is written at the end.
void InitGameSettings()
{
    CConfigManager *config = CConfigManager::Instance();

    LoadGameSettings();
    g_nWindowWidth = config->GetInt("COMMANDLINE", "gfxwidth", g_nWindowWidth);
    g_nWindowHeight = config->GetInt("COMMANDLINE", "gfxheight", g_nWindowHeight);
    gScreenmode = config->GetInt("COMMANDLINE", "gfxmode", gScreenmode);
    gBorderScroll = config->GetInt("COMMANDLINE", "borderscroll", gBorderScroll);
    gScrollStepValue = config->GetInt("COMMANDLINE", "scrollstepvalue", gScrollStepValue);
    LoadPlayerNames();
    SaveGameSettings();
}

// 0x004BF870: the section GAMESETTINGS to Config\GameSettings.cfg.
void SaveGameSettings()
{
    CConfigManager *config = CConfigManager::Instance();

    for (unsigned int i = 0; i < sizeof(kSettings) / sizeof(kSettings[0]); ++i)
        config->SetInt(kSection, kSettings[i].key, *kSettings[i].value);
    config->SetString(kSection, "PlayerName", GetPlayerName());
    config->Save(kSection, "Config\\GameSettings.cfg");
}
