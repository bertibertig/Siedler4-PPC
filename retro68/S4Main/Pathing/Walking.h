// S4_Main.exe: CWalkingNormal (class name from RTTI; vtable 0x005F93C8;
// file name inferred), a settler's way to its target (CSettler +0x54):
// SetTarget, then one Walk per step gives the direction of the next tile.
//
// The kinds: 0 CWalkingNormal (soldiers), 1 CWalkingEco (workers, vtable
// 0x005F9414), 3 CWalkingCatapult (the wheelers, vtable 0x005F9460: tile
// layer 1, the vehicle's seven tiles).
//
// Port: the followers of a leader (+0xB4-+0xBC, 0x00523B20) and kind 4
// (ships) are not in yet.
#ifndef S4MAIN_PATHING_WALKING_H
#define S4MAIN_PATHING_WALKING_H

// Walk's results besides a direction 0-5.
enum {
    kWalkArrived = 0x28,               // at the target (bit 0x20)
    kWalkFailed = 0x48,                // no target or no way (bit 0x40)
    kWalkDone = 0x70,                  // the bits that end a walk
};

// +0x48: the waypoints FindPath finds. The last one pushed comes first.
struct SWaypoints {
    int end;                           // +0x00: the end of the way, -1 none
    int cost;                          // +0x04
    int total;                         // +0x08: pushed
    int count;                         // +0x0C: left, up to 16
    int head;                          // +0x10
    int ring[16];                      // +0x14
    bool overflow;                     // +0x54: the last push had room
};

// +0xA0: the local search's steps.
struct SLocalWay {
    unsigned char count;
    unsigned char head;
    unsigned char direction[16];
};

class CWalkingNormal {
public:
    // 0x005257F0: kind 0 (vtable 0x005F93C8) for soldiers, it goes
    // anywhere; kind 1 (vtable 0x005F9414) for workers, within player's
    // land; kind 3 (0x00524F00) for the wheelers, the player unused.
    CWalkingNormal(int kind, int player);
    // +0x08 (0x00523A20): the target tile (y << 16 | x, -1 none) and the
    // walk's flags.
    void SetTarget(int target, unsigned int flags);
    // +0x0C (0x00523EA0): the direction from position to the next tile
    // of the way, or a result.
    unsigned int Walk(unsigned int position);
    // +0x2C
    int GetTarget() const { return m_nTarget; }
    // +0x14 (0x00523940, 0x00524E80, 0x00524F80): the settler may go on
    // tile.
    bool Allowed(int tile) const;
    // +0x18 (0x00523960, 0x00524FA0): no settler on tile (kind 3: on the
    // tile and its six around).
    bool Free(int tile) const;
    // +0x10 (0x00524700, 0x00525170): without a way: a neighbour to step
    // to, or 8.
    unsigned int Wander(unsigned int position, unsigned int arg);
    int Kind() const { return m_nKind; }

    // Walk's state: 6 walks to the next tile.
    int State() const { return m_nState; }
    unsigned int NextTile() const { return m_nNext; }

private:
    // +0x1C: the tile's sector for the walking's kind.
    int Sector(int tile) const;
    // +0x40 (0x005239D0, 0x00525070): the tile's region id on the
    // walking's layer.
    unsigned int RegionId(int tile) const;
    // +0x10 of kind 3 (0x00525170): off a building's ground only.
    unsigned int WanderCatapult(unsigned int position);
    // 0x00523C90
    void GoalCheck(unsigned int position);

    int m_nKind;
    int m_nPlayer;
    int m_nState;                      // +0x08
    unsigned int m_nLast;              // +0x0C: the last direction Wander chose
    int m_nTarget;                     // +0x10
    int m_nGoal;                       // +0x14: the target, or the tile next to it reached
    int m_nFirstTarget;                // +0x18
    int m_nOffTarget;                  // +0x1C: Wander's way off blocked ground
    int m_nTargetTile;                 // +0x20
    int m_nWaited;                     // +0x24
    unsigned int m_nNext;              // +0x28: the next tile
    int m_nWaypoint;                   // +0x2C
    unsigned int m_nFlags;             // +0x30
    unsigned int m_nBaseFlags;         // +0x34
    SWaypoints m_way;                  // +0x48
    SLocalWay m_local;                 // +0xA0
};

// Hex distance in steps between two tiles (y << 16 | x).
int TileDistance(unsigned int from, unsigned int to);

// AStarTiling.cpp. 0x00518730: the waypoints from start to goal over the
// regions: 1 found, 0 none, -1 with flag 0x40 as far as it goes.
int FindPath(int start, int goal, SWaypoints &out, unsigned int flags);
// 0x005194B0: the steps from start to target (less than 64 tiles apart); kind
// as CWalkingNormal's.
bool LocalPath(int kind, int start, int target, SLocalWay &way);
void AStarTilingInit();
// Port: the search's buffers, released at the end of a map.
void AStarTilingShutdown();

#endif
