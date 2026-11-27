// S4_Main.exe: CWalkingNormal (Walking.h; file name inferred).

#include <stdlib.h>

#include "win32.h"
#include "s4_platform.h"
#include "MapObjects/MapObjectMgr.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Vehicle/Vehicle.h"
#include "Pathing/TilesAndLinks.h"
#include "Pathing/Tiling.h"
#include "Pathing/Walking.h"

namespace {

const int kPositionStep[6] = {0x00001, 0x10001, 0x10000, -1, -0x10001, -0x10000};  // 0x005F7FC8

inline int TileOf(int position)
{
    return (position >> 16) * g_nMapSize + (position & 0xFFFF);
}

// +0x44 (0x00523A00, 0x00524EE0, 0x00525090): kind 3 takes its own markers
// 1-6 around the start out of the search and puts them back.
bool WalkLocalPath(int kind, int start, int target, SLocalWay &way)
{
    if (kind != 3)
        return LocalPath(kind, start, target, way);
    int here = TileOf(start);
    bool cleared[6];

    for (int i = 0; i < 6; ++i) {
        int tile = here + DirectionIndexStep(i);

        cleared[i] = g_pMovingLayer[tile] == i + 1;
        if (cleared[i])
            g_pMovingLayer[tile] = 0;
    }
    bool found = LocalPath(kind, start, target, way);

    for (int i = 0; i < 6; ++i) {
        if (cleared[i])
            g_pMovingLayer[here + DirectionIndexStep(i)] = (unsigned short)(i + 1);
    }
    return found;
}

}  // namespace

int TileDistance(unsigned int from, unsigned int to)
{
    return HexDistance((int)(to & 0xFFFF) - (int)(from & 0xFFFF), (int)(to >> 16) - (int)(from >> 16));
}

// 0x00524D90, 0x00524E00, 0x00524F00 (kind 3: the flags 0x200 select tile
// layer 1 in FindPath)
CWalkingNormal::CWalkingNormal(int kind, int player)
    : m_nKind(kind), m_nPlayer(player), m_nState(1), m_nLast(0), m_nTarget(0), m_nGoal(0), m_nFirstTarget(0),
      m_nOffTarget(0), m_nTargetTile(0), m_nWaited(0), m_nNext(0), m_nWaypoint(0), m_nFlags(0),
      m_nBaseFlags(kind == 3 ? 0x200u : (unsigned int)player | (kind == 1 ? 0x10u : 0u))
{
    m_way.end = 0;
    m_way.cost = 0;
    m_way.total = 0;
    m_way.count = 0;
    m_way.head = 0;
    m_way.overflow = false;
    m_local.count = 0;
    m_local.head = 0;
}

// 0x00523A20
void CWalkingNormal::SetTarget(int target, unsigned int flags)
{
    if (target < 0) {
        m_nState = target != -1 ? 1 : 0;
        m_nTarget = -1;
        m_nTargetTile = 0;
    } else {
        m_nTarget = target;
        m_nState = 8;
        m_nTargetTile = TileOf(target);
    }
    m_nGoal = m_nTarget;
    m_nFlags = m_nBaseFlags | (flags & 0xFFF43060u);
    m_nWaited = 0;
    if ((flags & 0x40000) == 0)
        m_nFirstTarget = m_nTarget;
}

// 0x00523940, 0x00524E80, 0x00524F80 (kind 3: a layer-1 region, two tiles
// off anything blocked)
bool CWalkingNormal::Allowed(int tile) const
{
    if (tile < 0 || tile >= g_nMapSize * g_nMapSize)
        return false;
    if (m_nKind == 0)
        return (g_pBlocking[tile] & 1) == 0;
    if (m_nKind == 3)
        return (unsigned int)g_pTileLayer[1][tile] - 1 < 0xBFFFu;
    unsigned int id = g_pTileLayer[0][tile];

    return id > 9 && (g_pTileRegions[id].flags & 0xF) == (unsigned int)m_nPlayer;
}

