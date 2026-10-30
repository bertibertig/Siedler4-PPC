// CFileEx (BaseLib\Include\FileEx.h in the original's assert strings): a
// file read from the disk or, when it is not there, from the .lib
// archives. Reconstructed as far as the game uses it so far: whole files.
#ifndef BASELIB_FILEEX_H
#define BASELIB_FILEEX_H

// Reads path ("Gfx\0.gil", "Menu\GUISetStartscreens.dat") into a new[]
// buffer; size gets its length. NULL if it exists nowhere. The way
// CFileEx::Open (0x00589F90: disk first, then 0x0059E010 in the archives),
// GetSize (0x0058A2B0) and Read (0x0058A0E0) are used together by the
// loaders (CGfxManager::LoadFile 0x00586B10, the GUI set 0x004BDCA0).
unsigned char *FileExLoad(const char *path, unsigned int *size);

#endif
