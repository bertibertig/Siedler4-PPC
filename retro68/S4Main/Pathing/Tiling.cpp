// S4_Main.exe: the territories of CTiling (Tiling.h) and the military
// buildings' claim on them (0x00401CF0-0x00401E30, CWorldManager's area of
// the executable, kept here with the tiling they write). Not yet: a
// building that loses its ground to another player (0x00425D50 from
// 0x00401E30, blocking bit 3 is not set by the port yet) and the building's tiles taken when it is placed (0x0041F570).

#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "MapObjects/MapObjectMgr.h"
#include "MapObjects/Building/Building.h"
#include "Pathing/Fogging.h"
#include "Pathing/TilesAndLinks.h"
#include "Pathing/Tiling.h"

CTiling *g_pTiling;

namespace {

enum {
    kBlock = 16,
    kWindow = 50,                      // 0x00401E30's influence grid: +-50 tiles
    kSide = 2 * kWindow + 1,
    kCellBest = 0,                     // the strongest influence
    kCellState = 9,                    // 0x80 | the owner (0x40: a tile outside the regions)
    kCellWinner = 10,                  // the strongest player
    kCell = 11,                        // the players' influence at 1-8
    kReach = 77                        // SpiralLimit word: 0x0066E65E, ring 40
};

// 0x00401E30's grid (on its stack, 0x1B67C bytes).
unsigned char gGrid[kSide * kSide * kCell];

// 0x00402D90 with the role's +0x1D: an occupied building at the tile's
// moving layer.
CBuilding *OccupiedBuilding(int tile)
{
    IEntity *entity = GetEntity(g_pMovingLayer[tile]);

    if (entity == NULL || entity->m_nKind != 8)
        return NULL;
    CBuilding *building = static_cast<CBuilding *>(entity);
    return building->m_pRole != NULL && building->m_pRole->FlagShown() ? building : NULL;
}

// The window [from, to] around c inside 1..size-2 (0x00401E30's clipping).
void Clip(int c, int reach, int &from, int &to)
{
    from = c - reach < 1 ? 1 - c : -reach;
    to = c + reach > g_nMapSize - 2 ? g_nMapSize - c - 2 : reach;
}

unsigned char *Cell(int dx, int dy)
{
    return gGrid + ((dy + kWindow) * kSide + dx + kWindow) * kCell;
}

bool InWindow(int d)
{
    return (unsigned int)(d + kWindow) < (unsigned int)kSide;
}

}  // namespace

CTiling::CTiling() : m_pLandscape(NULL), m_nSize(0), m_pBlockCounts(NULL)
{
    memset(m_owned, 0, sizeof(m_owned));
}

CTiling::~CTiling()
{
    Clear();
}

// 0x005225B0 (from 0x00402790, which reads the owners: byte 1 of the
// object chunk where the terrain type is above 8, else 0). 0x00520270 blocks
// the map's edge. 0x0051F620 sets the border bits of the blocks with owners
// (the others keep the map's light bytes).
void CTiling::Init(T_GFX_MAP_ELEMENT *landscape, int size, const unsigned char *objects, unsigned int objectsSize)
{
    Clear();
    m_pLandscape = landscape;
    m_nSize = size;
    TilesAllocate(size);
    int blocks = size / kBlock;
    m_pBlockCounts = new unsigned short[blocks * blocks * 16];
    memset(m_pBlockCounts, 0, sizeof(unsigned short) * (size_t)(blocks * blocks * 16));
    for (int tile = 0; tile < size * size; ++tile) {
        int owner = 0;

        if (landscape[tile].type < 9)
            g_pBlocking[tile] |= 1;
        else if (objects != NULL && (unsigned int)tile * 4 + 4 <= objectsSize)
            owner = objects[tile * 4 + 1] & 0xF;
        g_pTileLayer[0][tile] = (unsigned short)owner;
        int x = tile % size, y = tile / size;
        if (x / kBlock < blocks && y / kBlock < blocks)
            ++m_pBlockCounts[((y / kBlock) * blocks + x / kBlock) * 16 + owner];
    }
    for (int i = 0; i < size; ++i) {
        g_pBlocking[i] |= 1;
        g_pBlocking[(size - 1) * size + i] |= 1;
        g_pBlocking[i * size] |= 1;
        g_pBlocking[i * size + size - 1] |= 1;
    }
    TilesBuild(size, m_owned);
    for (int by = 0; by < blocks; ++by) {
        for (int bx = 0; bx < blocks; ++bx) {
            if (BlockOwners(bx, by) == 0)
                continue;
            for (int y = by * kBlock; y < by * kBlock + kBlock; ++y) {
                for (int x = bx * kBlock; x < bx * kBlock + kBlock; ++x)
                    Border(x, y);
            }
        }
    }
}

