// S4_Main.exe: CWalkingNormal (Walking.h; file name inferred). Port
// stand-in for the original's planning, see Walking.h.

#include <stdlib.h>
#include <string.h>
#include <algorithm>

#include "MapObjects/MapObjectMgr.h"
#include "Pathing/Tiling.h"
#include "Pathing/Walking.h"

namespace {

// The search: per tile the search's number when it was reached, its cost
// and the direction it was reached in; an open list as a binary heap.
// Bounded so that a far or unreachable target costs a fixed time; the
// settler then walks to the tile nearest the target and plans again.
enum { kMaxExpanded = 12000 };

// kDirectionStep as x and y.
const int kStepX[6] = {1, 1, 0, -1, -1, 0}, kStepY[6] = {0, 1, 1, 0, -1, -1};

unsigned int *gSeen;
unsigned short *gCost;
unsigned char *gFrom;
int gSize;
unsigned int gSearch;

struct SOpen {
    int tile;
    int rank;                          // cost + estimate
};
std::vector<SOpen> gOpen;

bool Lower(const SOpen &a, const SOpen &b)
{
    return a.rank > b.rank;
}

int Distance(int ax, int ay, int bx, int by)
{
    int dx = bx - ax, dy = by - ay;

    // the steps (+1, 0), (+1, +1), (0, +1) and their opposites
    if ((dx >= 0) == (dy >= 0))
        return std::max(abs(dx), abs(dy));
    return abs(dx) + abs(dy);
}

bool Walkable(int tile)
{
    return (g_pBlocking[tile] & 1) == 0;
}

bool Buffers()
{
    if (gSize == g_nMapSize && gSeen != NULL)
        return true;
    WalkingShutdown();
    if (g_nMapSize <= 0)
        return false;
    int tiles = g_nMapSize * g_nMapSize;
    gSeen = new unsigned int[tiles];
    gCost = new unsigned short[tiles];
    gFrom = new unsigned char[tiles];
    memset(gSeen, 0, tiles * sizeof(unsigned int));
    gSize = g_nMapSize;
    gSearch = 0;
    return true;
}

}  // namespace

int TileDistance(unsigned int from, unsigned int to)
{
    return Distance((int)(from & 0xFFFF), (int)(from >> 16), (int)(to & 0xFFFF), (int)(to >> 16));
}

void WalkingShutdown()
{
    delete[] gSeen;
    delete[] gCost;
    delete[] gFrom;
    gSeen = NULL;
    gCost = NULL;
    gFrom = NULL;
    gSize = 0;
    std::vector<SOpen>().swap(gOpen);
}

CWalkingNormal::CWalkingNormal(int kind, int player)
    : m_nKind(kind), m_nPlayer(player), m_nState(0), m_nLast(0), m_nTarget(-1), m_nOffTarget(-1),
      m_nFlags((unsigned int)player | (kind == 1 ? 0x10u : 0u)), m_nNext(-1), m_nBlocked(0)
{
}

// 0x00523A20
void CWalkingNormal::SetTarget(int target, unsigned int flags)
{
    if (target < 0) {
        m_nState = target != -1 ? 1 : 0;
        target = -1;
    } else {
        m_nState = 8;
    }
    m_nTarget = target;
    m_nFlags = (unsigned int)m_nPlayer | (m_nKind == 1 ? 0x10u : 0u) | (flags & 0xFFF43060u);
    m_way.clear();
    m_nNext = -1;
    m_nBlocked = 0;
}

bool CWalkingNormal::Allowed(int tile) const
{
    if (tile < 0 || tile >= g_nMapSize * g_nMapSize)
        return false;
    if ((g_pBlocking[tile] & 1) != 0)
        return false;
    return m_nKind == 0 || g_pTiling == NULL || g_pTiling->Owner(tile % g_nMapSize, tile / g_nMapSize) == m_nPlayer;
}

bool CWalkingNormal::Free(int tile) const
{
    if (tile < 0 || tile >= g_nMapSize * g_nMapSize)
        return false;
    return (g_pBlocking[tile] & 1) != 0 || g_pMovingLayer[tile] == 0;
}

int CWalkingNormal::Sector(int tile) const
{
    if (m_nKind == 1 && g_pTiling != NULL)
        return g_pTiling->Owner(tile % g_nMapSize, tile / g_nMapSize);
    return (g_pBlocking[tile] & 1) == 0 ? 1 : 0;
}

