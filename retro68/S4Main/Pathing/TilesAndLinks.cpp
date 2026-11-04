// S4_Main.exe: the regions and links (TilesAndLinks.h).

#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "GfxEngine/GfxEngine.h"
#include "MapObjects/MapObjectMgr.h"
#include "Pathing/Tiling.h"
#include "Pathing/TilesAndLinks.h"
#include "Economy/EcoSector.h"

STileRegion *g_pTileRegions;
unsigned short *g_pTileLayer[2];

extern T_GFX_MAP_ELEMENT *gLandscape;

namespace {

enum {
    kRegions = 0x8000,
    kBlock = 16,
    kCountMask = 0xFFC01FFF,           // the flags without the tiles
    kFlagSentinel = 0xFFFFFFFD,
    kFlagFree = 0xFFFFFFFF,
    kEcoSectors = 0x4000,
    kGroundSectors = 0x8000,
    kLinkPool = 0x40000,               // u16, 0x00873E04
    kFloodSize = 0x10000,              // the sector floods' lists (on the stack, 0x8000)
    kWindow = 576,
    kLabels = 128
};

int gSize;
int gCount;                            // 0x00904060
int gMax;                              // 0x00869D3C
int gFreeHead;                         // 0x009041B4: record 9's position

int *gEcoTiles;                        // 0x008F3E0C: tiles per eco sector
unsigned char *gGroundUsed;            // 0x008348BC +4
int gGroundCount;                      // +0
int gGroundCursor;                     // +0xA001 * 4

// 0x0086AD48 with 0x005F7F68: the neighbours as tile, 0x005F91B4 as window
// offset, 0x005F7FC8 as position.
int gTileStep[6];
const int kStepX[6] = {1, 1, 0, -1, -1, 0}, kStepY[6] = {0, 1, 1, 0, -1, -1};
const int kWindowStep[6] = {1, 33, 32, -1, -33, -32};
const int kPositionStep[6] = {0x00001, 0x10001, 0x10000, -1, -0x10001, -0x10000};

// 0x0083DADC: the first entries of the spiral (0x0066E6EC) after the tile
// itself as tile offsets.
int gSpiralTile[19];

// The block being labelled, 0x008348C0.
struct SBlockGrid {
    int x, y;
    int water;                         // +0x08: the tiles without land
    int blocked;                       // +0x0C
    int labels, regions;               // +0x10, +0x14
    int key[256];                      // +0x18
    int label[256];                    // 0x00834CD8
    int labelRegion[kLabels];          // 0x008350D8
    int labelKey[kLabels];             // 0x008352D8
    int members[kLabels][0x40];        // 0x008354D8: count, labels
    int regionCount;                   // 0x0083D4D8
    int regionId[kLabels];             // 0x0083D4DC
    unsigned int sum[kLabels][2];      // 0x0083D6DC
};
SBlockGrid *gBlockGrid;

// 0x00903E10: the marks of a flood around a block.
struct {
    int origin, tile, start;
    unsigned char generation;
    unsigned char marks[kWindow];
} gWindow;

// The change of a tile, 0x00904064-0x009040D4.
int gChangeLayer;                      // 0x00904064
int gLast;                             // 0x00904068: the last index of gNeighbours
unsigned int gRemoved;                 // 0x0090406C
unsigned int gKey;                     // 0x00904070
int gRemovedIndex;                     // 0x00904074
unsigned int gNeighbours[6];           // 0x00904078
int gOldOwner;                         // 0x00904090
int gTile;                             // 0x00904094
int gRemovedCount;                     // 0x00904098
unsigned int gAdded;                   // 0x0090409C
int gDirection[6];                     // 0x009040A0
int gPosition;                         // 0x009040B8
unsigned int gRaw[6];                  // 0x009040BC
bool gIsNew;                           // 0x009040D4

unsigned int gVisited[0x400];          // 0x00869D48
int *gFlood;                           // the floods' lists

unsigned short *gLinkPool;
int gLinkUsed;
int gLinkFree[8];
unsigned short gNoLinks[2];            // 0x00873E04: the empty list

inline STileRegion &Region(unsigned int id)
{
    return g_pTileRegions[id];
}

inline void SetTiles(STileRegion &region, int tiles)
{
    if (tiles < 0)
        tiles = 0;
    else if (tiles > 0x100)
        tiles = 0x100;
    region.flags = (region.flags & kCountMask) | (unsigned int)tiles << 13;
}

inline int Tiles(const STileRegion &region)
{
    return (int)(region.flags >> 13 & 0x1FF);
}

inline bool Visited(unsigned int id)
{
    return (gVisited[id >> 5] & 1u << (id & 0x1F)) != 0;
}

// The port's link pool: lists of 4 << class ids.
int LinkClass(int count)
{
    int size = 4, index = 0;

    while (size < count && index < 7) {
        size <<= 1;
        ++index;
    }
    return index;
}

unsigned short *LinksAllocate(int count)
{
    int index = LinkClass(count), capacity = 4 << index;
    unsigned short *links;

    if (gLinkFree[index] != 0) {
        links = gLinkPool + gLinkFree[index];
        gLinkFree[index] = links[2] | links[3] << 16;
    } else {
        if (gLinkUsed + capacity + 2 > kLinkPool) {
            S4Log("Tiling: Out of links!");
            return gNoLinks;
        }
        links = gLinkPool + gLinkUsed;
        gLinkUsed += capacity + 2;
    }
    links[0] = 0;
    links[1] = (unsigned short)capacity;
    return links;
}

void LinksFree(unsigned short *links)
{
    if (links == gNoLinks)
        return;
    int index = LinkClass(links[1]), at = (int)(links - gLinkPool);

    links[2] = (unsigned short)gLinkFree[index];
    links[3] = (unsigned short)(gLinkFree[index] >> 16);
    gLinkFree[index] = at;
}

// 0x0051F100
void LinkAdd(unsigned int id, unsigned int other)
{
    unsigned short *links = Region(id).links;
    int count = links[0];

    for (int i = 0; i < count; ++i) {
        if (links[i + 2] == other)
            return;
    }
    if (count >= links[1]) {
        unsigned short *larger = LinksAllocate(count + 1);

        if (larger == gNoLinks)
            return;
        memcpy(larger + 2, links + 2, (size_t)count * sizeof(unsigned short));
        larger[0] = (unsigned short)count;
        LinksFree(links);
        Region(id).links = larger;
        links = larger;
    }
    links[count + 2] = (unsigned short)other;
    links[0] = (unsigned short)(count + 1);
}

// 0x0051F1D0 (0x0051ECA0): the last link takes the place of the one removed.
void LinkRemove(unsigned int id, unsigned int other)
{
    unsigned short *links = Region(id).links;
    int count = links[0];

    for (int i = 0; i < count; ++i) {
        if (links[i + 2] == other) {
            links[i + 2] = links[count + 1];
            links[0] = (unsigned short)(count - 1);
            return;
        }
    }
}

// 0x0051F190 (0x0051ED30)
void LinkReplace(unsigned int id, unsigned int old, unsigned int other)
{
    unsigned short *links = Region(id).links;
    int count = links[0];

    for (int i = 0; i < count; ++i) {
        if (links[i + 2] == old) {
            links[i + 2] = (unsigned short)other;
            return;
        }
    }
    LinkAdd(id, other);
}

bool HasLink(unsigned int id, unsigned int other)
{
    const unsigned short *links = Region(id).links;

    for (int i = 0; i < links[0]; ++i) {
        if (links[i + 2] == other)
            return true;
    }
    return false;
}

// 0x0051F1F0
void LinksRelease(unsigned int id)
{
    unsigned short *links = Region(id).links;

    for (int i = 0; i < links[0]; ++i)
        LinkRemove(links[i + 2], id);
    LinksFree(links);
    Region(id).links = gNoLinks;
}

// 0x0051F2B0: the links of from go to id.
void LinksTakeOver(unsigned int id, unsigned int from)
{
    const unsigned short *links = Region(from).links;

    for (int i = 0; i < links[0]; ++i) {
        unsigned int other = links[i + 2];

        if (!HasLink(id, other) && other != id) {
            LinkAdd(id, other);
            LinkReplace(other, from, id);
        }
    }
}

// 0x0051E790
unsigned int RegionAllocate()
{
    if (gFreeHead - kFirstRegion >= kLastRegionRange || gCount >= 0x7FF5) {
        S4Log("Tiling: Out of tiles!");
        return 0;
    }
    int id = gFreeHead;

    gFreeHead = Region(id).position;
    Region(gFreeHead).sectors = 9;
    Region(id).flags = 0;
    ++gCount;
    if (gMax < id)
        gMax = id;
    return (unsigned int)id;
}

// 0x0051E880
unsigned int RegionNew(unsigned int flags, int position)
{
    unsigned int id = RegionAllocate();
    STileRegion &region = Region(id);

    region.flags = flags;
    region.position = position;
    region.links = gNoLinks;
    region.sectors = 0;
    return id;
}

// 0x0051E8D0
unsigned int RegionCopy(unsigned int from)
{
    unsigned int id = RegionAllocate();
    STileRegion &region = Region(id);

    region = Region(from);
    region.links = gNoLinks;
    region.flags &= kCountMask;
    return id;
}

// 0x0051F270 (0x0051E920)
void RegionFree(unsigned int id)
{
    if (!IsRegionId(id) || Region(id).flags >= kFlagSentinel)
        return;
    LinksRelease(id);
    STileRegion &region = Region(id);
    int head = gFreeHead;

    region.flags = kFlagFree;
    gFreeHead = (int)id;
    region.sectors = 9;
    region.position = head;
    --gCount;
    Region(head).sectors = id;
    if (gMax == (int)id) {
        gMax = (int)id - 1;
        while (Region(gMax).flags == kFlagFree)
            --gMax;
    }
}

// 0x00523220
unsigned int GroundAllocate(unsigned char kind)
{
    ++gGroundCount;
    while (gGroundUsed[gGroundCursor] != 0)
        gGroundCursor = (gGroundCursor + 1) & (kGroundSectors - 1);
    gGroundUsed[gGroundCursor] = (unsigned char)(kind | 1);
    return (unsigned int)gGroundCursor;
}

// 0x00523280
void GroundFree(unsigned int id)
{
    if ((int)id > 0 && gGroundCount > 0) {
        --gGroundCount;
        gGroundUsed[id] = 0;
    }
}

// 0x0051FAE0
void WindowStart(int x, int y)
{
    int wx = (x & ~0xF) - 1, wy = (y & ~0xF) - 1;

    gWindow.origin = wy * 0x10000 + wx;
    gWindow.tile = gSize * wy + wx;
    gWindow.start = (y - wy) * 32 - wx + x;
    memset(gWindow.marks + gWindow.generation * 4, 0xFF, 4);
    gWindow.generation = gWindow.generation > 0x8E ? 0 : (unsigned char)(gWindow.generation + 1);
}

inline int WindowTile(int key)
{
    return gWindow.tile + (key >> 5) * gSize + (key & 0x1F);
}

// 0x0051FB90: the links of the region at position by a flood of its tiles;
// the list holds the ids in the order the flood meets them.
int FloodLinks(int layer, int position, int *list, int &count)
{
    const unsigned short *tiles = g_pTileLayer[layer];
    unsigned int id = tiles[gSize * (position >> 16) + (position & 0xFFFF)];
    int queue[256];
    unsigned int head = 0, tail = 1;
    int inside = 1;

    count = 0;
    WindowStart(position & 0xFFFF, position >> 16);
    queue[0] = gWindow.start;
    gWindow.marks[gWindow.start] = gWindow.generation;
    do {
        int key = queue[head];

        head = (head + 1) & 0xFF;
        int tile = WindowTile(key);
        for (int i = 0; i < 6; ++i) {
            int next = key + kWindowStep[i];

            if (gWindow.marks[next] == gWindow.generation)
                continue;
            gWindow.marks[next] = gWindow.generation;
            unsigned int other = tiles[tile + gTileStep[i]];
            if (other == id) {
                ++inside;
                queue[tail] = next;
                tail = (tail + 1) & 0xFF;
            } else if (IsRegionId(other)) {
                int k = count - 1;

                while (k >= 0 && list[k] != (int)other)
                    --k;
                if (k < 0)
                    list[count++] = (int)other;
            }
        }
    } while (head != tail);
    return inside;
}

// 0x0051F0B0
unsigned short *LinksFromList(const int *list, int count)
{
    unsigned short *links = LinksAllocate(count);

    if (links == gNoLinks)
        return links;
    links[0] = (unsigned short)count;
    for (int i = 0; i < count; ++i)
        links[i + 2] = (unsigned short)list[i];
    return links;
}

int RegionLayer(unsigned int id)
{
    return (int)(Region(id).flags >> 27 & 1);
}

// 0x00520C60: the links of a new region, and back from its neighbours.
void LinksMake(unsigned int id)
{
    int list[64], count;

    FloodLinks(RegionLayer(id), Region(id).position, list, count);
    Region(id).links = LinksFromList(list, count);
    for (int i = 0; i < count; ++i)
        LinkAdd((unsigned int)list[i], id);
}

// 0x00520CC0: the same when the region changed.
void LinksRemake(unsigned int id)
{
    int list[64], count;

    FloodLinks(RegionLayer(id), Region(id).position, list, count);
    LinksRelease(id);
    Region(id).links = LinksFromList(list, count);
    for (int i = 0; i < count; ++i)
        LinkAdd((unsigned int)list[i], id);
}

// 0x005210F0: the ground sector of all regions connected to start.
void GroundFill(unsigned int start, unsigned int sector)
{
    unsigned int old = RegionGround(Region(start)), mask = Region(start).flags & 0x3C000000;
    int done = 0, count = 1;

    gFlood[0] = (int)start;
    do {
        STileRegion &region = Region((unsigned int)gFlood[done++]);

        if (RegionGround(region) == old) {
            region.sectors = (region.sectors & 0xFFFF0000) | sector;
            const unsigned short *links = region.links;
            for (int i = 0; i < links[0]; ++i) {
                if ((Region(links[i + 2]).flags & mask) != 0 && count < kFloodSize)
                    gFlood[count++] = links[i + 2];
            }
        }
    } while (done != count);
}

// 0x00521640
void EcoFillStatic(unsigned int start, unsigned int sector)
{
    unsigned int old = RegionEco(Region(start)), owner = Region(start).flags & 0xF;
    int done = 0, count = 1;

    gFlood[0] = (int)start;
    do {
        STileRegion &region = Region((unsigned int)gFlood[done++]);

        if (RegionEco(region) == old) {
            region.sectors = (region.sectors & 0xFFFF) | sector << 16;
            const unsigned short *links = region.links;
            for (int i = 0; i < links[0]; ++i) {
                if ((Region(links[i + 2]).flags & 0xF) == owner && count < kFloodSize)
                    gFlood[count++] = links[i + 2];
            }
        }
    } while (done != count);
}

// 0x0051F850: the keys of block (x, y) in layer 0.
void BlockKeysGround(int x, int y)
{
    unsigned int parity = (unsigned int)((y & 0x10) << 1 | (x & 0x10)) << 18;

    gBlockGrid->x = x;
    gBlockGrid->y = y;
    gBlockGrid->water = 0;
    gBlockGrid->blocked = 0;
    gBlockGrid->labels = 0;
    gBlockGrid->regions = 0;
    for (int row = 0; row < kBlock; ++row) {
        int tile = (y + row) * gSize + x;

        for (int column = 0; column < kBlock; ++column, ++tile) {
            unsigned int owner = Region(g_pTileLayer[0][tile]).flags & 0xF;
            unsigned int base = (unsigned int)TerrainFlags(gLandscape[tile].type) << 28 | 0x10u << owner;
            unsigned int key = base | owner | parity;
            bool excluded;

            if ((base & 0x10000000) == 0) {
                ++gBlockGrid->water;
                unsigned short word = g_pTileLayer[1][tile];

                if ((word & 0x400) != 0) {
                    key = (base & 0xDFFFFFFF) | owner | parity | 0x4000000;
                    excluded = false;
                } else {
                    excluded = (word & 0x300) != 0;
                }
            } else {
                excluded = (g_pBlocking[tile] & 1) != 0;
            }
            if (excluded) {
                ++gBlockGrid->blocked;
                gBlockGrid->key[row * kBlock + column] = -1;
            } else {
                gBlockGrid->key[row * kBlock + column] = (int)key;
            }
        }
    }
}

// 0x0051F980: layer 1, the land with nothing blocked within two tiles.
void BlockKeysBig(int x, int y)
{
    static const int kNewEntries[5] = {7, 8, 9, 17, 18};  // 0x005F91A0
    int key = (((y & 0x10) | 0x100) << 1 | (x & 0x10)) << 18;

    gBlockGrid->x = x;
    gBlockGrid->y = y;
    gBlockGrid->water = 0;
    gBlockGrid->blocked = 0;
    gBlockGrid->labels = 0;
    gBlockGrid->regions = 0;
    for (int row = 0; row < kBlock; ++row) {
        int tile = (y + row) * gSize + x;
        bool leftNear = true, leftBlocked = false;

        for (int column = 0; column < kBlock; ++column, ++tile) {
            int *cell = &gBlockGrid->key[row * kBlock + column];

            if ((g_pBlocking[tile] & 1) != 0) {
                leftBlocked = true;
                leftNear = true;
                *cell = -1;
                continue;
            }
            bool near = leftBlocked;

            if (!near && leftNear) {
                for (int i = 1; i < 19 && !near; ++i)
                    near = (g_pBlocking[gSpiralTile[i] + tile] & 1) != 0;
            } else if (!near) {
                for (int i = 0; i < 5 && !near; ++i)
                    near = (g_pBlocking[gSpiralTile[kNewEntries[i]] + tile] & 1) != 0;
            }
            leftBlocked = false;
            *cell = near ? -1 : key;
            leftNear = near;
        }
    }
}

void LabelCloseRegion(int label)
{
    int region = gBlockGrid->regions++;

    gBlockGrid->labelRegion[label] = region;
    gBlockGrid->members[region][1] = label;
    gBlockGrid->members[region][0] = 1;
}

int LabelNew(int key)
{
    int label = gBlockGrid->labels++;

    gBlockGrid->labelKey[label] = key;
    gBlockGrid->labelRegion[label] = -1;
    return label;
}

// 0x0051F720
void LabelMerge(int label, int other)
{
    int regionOther = gBlockGrid->labelRegion[other], regionLabel = gBlockGrid->labelRegion[label];

    if (regionLabel < 0) {
        int *members = gBlockGrid->members[regionOther];

        gBlockGrid->labelRegion[label] = regionOther;
        members[members[0] + 1] = label;
        ++members[0];
        return;
    }
    if (regionLabel == regionOther)
        return;
    int high = regionOther > regionLabel ? regionOther : regionLabel;
    int low = regionOther > regionLabel ? regionLabel : regionOther;
    int *from = gBlockGrid->members[high], *to = gBlockGrid->members[low];

    for (int i = 0; i < from[0]; ++i) {
        gBlockGrid->labelRegion[from[i + 1]] = low;
        to[to[0] + 1] = from[i + 1];
        ++to[0];
    }
    from[0] = 0;
}

// 0x0051FD80: the connected parts of a block, a scan of the rows.
void BlockLabel()
{
    const int *key = gBlockGrid->key;
    int *label = gBlockGrid->label;
    int current = -1;

    for (int x = 0; x < kBlock; ++x) {
        if (key[x] < 0) {
            if (current >= 0) {
                LabelCloseRegion(current);
                current = -1;
            }
            label[x] = -1;
        } else {
            if (current < 0) {
                current = LabelNew(key[x]);
            } else if (key[x] != key[x - 1]) {
                LabelCloseRegion(current);
                current = LabelNew(key[x]);
            }
            label[x] = current;
        }
    }
    if (current >= 0)
        LabelCloseRegion(current);
    for (int y = 1; y < kBlock; ++y) {
        const int *keys = key + y * kBlock, *keysUp = keys - kBlock;
        int *labels = label + y * kBlock, *labelsUp = labels - kBlock;

        current = -1;
        if (keys[0] >= 0)
            current = keys[0] == keysUp[0] ? labelsUp[0] : LabelNew(keys[0]);
        labels[0] = current;
        for (int x = 1; x < kBlock; ++x) {
            int k = keys[x], result;

            if (k < 0) {
                if (current >= 0 && gBlockGrid->labelRegion[current] < 0)
                    LabelCloseRegion(current);
                result = -1;
            } else if (current < 0) {
                if (k == keysUp[x - 1])
                    result = labelsUp[x - 1];
                else if (k == keysUp[x])
                    result = labelsUp[x];
                else
                    result = LabelNew(k);
            } else {
                if (k != keys[x - 1]) {
                    if (gBlockGrid->labelRegion[current] < 0)
                        LabelCloseRegion(current);
                    current = LabelNew(k);
                }
                if (current != labelsUp[x - 1] && k == keysUp[x - 1])
                    LabelMerge(current, labelsUp[x - 1]);
                else if (current != labelsUp[x] && k == keysUp[x])
                    LabelMerge(current, labelsUp[x]);
                result = current;
            }
            labels[x] = result;
            current = result;
        }
        if (current >= 0 && gBlockGrid->labelRegion[current] < 0)
            LabelCloseRegion(current);
    }
}

// 0x00520980: position, or the tile of the region next to it on the near
// spiral (0x005F8130, 705 entries).
int NearestOfRegion(int position, unsigned int id, int layer)
{
    const unsigned short *tiles = g_pTileLayer[layer];
    int x = position & 0xFFFF, y = position >> 16;

    if (tiles[y * gSize + x] == id)
        return position;
    for (int entry = 0; entry < 705; ++entry) {
        int dx, dy;

        if (!NearSpiralOffset(entry, dx, dy))
            break;
        unsigned int nx = (unsigned int)(x + dx), ny = (unsigned int)(y + dy);
        if (nx < (unsigned int)gSize && ny < (unsigned int)gSize && tiles[(int)ny * gSize + (int)nx] == id)
            return (int)(ny << 16) + (int)nx;
    }
    return position;
}

// 0x005200B0 (0x0051F7E0, 0x0051E570): the block's regions get their ids.
void BlockStore(int layer)
{
    int base = gMax + 1;

    gBlockGrid->regionCount = 0;
    for (int i = 0; i < gBlockGrid->regions; ++i)
        gBlockGrid->regionId[i] = gBlockGrid->members[i][0] < 1 ? 0 : base + gBlockGrid->regionCount++;
    gCount += gBlockGrid->regionCount;
    gMax += gBlockGrid->regionCount;
    memset(gBlockGrid->sum, 0, sizeof(gBlockGrid->sum));
    unsigned short *tiles = g_pTileLayer[layer];
    const int *label = gBlockGrid->label;
    for (int y = 0; y < kBlock; ++y) {
        unsigned short *row = tiles + (gBlockGrid->y + y) * gSize + gBlockGrid->x;

        for (int x = 0; x < kBlock; ++x, ++label) {
            if (*label >= 0) {
                int region = gBlockGrid->labelRegion[*label];

                row[x] = (unsigned short)gBlockGrid->regionId[region];
                gBlockGrid->sum[region][0] += (unsigned int)x + 0x100000;
                gBlockGrid->sum[region][1] += (unsigned int)y;
            }
        }
    }
    for (int i = 0; i < gBlockGrid->regions; ++i) {
        if (gBlockGrid->members[i][0] < 1)
            continue;
        int tilesIn = (int)gBlockGrid->sum[i][0] >> 20;
        int cx = (int)(gBlockGrid->sum[i][0] & 0xFFFFF) / tilesIn, cy = (int)gBlockGrid->sum[i][1] / tilesIn;
        unsigned int id = (unsigned int)gBlockGrid->regionId[i];
        STileRegion &region = Region(id);

        region.position = NearestOfRegion(gBlockGrid->x + cx + (gBlockGrid->y + cy) * 0x10000, id, layer);
        region.flags = (unsigned int)gBlockGrid->labelKey[gBlockGrid->members[i][1]];
        region.links = gNoLinks;
        region.sectors = 0;
        SetTiles(region, tilesIn);
    }
}

// 0x00526790: the words of the water in layer 1: how far the shore is. 0xC000
// open water, 0xC100 near, 0xC300 at something blocked in the water, 0xC500
// near a shore all around.
void WaterWords()
{
    const int width = gSize + 4;
    unsigned char *grid = new unsigned char[(size_t)(width * width)];
    int offset[61];

    for (int i = 0; i < 61; ++i) {
        int dx = 0, dy = 0;

        NearSpiralOffset(i, dx, dy);
        offset[i] = dy * width + dx;
    }
    memset(grid, 0x81, (size_t)(width * width));
    for (int y = 0; y < gSize; ++y) {
        unsigned char *row = grid + (y + 2) * width + 2;

        for (int x = 0; x < gSize; ++x) {
            int tile = y * gSize + x;

            if (gLandscape[tile].type < 9)
                row[x] = (g_pBlocking[tile] & 2) != 0 ? 0xC5 : 0x81;
            else
                row[x] = (g_pBlocking[tile] & 1) != 0 ? 0xC2 : 0x42;
        }
    }
    for (int pass = 0; pass < 2; ++pass) {
        const unsigned char mask = pass == 0 ? 6 : 0xE, mark = pass == 0 ? 0x48 : 0x50;

        for (int y = 0; y < gSize; ++y) {
            unsigned char *row = grid + (y + 2) * width + 2;

            for (int x = 0; x < gSize; ++x) {
                if ((row[x] & 0xE) != 0)
                    continue;
                for (int i = 1; i < 19; ++i) {
                    if ((row[x + offset[i]] & mask) != 0) {
                        row[x] |= mark;
                        break;
                    }
                }
            }
        }
    }
    // 0x00526710, 0x00526750: the map's edge
    for (int i = 0; i < width; ++i) {
        for (int edge = 0; edge < 4; ++edge) {
            int line = edge < 2 ? edge + 2 : gSize + edge - 2;
            unsigned char &across = grid[line * width + i], &down = grid[i * width + line];

            across = (across & 1) != 0 ? 0xC5 : 0xC2;
            down = (down & 1) != 0 ? 0xC5 : 0xC2;
        }
    }
    for (int y = 0; y < gSize; ++y) {
        const unsigned char *row = grid + (y + 2) * width + 2;

        for (int x = 0; x < gSize; ++x) {
            unsigned char cell = row[x];

            if ((cell & 1) == 0)
                continue;
            unsigned short word = 0xC100;

            if ((cell & 0x40) == 0) {
                word = 0xC000;
            } else if ((cell & 4) != 0) {
                word = 0xC300;
            } else if ((cell & 0x18) != 0) {
                unsigned char all = 0xFF;

                for (int i = 1; i <= 60; ++i)
                    all &= row[x + offset[i]];
                word = (all & 0xC0) != 0 ? 0xC100 : 0xC500;
            }
            g_pTileLayer[1][y * gSize + x] = word;
        }
    }
    delete[] grid;
}

// 0x00520720 (0x0051EA00, 0x0051EAC0)
void AddStartLink(unsigned short *lists, unsigned int a, unsigned int b)
{
    unsigned short *listA = lists + a * 64;
    int count = listA[0];

    for (int i = count - 1; i >= 0; --i) {
        if (listA[i + 1] == b)
            return;
    }
    listA[count + 1] = (unsigned short)b;
    listA[0] = (unsigned short)(count + 1);
    unsigned short *listB = lists + b * 64;
    listB[listB[0] + 1] = (unsigned short)a;
    ++listB[0];
}

void LinksBuild()
{
    unsigned short *lists = new unsigned short[(size_t)(gMax + 1) * 64];

    memset(lists, 0, (size_t)(gMax + 1) * 64 * sizeof(unsigned short));
    for (int y = 0; y < gSize - 1; ++y) {
        int tile = y * gSize;

        for (int x = 0; x < gSize - 1; ++x, ++tile) {
            unsigned int id = g_pTileLayer[0][tile];

            if (IsRegionId(id)) {
                for (int i = 0; i < 3; ++i) {
                    unsigned int other = g_pTileLayer[0][tile + gTileStep[i]];

                    if (other != id && IsRegionId(other))
                        AddStartLink(lists, id, other);
                }
            }
            unsigned int big = g_pTileLayer[1][tile];

            if (big > 0x7FFF)
                big = 0;
            if (IsRegionId(big)) {
                for (int i = 0; i < 3; ++i) {
                    unsigned int other = g_pTileLayer[1][tile + gTileStep[i]];

                    if (other > 0x7FFF)
                        other = 0;
                    if (other != big && IsRegionId(other))
                        AddStartLink(lists, big, other);
                }
            }
        }
    }
    for (int id = kFirstRegion; id <= gMax; ++id) {
        const unsigned short *list = lists + id * 64;
        unsigned short *links = LinksAllocate(list[0]);

        if (links == gNoLinks)
            continue;
        links[0] = list[0];
        for (int i = 0; i < list[0]; ++i)
            links[i + 2] = list[i + 1];
        Region((unsigned int)id).links = links;
    }
    delete[] lists;
}

// 0x00520B30, 0x00520AB0
void SectorsBuild()
{
    memset(gGroundUsed, 0, kGroundSectors);
    gGroundUsed[0] = 1;
    gGroundCount = 0;
    gGroundCursor = 1;
    for (int i = 0; i < kEcoSectors; ++i)
        gEcoTiles[i] = -1;
    for (int id = kFirstRegion; id <= gMax; ++id)
        Region((unsigned int)id).sectors = 0;
    for (int id = kFirstRegion; id <= gMax; ++id) {
        STileRegion &region = Region((unsigned int)id);

        if (RegionGround(region) == 0 && (region.flags & 0x4000000) == 0)
            GroundFill((unsigned int)id, GroundAllocate((region.flags & 0x8000000) == 0 ? 2 : 8));
    }
    for (int id = kFirstRegion; id <= gMax; ++id) {
        STileRegion &region = Region((unsigned int)id);

        if ((region.flags & 0xF) != 0 && RegionEco(region) == 0) {
            int sector = EcoSectorCreate((int)(region.flags & 0xF));

            gEcoTiles[sector] = 0;
            EcoFillStatic((unsigned int)id, (unsigned int)sector);
        }
    }
    int tiles = gSize * gSize;
    for (int tile = 0; tile < tiles; ++tile) {
        unsigned int eco = RegionEco(Region(g_pTileLayer[0][tile]));

        if (eco != 0)
            ++gEcoTiles[eco];
    }
}

// 0x00521890
void NeighboursReduce()
{
    gLast = 0;
    gNeighbours[0] = gRaw[0];
    gDirection[0] = 0;
    for (int i = 1; i < 6; ++i) {
        if (gRaw[i - 1] != gRaw[i]) {
            ++gLast;
            gNeighbours[gLast] = gRaw[i];
            gDirection[gLast] = i;
        }
    }
    if (gLast > 0 && gRaw[0] == gRaw[5]) {
        gDirection[0] = gDirection[gLast];
        --gLast;
    }
}

// 0x00521910
void NeighboursRead(int layer, int x, int y)
{
    gPosition = y * 0x10000 + x;
    gChangeLayer = layer;
    gTile = gSize * y + x;
    for (int i = 0; i < 6; ++i) {
        unsigned int id = g_pTileLayer[layer][gTile + gTileStep[i]];

        gRaw[i] = IsRegionId(id) ? id : 0;
    }
    NeighboursReduce();
}

// 0x005219B0
void RemovedRead(unsigned int id, int owner)
{
    gOldOwner = owner;
    gRemoved = id;
    gRemovedCount = 0;
    for (int i = 0; i <= gLast; ++i) {
        if (gNeighbours[i] == id) {
            if (gRemovedCount == 0)
                gRemovedIndex = i;
            ++gRemovedCount;
        }
    }
}

// 0x00521B60
void RemovedMovePosition()
{
    if (Region(gRemoved).position == gPosition)
        Region(gRemoved).position += kPositionStep[gDirection[gRemovedIndex]];
}

void EcoSectorDrop(unsigned int sector)
{
    gEcoTiles[sector] = -1;
    EcoSectorDestroy((int)sector);
}

// 0x005221B0: the region is gone: its sectors when no neighbour has them.
void SectorsCheckAlone()
{
    const STileRegion &removed = Region(gRemoved);
    unsigned int eco = RegionEco(removed), ground = RegionGround(removed);
    bool groundGone = true, ecoGone = gOldOwner != 0;

    for (int i = 0; i <= gLast; ++i) {
        const STileRegion &other = Region(gNeighbours[i]);

        groundGone = groundGone && RegionGround(other) != ground;
        ecoGone = ecoGone && RegionEco(other) != eco;
    }
    if (groundGone)
        GroundFree(ground);
    if (ecoGone)
        EcoSectorDrop(eco);
}

// 0x00522260
void EcoCheckAlone()
{
    unsigned int eco = RegionEco(Region(gRemoved));

    if (eco == 0)
        return;
    for (int i = 0; i <= gLast; ++i) {
        if (RegionEco(Region(gNeighbours[i])) == eco)
            return;
    }
    EcoSectorDrop(eco);
}

// 0x00520D20, 0x00520E60: the part of a region around position is a new one.
void RegionSplitOff(int layer, int position)
{
    int tile = (position >> 16) * gSize + (position & 0xFFFF);
    unsigned short *tiles = g_pTileLayer[layer];
    unsigned int old = tiles[tile], id = RegionCopy(old);
    int queue[257], head = 0, tail = 1;

    tiles[tile] = (unsigned short)id;
    queue[0] = tile;
    do {
        int at = queue[head++];

        for (int i = 0; i < 6; ++i) {
            int next = at + gTileStep[i];

            if (tiles[next] == old) {
                queue[tail++] = next;
                tiles[next] = (unsigned short)id;
            }
        }
    } while (head != tail);
    SetTiles(Region(old), Tiles(Region(old)) - tail);
    SetTiles(Region(id), Tiles(Region(id)) + tail);
    Region(id).position = position;
    LinksMake(id);
}

// 0x00521A60: a removed tile may have cut its region.
void RegionCheckCut()
{
    bool reached[6];

    LinksRemake(gRemoved);
    int here = ((gPosition - gWindow.origin) >> 16) * 32 + ((gPosition - gWindow.origin) & 0xFFFF);

    for (int i = 0; i < 6; ++i)
        reached[i] = gWindow.marks[here + kWindowStep[i]] == gWindow.generation;
    for (int i = 0; i < 6; ++i) {
        if (!reached[i] && gRaw[i] == gRemoved) {
            RegionSplitOff(gChangeLayer, kPositionStep[i] + gPosition);
            here = ((gPosition - gWindow.origin) >> 16) * 32 + ((gPosition - gWindow.origin) & 0xFFFF);
            for (int k = 0; k < 6; ++k)
                reached[k] = reached[k] || gWindow.marks[here + kWindowStep[k]] == gWindow.generation;
        }
    }
}

// 0x00520EC0: the tiles of position's region still touch region id?
bool TouchesRegion(int position, unsigned int id)
{
    const unsigned short *tiles = g_pTileLayer[RegionLayer(id)];
    unsigned int own = tiles[(position >> 16) * gSize + (position & 0xFFFF)];
    int queue[kWindow];
    int head = 0, tail = 1;

    WindowStart(position & 0xFFFF, position >> 16);
    queue[0] = gWindow.start;
    do {
        int key = queue[head++];

        if (gWindow.marks[key] == gWindow.generation)
            continue;
        gWindow.marks[key] = gWindow.generation;
        int tile = WindowTile(key), pushed = 0;
        bool inner = true;

        for (int i = 0; i < 6; ++i) {
            unsigned int other = tiles[tile + gTileStep[i]];

            if (other == id)
                return true;
            if (other == own) {
                int next = key + kWindowStep[i];

                if (gWindow.marks[next] != gWindow.generation && tail < kWindow) {
                    queue[tail++] = next;
                    ++pushed;
                }
            } else {
                inner = false;
            }
        }
        if (inner)
            tail -= pushed;
    } while (head != tail);
    return false;
}

// 0x00522500
void LinksCheckCut()
{
    if (gRemovedCount == 1) {
        for (int i = 0; i <= gLast; ++i) {
            unsigned int other = gNeighbours[i];

            if (other != gRemoved && IsRegionId(other) &&
                !TouchesRegion(kPositionStep[gDirection[i]] + gPosition, gRemoved)) {
                LinkRemove(gRemoved, other);
                LinkRemove(other, gRemoved);
            }
        }
    } else if (gRemovedCount > 1) {
        RegionCheckCut();
        NeighboursRead(gChangeLayer, gPosition & 0xFFFF, gPosition >> 16);
    }
}

void VisitedClear()
{
    memset(gVisited, 0, sizeof(gVisited));
}

// 0x00521030
void GroundVisit(unsigned int start)
{
    unsigned int mask = Region(start).flags & 0x3C000000;
    int done = 0, count = 1;

    gFlood[0] = (int)start;
    do {
        unsigned int id = (unsigned int)gFlood[done++];

        if (Visited(id))
            continue;
        gVisited[id >> 5] |= 1u << (id & 0x1F);
        const unsigned short *links = Region(id).links;
        for (int i = 0; i < links[0]; ++i) {
            if ((Region(links[i + 2]).flags & mask) != 0 && count < kFloodSize)
                gFlood[count++] = links[i + 2];
        }
    } while (done != count);
}

// 0x00521D60: the neighbours of a removed tile may no longer be connected:
// the parts without a way to the first get new ground sectors.
void GroundCheckCut()
{
    unsigned int list[6];
    int partOf[6], part = -1, parts = -1;

    for (int i = 0; i <= gLast; ++i) {
        unsigned int id = gNeighbours[i];

        if (RegionGround(Region(id)) == 0) {
            part = -1;
        } else if (part < 0) {
            for (int k = i - 2; k >= 0; --k) {
                if (gNeighbours[k] == id) {
                    part = partOf[k];
                    break;
                }
            }
            if (part < 0)
                list[part = ++parts] = id;
        }
        partOf[i] = part;
    }
    if (parts <= 0)
        return;
    unsigned int first = RegionGround(Region(list[0]));

    VisitedClear();
    GroundVisit(list[0]);
    for (int i = 1; i <= parts; ++i) {
        if (RegionGround(Region(list[i])) == first && !Visited(list[i]))
            GroundFill(list[i], GroundAllocate(2));
    }
}

// 0x00521330: the tiles of the regions of start's eco sector.
int EcoVisit(unsigned int start)
{
    unsigned int eco = RegionEco(Region(start));
    int tiles = Tiles(Region(start)), done = 0, count = 1;

    gFlood[0] = (int)start;
    do {
        unsigned int id = (unsigned int)gFlood[done++];

        if (Visited(id))
            continue;
        gVisited[id >> 5] |= 1u << (id & 0x1F);
        const unsigned short *links = Region(id).links;
        for (int i = 0; i < links[0]; ++i) {
            const STileRegion &other = Region(links[i + 2]);

            if (RegionEco(other) == eco && count < kFloodSize) {
                gFlood[count++] = links[i + 2];
                tiles += Tiles(other);
            }
        }
    } while (done != count);
    return tiles;
}

// 0x00521420: every tile of a region goes to another eco sector.
void EcoMoveTiles(unsigned int id, int from, int to)
{
    const STileRegion &region = Region(id);
    int queue[256];
    unsigned int head = 0, tail = 1;

    WindowStart(region.position & 0xFFFF, region.position >> 16);
    queue[0] = gWindow.start;
    gWindow.marks[gWindow.start] = gWindow.generation;
    do {
        int key = queue[head];

        head = (head + 1) & 0xFF;
        int tile = WindowTile(key);

        if (from != 0)
            --gEcoTiles[from];
        if (to != 0)
            ++gEcoTiles[to];
        EcoSectorTileChanged(tile, from, to);
        for (int i = 0; i < 6; ++i) {
            int next = key + kWindowStep[i];

            if (gWindow.marks[next] != gWindow.generation) {
                gWindow.marks[next] = gWindow.generation;
                if (g_pTileLayer[0][tile + gTileStep[i]] == id) {
                    queue[tail] = next;
                    tail = (tail + 1) & 0xFF;
                }
            }
        }
    } while (head != tail);
}

// 0x00521700
void EcoFill(unsigned int start, unsigned int sector)
{
    unsigned int old = RegionEco(Region(start)), owner = Region(start).flags & 0xF;
    int done = 0, count = 1;

    gFlood[0] = (int)start;
    do {
        unsigned int id = (unsigned int)gFlood[done++];
        STileRegion &region = Region(id);

        if (RegionEco(region) == old) {
            region.sectors = (region.sectors & 0xFFFF) | sector << 16;
            EcoMoveTiles(id, (int)old, (int)sector);
            const unsigned short *links = Region(id).links;
            for (int i = 0; i < links[0]; ++i) {
                if ((Region(links[i + 2]).flags & 0xF) == owner && count < kFloodSize)
                    gFlood[count++] = links[i + 2];
            }
        }
    } while (done != count);
}

// 0x00521BA0: the same for the eco sector; the largest part keeps it.
void EcoCheckCut(int owner)
{
    unsigned int list[6], parts[6];
    int tiles[6], partOf[6], part = -1, count = -1;

    for (int i = 0; i <= gLast; ++i) {
        unsigned int id = gNeighbours[i];

        if ((Region(id).flags & 0xF) != (unsigned int)owner) {
            part = -1;
        } else if (part < 0) {
            for (int k = i - 2; k >= 0; --k) {
                if (gNeighbours[k] == id) {
                    part = partOf[k];
                    break;
                }
            }
            if (part < 0)
                list[part = ++count] = id;
        }
        partOf[i] = part;
    }
    if (count <= 0)
        return;
    unsigned int eco = RegionEco(Region(list[0]));
    int found = 0;

    VisitedClear();
    parts[0] = list[0];
    tiles[0] = EcoVisit(list[0]);
    for (int i = 1; i <= count; ++i) {
        if (RegionEco(Region(list[i])) == eco && !Visited(list[i])) {
            ++found;
            parts[found] = list[i];
            tiles[found] = EcoVisit(list[i]);
        }
    }
    if (found <= 0)
        return;
    VisitedClear();
    int largest = 0;

    for (int i = 1; i <= found; ++i) {
        if (tiles[largest] < tiles[i])
            largest = i;
    }
    parts[largest] = 0;
    for (int i = 0; i <= found; ++i) {
        if ((int)parts[i] > 0) {
            int sector = EcoSectorCreate(owner);

            gEcoTiles[sector] = 0;
            EcoFill(parts[i], (unsigned int)sector);
            EcoSectorSplit((int)eco, sector);
        }
    }
}

// 0x00521E90
void GroundUnite(unsigned int keep, unsigned int other)
{
    unsigned int old = RegionGround(Region(other));

    GroundFill(other, RegionGround(Region(keep)));
    GroundFree(old);
}

// 0x00521F30: the smaller eco sector goes into the larger; returns the
// sector left.
unsigned int EcoUnite(unsigned int a, unsigned int b)
{
    unsigned int ecoA = RegionEco(Region(a)), ecoB = RegionEco(Region(b));
    unsigned int keep = ecoB, gone = ecoA, start = a;

    if (gEcoTiles[ecoB] < gEcoTiles[ecoA]) {
        start = b;
        gone = ecoB;
        keep = ecoA;
    }
    EcoSectorMergeStart();
    EcoFill(start, keep);
    EcoSectorMerge((int)keep, (int)gone);
    EcoSectorDrop(gone);
    return keep;
}

// 0x00521570: the tiles of region id get the id other.
void RegionRename(unsigned int id, unsigned int other)
{
    const STileRegion &region = Region(id);
    unsigned short *tiles = g_pTileLayer[RegionLayer(id)];
    int queue[256];
    unsigned int head = 0, tail = 1;

    queue[0] = (region.position >> 16) * gSize + (region.position & 0xFFFF);
    do {
        int tile = queue[head];

        head = (head + 1) & 0xFF;
        if (tiles[tile] == id) {
            tiles[tile] = (unsigned short)other;
            for (int i = 0; i < 6; ++i) {
                if (tiles[tile + gTileStep[i]] == id) {
                    queue[tail] = tile + gTileStep[i];
                    tail = (tail + 1) & 0xFF;
                }
            }
        }
    } while (head != tail);
}

// 0x005217D0
void RegionUnite(unsigned int keep, unsigned int other)
{
    if (RegionGround(Region(keep)) != RegionGround(Region(other)))
        GroundUnite(keep, other);
    if (RegionEco(Region(keep)) != RegionEco(Region(other)))
        EcoUnite(keep, other);
    RegionRename(other, keep);
    SetTiles(Region(keep), Tiles(Region(other)) + Tiles(Region(keep)));
    Region(other).flags &= kCountMask;
    LinksTakeOver(keep, other);
    RegionFree(other);
}

// 0x005222C0: the tile into the neighbour with its key, or a new region.
void TileJoin(unsigned int key)
{
    unsigned int id = 0;
    bool isNew = true;

    for (int i = 0; i <= gLast; ++i) {
        unsigned int other = gNeighbours[i];

        if ((Region(other).flags & kCountMask) == key) {
            if (other != 0) {
                id = other;
                isNew = false;
            }
            break;
        }
    }
    if (isNew) {
        id = RegionNew(key, gPosition);
        g_pTileLayer[gChangeLayer][gTile] = (unsigned short)id;
        LinksMake(id);
    } else {
        g_pTileLayer[gChangeLayer][gTile] = (unsigned short)id;
    }
    gKey = key;
    gAdded = id;
    gIsNew = isNew;
    SetTiles(Region(id), Tiles(Region(id)) + 1);
}

// 0x00522010: the region that took the tile now touches the neighbours.
void TileMergeNeighbours()
{
    unsigned int id = gAdded, flags = Region(id).flags;

    for (int i = 0; i <= gLast; ++i) {
        unsigned int other = gNeighbours[i];

        if (other == 0 || other == id)
            continue;
        unsigned int otherFlags = Region(other).flags;

        if ((otherFlags & kCountMask) == (flags & kCountMask)) {
            RegionUnite(id, other);
            gNeighbours[i] = id;
            for (int k = i + 1; k <= gLast; ++k) {
                if (gNeighbours[k] == other)
                    gNeighbours[k] = id;
            }
        } else if (!HasLink(id, other)) {
            LinkAdd(id, other);
            LinkAdd(other, id);
            unsigned int own = Region(id).sectors, theirs = Region(other).sectors;

            if (((own ^ theirs) & 0xFFFF) != 0 && (own & 0xFFFF) != 0 && (theirs & 0xFFFF) != 0)
                GroundUnite(id, other);
            unsigned int owner = flags & 0xF;
            if (owner != 0 && owner == (otherFlags & 0xF) &&
                ((Region(other).sectors ^ Region(id).sectors) & 0xFFFF0000) != 0)
                EcoUnite(id, other);
        }
    }
}

// 0x00522490 (0x00521ED0): the new region takes a neighbour's ground sector.
void NewRegionGround()
{
    for (int i = 0; i <= gLast; ++i) {
        if (gNeighbours[i] == 0)
            continue;
        unsigned int ground = RegionGround(Region(gNeighbours[i]));

        if (ground == 0)
            break;
        STileRegion &region = Region(gAdded);

        region.sectors = (region.sectors & 0xFFFF0000) | ground;
        for (int k = 0; k <= gLast; ++k) {
            unsigned int other = gNeighbours[k];

            if (other != 0 && RegionGround(Region(other)) != ground) {
                unsigned int old = RegionGround(Region(other));

                GroundFill(other, ground);
                GroundFree(old);
            }
        }
        return;
    }
    STileRegion &region = Region(gAdded);

    region.sectors = (region.sectors & 0xFFFF0000) | GroundAllocate(2);
}

// 0x005223B0 (0x00521FB0): the new region of owner takes a neighbour's eco
// sector or a new one.
void NewRegionEco(unsigned int owner)
{
    if (owner == 0)
        return;
    for (int i = 0; i <= gLast; ++i) {
        const STileRegion &other = Region(gNeighbours[i]);

        if ((other.flags & 0xF) != owner)
            continue;
        unsigned int eco = RegionEco(other);

        if (eco == 0)
            break;
        Region(gAdded).sectors = (Region(gAdded).sectors & 0xFFFF) | eco << 16;
        ++gEcoTiles[eco];
        EcoSectorTileChanged(gTile, 0, (int)eco);
        for (int k = 0; k <= gLast; ++k) {
            const STileRegion &next = Region(gNeighbours[k]);

            if ((next.flags & 0xF) == owner && RegionEco(next) != eco)
                eco = EcoUnite(gAdded, gNeighbours[k]);
        }
        return;
    }
    int sector = EcoSectorCreate((int)owner);

    gEcoTiles[sector] = 1;
    Region(gAdded).sectors = (Region(gAdded).sectors & 0xFFFF) | (unsigned int)sector << 16;
    EcoSectorTileChanged(gTile, 0, sector);
}

}  // namespace