// 0x00523960, 0x00524FA0
bool CWalkingNormal::Free(int tile) const
{
    if (tile < 0 || tile >= g_nMapSize * g_nMapSize)
        return false;
    if (m_nKind == 3) {
        for (int i = -1; i < 6; ++i) {
            int at = i < 0 ? tile : tile + DirectionIndexStep(i);

            if ((g_pBlocking[at] & 1) == 0 && g_pMovingLayer[at] != 0)
                return false;
        }
        return true;
    }
    return (g_pBlocking[tile] & 1) != 0 || g_pMovingLayer[tile] == 0;
}

// 0x005239D0, 0x00525070
unsigned int CWalkingNormal::RegionId(int tile) const
{
    if (m_nKind != 3)
        return g_pTileLayer[0][tile];
    unsigned int id = g_pTileLayer[1][tile];

    return id > 0x7FFF ? 0 : id;
}

// 0x005239A0, 0x00524EC0, 0x00525040
int CWalkingNormal::Sector(int tile) const
{
    const STileRegion &region = g_pTileRegions[RegionId(tile)];

    return (int)(m_nKind == 1 ? RegionEco(region) : RegionGround(region));
}

// 0x00525170: a wheeler on or next to a building's ground (walk flags 7
// with blocking bit 3) goes to the nearest tile of its sector with no
// building ground within two tiles; elsewhere it stands.
unsigned int CWalkingNormal::WanderCatapult(unsigned int position)
{
    const int edge = g_nMapSize;
    int x = (int)(position & 0xFFFF), y = (int)position >> 16;

    if ((unsigned int)(y - 1) >= (unsigned int)(edge - 2) || (unsigned int)(x - 1) >= (unsigned int)(edge - 2))
        return 8;
    int here = y * edge + x;

    if ((g_pWalkFlags[here] & 7) < 7) {
        bool near = false;

        for (int direction = 0; direction < 6 && !near; ++direction) {
            int tile = here + DirectionIndexStep(direction);

            near = (g_pBlocking[tile] & 8) != 0 && (g_pWalkFlags[tile] & 7) >= 7;
        }
        if (!near) {
            m_nOffTarget = -1;
            return 8;
        }
    }
    int sector = Sector(here);

    if ((m_nFlags & 0x20000) == 0)
        m_nOffTarget = -1;
    m_nFlags &= ~0x20000u;
    unsigned int off = (unsigned int)m_nOffTarget;

    if ((off & 0xFFFF) >= (unsigned int)edge || (unsigned int)((int)off >> 16) >= (unsigned int)edge) {
        m_nOffTarget = -1;
    } else {
        int tile = ((int)off >> 16) * edge + (int)(off & 0xFFFF);
        int its = Sector(tile);

        if ((g_pWalkFlags[tile] & 7) == 7 || its < 1 || its != sector)
            m_nOffTarget = -1;
    }
    if (m_nOffTarget < 0) {
        // the near spiral 0x005F8130, all 721 entries
        int dx, dy;

        for (int entry = 0;; ++entry) {
            if (!NearSpiralOffset(entry, dx, dy))
                return 8;
            unsigned int tx = (unsigned int)(x + dx), ty = (unsigned int)(y + dy);

            if (ty >= (unsigned int)edge || tx >= (unsigned int)edge)
                continue;
            int tile = (int)ty * edge + (int)tx;

            if (Sector(tile) != sector || (g_pWalkFlags[tile] & 7) >= 7 || !Free(tile))
                continue;
            bool building = false;

            // its entries 1-18 (0x00681E58)
            for (int ring = 1; ring <= 18 && !building; ++ring) {
                int rx = 0, ry = 0;

                NearSpiralOffset(ring, rx, ry);
                int at = tile + ry * edge + rx;
                building = (g_pBlocking[at] & 8) != 0 && (g_pWalkFlags[at] & 7) >= 7;
            }
            if (building)
                continue;
            m_nOffTarget = (int)(ty << 16 | tx);
            break;
        }
    }
    int direction = DirectionTo((m_nOffTarget & 0xFFFF) - x, (m_nOffTarget >> 16) - y);

    if (!Allowed(TileOf((int)position + kPositionStep[direction])))
        return 8;
    return (unsigned int)direction;
}

