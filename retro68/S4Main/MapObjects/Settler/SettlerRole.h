// S4_Main.exe: ISettlerRole (class name from RTTI; vtable 0x005C67A8; file
// name inferred), the job logic of a settler (CSettler +0x64): its goals,
// its state and its animation. The roles derived from
// ISelectableSettlerRole take the player's orders (CSoldierRole,
// SoldierRole.h, CPioneerRole, PioneerRole.h; the other specialists are
// not reconstructed yet); the workers
// are in CarrierRole.h and WorkerRoles.h, a tower's in TowerRoles.h.
#ifndef S4MAIN_MAPOBJECTS_SETTLER_SETTLERROLE_H
#define S4MAIN_MAPOBJECTS_SETTLER_SETTLERROLE_H

#include "MapObjects/MapObjectMgr.h"

class CSettler;

// The role's slots (the argument of its +0x50, 0x004465E0).
enum { kRoleSlotPile = 2 };

// A goal (0x1C bytes, vtable 0x005C3018; the job lists, JobInfo.h, and the
// soldiers' orders; the settler points at its list +0x58 and the current
// one +0x5C). type is a CEntityTask value (JobInfo.cpp).
struct SSettlerGoal {
    unsigned char type;                // +0x04: 7-9 walk, 0x10 work, 0x11 wait, ...
    unsigned char entity;              // +0x05: a good (into role +0x0B)
    signed char direction;             // +0x06: < 0 keeps the settler's
    signed char stepTicks;             // +0x07
    unsigned char frames;              // +0x08: the job's pictures
    unsigned short x, y;               // +0x0A, +0x0C (0x11: the order's flags in x)
    unsigned short job;                // +0x0E
    unsigned short target;             // +0x10: an entity (into role +0x22)
    unsigned char shown;               // +0x14
    unsigned char frameZero;           // +0x15: start at picture 0 (else the last)
};

// The role kinds (the byte at 0x0072E148 per tribe and settler type, from
// SettlerValues.xml <role>; the names' values from the registration at
// 0x00493E00; 0x00455E70 makes the role of the kind).
enum {
    kRoleCarrier = 1, kRoleDigger = 2, kRoleBuilder = 3, kRoleHouseWorker = 4, kRoleFreeWorker = 5,
    kRoleSoldier = 7, kRoleHunter = 8, kRolePriest = 9, kRolePioneer = 11, kRoleGeologist = 0xC, kRoleSquadLeader = 0x17,
};