unsigned char TerrainFlags(unsigned char type)
{
    if (type < 9)
        return 0x12;
    switch (type) {
    case 0x10: case 0x12: case 0x14: case 0x15: case 0x17: case 0x18: case 0x19: case 0x1C: case 0x1D:
    case 0x30: case 0x40: case 0x41: case 0x60: case 0x61: case 0x62: case 0x63: case 0x90: case 0x91:
        return 1;
    case 0x11: case 0x20: case 0x21: case 0x23:
        return 5;
    case 0x50: case 0x51: case 0x80: case 0x81:
        return 0x11;
    default:
        return 0;
    }
}

void TilesAllocate(int size)
{
    TilesRelease();
    gSize = size;
    g_pTileRegions = new STileRegion[kRegions];
    g_pTileLayer[0] = new unsigned short[(size_t)(size * size)];
    g_pTileLayer[1] = new unsigned short[(size_t)(size * size)];
    memset(g_pTileLayer[0], 0, (size_t)(size * size) * sizeof(unsigned short));
    memset(g_pTileLayer[1], 0, (size_t)(size * size) * sizeof(unsigned short));
    gEcoTiles = new int[kEcoSectors];
    gGroundUsed = new unsigned char[kGroundSectors];
    gFlood = new int[kFloodSize];
    gLinkPool = new unsigned short[kLinkPool];
    gBlockGrid = new SBlockGrid;
}

