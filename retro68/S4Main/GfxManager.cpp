// S4_Main.exe: CGfxManager (S4_MAIN\GfxManager.cpp), reconstructed in part
// (see GfxManager.h). The original relocates the little-endian offsets of
// the index files in place into pointers; the port keeps the index files
// as they are and builds native pointer tables beside them.

#include <stdio.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "GfxManager.h"
#include "BB_Support/BBSupport.h"
#include "BaseLib/FileEx.h"

namespace {

const char kGfxPath[] = "Gfx";

// The index files (type 0x8003, re/formats/container.md): u32 offsets
// from +0x14 into the data file; 0 stands for the first entry (0x14).
const unsigned char **RelocateIndex(const unsigned char *index, unsigned int size,
                                    const unsigned char *base, unsigned int *count)
{
    unsigned int n = size >= 0x14 ? (size - 0x14) >> 2 : 0;
    const unsigned char **table = new const unsigned char *[n ? n : 1];

    for (unsigned int i = 0; i < n; ++i) {
        unsigned int offset = S4ReadLE32(index + 0x14 + i * 4);

        table[i] = base + (offset ? offset : 0x14);
    }
    *count = n;
    return table;
}

}  // namespace

CGfxManager::CGfxManager()
    : m_b565(false), m_bHighTextures(false), m_nGuiFile(0)
{
    memset(m_gfx, 0, sizeof(m_gfx));
    memset(m_palettes, 0, sizeof(m_palettes));
    memset(m_imageIndex, 0, sizeof(m_imageIndex));
    memset(m_imageCount, 0, sizeof(m_imageCount));
    memset(m_paletteIndex, 0, sizeof(m_paletteIndex));
    memset(m_paletteCount, 0, sizeof(m_paletteCount));
    memset(m_jobIndex, 0, sizeof(m_jobIndex));
    memset(m_jobIndexSize, 0, sizeof(m_jobIndexSize));
    memset(m_directionIndex, 0, sizeof(m_directionIndex));
    memset(m_directionIndexSize, 0, sizeof(m_directionIndexSize));
}

CGfxManager::~CGfxManager()
{
    for (int i = 0; i < kFiles; ++i) {
        CloseDataFile(m_gfx[i]);
        CloseDataFile(m_palettes[i]);
        delete[] m_imageIndex[i];
        delete[] m_paletteIndex[i];
        delete[] m_jobIndex[i];
        delete[] m_directionIndex[i];
    }
}

// 0x00585E30. The original's range check lets id == count through and
// reads past the index; the port treats it as out of range.
void CGfxManager::GetGuiImage(SGfxGuiImage *out, unsigned int id)
{
    int file = m_nGuiFile;

    if (id >= m_imageCount[file] || id >= m_paletteCount[file] || m_imageIndex[file] == NULL ||
        m_paletteIndex[file] == NULL) {
        out->image = NULL;
        out->palette = NULL;
        return;
    }
    out->image = m_imageIndex[file][id];
    out->palette = m_paletteIndex[file][id];
}

// 0x00585E80
void CGfxManager::GetUserLogoImage(SGfxGuiImage *out, int id)
{
    unsigned int at = (unsigned int)(id - 1) * 2;

    if (at >= m_imageCount[1] || at >= m_paletteCount[1] || m_imageIndex[1] == NULL ||
        m_paletteIndex[1] == NULL) {
        out->image = NULL;
        out->palette = NULL;
        return;
    }
    out->image = m_imageIndex[1][at];
    out->palette = m_paletteIndex[1][at];
}