class ISettlerRole {
public:
    ISettlerRole();
    virtual ~ISettlerRole() {}
    // +0x10 (0x00458F20): one step of a walk.
    virtual void UpdateWalk(CSettler &settler);
    // +0x14: the settler's walking (+0x54).
    virtual void MakeWalking(CSettler &) {}
    // +0x18 (0x00458C10): the settler's logic update; in state 0x11 it
    // stands around, stepping aside when the others want to pass.
    virtual void LogicUpdate(CSettler &settler);
    // +0x1C: the role's own update.
    virtual void Update(CSettler &) {}
    // +0x20: the role's animation (UpdateJob) for m_nTicks.
    virtual void UpdateJob(CSettler &) {}
    // +0x24: on to the next goal.
    virtual void NextGoal(CSettler &) {}
    // +0x28: starts the settler's current goal.
    virtual void StartGoal(CSettler &) {}
    // +0x2C: the role of a new settler.
    virtual void Init(CSettler &) {}
    // +0x30: the building the settler belongs to.
    virtual void SetHome(unsigned short id) { m_nHome = id; }
    // +0x38: turns an event into goals.
    virtual void ConvertEventIntoGoal(CSettler &, const SEntityEvent &) {}
    // +0x40 (0x00459470): the goals are given up: the type's default list.
    virtual void Abort(CSettler &settler);
    // +0x50 (0x00459410): an entity for the role's slot (kRoleSlotPile, 0 the
    // home building), 0 clears it.
    virtual void SetSlot(int slot, unsigned short id)
    {
        if (slot == 0)
            m_nHome = id;
    }
    // 0x00459470, the part the digger and the builder use: the home lets
    // the settler go, its walk's target mark goes, a settler without a
    // class is listed in its sector again and takes its type's default list.
    // True when it fled instead (not in yet). Not yet: the slots 1-4
    // (0x00459790), the flight from land of another player (0x00449C20).
    bool LeaveWork(CSettler &settler);
    // +0x78 (0x00459630): the farthest tile of ring around the settler in its
    // sector that nothing blocks (& 0x77) becomes m_nOrigin; false none.
    bool FindFreeTile(CSettler &settler, int ring);
    // +0x7C (0x00459750): without a home the goals are given up.
    bool CheckHome(CSettler &settler);
    // 0x00452F40 (ISelectableSettlerRole, the pioneers and priests): a
    // walk goal (7) to the destination; false for the other goals.
    bool StartWalkGoal(CSettler &settler);
    // 0x00458FE0: from here to the tile position.
    void SetDestination(CSettler &settler, unsigned int position);
    // 0x00451650 / 0x00445FE0 event 0x18: to the vehicle's unload tile with
    // the type's CHECKIN list (flag 0x100000); false when the vehicle has
    // none or is not on the map.
    bool IntoVehicle(CSettler &settler, unsigned int vehicle);
    // +0x70 (0x00459870): the type a carrier will change to, 0 none.
    virtual int WorkerType() const { return 0; }
    // +0x74: the type a carrier will change to.
    virtual bool SetWorkerType(int) { return false; }
    // 0x00458CE0: the picture's state up to the current tick (called by
    // the settler's GetGfxInfo). Not yet: the job's sounds (0x00474310,
    // 0x004F35F0; they draw the CRT's rand(), not the logic's).
    void Animate(CSettler &settler);
    // 0x00459020: the settler and the role take the goal's state. Not
    // yet: the goal's trigger for the home building (0x0042A3C0).
    void TakeGoal(CSettler &settler, const SSettlerGoal &goal);

    unsigned char m_nState;            // +0x04
    unsigned char m_nResult;           // +0x05: the last step's result
    signed char m_nStepTicks;          // +0x06
    unsigned char m_nFrames;           // +0x07
    unsigned short m_nTicks;           // +0x08: ticks since the last picture
    unsigned char m_nFrameZero;        // +0x0A
    unsigned char m_nGood;             // +0x0B: a goal's entity
    unsigned short m_nX, m_nY;         // +0x0E, +0x10: the goal's tile
    unsigned short m_nSelf;            // +0x12: the settler's id
    unsigned int m_nDestination;       // +0x18
    unsigned int m_nOrigin;            // +0x1C
    unsigned short m_nHome;            // +0x20
    unsigned short m_nTarget;          // +0x22
};

// 0x00455E70's choice: the role kind of settler type for tribe (-1 when
// SettlerValues.xml has none).
int SettlerRoleKind(int tribe, int type);
// The byte at 0x0072E14D per tribe and settler type: the good the type
// needs as its tool (SettlerValues.xml <tool>), 0 none.
int SettlerTool(int tribe, int type);
// The byte at 0x0072E14E per tribe and settler type: the plant the type
// sows (SettlerValues.xml <other>: 0 vine, 1 agave, 2 tree, 3 grain, 4
// mushroom, 5 sunflower, 6 hive), 0xFF none.
int SettlerPlant(int tribe, int type);
// The word list at 0x0072E164 per tribe and settler type: the job list of
// the type's <animList> at index, 0 none.
int SettlerAnimList(int tribe, int type, int index);
// The search object at 0x0072E154 per tribe and settler type: the type
// (SEARCH_..., the index of 0x00438860's table) of its <searchType> at
// index, -1 none.
int SettlerSearch(int tribe, int type, int index);
// Port: SettlerValues.xml for SettlerRoleKind (the original reads it with
// the other settler values at the game's start).
void LoadSettlerValues();

#endif
