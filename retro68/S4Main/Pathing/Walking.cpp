// S4_Main.exe: CWalkingNormal (Walking.h; file name inferred). Port
// stand-in for the original's planning, see Walking.h.

#include <stdlib.h>
#include <string.h>
#include <algorithm>

#include "MapObjects/MapObjectMgr.h"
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

CWalkingNormal::CWalkingNormal()
    : m_nTarget(-1), m_nFlags(0), m_nNext(-1), m_nBlocked(0)
{
}

void CWalkingNormal::SetTarget(int target, unsigned int flags)
{
    m_nTarget = target;
    m_nFlags = flags;
    m_way.clear();
    m_nNext = -1;
    m_nBlocked = 0;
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

unsigned int CWalkingNormal::Walk(unsigned int position)
{
    if (m_nTarget < 0)
        return kWalkFailed;
    if ((int)position == m_nTarget)
        return kWalkArrived;
    int edge = g_nMapSize;
    int here = (int)(position >> 16) * edge + (int)(position & 0xFFFF);
    if (here != m_nNext || m_way.empty()) {
        if (!Plan(here, false))
            return kWalkFailed;
    }
    int direction = m_way.back();
    int next = here + DirectionIndexStep(direction);
    if (g_pMovingLayer[next] != 0) {
        // another settler on the way: wait, then plan around it; one
        // standing on the target ends the walk next to it
        ++m_nBlocked;
        if (m_nBlocked >= 3 && next == (m_nTarget >> 16) * edge + (m_nTarget & 0xFFFF))
            return kWalkArrived;
        if (m_nBlocked == 2 || m_nBlocked % 8 == 0) {
            if (!Plan(here, true))
                return m_nBlocked > 24 ? kWalkFailed : (unsigned int)direction;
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
