// Port stand-in for the game's map file reader (S4_Main.exe 0x004015E0
// opens, 0x004043E0 returns a chunk's unpacked data, 0x00404780 frees
// it; not reconstructed yet): the chunks are found as MapAccess.dll finds
// them (re/formats/map.md).
#ifndef S4MAIN_MAPFILE_H
#define S4MAIN_MAPFILE_H

// Maps and save games (Save\*.exe: the container behind a program stub,
// found through its section "sivmap"). The unpacked payload of the first
// chunk of the type (new[]; NULL when
// the file or chunk is missing), its size in *size.
unsigned char *MapFileLoadChunk(const char *path, unsigned int type, unsigned int *size);

#endif
