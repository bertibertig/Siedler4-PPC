// CGfxManager (S4_MAIN\GfxManager.cpp): the game's graphics files
// (Gfx\N.gfx with their index and palette files). Reconstructed so far:
// the GUI file (type 9, Gfx\0.gfx) the GUI engine draws its dialogs from,
// and the job images of Gfx file 7 (type 6) the free game's preview uses.
#ifndef S4MAIN_GFXMANAGER_H
#define S4MAIN_GFXMANAGER_H

#include "win32.h"

// What the GUI engine gets for an image (the original fills a 0x2D0-byte
// structure; GuiEngine2 uses its first two pointers). Both point into the
// files as they are on disk (little-endian): the image (u16 width,
// height, ?, ?, flags; pixels from +12) and its 256 RGB555/565 colours.
struct SGfxGuiImage {
    const unsigned char *image;
    const unsigned char *palette;
};

class CGfxManager {
public:
    CGfxManager();
    ~CGfxManager();

    // vtable +0x00 (0x00585E30): image id of the GUI file.
    virtual void GetGuiImage(SGfxGuiImage *out, unsigned int id);
    // vtable +0x04 (0x00585E80): image id-1 of file 1 (GuiEngine2's user
    // logos), every second index entry.
    virtual void GetUserLogoImage(SGfxGuiImage *out, int id);

    // 0x00586730: the first image of job id (id < 0x60, else 0) of the
    // file in slot 0x006662A8 (7: the minimap's player numbers), and its
    // palette.
    void GetJobImage(SGfxGuiImage *out, unsigned int id);

    // 0x00583F40: loads file number file as the given type (9 = the GUI
    // file); mapped keeps the data file as a file mapping.
    bool EnableGfxFile(int file, int type, bool mapped);

    // 0x00587BE0, GfxEngine's reload callback: request 1 loads the
    // landscape textures (Gfx file 2, as type 10) and returns them after
    // their 0x14-byte header, 0 releases them.
    static void *ReloadLandscape(int request, bool high, bool rgb555);

    bool m_b565;                   // +0xC8C: RGB565 screen (.pa6), else 555 (.pa5)
    bool m_bHighTextures;          // +0xC8D: .gh5/.gh6 landscape textures

private:
    enum { kFiles = 48 };
    struct SDataFile {             // +0x88C + file * 0x10 (gfx), +0x04 + file * 0x10 (palettes)
        const unsigned char *data;
        unsigned int size;
        HANDLE mapping;            // file mapping, or NULL for a loaded copy
        unsigned char *loaded;
    };

    bool OpenDataFile(SDataFile &file, const char *path, bool mapped);  // 0x00586FA0 / 0x00586B10
    void CloseDataFile(SDataFile &file);
    bool LoadGfx(int file, bool mapped);                     // 0x005840F0
    bool LoadImageIndex(int file);                           // 0x00584990 (.gil)
    bool LoadPalettes(int file, bool mapped, bool gui);      // 0x00585530
    bool LoadPaletteIndex(int file, bool gui);               // 0x00585980 (.pil/.pi2)
    bool LoadDirectionIndex(int file);                       // 0x00584C90 (.dil)
    bool LoadJobIndex(int file);                             // 0x00584F80 (.jil)

    SDataFile m_gfx[kFiles];
    SDataFile m_palettes[kFiles];
    const unsigned char **m_imageIndex[kFiles];    // +0x34C + file * 8
    unsigned int m_imageCount[kFiles];             // +0x350 + file * 8
    const unsigned char **m_paletteIndex[kFiles];  // +0x2A4 + file * 4
    unsigned int m_paletteCount[kFiles];
    // The job and direction indexes as file offsets (each entry points
    // into the next index: job -> direction -> image).
    unsigned char *m_jobIndex[kFiles];             // +0x5EC + file * 8
    unsigned int m_jobIndexSize[kFiles];
    unsigned char *m_directionIndex[kFiles];       // +0x46C + file * 8 (inferred)
    unsigned int m_directionIndexSize[kFiles];
    int m_nGuiFile;                                // +0xC90
    void ReleaseGfxFile(int file);                 // 0x00587EA0
};

#endif