// 0x00524700
unsigned int CWalkingNormal::Wander(unsigned int position, unsigned int arg)
{
    const int edge = g_nMapSize;
    int x = (int)(position & 0xFFFF), y = (int)position >> 16;
    int here = y * edge + x;
    int weight[7];
    int free = 0, notAllowed = 0, occupied = 0, near = 0;

    for (int direction = 0; direction < 6; ++direction) {
        int tile = here + DirectionIndexStep(direction);

        if (!Allowed(tile)) {
            weight[direction] = 0;
            ++notAllowed;
        } else if (!Free(tile)) {
            weight[direction] = 0;
            ++occupied;
        } else if ((g_pWalkFlags[tile] & 7) < 7) {
            weight[direction] = 4;
            ++near;
            ++free;
        } else {
            weight[direction] = 1;
            ++free;
        }
    }
    weight[6] = weight[0];
    if ((occupied == 0 || (notAllowed == 0 && occupied < 3)) && (g_pWalkFlags[here] & 7) == 7) {
        // on an object's ground: off to the nearest good tile
        int sector = Sector(here);

        if ((m_nFlags & 0x20000) == 0)
            m_nOffTarget = -1;
        m_nFlags &= ~0x20000u;
        if (m_nOffTarget >= 0) {
            int tile = (m_nOffTarget >> 16) * edge + (m_nOffTarget & 0xFFFF);

            if ((g_pWalkFlags[tile] & 7) == 7 || Sector(tile) < 1 || Sector(tile) != sector)
                m_nOffTarget = -1;
        }
        if (m_nOffTarget < 0) {
            int dx, dy;

            for (int entry = 0;; ++entry) {
                if (!NearSpiralOffset(entry, dx, dy))
                    return 8;
                unsigned int tx = (unsigned int)(x + dx), ty = (unsigned int)(y + dy);
                if (tx >= (unsigned int)edge || ty >= (unsigned int)edge)
                    continue;
                int tile = (int)ty * edge + (int)tx;
                if (Sector(tile) == sector && Free(tile) && (g_pWalkFlags[tile] & 7) < 7) {
                    m_nOffTarget = (int)(ty << 16 | tx);
                    break;
                }
            }
        }
        int direction = DirectionTo((m_nOffTarget & 0xFFFF) - x, (m_nOffTarget >> 16) - y);
        int before = direction != 0 ? direction - 1 : 5;
        if (weight[direction] < weight[before]) {
            g_gameLogic.Random();
            direction = before;
        }
        if (weight[direction] < 1) {
            m_nOffTarget = -1;
            return 8;
        }
        return (unsigned int)direction;
    }
    m_nOffTarget = -1;
    if (free > 0 && (((arg >> 0x1C) & 1) != 0 || occupied > 0)) {
        // the second ring, entries 7-18 of the near spiral (0x00681E58)
        int ring[14];

        for (int i = 0; i < 12; ++i) {
            int dx = 0, dy = 0;
            NearSpiralOffset(i + 7, dx, dy);
            int tile = here + dy * edge + dx;
            if (Allowed(tile) && Free(tile))
                ring[i + 1] = (g_pWalkFlags[tile] & 7) < 7 ? 2 : 1;
            else
                ring[i + 1] = 0;
        }
        ring[0] = ring[12];
        ring[13] = ring[1];
        if (near > 2 && near < free) {
            for (int i = 0; i < 7; ++i) {
                if (weight[i] == 1)
                    weight[i] = 0;
            }
        }
        int previous = weight[5];
        for (int i = 0; i < 6; ++i) {
            int own = weight[i];
            weight[i] = (ring[i * 2] + ring[i * 2 + 1] + ring[i * 2 + 2] + own * 2 + weight[i + 1] + previous) * own;
            previous = own;
        }
        int sum = 0;
        for (int i = 0; i < 6; ++i) {
            if (weight[i] > 0) {
                sum += weight[i];
                weight[i] = sum;
            }
        }
        int random = sum;
        if (sum > 0)
            random = (int)(g_gameLogic.Random() % (unsigned int)sum);
        for (int i = 0; i < 6; ++i) {
            if (random < weight[i]) {
                m_nFlags |= 0x20000;
                m_nLast = (unsigned int)i;
                return (unsigned int)i;
            }
        }
    }
    m_nFlags &= ~0x20000u;
    return 8;
}

