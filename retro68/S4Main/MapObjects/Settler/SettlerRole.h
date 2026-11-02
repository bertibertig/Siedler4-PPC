// S4_Main.exe: ISettlerRole (class name from RTTI; vtable 0x005C67A8; file
// name inferred), the job logic of a settler (CSettler +0x64): its goals,
// its state and its animation. The roles derived from
// ISelectableSettlerRole take the player's orders (CSoldierRole,
// SoldierRole.h; the specialists are not reconstructed yet).
#ifndef S4MAIN_MAPOBJECTS_SETTLER_SETTLERROLE_H
#define S4MAIN_MAPOBJECTS_SETTLER_SETTLERROLE_H

#include "MapObjects/MapObjectMgr.h"

class CSettler;

// A goal (0x1C bytes, vtable 0x005C3018; the roles keep a list of them,
// the settler points at the list +0x58 and the current one +0x5C).
struct SSettlerGoal {
    unsigned char type;                // +0x04: 7-9 walk, 0x11 wait, ...
    signed char direction;             // +0x06: < 0 keeps the settler's
    signed char stepTicks;             // +0x07
    unsigned char frames;              // +0x08: the job's pictures
    unsigned short x, y;               // +0x0A, +0x0C (0x11: the order's flags in x)
    unsigned short job;                // +0x0E
    unsigned char shown;               // +0x14
    unsigned char frameZero;           // +0x15: start at picture 0 (else the last)
};

// The role kinds (the byte at 0x0072E148 per tribe and settler type, from
// SettlerValues.xml <role>; the names' values from the registration at
// 0x00493E00: CARRIER_ROLE 1 ... SQUAD_LEADER_ROLE 0x17; 0x00455E70 makes
// the role of the kind).
enum { kRoleSoldier = 7, kRoleSquadLeader = 0x17 };

class ISettlerRole {
public:
    ISettlerRole();
    virtual ~ISettlerRole() {}
    // +0x18 (0x00458C10): the settler's logic update.
    virtual void LogicUpdate(CSettler &settler);
    // +0x1C: the role's own update.
    virtual void Update(CSettler &settler) = 0;
    // +0x20: the role's animation (UpdateJob) for m_nTicks.
    virtual void UpdateJob(CSettler &settler) = 0;
    // +0x38: turns an event into goals.
    virtual void ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event) = 0;
    // 0x00458CE0: the picture's state up to the current tick (called by
    // the settler's GetGfxInfo).
    void Animate(CSettler &settler);
    // 0x00459020: the settler and the role take the goal's state.
    void TakeGoal(CSettler &settler, const SSettlerGoal &goal);

    unsigned char m_nState;            // +0x04
    unsigned char m_nResult;           // +0x05: the last step's result
    signed char m_nStepTicks;          // +0x06
    unsigned char m_nFrames;           // +0x07
    unsigned short m_nTicks;           // +0x08: ticks since the last picture
    unsigned char m_nFrameZero;        // +0x0A
    unsigned short m_nX, m_nY;         // +0x0E, +0x10: the goal's tile
};

// 0x00455E70's choice: the role kind of settler type for tribe (-1 when
// SettlerValues.xml has none).
int SettlerRoleKind(int tribe, int type);
// Port: SettlerValues.xml for SettlerRoleKind (the original reads it with
// the other settler values at the game's start).
void LoadSettlerValues();

#endif
