// CLibManager, reconstructed (see LibManager.h): S4_Main.exe 0x0059CF60
// OpenLib, 0x0059D820 AddFolder, 0x0059D780 FindFolder, 0x0059D940
// AddFile, 0x0059DAE0 FindFile. Opened for game.lib and gfx.lib by
// 0x004EC100. The read path (0x0059E010 open, 0x0059E180 read,
// 0x0059E600 size) streams an entry through the unpacker; the port reads
// an entry whole (CFileEx reads whole files only), with the same result.

#include <stdio.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "LibManager.h"
#include "Unpacker.h"

namespace {

struct SLibFolder {
    char *name;                    // "" for the root
    SLibFile *files;
    short capacity;                // grows by 0x40
    short count;
};

char *gLibPath[8];                 // +0x1BC: the opened archives
int gLibCount;
SLibFolder *gFolder;               // +0x1C0
int gFolderCount, gFolderCapacity; // +0x20, +0x1C

char *CopyString(const char *text)
{
    char *copy = new char[strlen(text) + 1];

    strcpy(copy, text);
    return copy;
}

// 0x0059D780
SLibFolder *FindFolder(const char *name)
{
    for (int i = 0; i < gFolderCount; ++i)
        if (_stricmp(name, gFolder[i].name) == 0)
            return &gFolder[i];
    return NULL;
}

// 0x0059D820
SLibFolder *AddFolder(const char *name)
{
    SLibFolder *folder = FindFolder(name ? name : "");

    if (folder)
        return folder;
    if (gFolderCount == gFolderCapacity) {
        SLibFolder *grown = new SLibFolder[gFolderCapacity + 0x10];

        memset(grown, 0, sizeof(SLibFolder) * (gFolderCapacity + 0x10));
        if (gFolder) {
            memcpy(grown, gFolder, sizeof(SLibFolder) * gFolderCount);
            delete[] gFolder;
        }
        gFolder = grown;
        gFolderCapacity += 0x10;
    }
    folder = &gFolder[gFolderCount++];
    folder->name = CopyString(name ? name : "");
    return folder;
}

// 0x0059DAE0
SLibFile *FindFile(SLibFolder *folder, const char *name)
{
    for (int i = 0; i < folder->count; ++i)
        if (_stricmp(name, folder->files[i].name) == 0)
            return &folder->files[i];
    return NULL;
}

// 0x0059D940: entry is the 24-byte directory entry (little-endian).
void AddFile(SLibFolder *folder, const char *name, const unsigned char *entry, int lib,
             int skipKnown)
{
    char path[260];
    HANDLE loose;
    SLibFile *file = FindFile(folder, name);

    if (file == NULL) {
        if (folder->count == folder->capacity) {
            SLibFile *grown = new SLibFile[folder->capacity + 0x40];

            memset(grown, 0, sizeof(SLibFile) * (folder->capacity + 0x40));
            if (folder->files) {
                memcpy(grown, folder->files, sizeof(SLibFile) * folder->count);
                delete[] folder->files;
            }
            folder->files = grown;
            folder->capacity += 0x40;
        }
        file = &folder->files[folder->count++];
    } else if (skipKnown & 1) {
        return;
    }
    if (file->name == NULL)
        file->name = CopyString(name);
    file->offset = S4ReadLE32(entry + 0x00);
    file->stored = S4ReadLE32(entry + 0x04);
    file->size = S4ReadLE32(entry + 0x08);
    file->lib = (unsigned short)lib;
    file->packed = (short)S4ReadLE32(entry + 0x10);
    file->check = S4ReadLE32(entry + 0x14);
    // A loose file of the same name wins over the archive.
    sprintf(path, "%s\\%s", folder->name, name);
    loose = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                        FILE_ATTRIBUTE_NORMAL, NULL);
    if (loose != INVALID_HANDLE_VALUE) {
        file->lib = 0xFFFC;
        CloseHandle(loose);
    }
}

bool ReadAll(HANDLE file, void *buffer, DWORD size)
{
    DWORD got = 0;

    return ReadFile(file, buffer, size, &got, NULL) && got == size;
}

}  // namespace

