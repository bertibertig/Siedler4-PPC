// S4_Main.exe, reconstructed: declarations shared by the game's source
// files. Globals keep their original address in a comment; names are ours
// (re/symbols/functions.csv) unless the original's are known.
#ifndef S4MAIN_H
#define S4MAIN_H

#include <string>

#include "win32.h"

// WinMain's globals (Main/WinMain.cpp).
extern HINSTANCE g_hInstance;      // 0x00A325A8
extern HWND g_hMainWindow;         // 0x00A326AC
extern HANDLE g_hInstanceMutex;    // 0x00A326B8
extern char g_szVersionLine[100];  // 0x00A325B0 "The Settlers IV V2.50.1516 (...)"

// Version of S4_Main.exe (VS_FIXEDFILEINFO, read by GetExeVersion).
extern DWORD g_dwFileVersionMS;    // 0x00A326B0
extern DWORD g_dwFileVersionLS;    // 0x00A326B4
extern unsigned int g_nVersionMajor;  // 0x00A32694 (2)
extern unsigned int g_nVersionMinor;  // 0x00A32698 (50)
extern unsigned int g_nVersionBuild;  // 0x00A3269C (1516)

// Settings read at start-up (CGameSettings, Config/GameSettings.cfg and
// Config/MiscData1.cfg; reconstructed in Phase 2).
extern int g_nLanguage;            // 0x007B8D48: 1 = German, 0 = English, ...
extern int g_nWindowWidth;         // 0x007B8DC8
extern int g_nWindowHeight;        // 0x007B8CB0
extern int g_bWindowedLobby;       // 0x007B8D98: window hidden (lobby mode); the address is the Fullscreen setting's value (todo.md)

// Main/WinMain.cpp
bool IsDirectory(LPCSTR path);                         // 0x005836E0
void ChangeToDataDirectory();                          // 0x00583500
bool GetExeVersion(LPCSTR path, DWORD *ms, DWORD *ls); // 0x00583710
void FormatBuildDate(char *text, unsigned int size, void *module); // 0x00583650

// The engines (the original keeps pointers to its engine objects).
class IGfxEngine;
class IGuiEngine;
class CGfxManager;
extern IGfxEngine *g_pGfxEngine;   // 0x00A32A08
extern IGuiEngine *g_pGuiEngine;   // 0x00A32A0C: NULL until the main menu creates it
extern CGfxManager *g_pGfxManager; // 0x00A32A1C
extern int g_nDifficulty;          // 0x007B8DF8: single player difficulty (GameSettings AILevel)
extern int g_bCampaignVideos;      // 0x007B8E28: videos before campaign missions (ADVGAMESETTINGS ShowVideos)
extern int g_nMusicVolume;         // 0x007B8E48: GameSettings MusicVolume
extern int g_bMusicEnabled;        // 0x007B8CC8: GameSettings MusicEnabled
extern int g_bMP3UserFolder;       // 0x007B8BA0: GameSettings MP3UserFolder (Snd\User)

// Main/CampaignProgress.cpp
int GetCampaignProgress(int campaign);                 // 0x004E9470
void SetCampaignProgress(int campaign, int missions);  // 0x004E9640

// Main/SoundManager.cpp
bool InitSound();                                      // 0x004EC7B0 in part
void ShutdownSound();
void PlayGuiSound(int sound);                          // 0x005723D0: 0/1 press, 2 click
void StartMenuMusic();                                 // CStateMainMenu (0x004D505F)
void StartCreditsMusic();                              // CStateCredits (0x004C3690)
void StartGameMusic(int tribe);                        // CStateGame (0x004C7230)
void StopMusic();                                      // 0x004F4450
void PlaySoundFile(const char *path, int volume, int flags);  // 0x004F37A0
void StopSounds();                                     // 0x004F4470
// 0x004CF690 (Main/States/StateLobbyMapSettings.cpp): a map's preview and
// start numbers into a 160x160 owner image.
void DrawMapPreview(const unsigned short *preview, unsigned short *pixels, unsigned int pitch,
                    int width, int height);
void SoundEnginePerform();                             // ISoundEngine::Perform

// Main/Framework.cpp
bool CreateEventEngine();                              // 0x00583170

// Main/States/StateMainMenu.cpp
bool MainMenuCallback(int event, int control, int value);  // 0x00540420
extern unsigned char *g_pStartScreensGuiSet;           // 0x007B875C

// Main/GameStateHandler.cpp
void ShutdownGameStateLoop();                          // 0x004EB4C0 in part

// Main/GameStateEventHandle.cpp
class IEvn_Handle;
IEvn_Handle *CreateGameStateEventHandle();             // 0x004E9F00

// Main/GameStateHandler.cpp
bool OpenGameLibs();                                   // 0x004EC100
void LoadConfigs();                                    // 0x004EBF70
int GetLanguage();                                     // 0x004E7C10
bool InitStrings();                                    // 0x004EC0D0

// Not reconstructed yet (S4Main/Unported.cpp): logged stand-ins with the
// original's address in the name of the log line.
void InitTraceSettings();          // 0x00582300
bool InitFramework();              // 0x00583480, 0x00583280, 0x004E2A70
bool CreateGameStateHandler();     // 0x00583060, 0x00583170 (0x00A32A10)
void InitGameData();               // 0x005825A0, 0x004EC100 OpenGameLibs, 0x004F5650
bool InitEngines();                // engine interfaces, 0x00581C00 display modes
void RegisterWindowClass();        // 0x004EBD70, 0x004E8490, 0x004E8FF0
bool StartGameStates();            // 0x004EADF0
bool RunGameStateStep();           // 0x004EAB90: one pass of the state loop
void ShutdownGameStates();         // 0x004EB4C0
void ShutdownFramework();          // 0x00583440
// Main/GameSettings.cpp: Config\GameSettings.cfg.
void LoadGameSettings();
void InitGameSettings();           // 0x004E8490 (command line, names, save)
void SaveGameSettings();           // 0x004BF870
// Main/GameStateHandler.cpp: the player's name and the AI names.
const char *GetPlayerName();                            // 0x004BDAE0
void SetPlayerName(const std::string &name);            // 0x004E90A0
void LoadPlayerNames();                                 // 0x004E8490 (part)
void LoadAINames();                                     // 0x004E9220
std::string GetAIName(int slot);                        // 0x004CEDA0
// Main/States/StateLobbyGameSettings.cpp: the settings screen redraws
// when it is the current state (0x0057D300's dynamic_cast and vtable +0xC).
void RefreshGameSettingsScreen();
// Main/States/StateBriefing.cpp
extern std::string g_goal;                              // 0x007B43FC: the mission goal
// Main/ShowHtml.cpp: the manual and tips documents.
void LoadWebSettings();                                 // 0x004E8D09 (part)
bool ShowHtml(const std::string &url, const std::string &parameters);  // 0x004ED430
extern std::string g_manualURL;                         // 0x007B8E10
extern std::string g_tipsURL;                           // 0x007B8E50

#endif