// 0x00524700
unsigned int CWalkingNormal::Wander(unsigned int position, unsigned int arg)
{
    if (m_nKind == 3)
        return WanderCatapult(position);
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

// 0x00523C90
void CWalkingNormal::GoalCheck(unsigned int position)
{
    int here = TileOf((int)position);
    int sector = Sector(here);

    if (sector == 0) {
        S4Log("CWalkingBase::GoalCheck: no sector at %d %d", (int)(position & 0xFFFF), (int)position >> 16);
        m_nState = 1;
        return;
    }
    if ((m_nFlags & 0x1000) == 0) {
        if ((int)position == m_nTarget) {
            m_nState = 3;
            return;
        }
        if ((m_nFlags & 0x40) == 0 && sector != Sector(m_nTargetTile))
            m_nState = 1;
        return;
    }
    if (TileDistance(position, (unsigned int)m_nTarget) < 2) {
        m_nState = 3;
        return;
    }
    if (sector == Sector(m_nTargetTile)) {
        m_nGoal = m_nTarget;
        return;
    }
    if (sector == Sector(TileOf(m_nGoal)))
        return;
    for (int direction = 0; direction < 6; ++direction) {
        if (sector == Sector(m_nTargetTile + DirectionIndexStep(direction))) {
            m_nGoal = kPositionStep[direction] + m_nTarget;
            return;
        }
    }
    m_nState = 1;
}

// 0x00523EA0
unsigned int CWalkingNormal::Walk(unsigned int position)
{
    if (m_nFirstTarget != m_nTarget)
        SetTarget(m_nFirstTarget, m_nFlags & 0xFFF43060u);
    if (m_nState < 0 || m_nState > 5) {
        m_nFlags &= 0xFFFDFFFFu;
        GoalCheck(position);
    }
    bool blockedOnce = false, plannedAgain = false, nearChecked = false;

    for (int loops = 0; loops < 0x20; ++loops) {
        switch (m_nState) {
        case 0:
            return Wander(position, 0) | 0x10;
        case 1:
            m_nState = 2;
            return kWalkFailed;
        case 2:
            return Wander(position, 0) | 0x50;
        case 3:
            if ((m_nFlags & 0x40000) != 0) {
                m_nState = 0;
                return 0x18;
            }
            m_nState = (m_nFlags & 0x4000) != 0 ? 4 : 5;
            return kWalkArrived;
        case 4:
            return kWalkArrived;
        case 5:
            return Wander(position, 0) | 0x30;
        case 6: {
            if (!nearChecked) {
                if (++m_nWaited > 0x10) {
                    m_nWaited = 0;
                    m_nState = 7;
                    return Wander(position, 0);
                }
                if (m_nWaited >= 3) {
                    // still waiting: near the target it may do, else plan again
                    m_nState = (m_nFlags & 0x2000) != 0 && TileDistance(position, (unsigned int)m_nTarget) < 4 ? 3 : 9;
                    break;
                }
                // the settler on the next tile wants this tile: plan around it
                if (TileDistance(position, m_nNext) == 1) {
                    int next = TileOf((int)m_nNext);

                    if ((g_pBlocking[next] & 1) == 0 && g_pMovingLayer[next] != 0) {
                        IEntity *entity = GetEntity(g_pMovingLayer[next]);

                        const CWalkingNormal *other = NULL;

                        // Port: the original reads +0x54 of any entity
                        // there; the settlers' and wheelers' walking.
                        if (entity != NULL && entity->m_nKind == 1)
                            other = static_cast<CSettler *>(entity)->m_pWalking;
                        else if (entity != NULL && entity->m_nKind == 4 && m_nKind == 3)
                            other = VehicleWalking(entity);
                        if (other != NULL && other->State() == 6 && other->NextTile() == position) {
                            m_nState = 9;
                            break;
                        }
                    }
                }
                nearChecked = true;
            }
            unsigned int direction;

            if (m_nNext == position) {
                m_nWaited = 0;
                if (m_local.count == 0) {
                    m_nState = 9;
                    break;
                }
                direction = m_local.direction[m_local.head];
                m_nNext = (unsigned int)kPositionStep[direction] + position;
                --m_local.count;
                m_local.head = (unsigned char)((m_local.head - 1) & 0xF);
            } else {
                if (TileDistance(position, m_nNext) != 1) {
                    m_nState = 9;
                    break;
                }
                direction = (unsigned int)DirectionTo((int)(m_nNext & 0xFFFF) - (int)(position & 0xFFFF),
                                                      ((int)m_nNext >> 16) - ((int)position >> 16));
            }
            if (Allowed(TileOf((int)m_nNext)))
                return direction;
            if (blockedOnce) {
                S4Log("CWalking::Walk: waypoint blocked");
                m_nState = 7;
            } else {
                blockedOnce = true;
                m_nState = 9;
            }
            break;
        }
        case 7:
            m_nState = 8;
            GoalCheck(position);
            break;
        case 8: {
            int found = FindPath((int)position, m_nGoal, m_way, m_nFlags);

            if (found == 0) {
                m_nState = 1;
                break;
            }
            if (found < 0 && (m_nFlags & 0x40) != 0) {
                m_nTarget = m_way.end;
                m_nGoal = m_way.end;
                m_nTargetTile = TileOf(m_way.end);
            }
            m_nWaypoint = m_way.ring[m_way.head];
            if (m_way.count > 0) {
                --m_way.count;
                m_way.head = (m_way.head - 1) & 0xF;
            }
            m_nState = 9;
            break;
        }
        case 9: {
            bool local = m_nWaypoint == m_nGoal;

            if (!local) {
                // waypoints whose region touches the settler's are skipped
                m_nState = 8;
                if (m_way.count != 0 && (m_way.count > 1 || m_way.overflow)) {
                    int here = TileOf((int)position);
                    int sector = Sector(here);
                    unsigned int region = RegionId(here);
                    int tile = TileOf(m_nWaypoint);
                    unsigned int regionWay = RegionId(tile);

                    while (Sector(tile) == sector) {
                        if (regionWay != region) {
                            const unsigned short *links = g_pTileRegions[regionWay].links;
                            int i = 0;

                            while (i < links[0] && links[i + 2] != region)
                                ++i;
                            if (i >= links[0]) {
                                local = true;
                                break;
                            }
                        }
                        m_nWaypoint = m_way.ring[m_way.head];
                        if (m_way.count > 0) {
                            --m_way.count;
                            m_way.head = (m_way.head - 1) & 0xF;
                        }
                        if (m_nWaypoint == m_nGoal) {
                            local = true;
                            break;
                        }
                        if (m_way.count < 1)
                            break;
                        tile = TileOf(m_nWaypoint);
                        regionWay = RegionId(tile);
                    }
                }
                if (!local)
                    break;
            }
            int to = m_nWaypoint == m_nGoal ? m_nTarget : m_nWaypoint;

            if (!WalkLocalPath(m_nKind, (int)position, to, m_local)) {
                if (plannedAgain) {
                    m_nState = 1;
                } else {
                    plannedAgain = true;
                    m_nState = 7;
                }
            } else {
                m_nNext = (unsigned int)kPositionStep[m_local.direction[m_local.head]] + position;
                --m_local.count;
                m_local.head = (unsigned char)((m_local.head - 1) & 0xF);
                m_nState = 6;
            }
            break;
        }
        default:
            m_nState = 1;
            break;
        }
    }
    m_nState = 7;
    return 8;
}
