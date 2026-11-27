// S4_Main.exe: CSettler (class name from RTTI and its trace; vtable
// 0x005C8238) and CSettlerMgr (MapObjects\Settler\SettlerMgr.cpp, from an
// assert string). Reconstructed so far: the settlers of the map's chunk 7
// at their places with their job lists (JobInfo.h), their logic update and
// events, the steps and the roles of SoldierRole.h, CarrierRole.h,
// WorkerRoles.h and TowerRoles.h.
//
// Not yet: the other roles (+0x64: the job logic, working), the settlers' icons and carried goods, the vehicles of chunk 7 (types
// 200 and up, 0x0046BD00), the add-on's special pictures (0x004540A0's
// other branches).
#ifndef S4MAIN_MAPOBJECTS_SETTLER_SETTLER_H
#define S4MAIN_MAPOBJECTS_SETTLER_SETTLER_H

#include <deque>

#include "MapObjects/MapObjectMgr.h"

#include "MapObjects/Settler/JobInfo.h"

class CWalkingNormal;
class ISettlerRole;

class CSettler : public IEntity {
public:
    // 0x00453180; the settler takes over role (the role's walking, its
    // Init and the type's job list follow).
    CSettler(int x, int y, int type, int player, int id, ISettlerRole *role);
    // 0x004534D0: a building's door (type 0x45), no direction and no
    // walking.
    CSettler(int x, int y, int player, int id, ISettlerRole *role);
    ~CSettler();
    SGfxObjectInfo *GetGfxInfo();      // 0x004540A0
    void LogicUpdate();                // 0x00454510
    // vtable +0x10 (0x004539D0), from KillEntity: off the map and its logic
    // update, out of the settler manager.
    void OnKilled();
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
    // 0x00453FB0: the settler goes on with the job list at list index
    // index, from its first goal.
    void SetJob(const SSettlerGoalList *list, int index);
    // 0x00454010: the type's default list.
    void AssignJob();
    // 0x00453AF0: role instead of the current one, with its walking and
    // Init (not while the current role is running).
    void ReplaceRole(ISettlerRole *role);
    // 0x00453C50: the settler becomes type: with a new role, its default
    // list when assign, into its sector's list when list. Not yet: +0x21.
    void ChangeType(int type, bool assign, bool list);
    // 0x00479FF0: the step's progress down by amount (0xFF counts as 256).
    void ProgressDown(unsigned int amount);
    const SSettlerGoal &CurrentGoal() const { return (*m_pGoals)[m_nGoal]; }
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
    unsigned short m_nListIndex;       // +0x48
    CWalkingNormal *m_pWalking;        // +0x54
    const SSettlerGoalList *m_pGoals;  // +0x58
    unsigned int m_nGoal;              // +0x5C
    ISettlerRole *m_pRole;             // +0x64
    // the role's (+0x64) place in a building, +0x24 / +0x28
    float m_fInsideX, m_fInsideY;
};

// 0x004551D0: a new settler of type for player at (x, y); its id or 0.
int AddSettler(int x, int y, int player, int type);
// Port: the settler manager's state for a new game (its constructor).
void SettlerMgrInit();
// 0x00455740 / 0x004557C0: the settlers with a class (the soldiers) per
// player and type, linked through +0x28/+0x2A; flag 0x40000000 while
// listed. 0x00455720: the list's first settler, 0 none.
void ListSoldier(CSettler *settler);
void UnlistSoldier(CSettler *settler);
unsigned int SoldierListHead(int player, int type);
// 0x004558E0: calls the nearest free soldier of type within radius to the
// building (Link, event 1); its id or 0. 0x00455B50: the same for the
// soldier of class at the building's door.
unsigned int CallSoldier(unsigned short building, int type, unsigned int radius);
unsigned int CallDoorSoldier(unsigned short building, int settlerClass);
// 0x00455E70, the roles reconstructed so far; NULL for the others. It may
// draw from the random generator (the carrier's constructor).
ISettlerRole *MakeSettlerRole(int tribe, int type);
// 0x00455660: settler id onto the free tile nearest (x, y) (the first 1000
// of the spiral: no moving entity, a ground sector), with its type's job
// list; false when there is none.
bool PlaceSettlerNear(unsigned int id, int x, int y);
// 0x00455CD0: the nearest free settler of type into the vehicle (event
// 0x18); its id or 0.
int CallSettlerToVehicle(unsigned short vehicleId, int type);
// 0x00455570: a killed settler leaves the settler manager.
void RemoveSettler(CSettler *settler);
// The player's settlers per type (0x0072CDD8, the manager's +0x988):
// 0x00455860 one more, 0x004558A0 one less (not below 0).
void PlayerSettlerAdded(int player, int type);
void PlayerSettlerRemoved(int player, int type);
int PlayerSettlers(int player, int type);
// 0x00455420: a building's door at (x, y); its id or 0.
int AddDoor(int x, int y, int player);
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
// The player's team (0x008076DC[player], inferred). Port: the game
// settings' team of the player's slot; the player itself without them.
int PlayerTeam(int player);

#endif
