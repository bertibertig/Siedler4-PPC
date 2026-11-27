// S4_Main.exe: AStarTiling::FindPath (Pathing/AStarTiling.cpp inferred from
// the trace strings) over the regions and links, and the local search of up
// to 16 steps (CAStar64Normal, vtable 0x005F7CCC; CAStar64Eco 0x005F7CD4;
// RTTI). Walking.h.
//
// Not yet: FindPath's other kinds of way (the alliances, (flags >> 8 & 7) 3-6,
// the danger map of flag 0x20) and the path without skipping (flag 0x80): the
// walkings of the settlers do not ask for them; CAStar64 for ships and
// vehicles (0x00519E80, 0x00519F20).

#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "MapObjects/MapObjectMgr.h"
#include "MapObjects/Settler/Settler.h"
#include "Pathing/TilesAndLinks.h"
#include "Pathing/Walking.h"

namespace {

// The binary heaps of both searches: 1-based, entry 0 the lower sentinel
// (key 0), compared by key alone.
struct SHeapEntry {
    unsigned int key;
    unsigned int value;
};

// 0x0051A010
inline void SiftUp(SHeapEntry *heap, int at)
{
    SHeapEntry item = heap[at];
    int parent = at >> 1;

    while (heap[parent].key > item.key) {
        heap[at] = heap[parent];
        at = parent;
        parent = at >> 1;
    }
    heap[at] = item;
}

// 0x0051A060
inline void SiftDown(SHeapEntry *heap, int size, int at)
{
    SHeapEntry item = heap[at];
    int half = size >> 1;

    while (at <= half) {
        int child = at + at;

        if (child < size && heap[child].key > heap[child + 1].key)
            ++child;
        if (item.key <= heap[child].key)
            break;
        heap[at] = heap[child];
        at = child;
    }
    heap[at] = item;
}

// FindPath's buffers, on its stack in the original.
struct SRegionNode {
    int cost;
    unsigned short parent;
    bool closed;
};

enum { kRegions = 0x8000, kPathStep = 0x28 };

unsigned int gRegionSeen[0x400];
SRegionNode *gRegionNodes;
SHeapEntry *gRegionHeap;

inline void PathPush(SWaypoints &out, int position)
{
    out.overflow = out.count < 16;
    ++out.total;
    if (out.count < 16)
        ++out.count;
    out.head = (out.head + 1) & 0xF;
    out.ring[out.head] = position;
}

// 0x00518F20
inline int RegionCost(const STileRegion &from, const STileRegion &to)
{
    int distance = HexDistance((to.position & 0xFFFF) - (from.position & 0xFFFF), (to.position >> 16) - (from.position >> 16))
                   << ((to.flags >> 30 & 1) + 1);

    return distance < 2 ? 1 : distance >> 1;
}

// 0x00519090: the way back from the goal; the regions are the waypoints.
void PathFromNodes(int goalId, int startId, int goal, SWaypoints &out)
{
    out.end = goal;
    out.total = 1;
    out.count = 1;
    out.head = 0;
    out.ring[0] = goal;
    out.cost = gRegionNodes[goalId].cost;
    out.overflow = true;
    int id = gRegionNodes[goalId].parent, guard = 0x8000;

    while (id != startId) {
        PathPush(out, g_pTileRegions[id].position);
        id = gRegionNodes[id].parent;
        if (--guard == 0) {
            S4Log("AStarTiling: DefaultConstructPath: no way back");
            out.end = -1;
            out.total = 0;
            out.count = 0;
            out.head = 0xF;
            out.overflow = false;
            return;
        }
    }
}

// The local search's buffers. A tile is y << 7 | x in a window of 64 x 64.
enum { kWindowOutside = 0xFFFFE040, kNodeClosed = 0x80, kNodeDirection = 0x7F };

const int kLocalStep[6] = {1, 129, 128, -1, -129, -128};      // 0x005F7C40
const int kLocalBack[6] = {-1, -129, -128, 1, 129, 128};      // 0x005F7C4C
const int kTurnCost[6] = {0, 1, 2, 3, 3, 2};                  // 0x005F7CB0

SHeapEntry gLocalHeap[0x2001];         // 0x008079E0
int gLocalHeapSize;
unsigned int gLocalNode[0x2000];       // 0x008179E8
unsigned int gLocalSeen[0x100];        // 0x0081F9F0
int gLocalGoal;                        // 0x0081F9E8
int gLocalOrigin;                      // 0x0081F9EC
int gLocalStart;                       // 0x008179E4
unsigned int gLocalEco;                // 0x0081FDF8

inline int HexDistanceLocal(int a, int b)
{
    return HexDistance((a & 0x3F) - (b & 0x3F), (a >> 7) - (b >> 7));
}

inline int LocalTile(int key)
{
    return (key >> 7) * g_nMapSize + (key & 0x3F) + gLocalOrigin;
}

inline int EntryKey(const SHeapEntry &entry)
{
    return (int)(entry.value >> 24 | (entry.key & 0xFF) << 8);
}

inline void LocalPush(int key, unsigned int cost)
{
    ++gLocalHeapSize;
    gLocalHeap[gLocalHeapSize].key =
        (((unsigned int)HexDistanceLocal(gLocalGoal, key) << 7) + cost) << 8 | (unsigned int)key >> 8;
    gLocalHeap[gLocalHeapSize].value = (unsigned int)key << 24 | cost;
    SiftUp(gLocalHeap, gLocalHeapSize);
}

inline SHeapEntry LocalPop()
{
    SHeapEntry top = gLocalHeap[1];

    gLocalHeap[1] = gLocalHeap[gLocalHeapSize];
    --gLocalHeapSize;
    SiftDown(gLocalHeap, gLocalHeapSize, 1);
    return top;
}

// 0x00519920
bool LocalWindow(int start, int target)
{
    int sx = start & 0xFFFF, sy = start >> 16, tx = target & 0xFFFF, ty = target >> 16;
    int dx = tx > sx ? tx - sx : sx - tx, dy = ty > sy ? ty - sy : sy - ty;

    if ((dx | dy) >= 0x40)
        return false;
    int ox = (sx < tx ? sx : tx) + (dx >> 1) - 0x20, oy = (sy < ty ? sy : ty) + (dy >> 1) - 0x20;

    if (ox < 0)
        ox = 0;
    if (oy < 0)
        oy = 0;
    gLocalOrigin = g_nMapSize * oy + ox;
    gLocalStart = (sy - oy) << 7 | (sx - ox);
    gLocalGoal = (ty - oy) << 7 | (tx - ox);
    memset(gLocalSeen, 0, sizeof(gLocalSeen));
    gLocalSeen[gLocalStart >> 5] |= 1u << (gLocalStart & 0x1F);
    gLocalNode[gLocalStart] = 8;
    gLocalHeapSize = 0;
    LocalPush(gLocalStart, 0);
    return true;
}

// 0x00519B10: the steps from the goal back; the first step ends up on top.
void LocalWay(SLocalWay &way)
{
    int key = gLocalGoal;
    int direction = (int)(gLocalNode[key] & kNodeDirection);

    while (direction < 6) {
        if (way.count < 16)
            ++way.count;
        way.head = (unsigned char)((way.head + 1) & 0xF);
        way.direction[way.head] = (unsigned char)direction;
        key += kLocalBack[direction];
        direction = (int)(gLocalNode[key] & kNodeDirection);
    }
}

// 0x00519B70
bool LocalMayOpen(int key, unsigned int cost)
{
    if ((gLocalSeen[(unsigned int)key >> 5] & 1u << (key & 0x1F)) == 0)
        return true;
    unsigned int node = gLocalNode[key];

    if (cost >= node >> 8)
        return false;
    if ((node & kNodeClosed) != 0)
        return true;
    for (int at = gLocalHeapSize; at >= 1; --at) {
        if (EntryKey(gLocalHeap[at]) == key) {
            gLocalHeap[at] = gLocalHeap[gLocalHeapSize];
            --gLocalHeapSize;
            SiftDown(gLocalHeap, gLocalHeapSize, at);
            return true;
        }
    }
    return true;
}

// 0x00519CA0, 0x00519DB0, 0x00519EA0
inline bool LocalPassable(int kind, int tile)
{
    if (kind == 0)
        return (g_pBlocking[tile] & 1) == 0;
    if (kind == 3)
        return (unsigned int)g_pTileLayer[1][tile] - 1 < 0xBFFFu;
    unsigned int id = g_pTileLayer[0][tile];

    return id >= kFirstRegion && RegionEco(g_pTileRegions[id]) == gLocalEco;
}

// 0x00519CB0, 0x00519DE0: the ground, and while near a settler on the tile.
// 0x00519EC0 (kind 3): only other wheelers' markers (moving ids 1-7) on the
// tile and its six around.
inline int LocalCost(int kind, int tile, int steps)
{
    if (kind == 3) {
        if (steps >= 7)
            return 0x10;
        int n = 0;

        // the near spiral's entries 0-6 (0x00681E58): the tile and its six
        for (int i = -1; i < 6; ++i) {
            unsigned int id = g_pMovingLayer[i < 0 ? tile : tile + DirectionIndexStep(i)];

            if (id - 1 < 7)
                ++n;
        }
        if (n == 0)
            return 0x10;
        return (n < 3 ? n * 8 + 0x18 : 0x30) + (steps < 5 ? 0x10 : 0);
    }
    int ground = kind == 0 ? ((g_pWalkFlags[tile] & 5) | 2) : (g_pWalkFlags[tile] & 7);
    int cost = 8 + ground * 4;

    if (steps < 7 && g_pMovingLayer[tile] != 0) {
        IEntity *entity = GetEntity(g_pMovingLayer[tile]);

        if (entity != NULL && entity->m_nKind == 1) {
            int wait = (1 << (static_cast<CSettler *>(entity)->m_nAction & 0x1F)) >> (steps >> 1);

            cost += wait > 0x100 ? 0x100 : wait;
        }
    }
    return cost;
}

}  // namespace

