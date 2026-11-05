// S4_Main.exe: the AI's resource map (AI\AI_ResourceMap.cpp, from an assert
// string): per 16x16 block of the map what is on it, for the AI and for the
// animals (AnimalMgr.h). The record of 0x2A bytes at 0x007DB3A8.
//
// Not yet: the sums over the neighbour blocks (+0x10, +0x28, 0x0050E430) and
// the updates of the running game (AI messages, 0x0050B0A0: 0x0050E9A0 a
// tile's resource changed, 0x0050EAC0 its ground changed).
#ifndef S4MAIN_AI_AI_RESOURCEMAP_H
#define S4MAIN_AI_AI_RESOURCEMAP_H

struct SResourceBlock {
    // +0x00: per kind (the high nibble of the tile's object flags,
    // 0x00681E0C) the sum of the amounts (the low nibble); kind 7: trees.
    unsigned short resources[8];
    // +0x20: the tiles of the land classes (0 dark land, 1 grass, ...;
    // 0x00805E74), 256 stored as 255.
    unsigned char land[7];
    // +0x27: what ground the block has (0x0050E530).
    unsigned char flags;
};

enum { kResourceBlocksPerLine = 0x40 };

// 0x0050E280: from the map as it is loaded now.
void ResourceMapInit();
void ResourceMapShutdown();
// 0x0050E890: a share of the blocks counted again, per AI update.
void ResourceMapUpdate();
SResourceBlock &ResourceBlockAt(int blockX, int blockY);

#endif