// 0x0059CF60
int LibOpen(const char *path, int skipKnown)
{
    unsigned char head[0x18], tail[4];
    char *folderNames, *fileNames;
    unsigned char *entries;
    const char **folderName, **fileName;
    unsigned int folderBytes, folderCount, fileBytes, fileCount, i;
    int lib;
    bool ok = false;
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, NULL);

    if (file == INVALID_HANDLE_VALUE || gLibCount == 8) {
        if (file != INVALID_HANDLE_VALUE)
            CloseHandle(file);
        return 6;
    }
    lib = gLibCount++;
    gLibPath[lib] = CopyString(path);
    // The last u32 is the offset of the directory.
    if (SetFilePointer(file, -4, NULL, FILE_END) == 0xFFFFFFFF || !ReadAll(file, tail, 4) ||
        SetFilePointer(file, (LONG)S4ReadLE32(tail), NULL, FILE_BEGIN) == 0xFFFFFFFF ||
        !ReadAll(file, head, sizeof(head))) {
        CloseHandle(file);
        return 6;
    }
    if (S4ReadLE32(head + 4) != 0x1000) {
        CloseHandle(file);
        return 7;
    }
    folderBytes = S4ReadLE32(head + 0x08);
    folderCount = S4ReadLE32(head + 0x0C);
    fileBytes = S4ReadLE32(head + 0x10);
    fileCount = S4ReadLE32(head + 0x14);
    folderNames = new char[folderBytes + 1];
    fileNames = new char[fileBytes + 1];
    entries = new unsigned char[fileCount * 0x18];
    if (ReadAll(file, folderNames, folderBytes) && ReadAll(file, fileNames, fileBytes) &&
        ReadAll(file, entries, fileCount * 0x18)) {
        const char *p;

        folderNames[folderBytes] = 0;
        fileNames[fileBytes] = 0;
        folderName = new const char *[folderCount + 1];
        fileName = new const char *[fileCount + 1];
        for (i = 0, p = folderNames; i < folderCount; ++i, p += strlen(p) + 1)
            folderName[i] = p;
        for (i = 0, p = fileNames; i < fileCount; ++i, p += strlen(p) + 1)
            fileName[i] = p;
        // The root's files first, then folder by folder.
        SLibFolder *folder = AddFolder(NULL);

        for (i = 0; i < fileCount; ++i)
            if (S4ReadLE16(entries + i * 0x18 + 0x0C) == 0xFFFF)
                AddFile(folder, fileName[i], entries + i * 0x18, lib, skipKnown);
        for (unsigned int f = 0; f < folderCount; ++f) {
            folder = AddFolder(folderName[f]);
            for (i = 0; i < fileCount; ++i)
                if (S4ReadLE16(entries + i * 0x18 + 0x0C) == f)
                    AddFile(folder, fileName[i], entries + i * 0x18, lib, skipKnown);
        }
        delete[] folderName;
        delete[] fileName;
        ok = true;
    }
    delete[] folderNames;
    delete[] fileNames;
    delete[] entries;
    CloseHandle(file);
    S4Log("lib: %s %s, %d folders", path, ok ? "opened" : "unreadable", gFolderCount);
    return ok ? 1 : 6;
}

const SLibFile *LibFind(const char *path)
{
    char folderName[260];
    const char *slash = strrchr(path, '\\');
    SLibFolder *folder;
    const SLibFile *file;

    if (slash == NULL) {
        folderName[0] = 0;
    } else {
        size_t length = (size_t)(slash - path);

        if (length >= sizeof(folderName))
            return NULL;
        memcpy(folderName, path, length);
        folderName[length] = 0;
        path = slash + 1;
    }
    folder = FindFolder(folderName);
    if (folder == NULL)
        return NULL;
    file = FindFile(folder, path);
    if (file == NULL || file->lib == 0xFFFC)
        return NULL;
    return file;
}

bool LibRead(const SLibFile *entry, unsigned char *buffer)
{
    HANDLE file;
    unsigned char *packed;
    bool ok;

    if (entry->lib >= gLibCount)
        return false;
    file = CreateFileA(gLibPath[entry->lib], GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    if (SetFilePointer(file, (LONG)entry->offset, NULL, FILE_BEGIN) == 0xFFFFFFFF) {
        CloseHandle(file);
        return false;
    }
    if (!entry->packed) {
        ok = ReadAll(file, buffer, entry->size);
    } else {
        // Unpacked in place in a buffer large enough for both.
        unsigned int size = entry->stored > entry->size ? entry->stored : entry->size;

        packed = new unsigned char[size];
        ok = ReadAll(file, packed, entry->stored) &&
             UnpackBuffer(packed, entry->stored, entry->size);
        if (ok)
            memcpy(buffer, packed, entry->size);
        delete[] packed;
    }
    CloseHandle(file);
    return ok;
}

void LibCloseAll()
{
    for (int f = 0; f < gFolderCount; ++f) {
        for (int i = 0; i < gFolder[f].count; ++i)
            delete[] gFolder[f].files[i].name;
        delete[] gFolder[f].files;
        delete[] gFolder[f].name;
    }
    delete[] gFolder;
    gFolder = NULL;
    gFolderCount = gFolderCapacity = 0;
    for (int i = 0; i < gLibCount; ++i)
        delete[] gLibPath[i];
    gLibCount = 0;
}
