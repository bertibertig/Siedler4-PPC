// S4_Main.exe: the AI's resource map (AI_ResourceMap.h).

#include <string.h>

#include "MapObjects/MapObjectMgr.h"
#include "AI/AI_ResourceMap.h"

namespace {

SResourceBlock *gBlocks;
// 0x00805EBC, 0x00805EB8: the sweep's next block; 0x00805E28 blocks per
// update, 0x00805E3C blocks per line; 0x00805EC0 on after the first count.
int gSweepX, gSweepY, gSweepCount, gBlocksPerLine;
bool gSweeping;

// 0x0050DFD0 (0x00805E74): the land class per high nibble of the tile's type.
int LandClass(unsigned char type)
{
    switch (type >> 4) {
    case 1:
        return 1;
    case 4:
        return 2;
    case 9:
        return 3;
    case 2:
        return 4;
    default:
        return 7;
    }
}

// 0x0050E390
void CountResources(int blockX, int blockY)
{
    int counts[16];
    int tile = blockY * 16 * g_nMapSize + blockX * 16;

    memset(counts, 0, sizeof(counts));
    for (int y = 0; y < 16; ++y, tile += g_nMapSize - 16) {
        for (int x = 0; x < 16; ++x, ++tile)
            counts[g_pObjectFlags[tile] >> 4] += g_pObjectFlags[tile] & 0xF;
    }
    SResourceBlock &block = ResourceBlockAt(blockX, blockY);
    for (int i = 0; i < 8; ++i)
        block.resources[i] = (unsigned short)counts[i];
}

// 0x0050E530: false when all of the block is water. The ground's kinds: 0x40
// type 0x80, 0x20 type 0x70, 4 type 0x60, 0x10 type 0x50, 8 type 0x40, 2
// water, 1 not only water.
bool CountGround(int blockX, int blockY)
{
    int water = 0, type40 = 0, type50 = 0, type60 = 0, type70 = 0, type80 = 0;
    int tile = blockY * 16 * g_nMapSize + blockX * 16;

    for (int y = 0; y < 16; ++y, tile += g_nMapSize - 16) {
        for (int x = 0; x < 16; ++x, ++tile) {
            switch (gLandscape[tile].type & 0xF0) {
            case 0:
                ++water;
                break;
            case 0x40:
                ++type40;
                break;
            case 0x50:
                ++type50;
                break;
            case 0x60:
                ++type60;
                break;
            case 0x70:
                ++type70;
                break;
            case 0x80:
                ++type80;
                break;
            }
        }
    }
    ResourceBlockAt(blockX, blockY).flags = (unsigned char)((water != 0x100 ? 1 : 0) | (type80 != 0 ? 0x40 : 0) |
        (type70 != 0 ? 0x20 : 0) | (type60 != 0 ? 4 : 0) | (type50 != 0 ? 0x10 : 0) | (type40 != 0 ? 8 : 0) |
        (water != 0 ? 2 : 0));
    return water != 0x100;
}

// 0x0050E6A0. Dark land counts as class 0; the steepness split of class 1
// (+0x25, +0x26) feeds the AI only and is not reconstructed yet.
void CountLand(int blockX, int blockY)
{
    int counts[8];
    int tile = blockY * 16 * g_nMapSize + blockX * 16;

    memset(counts, 0, sizeof(counts));
    for (int y = 0; y < 16; ++y, tile += g_nMapSize - 16) {
        for (int x = 0; x < 16; ++x, ++tile) {
            if ((g_pBlocking[tile] & 0x49) == 0)
                ++counts[(g_pBlocking[tile] & 4) != 0 ? 0 : LandClass(gLandscape[tile].type)];
        }
    }
    SResourceBlock &block = ResourceBlockAt(blockX, blockY);
    for (int i = 0; i < 7; ++i)
        block.land[i] = (unsigned char)(counts[i] - (counts[i] == 0x100 ? 1 : 0));
}

}  // namespace

SResourceBlock &ResourceBlockAt(int blockX, int blockY)
{
    return gBlocks[blockY * kResourceBlocksPerLine + blockX];
}

void ResourceMapInit()
{
    if (gBlocks == NULL)
        gBlocks = new SResourceBlock[kResourceBlocksPerLine * kResourceBlocksPerLine];
    memset(gBlocks, 0, sizeof(SResourceBlock) * kResourceBlocksPerLine * kResourceBlocksPerLine);
    int blocks = g_nMapSize >> 4;

    gBlocksPerLine = blocks;
    gSweepCount = (blocks * blocks + 0x2F) / 0x30;
    gSweepX = gSweepY = 0;
    gSweeping = true;

    for (int y = 0; y < blocks; ++y) {
        for (int x = 0; x < blocks; ++x) {
            CountResources(x, y);
            if (CountGround(x, y))
                CountLand(x, y);
        }
    }
}

// 0x0050E890 (from the AI's update 0x0050AFC0): the next blocks' resources
// counted again (0x0050E900 -> 0x0050E390), the whole map every 48 updates.
// Not yet: the 3x3 sums around each (0x0050E430, +0x10), read by nothing
// ported.
void ResourceMapUpdate()
{
    if (!gSweeping || gBlocks == NULL)
        return;
    for (int count = gSweepCount; count > 0; --count) {
        CountResources(gSweepX, gSweepY);
        if (++gSweepX >= gBlocksPerLine) {
            gSweepX = 0;
            if (++gSweepY >= gBlocksPerLine)
                gSweepY = 0;
        }
    }
}

void ResourceMapShutdown()
{
    gSweeping = false;
    delete[] gBlocks;
    gBlocks = NULL;
}
