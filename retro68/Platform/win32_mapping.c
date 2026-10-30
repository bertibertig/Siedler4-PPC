/* S4 PPC: file mappings (CreateFileMappingA, MapViewOfFile,
 * UnmapViewOfFile), as S4_Main.exe's CFile::MapFile (0x0058A4D0) and the
 * .lib loader (0x0059E6B0) use them: read-only views of whole files
 * (the Gfx .gfx files up to 47 MB, gfx.lib 22 MB).
 *
 * Mac OS 9 has no mapped files. A view is the requested range read into
 * memory when it is mapped (the game closes the file handle right after
 * mapping, so the data is read at MapViewOfFile time). This keeps the Win32
 * semantics exactly; the memory it costs is logged (total of live views)
 * so Phase 2 can decide from GfxManager's real access pattern whether the
 * reconstructed loader needs demand loading (docs/plan.md "Data on the
 * Mac"). */

#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"

#define MAPPING_MAGIC 0x53344D50UL /* 'S4MP' */
#define MAX_VIEWS 64

typedef struct {
    unsigned long magic;
    HANDLE file;
    DWORD size;
} Mapping;

typedef struct {
    void *data;
    DWORD size;
} View;

static View gViews[MAX_VIEWS];
static unsigned long gMappedBytes, gPeakBytes;

HANDLE CreateFileMappingA(HANDLE file, void *security, DWORD protect, DWORD sizeHigh, DWORD sizeLow, LPCSTR name)
{
    Mapping *mapping;
    DWORD size;

    (void)security;
    (void)name;
    if (protect != PAGE_READONLY || sizeHigh != 0) {
        S4Log("win32: CreateFileMappingA protect 0x%lx unsupported", (unsigned long)protect);
        return NULL;
    }
    size = sizeLow ? sizeLow : GetFileSize(file, NULL);
    if (size == INVALID_FILE_SIZE)
        return NULL;
    mapping = (Mapping *)malloc(sizeof(Mapping));
    if (mapping == NULL)
        return NULL;
    mapping->magic = MAPPING_MAGIC;
    mapping->file = file;
    mapping->size = size;
    return (HANDLE)mapping;
}

void *MapViewOfFile(HANDLE handle, DWORD access, DWORD offsetHigh, DWORD offsetLow, DWORD bytes)
{
    Mapping *mapping = (Mapping *)handle;
    DWORD read = 0;
    int slot;
    void *data;

    if (mapping == NULL || mapping->magic != MAPPING_MAGIC || offsetHigh != 0 || offsetLow > mapping->size ||
        (access & FILE_MAP_WRITE))
        return NULL;
    if (bytes == 0)
        bytes = mapping->size - offsetLow;
    for (slot = 0; slot < MAX_VIEWS && gViews[slot].data; ++slot)
        ;
    if (slot == MAX_VIEWS || (data = malloc(bytes ? bytes : 1)) == NULL) {
        S4LogAlways("win32: MapViewOfFile of %lu bytes failed (%lu bytes mapped)", (unsigned long)bytes,
                    gMappedBytes);
        return NULL;
    }
    if (SetFilePointer(mapping->file, (LONG)offsetLow, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER ||
        !ReadFile(mapping->file, data, bytes, &read, NULL) || read != bytes) {
        free(data);
        return NULL;
    }
    gViews[slot].data = data;
    gViews[slot].size = bytes;
    gMappedBytes += bytes;
    if (gMappedBytes > gPeakBytes)
        gPeakBytes = gMappedBytes;
    S4Log("win32: MapViewOfFile %lu bytes (live views %lu bytes, peak %lu)", (unsigned long)bytes, gMappedBytes,
          gPeakBytes);
    return data;
}

BOOL UnmapViewOfFile(const void *address)
{
    int slot;

    for (slot = 0; slot < MAX_VIEWS; ++slot) {
        if (gViews[slot].data == address && address != NULL) {
            free(gViews[slot].data);
            gMappedBytes -= gViews[slot].size;
            gViews[slot].data = NULL;
            gViews[slot].size = 0;
            return TRUE;
        }
    }
    return FALSE;
}

/* CloseHandle (win32_file.c) asks here first. */
int S4CloseMapping(void *handle)
{
    Mapping *mapping = (Mapping *)handle;

    if (mapping == NULL || mapping->magic != MAPPING_MAGIC)
        return FALSE;
    mapping->magic = 0;
    free(mapping);
    return TRUE;
}
