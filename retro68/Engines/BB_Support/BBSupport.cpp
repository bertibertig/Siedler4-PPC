// BB_Support.dll, reconstructed (see BBSupport.h). The trace file is the
// original's Log\TraceNNN.txt with the same header, line format and
// numbering, so traces from Windows and the Mac can be compared line by
// line. The Windows crash machinery (unhandled exception filter, DbgHelp,
// new handler, CRT report hook) has no Mac OS 9 counterpart: no-ops.

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "win32.h"
#include "s4_platform.h"
#include "BB_Support/BBSupport.h"

namespace {

const unsigned int kDllVersion = 0x146;  // BBSupportDllVersion (oracle)
const unsigned int kLevels = 200;        // trace levels 1..199

// BBSupportLib::CBBSupportTraceFile (the object behind DAT_18007D88).
struct TraceFile {
    HANDLE file;
    bool disabled;                       // +0x10: set while no file may be opened
};

TraceFile gTrace = {INVALID_HANDLE_VALUE, false};
unsigned char gLevel[kLevels];           // DAT_18007CC0: printed when >= 4
int gErrorMode;

void Write(const char *text)
{
    DWORD written;

    if (gTrace.file != INVALID_HANDLE_VALUE)
        WriteFile(gTrace.file, text, (DWORD)strlen(text), &written, NULL);
}

// The levels the game prints. Assumption until the level setup in
// BB_Support's start-up is reconstructed: every level is on (the
// reference trace shows levels 1 and 3).
void InitLevels()
{
    static bool done;

    if (!done) {
        memset(gLevel, 4, sizeof(gLevel));
        done = true;
    }
}

// CBBSupportTraceFile::Open (vtable +0x0C): mode 1 = new file.
void OpenFile(int mode, const char *path)
{
    char line[64];
    time_t now = time(NULL);
    const struct tm *local = localtime(&now);

    if (gTrace.file != INVALID_HANDLE_VALUE)
        BBSupportCloseTraceFile();
    gTrace.file = CreateFileA(path ? path : "Trace.txt", GENERIC_WRITE, FILE_SHARE_READ, NULL,
                              mode == 1 ? CREATE_ALWAYS : OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (gTrace.file == INVALID_HANDLE_VALUE) {
        S4Log("BB_Support: cannot open trace file %s", path ? path : "Trace.txt");
        return;
    }
    SetFilePointer(gTrace.file, 0, NULL, FILE_END);
    InitLevels();
    sprintf(line, "[ %02i/%02i/%04i %02i:%02i:%02i ]", local->tm_mon + 1, local->tm_mday,
            local->tm_year + 1900, local->tm_hour, local->tm_min, local->tm_sec);
    Write(line);
    Write(" Trace file opened.\r\n\r\n");
    S4Log("BB_Support: trace file %s", path ? path : "Trace.txt");
}

// "Trace123.txt" -> 123 for names of exactly len(name) + 7 characters
// (0x18003872).
int TraceNumber(const char *digits)
{
    int value = 0, index;

    for (index = 0; index < 3; ++index) {
        if (digits[index] < '0' || digits[index] > '9')
            return -1;
        value = value * 10 + digits[index] - '0';
    }
    return value;
}

}  // namespace

// BB_Support.dll 0x180021B0
void BBSupportSetErrorHandlingMode(int mode)
{
    gErrorMode = mode;
}

// BB_Support.dll 0x1800361C
void BBSupportOpenTraceFile(int mode, const char *path)
{
    BBSupportSetErrorHandlingMode(-1);
    if (!gTrace.disabled)
        OpenFile(mode, path);
}

// BB_Support.dll 0x18003643: Log\<name>NNN.txt with the next free number.
// At most 9 older files are kept (the oldest are deleted when there are
// ten or more, or when the numbers reach 900); after 900 numbering starts
// again at the lowest free number.
void BBSupportSmartOpenTraceFile(const char *directory, const char *name)
{
    char pattern[1024], path[1024];
    unsigned char used[1000];
    const char *folder = "Log\\";
    int lowest = 1000, highest = 0, count = 0, next, number;
    size_t nameLength;
    WIN32_FIND_DATAA found;
    HANDLE find;

    (void)directory;  // ignored by the original as well
    BBSupportSetErrorHandlingMode(-1);
    if (gTrace.disabled)
        return;
    if (name == NULL || *name == '\0')
        name = "Trace";
    if ((GetFileAttributesA("Log\\") & FILE_ATTRIBUTE_DIRECTORY) == 0 ||
        GetFileAttributesA("Log\\") == INVALID_FILE_ATTRIBUTES) {
        if (!CreateDirectoryA("Log\\", NULL))
            folder = "";
    }
    memset(used, 0, sizeof(used));
    nameLength = strlen(name);
    wsprintfA(pattern, "%s%s???.txt", folder, name);
    find = FindFirstFileA(pattern, &found);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (strlen(found.cFileName) == nameLength + 7 &&
                (number = TraceNumber(found.cFileName + nameLength)) > 0 && number < 1000) {
                used[number] = 1;
                if (number < lowest)
                    lowest = number;
                if (number > highest)
                    highest = number;
                ++count;
            }
        } while (FindNextFileA(find, &found));
        FindClose(find);
        if (highest >= 900 || count >= 10) {
            int remove = highest >= 900 ? count : count - 9, removed = 0;

            for (number = lowest; number <= highest && removed < remove; ++number) {
                wsprintfA(path, "%s%s%03u.txt", folder, name, number);
                if (DeleteFileA(path)) {
                    used[number] = 0;
                    ++removed;
                }
            }
            highest = -1;
            for (number = lowest; number <= 999; ++number) {
                if (used[number])
                    highest = number;
            }
        }
    }
    next = highest + 1;
    if (next < 1 || next > 900) {
        for (next = 1; next < 999 && used[next]; ++next)
            ;
    }
    wsprintfA(path, "%s%s%03u.txt", folder, name, next);
    OpenFile(1, path);
}

