// CLibManager: the .lib archives (game.lib, gfx.lib) as an overlay of the
// game's file tree, reconstructed. Format: re/formats/lib.md. The source
// file name is inferred (re/symbols/functions.csv).
#ifndef BASELIB_LIBMANAGER_H
#define BASELIB_LIBMANAGER_H

// One file of an archive (0x20 bytes in the original's folder lists).
struct SLibFile {
    char *name;                    // +0x00 without the folder
    short packed;                  // +0x04 entry +0x10: 1 = compressed
    unsigned int offset;           // +0x08 in the archive
    unsigned int stored;           // +0x0C
    unsigned int size;             // +0x10 unpacked
    unsigned short lib;            // +0x14 archive index; 0xFFFC = a loose
                                   //       file of the same name exists
    unsigned int check;            // +0x18 entry +0x14 (meaning open)
};

// Opens an archive and registers its files (0x0059CF60). Returns 1, or
// 6 (cannot read) / 7 (bad directory) like the original. skipKnown
// (flag bit 0): keep files another archive registered first.
int LibOpen(const char *path, int skipKnown);
// "Folder\Name" (case-insensitive) in the registered archives, or NULL.
const SLibFile *LibFind(const char *path);
// Reads the whole file into buffer (file->size bytes), unpacked.
bool LibRead(const SLibFile *file, unsigned char *buffer);
void LibCloseAll();

#endif
