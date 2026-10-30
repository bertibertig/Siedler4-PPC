// CFileEx, reconstructed in part (see FileEx.h).

#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "FileEx.h"
#include "LibManager.h"

unsigned char *FileExLoad(const char *path, unsigned int *size)
{
    unsigned char *data = NULL;
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, NULL);

    *size = 0;
    if (file != INVALID_HANDLE_VALUE) {
        DWORD length = GetFileSize(file, NULL), got = 0;

        if (length != 0xFFFFFFFF) {
            data = new unsigned char[length ? length : 1];
            if (!ReadFile(file, data, length, &got, NULL) || got != length) {
                delete[] data;
                data = NULL;
            } else {
                *size = length;
            }
        }
        CloseHandle(file);
        return data;
    }
    const SLibFile *entry = LibFind(path);

    if (entry == NULL)
        return NULL;
    data = new unsigned char[entry->size ? entry->size : 1];
    if (!LibRead(entry, data)) {
        S4LogAlways("FileEx: cannot read %s from the archive", path);
        delete[] data;
        return NULL;
    }
    *size = entry->size;
    return data;
}
