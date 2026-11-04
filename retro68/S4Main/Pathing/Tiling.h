// S4_Main.exe: CTiling (class name from RTTI, vtable 0x005F9210, bases
// ITiling, CTilingWorld, CTilesAndLinks, CTilesEx, CTiles, CLinks; the
// object 0x009040F0 behind the pointer 0x005F916C; Tiling.cpp inferred,
// Pathing/TilesAndLinks.cpp from the assert strings). The original splits
// every 16x16 block of the map into regions of connected tiles (per tile
// a u16 region id at 0x009A4124, records of 0x14 bytes at 0x009040F8 with
// the owner in the low 4 bits of +0), links the regions for the path
// finder (AStarTiling) and keeps the territories in the same records; the
// regions themselves are in TilesAndLinks.h.
#ifndef S4MAIN_PATHING_TILING_H
#define S4MAIN_PATHING_TILING_H

#include "GfxEngine/GfxEngine.h"

class CTiling {
public:
    CTiling();
    ~CTiling();
    // vtable +0x00 (0x005225B0, from 0x00402790): the owners of the map's
    // object chunk (byte 1 of its 4 per tile; land only, terrain type > 8)
    // and the border bits.
    void Init(T_GFX_MAP_ELEMENT *landscape, int size, const unsigned char *objects, unsigned int objectsSize);
    // vtable +0x04 (0x00522660)
    void Clear();
    // The owner of tile (x, y) (the record's +0 & 0xF), 0 none or outside.
    int Owner(int x, int y) const;
    // 0x00832828: bit (1 << player) >> 1 for each player who owns a tile
    // of the 16x16 block (bx, by).
    unsigned char BlockOwners(int bx, int by) const;
    // 0x009A4100: the tiles player owns.
    int OwnedTiles(int player) const;
    // vtable +0x1C (0x00522B40): tile (x, y) to player; the fog follows.
    void SetOwner(int x, int y, int player);
    // vtable +0x0C (0x005226C0): the land at (x, y) is blocked (a building)
    // and out of the regions, layer 1 around it as well.
    void Block(int x, int y);
    // vtable +0x14 (0x005228D0): free again.
    void Unblock(int x, int y);

private:
    void Border(int x, int y);         // 0x0051F520
    void Borders(int x, int y);        // 0x0051F5C0
    void EnclosedLand(int x, int y);   // 0x005232F0

    T_GFX_MAP_ELEMENT *m_pLandscape;   // 0x009A413C
    int m_nSize;                       // 0x009A4134
    unsigned short *m_pBlockCounts;    // port: per block and player the tiles
    int m_owned[16];                   // 0x009A4100
};

extern CTiling *g_pTiling;             // 0x005F916C -> 0x009040F0

// 0x00401CF0: the territory a military building of type claims: the
// spiral entries (count) and the radius its influence reaches; 0 for the
// others (types 0x2E-0x30).
void TerritoryInfluence(int type, int &count, int &radius);
// 0x00401D60: the tiles in reach of a building of type at (x, y) that
// player already owns marked as defended (blocking bit 7); a map's
// buildings while they load.
void MarkTerritory(int x, int y, int type, int player);
// 0x00401E30: the territories around (x, y) again from the occupied
// military buildings within 100 tiles: every building adds 50 - ring to
// its player's influence on the tiles in its reach, the strongest player
// takes a tile in ring 40 unless its owner keeps some influence there.
void UpdateTerritory(int x, int y);

#endif
