// S4_Main.exe: the territories of CTiling (Tiling.h) and the military
// buildings' claim on them (0x00401CF0-0x00401E30, CWorldManager's area of
// the executable, kept here with the tiling they write). Not yet: a
// building that loses its ground to another player (0x00425D50 from
// 0x00401E30, blocking bit 3 is not set by the port yet), the regions and
// the eco sectors behind the owners (0x005222C0, 0x00522010, 0x004A09E0)
// and the building's tiles taken when it is placed (0x0041F570).

#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "MapObjects/MapObjectMgr.h"
#include "MapObjects/Building/Building.h"
#include "Pathing/Fogging.h"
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

// 0x0051BCA0: the hex distance of the offset (dx, dy).
int HexDistance(int dx, int dy)
{
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;

    if ((dx ^ dy) < 0)
        return ax + ay;
    return ay > ax ? ay : ax;
}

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

CTiling::CTiling() : m_pLandscape(NULL), m_nSize(0), m_pOwners(NULL), m_pBlockCounts(NULL)
{
    memset(m_owned, 0, sizeof(m_owned));
}

CTiling::~CTiling()
{
    Clear();
}

// 0x005225B0 (from 0x00402790, which reads the owners: byte 1 of the
// object chunk where the terrain type is above 8, else 0). The original
// then builds the regions; 0x0051F620 sets the border bits of the blocks
// with owners (the others keep the map's light bytes).
void CTiling::Init(T_GFX_MAP_ELEMENT *landscape, int size, const unsigned char *objects, unsigned int objectsSize)
{
    Clear();
    m_pLandscape = landscape;
    m_nSize = size;
    m_pOwners = new unsigned char[size * size];
    memset(m_pOwners, 0, (size_t)(size * size));
    int blocks = size / kBlock;
    m_pBlockCounts = new unsigned short[blocks * blocks * 16];
    memset(m_pBlockCounts, 0, sizeof(unsigned short) * (size_t)(blocks * blocks * 16));
    for (int tile = 0; tile < size * size; ++tile) {
        int owner = 0;

        if (objects != NULL && (unsigned int)tile * 4 + 4 <= objectsSize && landscape[tile].type >= 9)
            owner = objects[tile * 4 + 1] & 0xF;
        m_pOwners[tile] = (unsigned char)owner;
        ++m_owned[owner];
        int x = tile % size, y = tile / size;
        if (x / kBlock < blocks && y / kBlock < blocks)
            ++m_pBlockCounts[((y / kBlock) * blocks + x / kBlock) * 16 + owner];
    }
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
    delete[] m_pOwners;
    m_pOwners = NULL;
    delete[] m_pBlockCounts;
    m_pBlockCounts = NULL;
    m_pLandscape = NULL;
    m_nSize = 0;
    memset(m_owned, 0, sizeof(m_owned));
}

int CTiling::Owner(int x, int y) const
{
    if (m_pOwners == NULL || (unsigned int)x >= (unsigned int)m_nSize || (unsigned int)y >= (unsigned int)m_nSize)
        return 0;
    return m_pOwners[y * m_nSize + x];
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
    if (m_pOwners == NULL || (unsigned int)x >= (unsigned int)m_nSize || (unsigned int)y >= (unsigned int)m_nSize)
        return;
    int tile = y * m_nSize + x, old = m_pOwners[tile];

    player &= 0xF;
    if (old == player)
        return;
    --m_owned[old];
    ++m_owned[player];
    if (m_pLandscape[tile].type <= 8)
        return;
    m_pOwners[tile] = (unsigned char)player;
    int blocks = m_nSize / kBlock;
    if (x / kBlock < blocks && y / kBlock < blocks) {
        unsigned short *counts = m_pBlockCounts + ((y / kBlock) * blocks + x / kBlock) * 16;
        --counts[old];
        ++counts[player];
    }
    Borders(x, y);
    if (g_pFogging != NULL)
        g_pFogging->OwnerChanged(x, y, player);
}

// 0x0051F520: light bit 7 (a border stone) on an owned tile inside the
// map's frame with land of another owner next to it.
void CTiling::Border(int x, int y)
{
    int tile = y * m_nSize + x;

    if ((unsigned int)(y - 1) < (unsigned int)(m_nSize - 2) && (unsigned int)(x - 1) < (unsigned int)(m_nSize - 2) &&
        m_pOwners[tile] != 0) {
        for (int direction = 0; direction < 6; ++direction) {
            int next = tile + DirectionIndexStep(direction);

            if (m_pOwners[next] != m_pOwners[tile] && m_pLandscape[next].type > 8) {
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
