/* S4 PPC: Win32 odds and ends S4_Main.exe imports (see win32.h): the
 * registry (the Mac has none; every key is missing, which the game handles
 * like a missing installation entry), the x87 control word (PowerPC uses
 * IEEE double throughout; the game's value is only remembered), machine
 * and user names, wsprintfA/_snprintf and the thread id. */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"

static unsigned int gControlWord = 0x9001F; /* MSVC default: 53-bit, all masked */

/* The keys GOG's installer creates (goggame-*.script): the game, the
   Mission CD (Extra1) and the add-on (Extra2), which CExtraCD asks for.
   Their values are not read. */
static const char *const kInstalledKeys[] = {
    "SOFTWARE\\BlueByte\\Settlers4",
    "SOFTWARE\\BlueByte\\Settlers4\\Extra1",
    "SOFTWARE\\BlueByte\\Settlers4\\Extra2",
};

LSTATUS RegOpenKeyExA(HKEY key, LPCSTR subKey, DWORD options, DWORD access, HKEY *result)
{
    unsigned int i;

    (void)options; (void)access;
    if (result)
        *result = NULL;
    if (key == HKEY_LOCAL_MACHINE && subKey != NULL) {
        for (i = 0; i < sizeof(kInstalledKeys) / sizeof(kInstalledKeys[0]); ++i) {
            if (_stricmp(subKey, kInstalledKeys[i]) == 0) {
                if (result)
                    *result = (HKEY)(i + 1);
                return ERROR_SUCCESS;
            }
        }
    }
    S4Log("win32: RegOpenKeyExA(%s): no such key", subKey ? subKey : "");
    return ERROR_FILE_NOT_FOUND;
}

LSTATUS RegCreateKeyExA(HKEY key, LPCSTR subKey, DWORD reserved, LPSTR className, DWORD options,
                        DWORD access, void *security, HKEY *result, LPDWORD disposition)
{
    (void)key; (void)reserved; (void)className; (void)options; (void)access; (void)security;
    (void)disposition;
    S4Log("win32: RegCreateKeyExA(%s): no registry", subKey ? subKey : "");
    if (result)
        *result = NULL;
    return ERROR_ACCESS_DENIED;
}

LSTATUS RegQueryValueExA(HKEY key, LPCSTR name, LPDWORD reserved, LPDWORD type, BYTE *data,
                         LPDWORD size)
{
    (void)key; (void)name; (void)reserved; (void)type; (void)data; (void)size;
    return ERROR_FILE_NOT_FOUND;
}

LSTATUS RegCloseKey(HKEY key)
{
    (void)key;
    return ERROR_SUCCESS;
}

/* Only one copy of the port runs at a time (the Process Manager starts an
   application once), so the game's "already running" mutex never exists. */
HANDLE OpenMutexA(DWORD access, BOOL inherit, LPCSTR name)
{
    (void)access; (void)inherit; (void)name;
    return NULL;
}

unsigned int _controlfp(unsigned int newValue, unsigned int mask)
{
    gControlWord = (gControlWord & ~mask) | (newValue & mask);
    return gControlWord;
}

static BOOL CopyName(LPSTR buffer, LPDWORD size, const char *name)
{
    size_t length = strlen(name);

    if (buffer == NULL || size == NULL || *size <= length) {
        if (size)
            *size = (DWORD)length + 1;
        return FALSE;
    }
    memcpy(buffer, name, length + 1);
    *size = (DWORD)length;
    return TRUE;
}

BOOL GetComputerNameA(LPSTR buffer, LPDWORD size)
{
    return CopyName(buffer, size, "MACINTOSH");
}

BOOL GetUserNameA(LPSTR buffer, LPDWORD size)
{
    return CopyName(buffer, size, "Siedler");
}

/* wsprintfA writes at most 1024 characters. */
int wsprintfA(LPSTR buffer, LPCSTR format, ...)
{
    va_list arguments;
    int written;

    va_start(arguments, format);
    written = vsnprintf(buffer, 1025, format, arguments);
    va_end(arguments);
    return written > 1024 ? 1024 : written;
}

/* MSVC _snprintf: no terminator when the text fills the buffer, -1 when
   it was truncated. */
int _snprintf(char *buffer, size_t count, const char *format, ...)
{
    char text[4096];
    va_list arguments;
    int length;

    va_start(arguments, format);
    length = vsnprintf(text, sizeof(text), format, arguments);
    va_end(arguments);
    if (length < 0)
        return -1;
    if ((size_t)length > count) {
        memcpy(buffer, text, count);
        return -1;
    }
    memcpy(buffer, text, (size_t)length < count ? (size_t)length + 1 : count);
    return length;
}

DWORD GetCurrentThreadId(void)
{
    return 0x160; /* one thread; the value Windows logged in the reference */
}