// 0x00522660
void CTiling::Clear()
{
    TilesRelease();
    delete[] m_pBlockCounts;
    m_pBlockCounts = NULL;
    m_pLandscape = NULL;
    m_nSize = 0;
    memset(m_owned, 0, sizeof(m_owned));
}

int CTiling::Owner(int x, int y) const
{
    if (g_pTileRegions == NULL || (unsigned int)x >= (unsigned int)m_nSize || (unsigned int)y >= (unsigned int)m_nSize)
        return 0;
    return (int)(g_pTileRegions[g_pTileLayer[0][y * m_nSize + x]].flags & 0xF);
}

unsigned char CTiling::BlockOwners(int bx, int by) const
{
    int blocks = m_nSize / kBlock;
    unsigned char bits = 0;

    if (m_pBlockCounts == NULL || (unsigned int)bx >= (unsigned int)blocks || (unsigned int)by >= (unsigned int)blocks)
        return 0;
    const unsigned short *counts = m_pBlockCounts + (by * blocks + bx) * 16;
    for (int player = 1; player <= 8; ++player) {
        if (counts[player] != 0)
            bits |= (unsigned char)((1u << player) >> 1);
    }
    return bits;
}

int CTiling::OwnedTiles(int player) const
{
    return player >= 0 && player < 16 ? m_owned[player] : 0;
}

// 0x00522B40. The counts change first; the owner only where the original
// writes one (a tile in the regions, or blocked land: water keeps its
// owner, the counts notwithstanding).
void CTiling::SetOwner(int x, int y, int player)
{
    if (g_pTileRegions == NULL || (unsigned int)x >= (unsigned int)m_nSize || (unsigned int)y >= (unsigned int)m_nSize)
        return;
    int tile = y * m_nSize + x, old = Owner(x, y);

    player &= 0xF;
    if (old == player)
        return;
    --m_owned[old];
    ++m_owned[player];
    bool inRegion = (g_pBlocking[tile] & 1) == 0;

    if (inRegion)
        TileChangeOwner(x, y, player);
    else if (m_pLandscape[tile].type > 8)
        g_pTileLayer[0][tile] = (unsigned short)player;
    else
        return;
    int blocks = m_nSize / kBlock;
    if (x / kBlock < blocks && y / kBlock < blocks) {
        unsigned short *counts = m_pBlockCounts + ((y / kBlock) * blocks + x / kBlock) * 16;
        --counts[old];
        ++counts[player];
    }
    Borders(x, y);
    if (inRegion)
        EnclosedLand(x, y);
    if (g_pFogging != NULL)
        g_pFogging->OwnerChanged(x, y, player);
}

// 0x005226C0
void CTiling::Block(int x, int y)
{
    if ((unsigned int)(y - 2) >= (unsigned int)(m_nSize - 4) || (unsigned int)(x - 2) >= (unsigned int)(m_nSize - 4))
        return;
    int tile = m_nSize * y + x;

    if ((g_pBlocking[tile] & 1) != 0)
        return;
    g_pBlocking[tile] |= 1;
    TileRemove(0, x, y);
    for (int entry = 0; entry < 19; ++entry) {
        int dx = 0, dy = 0;

        SpiralOffset(entry, dx, dy);
        TileRemove(1, x + dx, y + dy);
    }
    Borders(x, y);
}

// 0x005228D0
void CTiling::Unblock(int x, int y)
{
    if ((unsigned int)(y - 2) >= (unsigned int)(m_nSize - 4) || (unsigned int)(x - 2) >= (unsigned int)(m_nSize - 4))
        return;
    int tile = m_nSize * y + x;

    if (m_pLandscape[tile].type <= 8 || (g_pBlocking[tile] & 1) == 0)
        return;
    g_pBlocking[tile] &= 0xFE;
    TileAdd(0, x, y);
    for (int entry = 0; entry < 19; ++entry) {
        int dx = 0, dy = 0;

        SpiralOffset(entry, dx, dy);
        bool blocked = false;
        for (int around = 0; around < 19 && !blocked; ++around) {
            int ax = 0, ay = 0;

            SpiralOffset(around, ax, ay);
            blocked = (g_pBlocking[(y + dy + ay) * m_nSize + x + dx + ax] & 1) != 0;
        }
        if (!blocked)
            TileAdd(1, x + dx, y + dy);
    }
    Borders(x, y);
}