void TilesRelease()
{
    delete[] g_pTileRegions;
    delete[] g_pTileLayer[0];
    delete[] g_pTileLayer[1];
    delete[] gEcoTiles;
    delete[] gGroundUsed;
    delete[] gFlood;
    delete[] gLinkPool;
    delete gBlockGrid;
    gBlockGrid = NULL;
    g_pTileRegions = NULL;
    g_pTileLayer[0] = NULL;
    g_pTileLayer[1] = NULL;
    gEcoTiles = NULL;
    gGroundUsed = NULL;
    gFlood = NULL;
    gLinkPool = NULL;
    gSize = 0;
}

void TilesBuild(int size, int *owned)
{
    for (int i = 0; i < 6; ++i)
        gTileStep[i] = kStepY[i] * size + kStepX[i];
    for (int i = 0; i < 19; ++i) {
        int dx = 0, dy = 0;

        SpiralOffset(i, dx, dy);
        gSpiralTile[i] = dy * size + dx;
    }
    memset(gWindow.marks, 0xFF, sizeof(gWindow.marks));
    gWindow.generation = 0;
    memset(gLinkFree, 0, sizeof(gLinkFree));
    gLinkUsed = 2;
    gNoLinks[0] = 0;
    gNoLinks[1] = 0;
    // 0x0051E410
    Region(0).flags = 0x10;
    Region(0).sectors = 0;
    Region(0).position = 0;
    Region(0).links = gNoLinks;
    for (unsigned int i = 1; i < 9; ++i) {
        Region(i).flags = 0x10u << i | i;
        Region(i).sectors = 0;
        Region(i).position = 0;
        Region(i).links = gNoLinks;
    }
    Region(9).flags = kFlagSentinel;
    Region(9).sectors = 0;
    Region(9).links = gNoLinks;
    for (int i = kFirstRegion; i < kRegions - 1; ++i) {
        Region((unsigned int)i).flags = kFlagFree;
        Region((unsigned int)i).sectors = (unsigned int)(i - 1);
        Region((unsigned int)i).position = i + 1;
        Region((unsigned int)i).links = gNoLinks;
    }
    Region(kFirstRegion).sectors = 9;
    Region(kRegions - 1).flags = 0xFFFFFFFE;
    Region(kRegions - 1).sectors = kRegions - 2;
    Region(kRegions - 1).position = 0;
    Region(kRegions - 1).links = gNoLinks;
    gCount = 0;
    gMax = 9;
    WaterWords();
    // 0x005202F0
    for (int i = 0; i < 16; ++i)
        owned[i] = 0;
    for (int y = 0; y < size; y += kBlock) {
        for (int x = 0; x < size; x += kBlock) {
            BlockKeysGround(x, y);
            BlockLabel();
            BlockStore(0);
            if (gBlockGrid->water != 0x100) {
                BlockKeysBig(x, y);
                BlockLabel();
                BlockStore(1);
            }
        }
    }
    // 0x0051E510: the ids came in a row
    gFreeHead = gMax + 1;
    Region((unsigned int)gFreeHead).sectors = 9;
    Region(9).position = gFreeHead;
    for (int tile = 0; tile < size * size; ++tile) {
        unsigned int flags = Region(g_pTileLayer[0][tile]).flags;

        if ((flags & 0x10000000) != 0)
            ++owned[flags & 0xF];
    }
    LinksBuild();
    SectorsBuild();
}