void AStarTilingInit()
{
    if (gRegionNodes == NULL) {
        gRegionNodes = new SRegionNode[kRegions];
        gRegionHeap = new SHeapEntry[kRegions + 1];
    }
}

void AStarTilingShutdown()
{
    delete[] gRegionNodes;
    delete[] gRegionHeap;
    gRegionNodes = NULL;
    gRegionHeap = NULL;
}

// 0x00518730
int FindPath(int start, int goal, SWaypoints &out, unsigned int flags)
{
    out.total = 0;
    out.count = 0;
    out.overflow = false;
    out.end = -1;
    out.head = 0xF;
    const unsigned short *tiles = g_pTileLayer[(flags & 0x700) == 0x200 ? 1 : 0];
    int goalX = goal & 0xFFFF, goalY = goal >> 16;
    int startId = tiles[(start >> 16) * g_nMapSize + (start & 0xFFFF)];
    int goalId = tiles[goalY * g_nMapSize + goalX];

    if (startId == 0 || (goalId == 0 && (flags & 0x40) == 0)) {
        S4Log("AStarTiling::FindPath: no start or goal");
        return 0;
    }
    if (startId == goalId) {
        PathPush(out, goal);
        return 1;
    }
    unsigned int mask = (flags & 0x10) != 0 ? (0x10u << (flags & 0xF)) ^ 0x1FF0 : 0;

    switch (flags >> 8 & 7) {
    case 1:
        mask |= 0x1C000000;
        break;
    case 2:
        mask |= 0x34000000;
        break;
    default:
        mask |= 0x2C000000;
        break;
    }
    if ((g_pTileRegions[startId].flags & mask) != 0) {
        S4Log("AStarTiling::FindPath: start not allowed");
        return 0;
    }
    AStarTilingInit();
    int best = (flags & 0x40) != 0 ? 0x50 : 0, bestId = 0, size = 0;

    memset(gRegionSeen, 0, sizeof(gRegionSeen));
    gRegionSeen[(unsigned int)startId >> 5] |= 1u << (startId & 0x1F);
    gRegionNodes[startId].cost = 0;
    gRegionNodes[startId].parent = 0;
    gRegionNodes[startId].closed = false;
    gRegionHeap[0].key = 0;
    const STileRegion &first = g_pTileRegions[startId];
    size = 1;
    gRegionHeap[1].key =
        (unsigned int)HexDistance(goalX - (first.position & 0xFFFF), goalY - (first.position >> 16)) << 16;
    gRegionHeap[1].value = (unsigned int)startId;
    while (size != 0) {
        SHeapEntry top = gRegionHeap[1];

        gRegionHeap[1] = gRegionHeap[size];
        --size;
        SiftDown(gRegionHeap, size, 1);
        int id = (int)top.value, cost = (int)(top.key & 0xFFFF);
        const STileRegion &region = g_pTileRegions[id];

        gRegionNodes[id].closed = true;
        const unsigned short *links = region.links;
        for (int i = 0; i < links[0]; ++i) {
            int next = links[i + 2];
            const STileRegion &other = g_pTileRegions[next];

            if ((other.flags & mask) != 0)
                continue;
            int total = RegionCost(region, other) + cost;

            if (next == goalId) {
                gRegionNodes[next].cost = total;
                gRegionNodes[next].parent = (unsigned short)id;
                gRegionNodes[next].closed = false;
                PathFromNodes(goalId, startId, goal, out);
                return out.end == -1 ? 0 : 1;
            }
            unsigned int bit = 1u << (next & 0x1F);
            unsigned int &seen = gRegionSeen[(unsigned int)next >> 5];

            if ((seen & bit) != 0) {
                if (total >= gRegionNodes[next].cost)
                    continue;
                if (!gRegionNodes[next].closed) {
                    int at = size;

                    while (at >= 1 && (int)gRegionHeap[at].value != next)
                        --at;
                    if (at > 0) {
                        gRegionHeap[at] = gRegionHeap[size];
                        --size;
                        SiftDown(gRegionHeap, size, at);
                    }
                }
            }
            int left = HexDistance(goalX - (other.position & 0xFFFF), goalY - (other.position >> 16));

            if (left < best) {
                bestId = next;
                best = left;
            }
            ++size;
            gRegionHeap[size].key = (unsigned int)(left + total) << 16 | (unsigned int)total;
            gRegionHeap[size].value = (unsigned int)next;
            SiftUp(gRegionHeap, size);
            seen |= bit;
            gRegionNodes[next].cost = total;
            gRegionNodes[next].parent = (unsigned short)id;
            gRegionNodes[next].closed = false;
        }
    }
    if (bestId == startId || bestId == 0) {
        S4Log("AStarTiling::FindPath: no way");
        return 0;
    }
    // flag 0x40: as far as it goes
    int position = g_pTileRegions[bestId].position;

    out.total = 1;
    out.count = 1;
    out.head = 0;
    out.end = position;
    out.ring[0] = position;
    out.cost = 0;
    out.overflow = true;
    for (int id = bestId; id != startId; id = gRegionNodes[id].parent)
        PathPush(out, g_pTileRegions[id].position);
    return -1;
}

