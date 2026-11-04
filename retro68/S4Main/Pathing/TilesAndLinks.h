// S4_Main.exe: CTiles, CLinks, CTilesEx, CTilesAndLinks (bases of CTiling,
// names from RTTI; Pathing/TilesAndLinks.cpp from the assert strings). Every
// 16x16 block of the map is split into regions of connected tiles of one
// owner and terrain class. A tile holds its region's id, or below 10 its
// owner where it is in no region (blocked or water). Regions know their
// neighbours (the links the path finder walks), the ground sector (land
// connected for the walkers) and the eco sector (connected land of a
// player). Layer 0 is the ground; layer 1 the land at least two tiles off
// everything blocked (the big units).
//
// Port: the regions' lists per block (0x0083DC2C, read by the tiling's +0x20,
// 0x00522F50, not yet) and the free lists' compaction of the link pool
// (0x0051EE50; the port's pool has size classes) are left out. The ids, the
// order of the links and the positions are the original's.
#ifndef S4MAIN_PATHING_TILESANDLINKS_H
#define S4MAIN_PATHING_TILESANDLINKS_H

enum { kFirstRegion = 10, kLastRegionRange = 0x7FF5 };

struct STileRegion {
    unsigned int flags;                // +0x00: owner (low 4), 0x10 << owner, tiles (bits 13-21),
                                       //  parity (22-23), 0x4000000 by the shore, 0x8000000 layer 1,
                                       //  terrain class (top 4)
    unsigned int sectors;              // +0x04: ground sector (low 16), eco sector (high 16)
    int position;                      // +0x08: a tile of the region, y << 16 | x
    unsigned short *links;             // +0x10: {count, capacity, ids...}
};

extern STileRegion *g_pTileRegions;    // 0x009040F8
extern unsigned short *g_pTileLayer[2]; // 0x009A4124: per tile the region id

inline unsigned int RegionGround(const STileRegion &region)
{
    return region.sectors & 0xFFFF;
}

inline unsigned int RegionEco(const STileRegion &region)
{
    return region.sectors >> 16;
}

inline bool IsRegionId(unsigned int id)
{
    return id - kFirstRegion < kLastRegionRange;
}

// 0x0051BCA0: the hex distance of the offset (dx, dy).
inline int HexDistance(int dx, int dy)
{
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;

    if ((dx ^ dy) < 0)
        return ax + ay;
    return ay > ax ? ay : ax;
}

// 0x004010D0 (the table 0x00681CF8): bit 0 land, bit 2 double way, bit 4
// not for buildings; the terrain class of a region is its low nibble.
unsigned char TerrainFlags(unsigned char type);

// Allocates the tables; the layers come in zeroed, layer 0 is then filled
// with the owners (0x00402790) before TilesBuild.
void TilesAllocate(int size);
void TilesRelease();
// 0x005225B0's part of the regions: 0x00526CA0, 0x005202F0, 0x00520720,
// 0x00520B30, 0x00520AB0. owned counts the land per owner (0x009A4100).
void TilesBuild(int size, int *owned);

// 0x005227C0: the tile leaves its region.
void TileRemove(int layer, int x, int y);
// 0x00522A40: the tile joins or makes a region.
void TileAdd(int layer, int x, int y);
// 0x00522B40's regions for an unblocked tile: to the region of owner.
void TileChangeOwner(int x, int y, int owner);

// The tiling's 0x00A094C8 word per tile = layer 1 (values from 0xC000: the
// water's distance from the shore).

#endif