// 0x005227C0
void TileRemove(int layer, int x, int y)
{
    int tile = gSize * y + x;
    unsigned int id = g_pTileLayer[layer][tile];

    if (!IsRegionId(id))
        return;
    int owner = (int)(Region(id).flags & 0xF);

    NeighboursRead(layer, x, y);
    RemovedRead(id, owner);
    g_pTileLayer[layer][tile] = (unsigned short)owner;
    SetTiles(Region(id), Tiles(Region(id)) - 1);
    if (owner != 0) {
        unsigned int eco = RegionEco(Region(id));

        if (eco != 0)
            --gEcoTiles[eco];
        EcoSectorTileChanged(tile, (int)eco, 0);
    }
    if (gRemovedCount == 0) {
        SectorsCheckAlone();
        RegionFree(id);
    } else {
        RemovedMovePosition();
    }
    if (gLast > 2) {
        LinksCheckCut();
        GroundCheckCut();
        if (owner != 0)
            EcoCheckCut(owner);
    }
}

// 0x00522A40
void TileAdd(int layer, int x, int y)
{
    int tile = gSize * y + x;
    unsigned int owner = g_pTileLayer[layer][tile];

    if (owner >= kFirstRegion)
        return;
    NeighboursRead(layer, x, y);
    unsigned int key;

    if (layer == 0) {
        key = (((unsigned int)TerrainFlags(gLandscape[tile].type) << 9 | (y & 0x10)) << 1 | (x & 0x10)) << 18 |
              0x10u << owner | owner;
    } else {
        key = (unsigned int)(((y & 0x10) | 0x100) << 1 | (x & 0x10)) << 18;
    }
    TileJoin(key);
    if (!gIsNew) {
        if (owner != 0) {
            unsigned int eco = RegionEco(Region(gAdded));

            if (eco != 0)
                ++gEcoTiles[eco];
            EcoSectorTileChanged(tile, 0, (int)eco);
        }
        TileMergeNeighbours();
    } else {
        NewRegionGround();
        NewRegionEco(owner);
    }
}