void BBSupportCloseTraceFile()
{
    if (gTrace.file == INVALID_HANDLE_VALUE)
        return;
    Write(" Closing trace file...\r\n");
    CloseHandle(gTrace.file);
    gTrace.file = INVALID_HANDLE_VALUE;
}

// BB_Support.dll 0x180038E5. Level 0 and levels >= 200 are never
// printed; bit 31 prints the text without tick and thread columns.
void BBSupportTracePrint(unsigned int level, const char *text)
{
    char line[2048 + 64], copy[2048];
    unsigned int channel = level & 0x7fffffff;
    size_t length;

    if (channel >= kLevels)
        channel = 0;
    if (channel == 0 || text == NULL || gTrace.file == INVALID_HANDLE_VALUE)
        return;
    if (gLevel[channel] < 4)
        return;
    strncpy(copy, text, sizeof(copy) - 1);
    copy[sizeof(copy) - 1] = '\0';
    length = strlen(copy);
    while (length > 0 && (unsigned char)copy[length - 1] - 1u < 0x20u)
        copy[--length] = '\0';
    if (level & 0x80000000u)
        sprintf(line, "%s\r\n", copy);
    else
        sprintf(line, "%10u  %08x    %s\r\n", (unsigned)GetTickCount(),
                (unsigned)GetCurrentThreadId(), copy);
    Write(line);
    S4Log("trace: %s", copy);
}

// BB_Support.dll 0x18003A12
void BBSupportTracePrintF(unsigned int level, const char *format, ...)
{
    char text[2048];
    va_list arguments;

    va_start(arguments, format);
    vsnprintf(text, sizeof(text), format, arguments);
    va_end(arguments);
    BBSupportTracePrint(level, text);
}

void BBSupportEnableTraceLevel(unsigned int level)
{
    if (level < kLevels)
        gLevel[level] = 4;
}

void BBSupportDisableTraceLevel(unsigned int level)
{
    if (level < kLevels)
        gLevel[level] = 0;
}

// On Windows every loaded module with base, size and link time; the port
// is one application.
void BBSupportTraceDumpModules()
{
    BBSupportTracePrintF(1, "0x%08x (0x%08x) %s (0x%08x)", 0x00400000u, 0x00636000u, "S4_Main.exe",
                         BBSupportGetModuleTimeDateStamp(NULL));
}

unsigned int BBSupportDllVersion()
{
    return kDllVersion;
}

const char *BBSupportDllVersionString()
{
    return "1.46";  // assumption from kDllVersion; to be read from the DLL
}

bool BBSupportIsDevelopmentMachine()
{
    return false;
}

unsigned int BBSupportDevelopmentMachineId()
{
    return 0;
}

// The link time of S4_Main.exe V2.50.1516 (PE header), which the build
// string of the trace and the main menu derive from.
unsigned int BBSupportGetModuleTimeDateStamp(void *module)
{
    (void)module;
    return 0x3F8BE5BBu;
}

int BBSupportLoadDbgHelpDll(int load)
{
    (void)load;
    return 0;
}

void BBSupportActivateUnhandledExceptionFilter() {}
void BBSupportActivateNewHandler() {}
void BBSupportActivateDbgReportHook() {}