// The way from tile from to the target (or to the reached tile nearest to
// it) into m_way.
bool CWalkingNormal::Plan(int from, bool avoidSettlers)
{
    m_way.clear();
    if (!Buffers())
        return false;
    int edge = g_nMapSize;
    int tx = m_nTarget & 0xFFFF, ty = m_nTarget >> 16;
    int target = ty * edge + tx;
    if (++gSearch == 0) {
        memset(gSeen, 0, edge * edge * sizeof(unsigned int));
        gSearch = 1;
    }
    gOpen.clear();
    gSeen[from] = gSearch;
    gCost[from] = 0;
    gFrom[from] = 0xFF;
    SOpen start = {from, Distance(from % edge, from / edge, tx, ty)};
    gOpen.push_back(start);
    int best = from, bestLeft = start.rank, expanded = 0;
    while (!gOpen.empty() && expanded < kMaxExpanded) {
        std::pop_heap(gOpen.begin(), gOpen.end(), Lower);
        SOpen open = gOpen.back();
        gOpen.pop_back();
        int tile = open.tile, x = tile % edge, y = tile / edge;
        if (open.rank != gCost[tile] + Distance(x, y, tx, ty))
            continue;                  // a stale entry
        ++expanded;
        int left = open.rank - gCost[tile];
        if (left < bestLeft) {
            bestLeft = left;
            best = tile;
        }
        if (tile == target)
            break;
        for (int direction = 0; direction < 6; ++direction) {
            int nx = x + kStepX[direction], ny = y + kStepY[direction];
            if ((unsigned int)nx >= (unsigned int)edge || (unsigned int)ny >= (unsigned int)edge)
                continue;
            int next = ny * edge + nx;
            if (!Walkable(next))
                continue;
            if (avoidSettlers && next != target && g_pMovingLayer[next] != 0)
                continue;
            unsigned int cost = gCost[tile] + 1u;
            if (cost > 0xFFFF || (gSeen[next] == gSearch && gCost[next] <= cost))
                continue;
            gSeen[next] = gSearch;
            gCost[next] = (unsigned short)cost;
            gFrom[next] = (unsigned char)direction;
            SOpen add = {next, (int)cost + Distance(nx, ny, tx, ty)};
            gOpen.push_back(add);
            std::push_heap(gOpen.begin(), gOpen.end(), Lower);
        }
    }
    if (best == from)
        return false;
    for (int tile = best; tile != from;) {
        int direction = gFrom[tile];
        m_way.push_back((unsigned char)direction);
        tile -= kStepY[direction] * edge + kStepX[direction];
    }
    m_nNext = from;
    return true;
}

// 0x00523EA0, state 3
unsigned int CWalkingNormal::Arrived()
{
    if ((m_nFlags & 0x40000) != 0) {
        m_nState = 0;
        return 0x18;
    }
    m_nState = (m_nFlags & 0x4000) != 0 ? 4 : 5;
    return kWalkArrived;
}

// 0x00523EA0; states 6-9 (the way) are the port's search.
unsigned int CWalkingNormal::Walk(unsigned int position)
{
    switch (m_nState) {
    case 0:
        return Wander(position, 0) | 0x10;
    case 1:
        m_nState = 2;
        return kWalkFailed;
    case 2:
        return Wander(position, 0) | 0x50;
    case 3:
        return Arrived();
    case 4:
        return kWalkArrived;
    case 5:
        return Wander(position, 0) | 0x30;
    default:
        break;
    }
    if ((int)position == m_nTarget)
        return Arrived();
    if ((m_nFlags & 0x1000) != 0) {
        // 0x00523C90: next to the target is enough (0x0051BCA0 < 2).
        int dx = (m_nTarget & 0xFFFF) - (int)(position & 0xFFFF), dy = (m_nTarget >> 16) - (int)(position >> 16);
        int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;

        if (((dx ^ dy) < 0 ? ax + ay : ax > ay ? ax : ay) < 2)
            return Arrived();
    }
    int edge = g_nMapSize;
    int here = (int)(position >> 16) * edge + (int)(position & 0xFFFF);
    if (here != m_nNext || m_way.empty()) {
        if (!Plan(here, false)) {
            m_nState = 2;
            return kWalkFailed;
        }
    }
    int direction = m_way.back();
    int next = here + DirectionIndexStep(direction);
    if (g_pMovingLayer[next] != 0) {
        // another settler on the way: wait, then plan around it; one
        // standing on the target ends the walk next to it
        ++m_nBlocked;
        if (m_nBlocked >= 3 && next == (m_nTarget >> 16) * edge + (m_nTarget & 0xFFFF))
            return Arrived();
        if (m_nBlocked == 2 || m_nBlocked % 8 == 0) {
            if (!Plan(here, true)) {
                if (m_nBlocked <= 24)
                    return (unsigned int)direction;
                m_nState = 2;
                return kWalkFailed;
            }
            direction = m_way.back();
            next = here + DirectionIndexStep(direction);
        }
        if (g_pMovingLayer[next] != 0)
            return (unsigned int)direction;
    }
    m_nBlocked = 0;
    m_way.pop_back();
    m_nNext = next;
    return (unsigned int)direction;
}