// 0x005194B0 with the setups 0x00519C80 (kind 0) and 0x00519D50 (kind 1).
bool LocalPath(int kind, int start, int target, SLocalWay &way)
{
    way.count = 0;
    way.head = 0xF;
    if (!LocalWindow(start, target))
        return false;
    if (kind == 1) {
        gLocalEco = RegionEco(g_pTileRegions[g_pTileLayer[0][LocalTile(gLocalStart)]]);
        if (gLocalEco == 0)
            return false;
    }
    SHeapEntry top = LocalPop();
    const int startKey = EntryKey(top);
    const unsigned int startCost = top.value & 0xFFFFFF;

    for (int direction = 0; direction < 6; ++direction) {
        int key = startKey + kLocalStep[direction];

        if ((key & kWindowOutside) != 0)
            continue;
        if (key == gLocalGoal) {
            gLocalNode[key] = top.value << 8 | (unsigned int)direction;
            LocalWay(way);
            return true;
        }
        int tile = LocalTile(key);

        if (!LocalPassable(kind, tile))
            continue;
        unsigned int cost = startCost + 1 + (unsigned int)LocalCost(kind, tile, 0) * 8;

        gLocalSeen[(unsigned int)key >> 5] |= 1u << (key & 0x1F);
        gLocalNode[key] = cost << 8 | (unsigned int)direction;
        LocalPush(key, cost);
    }
    while (gLocalHeapSize != 0) {
        top = LocalPop();
        int here = EntryKey(top);
        unsigned int node = gLocalNode[here] | kNodeClosed;

        gLocalNode[here] = node;
        int from = (int)(node & kNodeDirection), direction = (from & 7) != 0 ? (from & 7) - 1 : 5;
        const unsigned int hereCost = top.value & 0xFFFFFF;
        const int steps = (int)(top.value & 7);

        for (int turn = 0; turn < 3; ++turn) {
            int key = here + kLocalStep[direction];

            if ((key & kWindowOutside) == 0) {
                if (key == gLocalGoal) {
                    gLocalNode[key] = top.value << 8 | (unsigned int)direction;
                    LocalWay(way);
                    return true;
                }
                int tile = LocalTile(key);

                if (LocalPassable(kind, tile)) {
                    int change = direction - from;

                    if (change < 0)
                        change += 6;
                    int extra = LocalCost(kind, tile, steps) + kTurnCost[change];
                    unsigned int cost = (unsigned int)(extra * 8) + (steps < 7 ? 1u : 0u) + hereCost;

                    if (LocalMayOpen(key, cost)) {
                        gLocalSeen[(unsigned int)key >> 5] |= 1u << (key & 0x1F);
                        gLocalNode[key] = cost << 8 | (unsigned int)direction;
                        LocalPush(key, cost);
                    }
                }
            }
            direction = direction == 5 ? 0 : direction + 1;
        }
    }
    return false;
}