// 0x00522B40
void TileChangeOwner(int x, int y, int owner)
{
    int tile = gSize * y + x;
    unsigned int id = g_pTileLayer[0][tile];
    unsigned int sectors = Region(id).sectors, old = Region(id).flags & 0xF;

    NeighboursRead(0, x, y);
    RemovedRead(id, (int)old);
    g_pTileLayer[0][tile] = 0;
    SetTiles(Region(id), Tiles(Region(id)) - 1);
    if (RegionEco(Region(id)) != 0) {
        unsigned int eco = RegionEco(Region(id));

        --gEcoTiles[eco];
        EcoSectorTileChanged(tile, (int)eco, 0);
    }
    if (gRemovedCount == 0) {
        EcoCheckAlone();
        RegionFree(id);
    } else {
        RemovedMovePosition();
    }
    if (gLast > 2) {
        LinksCheckCut();
        if (old != 0)
            EcoCheckCut((int)old);
    }
    unsigned int key = (((unsigned int)TerrainFlags(gLandscape[tile].type) << 9 | (y & 0x10)) << 1 | (x & 0x10)) << 18 |
                       0x10u << owner | (unsigned int)owner;
    TileJoin(key);
    if (!gIsNew) {
        if (owner != 0) {
            unsigned int eco = RegionEco(Region(gAdded));

            if (eco != 0)
                ++gEcoTiles[eco];
            EcoSectorTileChanged(tile, 0, (int)eco);
        }
        TileMergeNeighbours();
    } else {
        Region(gAdded).sectors = (Region(gAdded).sectors & 0xFFFF0000) | (sectors & 0xFFFF);
        NewRegionEco((unsigned int)owner);
    }
}
