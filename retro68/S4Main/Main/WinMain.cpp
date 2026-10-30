// S4_Main.exe: WinMain and its directory/version helpers. Source file name
// inferred (re/symbols/functions.csv); the original's start-up code sits
// next to Framework.cpp.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "BB_Support/BBSupport.h"

HINSTANCE g_hInstance;
HWND g_hMainWindow;
HANDLE g_hInstanceMutex;
char g_szVersionLine[100];
DWORD g_dwFileVersionMS;
DWORD g_dwFileVersionLS;

static unsigned int g_nVersionMajor;   // 0x00A32694
static unsigned int g_nVersionMinor;   // 0x00A32698
static unsigned int g_nVersionBuild;   // 0x00A3269C

// S4_Main.exe 0x005836E0
bool IsDirectory(LPCSTR path)
{
    DWORD attributes;

    if (path == NULL || *path == '\0')
        return false;
    attributes = GetFileAttributesA(path);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

// S4_Main.exe 0x00583500: leave the program folder ("\exe", or a build
// folder of the developers) for the data folder above it, and the
// developers' "\s4_main" project folder for "..\s4_data".
void ChangeToDataDirectory()
{
    static const char *const kBuildFolders[] = {
        "\\debug", "\\debugfast", "\\demo", "\\openbeta", "\\release", "\\production",
    };
    char directory[1024];
    size_t length;
    unsigned int index;

    if (_getcwd(directory, sizeof(directory) - 1) == NULL)
        return;
    directory[sizeof(directory) - 1] = '\0';
    length = strlen(directory);
    if (length < 11)
        return;
    if (_stricmp("\\exe", directory + length - 4) == 0) {
        _chdir("..");
        return;
    }
    for (index = 0; index < sizeof(kBuildFolders) / sizeof(kBuildFolders[0]); ++index) {
        size_t tail = strlen(kBuildFolders[index]);

        if (_stricmp(kBuildFolders[index], directory + length - tail) == 0) {
            _chdir("..");
            break;
        }
    }
    if (_getcwd(directory, sizeof(directory) - 1) == NULL)
        return;
    length = strlen(directory);
    if (length > 10 && _stricmp("\\s4_main", directory + length - 8) == 0)
        _chdir("..\\s4_data");
}

// S4_Main.exe 0x00583710: the exe's file version (VS_FIXEDFILEINFO
// dwFileVersionMS/LS). The Mac application carries the original's number.
bool GetExeVersion(LPCSTR path, DWORD *ms, DWORD *ls)
{
    (void)path;
    if (ms)
        *ms = 0x00020032;  // 2.50
    if (ls)
        *ls = 0x05EC0000;  // build 1516 in the high word
    return true;
}

// S4_Main.exe 0x00583650: "MM/DD/HH/MM"-style build stamp from the
// module's link time (UTC).
void FormatBuildDate(char *text, unsigned int size, void *module)
{
    time_t stamp;
    const struct tm *utc;

    if (text == NULL)
        return;
    memset(text, 0, size);
    stamp = (time_t)BBSupportGetModuleTimeDateStamp(module);
    if (stamp == 0)
        return;
    utc = gmtime(&stamp);
    _snprintf(text, size, "%02i%02i%02i%02i", utc->tm_mon + 1, utc->tm_mday, utc->tm_hour, utc->tm_min);
}

// S4_Main.exe 0x00582800
int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR commandLine, int show)
{
    char exePath[MAX_PATH], drive[MAX_PATH], folder[MAX_PATH], dataPath[2 * MAX_PATH], name[MAX_PATH];
    char startDirectory[1024], nowDirectory[2056], buildDate[64], computer[16];
    DWORD size;
    HKEY key;
    BYTE registryPath[1276];
    const char *title;
    HWND window;

    (void)previous;
    (void)commandLine;
    (void)show;
    g_hInstanceMutex = OpenMutexA(MUTEX_ALL_ACCESS, FALSE, "S4_EXE");
    if (g_hInstanceMutex != NULL) {
        MessageBoxA(NULL, "The Settlers IV is already running!\nDie Siedler IV l\xe4uft bereits!", "S4",
                    MB_ICONWARNING);
        return 0;
    }
    g_hInstanceMutex = CreateMutexA(NULL, TRUE, "S4_EXE");
    _controlfp(0xA031F, 0x30F031F);
    srand(timeGetTime());
    g_hInstance = instance;
    GetModuleFileNameA(instance, exePath, sizeof(exePath));
    GetExeVersion(exePath, &g_dwFileVersionMS, &g_dwFileVersionLS);
    g_nVersionMinor = g_dwFileVersionMS & 0xFFFF;
    g_nVersionMajor = g_dwFileVersionMS >> 16;
    memset(startDirectory, 0, sizeof(startDirectory));
    g_nVersionBuild = g_dwFileVersionLS >> 16;
    memset(nowDirectory, 0, sizeof(nowDirectory));

    // The data folder ("Gfx" in the current folder): else the exe's folder,
    // its parent ("Exe" -> root), else the installation path in the registry.
    if (!IsDirectory("Gfx")) {
        _splitpath(exePath, drive, folder, dataPath, name);
        sprintf(dataPath, "%s%s", drive, folder);
        SetCurrentDirectoryA(dataPath);
    }
    GetCurrentDirectoryA(0x3FF, startDirectory);
    ChangeToDataDirectory();
    GetCurrentDirectoryA(0x3FF, nowDirectory);
    if (!IsDirectory("Gfx") &&
        RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\BlueByte\\Settlers4\\", 0, KEY_READ, &key) == ERROR_SUCCESS) {
        size = MAX_PATH;
        if (RegQueryValueExA(key, "Path", NULL, NULL, registryPath, &size) == ERROR_SUCCESS) {
            SetCurrentDirectoryA((LPCSTR)registryPath);
            GetCurrentDirectoryA(0x3FF, startDirectory);
            ChangeToDataDirectory();
            GetCurrentDirectoryA(0x3FF, nowDirectory);
        }
    }
    if (!IsDirectory("Gfx")) {
        BBSupportSetErrorHandlingMode(1);
        BBSupportOpenTraceFile(1, NULL);
        BBSupportTracePrint(3, "FATAL ERROR: Can't find data directory!");
        BBSupportTracePrint(3, "");
        BBSupportTracePrintF(3, "Current directory at start: %s", startDirectory);
        BBSupportTracePrintF(3, "Current directory now: %s", nowDirectory);
        MessageBoxA(NULL, "Can't find data directory!", "The Settlers IV - Fatal error", MB_ICONERROR);
        return 0;
    }
    if (!IsDirectory("Config"))
        CreateDirectoryA("Config", NULL);
    if (!IsDirectory("Save"))
        CreateDirectoryA("Save", NULL);

    InitTraceSettings();
    BBSupportSetErrorHandlingMode(0);
    BBSupportSmartOpenTraceFile(NULL, NULL);
    BBSupportLoadDbgHelpDll(1);
    BBSupportActivateUnhandledExceptionFilter();
    BBSupportActivateNewHandler();
    BBSupportActivateDbgReportHook();
    FormatBuildDate(buildDate, sizeof(buildDate), NULL);
    _snprintf(g_szVersionLine, sizeof(g_szVersionLine), "%s V%u.%02u.%04u (%s build%s%s)", "The Settlers IV",
              g_nVersionMajor, g_nVersionMinor, g_nVersionBuild, "Production", " ", buildDate);
    BBSupportTracePrint(1, "");
    BBSupportTracePrint(1, g_szVersionLine);
    BBSupportTracePrint(1, "");
    BBSupportTraceDumpModules();
    BBSupportTracePrintF(1, "BB_Support version %s%s", BBSupportDllVersionString(),
                         BBSupportIsDevelopmentMachine() ? " (development machine)" : "");
    BBSupportTracePrintF(1, "LoadDbgHelpDll() returned %i", BBSupportLoadDbgHelpDll(1));
    BBSupportTracePrintF(1, "UploadDir: %s", "");
    size = sizeof(computer);
    GetComputerNameA(computer, &size);
    BBSupportTracePrintF(0, "Current directory is '%s' (%s)", nowDirectory, computer);

    if (!InitFramework())
        return 0;
    if (!CreateGameStateHandler())
        return 0;
    InitGameData();
    if (!InitEngines())
        return 0;
    RegisterWindowClass();
    title = g_nLanguage == 1 ? "Die Siedler IV" : "The Settlers IV";
    window = CreateWindowExA(0, "S4", title, g_bWindowedLobby ? 0x7FFF0000u : WS_POPUP | WS_VISIBLE, 0, 0,
                             g_nWindowWidth, g_nWindowHeight, NULL, NULL, instance, NULL);
    if (window == NULL)
        return 0;
    g_hMainWindow = window;
    if (g_bWindowedLobby) {
        ShowWindow(window, SW_HIDE);
        EnableWindow(NULL, FALSE);
    } else {
        ShowWindow(window, SW_SHOWNORMAL);
    }
    if (StartGameStates()) {
        while (RunGameStateStep())
            ;
        if (g_bWindowedLobby)
            EnableWindow(NULL, TRUE);
        ShutdownGameStates();
        ShutdownFramework();
        DeleteFileA("Crashinfo.txt");
        if (g_hInstanceMutex != NULL)
            CloseHandle(g_hInstanceMutex);
    }
    return 0;
}
