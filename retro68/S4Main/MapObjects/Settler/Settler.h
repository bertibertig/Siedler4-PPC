// S4_Main.exe: CSettler (class name from RTTI and its trace; vtable
// 0x005C8238) and CSettlerMgr (MapObjects\Settler\SettlerMgr.cpp, from an
// assert string). Reconstructed so far: the settlers of the map's chunk 7
// at their places with their first job's picture, their logic update and
// events, the steps and the soldiers' role (SoldierRole.h).
//
// Not yet: the other roles (+0x64: the job logic, working), the settlers' icons and carried goods, the vehicles of chunk 7 (types
// 200 and up, 0x0046BD00), the add-on's special pictures (0x004540A0's
// other branches).
#ifndef S4MAIN_MAPOBJECTS_SETTLER_SETTLER_H
#define S4MAIN_MAPOBJECTS_SETTLER_SETTLER_H

#include <deque>

#include "MapObjects/MapObjectMgr.h"

class CWalkingNormal;
class ISettlerRole;

class CSettler : public IEntity {
public:
    // 0x00453180
    CSettler(int x, int y, int type, int player, int id);
    ~CSettler();
    SGfxObjectInfo *GetGfxInfo();      // 0x004540A0
    void LogicUpdate();                // 0x00454510
    void SetEvent(const SEntityEvent &event);  // 0x00471130
    // 0x00470CD0: the queued events to the role; true when the last one
    // was not taken (the role's update is skipped then).
    bool ProcessEvents();
    // 0x00454590: one step in direction (the low 4 bits of a walk's
    // result); the result, with 0x88 when the tile is not free.
    unsigned int Step(unsigned int direction);
    // 0x00454550: the walking's next direction and the step.
    unsigned int WalkStep();
    // 0x00470C70: the next logic update in ticks.
    void Schedule(int ticks);
    // 0x004544B0: the picture of a settler inside a building (a soldier
    // in its tower) at its place there.
    void GetInsideGfxInfo(SGfxObjectPart *part);

    unsigned char m_nOwner;            // +0x20: player << 4 | tribe
    unsigned char m_nFrame;            // +0x24
    unsigned short m_nJob;             // +0x26
    unsigned int m_nAnimTick;          // +0x2C: the tick of the picture's state
    std::deque<SEntityEvent> m_events; // +0x38
    unsigned char m_nDirection;        // +0x44: 0-5
    unsigned char m_nProgress;         // +0x45: 0xFF at a step's start, down to 0
    unsigned char m_nAction;           // +0x46
    CWalkingNormal *m_pWalking;        // +0x54
    ISettlerRole *m_pRole;             // +0x64
    // the role's (+0x64) place in a building, +0x24 / +0x28
    float m_fInsideX, m_fInsideY;
};

// 0x004551D0: a new settler of type for player at (x, y); its id or 0.
int AddSettler(int x, int y, int player, int type);
// 0x00455370: count settlers on the free tiles nearest (x, y).
void AddSettlersAround(int x, int y, int player, int type, int count);
// 0x00457220: the settlers of the map's chunk 7 (6 bytes each: x, y,
// type, player).
void LoadSettlers(const unsigned char *chunk, unsigned int size);

// The players' tribe and colour (the player table 0x007D19B4, 0x30 bytes
// per player: +0x00 tribe, +0x10 colour). Port: from the game settings,
// player n is slot n - 1 and has colour n - 1 (s4ref, Tutorial 1:
// player 1 is tribe 0, colour 0).
int PlayerTribe(int player);
// 0x0072E0B4[type]: the settler type's class (also in the low bits of a
// settler's flags).
int SettlerClass(int type);
int PlayerColour(int player);
// The player takes part in the game (0x008076DC[player] > 0 in the
// original; that table is not identified yet). Port: player 1-8 within
// the game's slots.
bool PlayerExists(int player);

#endif