// The original resolves three relocated pointers (job -> direction ->
// image). The port follows the offsets: an index entry 0 stands for the
// first entry (+0x14), as RelocateIndex has it.
void CGfxManager::GetJobImage(SGfxGuiImage *out, unsigned int id)
{
    const int file = 7;                // 0x006662A8
    unsigned int job, direction, image;

    out->image = NULL;
    out->palette = NULL;
    if (id >= 0x60)
        id = 0;
    if (m_jobIndex[file] == NULL || m_directionIndex[file] == NULL || m_imageIndex[file] == NULL ||
        0x14 + id * 4 + 4 > m_jobIndexSize[file])
        return;
    job = S4ReadLE32(m_jobIndex[file] + 0x14 + id * 4);
    if (job == 0)
        job = 0x14;
    if (job + 4 > m_directionIndexSize[file])
        return;
    direction = S4ReadLE32(m_directionIndex[file] + job);
    if (direction < 0x14 || (direction - 0x14) / 4 >= m_imageCount[file])
        direction = 0x14;
    image = (direction - 0x14) / 4;
    out->image = m_imageIndex[file][image];
    // Port: Gfx file 7 has no palette index (.pi2) in the data; its images
    // use the first palette of 7.p25/.p26 (0x14), which gives the white
    // numbers of the reference.
    if (m_paletteIndex[file] != NULL && id < m_paletteCount[file])
        out->palette = m_paletteIndex[file][id];
    else if (m_palettes[file].data != NULL && m_palettes[file].size >= 0x14 + 0x200)
        out->palette = m_palettes[file].data + 0x14;
}

// 0x00583F40. Types 0-8 and 10 (settlers, buildings, landscape, ...)
// follow with the game screens.
bool CGfxManager::EnableGfxFile(int file, int type, bool mapped)
{
    BBSupportTracePrintF(2, "GfxManager.cpp: Enabling GfxFile %d", file);
    if (file < 0 || file >= kFiles)
        return false;
    switch (type) {
    case 9:
        if (!LoadGfx(file, mapped) || !LoadImageIndex(file) || !LoadPalettes(file, mapped, true) ||
            !LoadPaletteIndex(file, true))
            return false;
        m_nGuiFile = file;
        return true;
    // Settlers, objects (0x00583F6E): images, directions, jobs, the shadow
    // index (.sil, not yet) and the palettes. Port: a missing palette index
    // is not fatal (Gfx file 7 has none).
    case 0: case 1: case 3: case 4: case 5: case 6: case 7:
        if (!LoadGfx(file, mapped) || !LoadImageIndex(file) || !LoadDirectionIndex(file) ||
            !LoadJobIndex(file) || !LoadPalettes(file, mapped, false))
            return false;
        if (!LoadPaletteIndex(file, false))
            S4Log("CGfxManager: no palette index for Gfx file %d", file);
        return true;
    case 10:
        return LoadGfx(file, mapped);
    default:
        S4Log("unported: CGfxManager::EnableGfxFile type %d (file %d)", type, file);
        return false;
    }
}

extern CGfxManager *g_pGfxManager;

// The add-on's own textures (+0xCA6, file 0x29) are not used yet.
void *CGfxManager::ReloadLandscape(int request, bool high, bool rgb555)
{
    CGfxManager *manager = g_pGfxManager;

    if (manager == NULL)
        return NULL;
    manager->m_b565 = !rgb555;
    manager->m_bHighTextures = high;
    if (request == 1) {
        if (!manager->EnableGfxFile(2, 10, true))
            BBSupportTracePrintF(3, "GfxManager.cpp: landscape textures (Gfx file 2) not loaded");
        if (manager->m_gfx[2].data == NULL)
            return NULL;
        return (void *)(manager->m_gfx[2].data + 0x14);
    }
    if (request == 0)
        manager->ReleaseGfxFile(2);
    return NULL;
}

void CGfxManager::ReleaseGfxFile(int file)
{
    CloseDataFile(m_gfx[file]);
}

// 0x00586FA0 (mapped: a read-only view) or 0x00586B10 (CGfxManager::
// LoadFile: read whole). A file only in the archives (Gfx\0.pa5) is read
// whole either way.
bool CGfxManager::OpenDataFile(SDataFile &data, const char *path, bool mapped)
{
    CloseDataFile(data);
    if (mapped) {
        HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);

        if (file != INVALID_HANDLE_VALUE) {
            data.size = GetFileSize(file, NULL);
            data.mapping = CreateFileMappingA(file, NULL, PAGE_READONLY, 0, 0, NULL);
            CloseHandle(file);
            if (data.mapping)
                data.data = (const unsigned char *)MapViewOfFile(data.mapping, FILE_MAP_READ, 0, 0, 0);
            if (data.data)
                return true;
            BBSupportTracePrintF(2, "Unable map view of file %s", path);
            CloseDataFile(data);
            return false;
        }
    }
    data.loaded = FileExLoad(path, &data.size);
    data.data = data.loaded;
    if (data.data == NULL) {
        BBSupportTracePrintF(2, "CGfxManager::LoadFile : Couldn't get size of : %s", path);
        return false;
    }
    return true;
}