// 0x005232F0: the changed tile may have closed a ring of land: blocked land
// inside it that belongs to another owner comes to the owner. It walks along
// the blocked land next to the tile; only a walk around that land (more
// turns to one side than the other) counts.
void CTiling::EnclosedLand(int x, int y)
{
    static const int kDx[6] = {1, 1, 0, -1, -1, 0}, kDy[6] = {0, 1, 1, 0, -1, -1};
    static const unsigned int kStep[6] = {0x00001, 0x10001, 0x10000, 0xFFFFFFFFu, 0xFFFEFFFFu, 0xFFFF0000u};
    const int here = m_nSize * y + x;
    const int owner = Owner(x, y);
    int side = -1, blocked = 0;

    for (int direction = 0; direction < 6; ++direction) {
        int next = here + DirectionIndexStep(direction);

        if ((g_pBlocking[next] & 1) != 0) {
            ++blocked;
            if (m_pLandscape[next].type > 8)
                side = direction;
        }
    }
    if (side < 0 || blocked > 5)
        return;
    int turns = 1, direction = side == 5 ? 0 : side + 1, cx = x, cy = y;
    bool closed = false;

    for (int step = 0; step < 0x40000 && !closed; ++step) {
        int ny = kDy[direction] + cy, nx = kDx[direction] + cx, next = m_nSize * ny + nx;

        if ((g_pBlocking[next] & 1) != 0) {
            if (m_pLandscape[next].type < 9)
                return;
            ++turns;
            direction = direction == 5 ? 0 : direction + 1;
            continue;
        }
        if (Owner(nx, ny) != owner)
            return;
        --turns;
        direction = direction != 0 ? direction - 1 : 5;
        cx = nx;
        cy = ny;
        closed = ny == y && nx == x;
    }
    if (!closed || turns > -1)
        return;
    static unsigned int queue[0x1000];
    do {
        int ny, nx;

        for (;;) {
            ny = kDy[side] + cy;
            nx = kDx[side] + cx;
            if ((g_pBlocking[m_nSize * ny + nx] & 1) == 0)
                break;
            if (Owner(nx, ny) != owner) {
                unsigned int head = 0, tail = 1;

                queue[0] = (unsigned int)ny * 0x10000 + (unsigned int)nx;
                do {
                    unsigned int position = queue[head];
                    int px = (int)(position & 0xFFFF), py = (int)position >> 16;

                    head = (head + 1) & 0xFFF;
                    if ((unsigned int)px >= (unsigned int)m_nSize || (unsigned int)py >= (unsigned int)m_nSize)
                        continue;
                    int tile = py * m_nSize + px;

                    if ((g_pBlocking[tile] & 1) != 0 && m_pLandscape[tile].type > 8 && Owner(px, py) != owner) {
                        g_pTileLayer[0][tile] = (unsigned short)owner;
                        if (g_pFogging != NULL)
                            g_pFogging->OwnerChanged(px, py, owner);
                        for (int i = 0; i < 6; ++i) {
                            queue[tail] = position + kStep[i];
                            tail = (tail + 1) & 0xFFF;
                        }
                    }
                } while (head != tail);
            }
            Borders(nx, ny);
            side = side == 5 ? 0 : side + 1;
        }
        side = side != 0 ? side - 1 : 5;
        cx = nx;
        cy = ny;
    } while (cy != y || cx != x);
}

// 0x0051F520: light bit 7 (a border stone) on an owned tile inside the
// map's frame with land of another owner next to it.
void CTiling::Border(int x, int y)
{
    int tile = y * m_nSize + x;

    if ((unsigned int)(y - 1) < (unsigned int)(m_nSize - 2) && (unsigned int)(x - 1) < (unsigned int)(m_nSize - 2) &&
        Owner(x, y) != 0) {
        for (int direction = 0; direction < 6; ++direction) {
            int next = tile + DirectionIndexStep(direction);

            if (((g_pTileRegions[g_pTileLayer[0][next]].flags ^ g_pTileRegions[g_pTileLayer[0][tile]].flags) & 0xF) != 0 &&
                m_pLandscape[next].type > 8) {
                m_pLandscape[tile].light |= 0x80;
                return;
            }
        }
    }
    m_pLandscape[tile].light &= 0x7F;
}

// 0x0051F5C0: the tile and its six neighbours (0x005F7F68).
void CTiling::Borders(int x, int y)
{
    static const int kDx[6] = {1, 1, 0, -1, -1, 0}, kDy[6] = {0, 1, 1, 0, -1, -1};

    Border(x, y);
    for (int direction = 0; direction < 6; ++direction) {
        unsigned int nx = (unsigned int)(x + kDx[direction]), ny = (unsigned int)(y + kDy[direction]);

        if (nx < (unsigned int)m_nSize && ny < (unsigned int)m_nSize)
            Border((int)nx, (int)ny);
    }
}

