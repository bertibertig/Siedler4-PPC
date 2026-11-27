// CGfxManager (S4_MAIN\GfxManager.cpp): the game's graphics files
// (Gfx\N.gfx with their index and palette files). Reconstructed so far:
// the GUI file (type 9, Gfx\0.gfx) the GUI engine draws its dialogs from,
// the job images of Gfx file 7 (type 6) the free game's preview uses, and
// the files of a running game (0x00583D80) with the image lookups of the
// map objects, piles and settlers.
//
// A file's images come in jobs (an animation, .jil), each with one or
// more directions (.dil), each a run of images (.gil); .sil maps an
// object or settler type to its first job, .pi2 a job to its palette.
#ifndef S4MAIN_GFXMANAGER_H
#define S4MAIN_GFXMANAGER_H

#include "win32.h"

struct SGfxObjectInfo;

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
    // 0x005873B0: images 0-95 of file 7 and their palettes as GfxEngine's
    // icons 0-95 (the placement markers).
    bool PutIcons();

    // 0x00583F40: loads file number file as the given type (9 = the GUI
    // file); mapped keeps the data file as a file mapping.
    bool EnableGfxFile(int file, int type, bool mapped);
    // 0x00587EA0 (0x00585C80): closes file (-1: all) with its palettes
    // and indexes.
    bool DisableGfxFile(int file);
    // 0x00583D80: the files of a running game. Port: they are loaded when
    // first used (the settler files of all five tribes are 88 MB; the
    // original maps them, Mac OS 9 has to read them).
    bool EnableGameFiles();

    // 0x00586030: the first job of object type in Gfx file 5 (.sil).
    int GetObjectJob(int type);
    // 0x00585FC0 GetSettlerFirstJob (name from its trace): the first job
    // of settler type in the tribe's file (0x14 + tribe); 0 for an empty
    // job, 1 when the file is not loaded.
    int GetSettlerFirstJob(int tribe, int type);
    // 0x00586090 (0x00587D60 for files 10-0x13): the first direction entry
    // of building type's job in the tribe's building file (10 + tribe), the
    // number a patch names.
    int GetBuildingFirstDirection(int tribe, int type);
    // 0x00586050: the first job of animal type in Gfx file 8.
    int GetAnimalFirstJob(int type);
    // 0x005866B0: image frame (0 past the end) of job, direction direction
    // (0-based) of the animals (file 8) and the job's palette.
    void GetAnimalImage(SGfxGuiImage *out, unsigned int job, int direction, unsigned int frame);
    // 0x00586810: the number of images of effect type (< 100: Gfx file 6,
    // else type - 100 of file 0x25; 4 and 0x24 with 4444 palettes).
    unsigned int GetEffectFrameCount(unsigned int type);
    // 0x00586770: image frame (0 past the end) of effect type, direction
    // direction, and the type's palette.
    void GetEffectImage(SGfxGuiImage *out, unsigned int type, int direction, unsigned int frame);
    // 0x00586160: the number of images of job (direction direction) of
    // file; 1 for an empty job.
    unsigned int GetJobFrameCount(int file, unsigned int job, unsigned int direction);
    // 0x005864E0: image frame (0 past the end) of job (< 0x228, else 0),
    // direction direction (1-based), of the landscape objects (file
    // 0x0066629C, 5) and the job's palette.
    void GetObjectImage(SGfxGuiImage *out, unsigned int job, unsigned int frame, int direction);
    // 0x00586540: pile of good (job) and count (direction (count - 1) & 15)
    // in file 0x006662A0 (3).
    void GetPileImage(SGfxGuiImage *out, int good, int count, unsigned int frame);
    // 0x00585EB0: settler image of the tribe's file (0x14 + tribe): job
    // (< 0x16F, else 0), frame (0 past the end), direction (0-based).
    void GetSettlerImage(SGfxGuiImage *out, int tribe, unsigned int job, unsigned int frame,
                         int direction);
    // 0x00586600: vehicle image of the tribe's file (0x1E + tribe): job
    // (0 past the file's jobs), direction (0-based), frame (0 past the
    // job's frames), and the job's palette. The original's second part
    // (job2, frame2 into +0x0C/+0x10) is GetVehicleImage again.
    void GetVehicleImage(SGfxGuiImage *out, int tribe, unsigned int job, int direction, unsigned int frame);
    // 0x00586070: the first job of vehicle type in the tribe's file.
    int GetVehicleFirstJob(int tribe, int type);
    // 0x00586100: the frames of the job (direction 2).
    unsigned int GetVehicleFrameCount(int tribe, unsigned int job);
    // 0x00585F20: the same without the frame check (the settlers in a
    // building, 0x004544B0).
    void GetSettlerFrame(SGfxGuiImage *out, int tribe, unsigned int job, unsigned int frame,
                         int direction);
    // 0x00586370: the pictures of a building of type in the tribe's file
    // (10 + tribe; one job per type with three directions: 0 the building
    // site, 1 the building, 2 its front). parts 1: info->image, 2:
    // info->image2, 8: info->parts[5]; the patches (pairs {direction
    // entry, frame} of the same file, 0 none) into info->parts.
    void GetBuildingImage(SGfxObjectInfo *info, int tribe, unsigned int type, unsigned int parts,
                          unsigned int *patches);

    // 0x00587400: the landscape objects to GfxEngine (file 5): the waves'
    // first ids (SetIndexWave1-16, not drawn yet) and the 8 border stones
    // (job 0x215, SetIndexBorderstone and PutLandscapeObject).
    void LoadLandscapeObjects();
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
    bool LoadTypeIndex(int file);                            // 0x00585270 (.sil)
    // Port: a file EnableGameFiles enabled is loaded here when first used.
    bool Ready(int file);
    // The direction index entry (an offset into the image index) of
    // direction of job, or 0 (the empty entry) when out of range.
    unsigned int DirectionEntry(int file, unsigned int job, unsigned int direction);
    const unsigned char *Image(int file, unsigned int entry, unsigned int frame);
    const unsigned char *JobPalette(int file, unsigned int job);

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
    unsigned char *m_typeIndex[kFiles];            // +0x73C + file * 8
    unsigned int m_typeIndexSize[kFiles];
    signed char m_pendingType[kFiles];             // port: enabled, not loaded yet (-1: none)
    bool m_bMissingReported[kFiles];               // 0x00A326E0
    int m_nGuiFile;                                // +0xC90
};

#endif
