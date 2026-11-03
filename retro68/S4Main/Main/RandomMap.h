// S4_Main.exe: the random maps (class and file names inferred). The
// holder (the object 0x007D2088, vtable 0x005E8EF8) owns a
// CMapGeneratorHost (0x004F1640, 0x140 bytes, vtable 0x005E8DF8) that
// MapGenerator.dll fills, the 160x160 preview and the generated map as a
// map file in memory (chunks 1, 0xD, 6 and 0xDC). A random map travels
// as an 8 character code (the parameters in base 32); its "path" is
// "<CODE>", and every map file read of such a path reads the holder's
// map (MapFileLoadChunk).
#ifndef S4MAIN_MAIN_RANDOMMAP_H
#define S4MAIN_MAIN_RANDOMMAP_H

#include <string>
#include <vector>

#include "MapGenerator/MapGenerator.h"

class CMapGeneratorHost;

class CRandomMap {
public:
    CRandomMap();
    ~CRandomMap();                     // 0x004F1D80

    // +0x00 (0x004F1E00): a new host on the parameters, the players'
    // places and the preview.
    void Init(const SRandomMapParams &params);
    void Reset();                      // +0x04 (0x004F1DC0)
    // +0x08 (0x004F1EE0): the landscape and objects, written as the map
    // file's chunks.
    bool Generate();
    bool HasMapFile() const;           // +0x0C (0x004F1DA0)
    // +0x10/+0x14 (0x004F2220, 0x004F1F10): the code's parameters; false
    // (params zeroed) for an invalid code.
    static bool Decode(const std::string &code, SRandomMapParams &params);
    // +0x18/+0x1C (0x004F2370, 0x004F2240)
    static std::string Encode(const SRandomMapParams &params);
    // +0x20/+0x24 (0x004F26B0, 0x004F2450): "<...>" is a random map, inner
    // gets the text between the brackets ("random map" otherwise).
    static bool IsRandom(const std::string &path, std::string *inner);
    // +0x28 (0x004F2B60): "<CODE>".
    static std::string Path(const SRandomMapParams &params);
    // +0x38 (0x004F2F30): the 160x160 preview (RGB555), NULL before Init.
    const unsigned short *Preview() const;
    // +0x3C (0x004F2F40): the starts record (the 0xDC chunk, 0x5C bytes,
    // little-endian: +0x0C size, +0x10 players, +0x14 + 4 * p x and
    // +0x38 + 4 * p y of player p 1-8); NULL before Init.
    const unsigned char *Starts() const;

    // The map file's chunk of the type, copied (new[]), NULL without it.
    unsigned char *LoadChunk(unsigned int type, unsigned int *size) const;

private:
    void WriteChunks();                // 0x004F1C60

    bool m_bActive;                    // +0x04
    CMapGeneratorHost *m_pHost;        // +0x08
    std::vector<unsigned short> m_preview;  // +0x0C (0xC800 bytes)
    bool m_bMapFile;                   // +0x10: the map file (0x00403810)
    std::vector<unsigned char> m_chunks[4];  // 1, 0xD, 6, 0xDC
};

extern CRandomMap g_randomMap;         // 0x007D2088

#endif