void CGfxManager::CloseDataFile(SDataFile &data)
{
    if (data.mapping) {
        if (data.data)
            UnmapViewOfFile(data.data);
        CloseHandle(data.mapping);
    }
    delete[] data.loaded;
    memset(&data, 0, sizeof(data));
}

// 0x005840F0: types 2 and 0x29 are the landscape textures (.gl5/.gl6,
// .gh5/.gh6 by m_bHighTextures and the pixel format), all others .gfx.
bool CGfxManager::LoadGfx(int file, bool mapped)
{
    char path[260];

    if (file == 2 || file == 0x29)
        sprintf(path, m_bHighTextures ? (m_b565 ? "%s\\%d.gh6" : "%s\\%d.gh5")
                                      : (m_b565 ? "%s\\%d.gl6" : "%s\\%d.gl5"), kGfxPath, file);
    else
        sprintf(path, "%s\\%d.gfx", kGfxPath, file);
    return OpenDataFile(m_gfx[file], path, mapped);
}

// 0x00584990
bool CGfxManager::LoadImageIndex(int file)
{
    char path[260];
    unsigned int size;
    unsigned char *index;

    sprintf(path, "%s\\%d.gil", kGfxPath, file);
    index = FileExLoad(path, &size);
    if (index == NULL)
        return false;
    delete[] m_imageIndex[file];
    m_imageIndex[file] = RelocateIndex(index, size, m_gfx[file].data, &m_imageCount[file]);
    delete[] index;
    return true;
}

// 0x00585530: the GUI file's palettes are .pa5/.pa6; the others .p25/.p26
// (or the 4444 .p24 when the engine asks for them, Phase 4).
bool CGfxManager::LoadPalettes(int file, bool mapped, bool gui)
{
    char path[260];

    if (gui)
        sprintf(path, m_b565 ? "%s\\%d.pa6" : "%s\\%d.pa5", kGfxPath, file);
    else
        sprintf(path, m_b565 ? "%s\\%d.p26" : "%s\\%d.p25", kGfxPath, file);
    return OpenDataFile(m_palettes[file], path, mapped);
}

// 0x00585980
bool CGfxManager::LoadPaletteIndex(int file, bool gui)
{
    char path[260];
    unsigned int size;
    unsigned char *index;

    sprintf(path, gui ? "%s\\%d.pil" : "%s\\%d.pi2", kGfxPath, file);
    index = FileExLoad(path, &size);
    if (index == NULL)
        return false;
    delete[] m_paletteIndex[file];
    m_paletteIndex[file] = RelocateIndex(index, size, m_palettes[file].data, &m_paletteCount[file]);
    delete[] index;
    return true;
}

namespace {

unsigned char *LoadIndexFile(const char *format, int file, unsigned int *size)
{
    char path[260];

    sprintf(path, format, kGfxPath, file);
    return FileExLoad(path, size);
}

}  // namespace

// 0x00584C90
bool CGfxManager::LoadDirectionIndex(int file)
{
    unsigned char *index = LoadIndexFile("%s\\%d.dil", file, &m_directionIndexSize[file]);

    if (index == NULL)
        return false;
    delete[] m_directionIndex[file];
    m_directionIndex[file] = index;
    return true;
}

// 0x00584F80
bool CGfxManager::LoadJobIndex(int file)
{
    unsigned char *index = LoadIndexFile("%s\\%d.jil", file, &m_jobIndexSize[file]);

    if (index == NULL)
        return false;
    delete[] m_jobIndex[file];
    m_jobIndex[file] = index;
    return true;
}