// 0x00401CF0
void TerritoryInfluence(int type, int &count, int &radius)
{
    switch (type) {
    case 0x2E:
        count = 3499;
        radius = 37;
        return;
    case 0x2F:
        count = 3999;
        radius = 40;
        return;
    case 0x30:
        count = 4999;
        radius = 44;
        return;
    }
    count = radius = 0;
}

// 0x00401D60: spiral entries 0..count.
void MarkTerritory(int x, int y, int type, int player)
{
    int count, radius;

    TerritoryInfluence(type, count, radius);
    if (count <= 0 || g_pTiling == NULL)
        return;
    for (int entry = 0; entry <= count; ++entry) {
        int dx, dy;

        if (!SpiralOffset(entry, dx, dy))
            break;
        unsigned int tx = (unsigned int)(x + dx), ty = (unsigned int)(y + dy);
        if (ty < (unsigned int)g_nMapSize && tx < (unsigned int)g_nMapSize && g_pTiling->Owner((int)tx, (int)ty) == player)
            g_pBlocking[ty * (unsigned int)g_nMapSize + tx] |= 0x80;
    }
}

// 0x00401E30
void UpdateTerritory(int x, int y)
{
    if (g_pTiling == NULL || g_nMapSize <= 0)
        return;
    memset(gGrid, 0, sizeof(gGrid));

    // The occupied military buildings within 100 tiles whose reach comes
    // into the window: their influence, 50 - ring per spiral entry.
    int fromX, toX, fromY, toY;
    Clip(x, 2 * kWindow, fromX, toX);
    Clip(y, 2 * kWindow, fromY, toY);
    for (int dy = fromY; dy <= toY; ++dy) {
        for (int dx = fromX; dx <= toX; ++dx) {
            CBuilding *building = OccupiedBuilding((y + dy) * g_nMapSize + x + dx);

            if (building == NULL)
                continue;
            int count, radius;
            TerritoryInfluence(building->m_nType, count, radius);
            if (count <= 0 || radius + kWindow < HexDistance(dx, dy))
                continue;
            int player = building->m_nOwner >> 4;
            if (InWindow(dx) && InWindow(dy)) {
                unsigned char *cell = Cell(dx, dy);
                cell[kCellBest] = 0xFF;
                cell[player] = 0xFF;
                cell[kCellWinner] = (unsigned char)player;
            }
            for (int entry = 1; entry <= count; ++entry) {
                int sx, sy;

                if (!SpiralOffset(entry, sx, sy))
                    break;
                if (!InWindow(dx + sx) || !InWindow(dy + sy))
                    continue;
                unsigned char *cell = Cell(dx + sx, dy + sy);
                unsigned int value = (unsigned int)cell[player] - (unsigned int)SpiralRing(entry) + 50u;
                if (value > 0xFE)
                    value = 0xFE;
                cell[player] = (unsigned char)value;
                if (value > cell[kCellBest]) {
                    cell[kCellBest] = (unsigned char)value;
                    cell[kCellWinner] = (unsigned char)player;
                }
            }
        }
    }

    // The owners in the window (the original marks tiles outside the
    // regions with 0x40; only the low six bits are read).
    Clip(x, kWindow, fromX, toX);
    Clip(y, kWindow, fromY, toY);
    for (int dy = fromY; dy <= toY; ++dy) {
        for (int dx = fromX; dx <= toX; ++dx)
            Cell(dx, dy)[kCellState] = (unsigned char)(g_pTiling->Owner(x + dx, y + dy) | 0x80);
    }

    // The tiles up to ring 40: the strongest player takes a tile whose
    // owner has no influence left there.
    int last = SpiralLimit(kReach);
    for (int entry = 0; entry <= last; ++entry) {
        int sx, sy;

        if (!SpiralOffset(entry, sx, sy))
            break;
        const unsigned char *cell = Cell(sx, sy);
        if ((cell[kCellState] & 0x80) == 0)
            continue;
        int owner = cell[kCellState] & 0x3F, winner = cell[kCellWinner] & 0x3F;
        int tx = x + sx, ty = y + sy, tile = ty * g_nMapSize + tx;
        if (winner == 0) {
            g_pBlocking[tile] &= 0x7F;
            continue;
        }
        g_pBlocking[tile] |= 0x80;
        if ((owner != 0 && cell[owner] != 0) || owner == winner)
            continue;
        if (owner != 0 && (g_pBlocking[tile] & 8) != 0)
            S4Log("territory: unported 0x00425D50 (building at %d,%d loses its ground)", tx, ty);
        g_pTiling->SetOwner(tx, ty, winner);
    }
}
