// S4_Main.exe, reconstructed: declarations shared by the game's source
// files. Globals keep their original address in a comment; names are ours
// (re/symbols/functions.csv) unless the original's are known.
#ifndef S4MAIN_H
#define S4MAIN_H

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
extern int g_bWindowedLobby;       // 0x007B8D98: window hidden (lobby mode)

// Main/WinMain.cpp
bool IsDirectory(LPCSTR path);                         // 0x005836E0
void ChangeToDataDirectory();                          // 0x00583500
bool GetExeVersion(LPCSTR path, DWORD *ms, DWORD *ls); // 0x00583710
void FormatBuildDate(char *text, unsigned int size, void *module); // 0x00583650

// Main/States/StateMainMenu.cpp
bool MainMenuCallback(int event, int control, int value);  // 0x00540420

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

#endif
