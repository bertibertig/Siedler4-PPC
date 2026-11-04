// S4_Main.exe: CWalkingNormal (class name from RTTI; vtable 0x005F93C8;
// file name inferred), a settler's way to its target (CSettler +0x54):
// SetTarget, then one Walk per step gives the direction of the next tile.
//
// Port stand-in: the original plans with Pathing/TilesAndLinks.cpp
// (AStarTiling::FindPath 0x00518730 over the map's sectors and links) and
// a local A* of up to 16 steps (CAStar64Normal, 0x005194B0); neither is
// reconstructed yet. The port searches the hex grid directly (A* over the
// tiles without blocking bit 0), keeps the way and plans again when it is
// blocked. The results keep the original's encoding. The rest of the
// original's states (no target: the settler stands and steps aside,
// 0x00524700) are reconstructed; the sectors there are approximated: the
// original's regions are not in the port, the owner of the tile (kind 1)
// or the ground (kind 0) stands in for them.
#ifndef S4MAIN_PATHING_WALKING_H
#define S4MAIN_PATHING_WALKING_H

#include <vector>

// Walk's results besides a direction 0-5.
enum {
    kWalkArrived = 0x28,               // at the target (bit 0x20)
    kWalkFailed = 0x48,                // no target or no way (bit 0x40)
    kWalkDone = 0x70,                  // the bits that end a walk
};

class CWalkingNormal {
public:
    // 0x005257F0: kind 0 (vtable 0x005F93C8) for soldiers, it goes
    // anywhere; kind 1 (vtable 0x005F9414) for workers, within player's
    // land.
    CWalkingNormal(int kind, int player);
    // +0x08 (0x00523A20): the target tile (y << 16 | x, -1 none) and the
    // walk's flags.
    void SetTarget(int target, unsigned int flags);
    // +0x0C (0x00523EA0): the direction from position to the next tile
    // of the way, or a result.
    unsigned int Walk(unsigned int position);
    // +0x2C
    int GetTarget() const { return m_nTarget; }
    // +0x14 (0x00523940, 0x00524E80): the settler may go on tile.
    bool Allowed(int tile) const;
    // +0x18 (0x00523960): no settler on tile.
    bool Free(int tile) const;
    // +0x10 (0x00524700): without a way: a neighbour to step to, or 8.
    unsigned int Wander(unsigned int position, unsigned int arg);

private:
    bool Plan(int from, bool avoidSettlers);
    // +0x1C: the tile's sector for the walking's kind.
    int Sector(int tile) const;
    unsigned int Arrived();

    int m_nKind;
    int m_nPlayer;
    int m_nState;                      // +0x08
    unsigned int m_nLast;              // +0x0C: the last direction Wander chose
    int m_nTarget;                     // +0x10
    int m_nOffTarget;                  // +0x1C: Wander's way off blocked ground
    unsigned int m_nFlags;             // +0x30
    std::vector<unsigned char> m_way;  // the directions, the last first
    int m_nNext;                       // the tile the way expects the settler on
    int m_nBlocked;                    // steps blocked by other settlers in a row
};

// Hex distance in steps between two tiles (y << 16 | x).
int TileDistance(unsigned int from, unsigned int to);
// Port: the search's buffers, released at the end of a map.
void WalkingShutdown();

#endif
