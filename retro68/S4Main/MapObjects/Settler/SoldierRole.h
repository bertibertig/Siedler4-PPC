// S4_Main.exe: CSoldierRole (class name from RTTI; vtable 0x005C967C,
// constructor 0x0045B200, 100 bytes; file name inferred) and its
// CWarriorBehavior (+0x30, vtable 0x005C9664): the role of the swordsmen,
// bowmen, spear/blowgun warriors and medics, and for now of the squad
// leader (CSquadLeaderRole derives from it). Reconstructed so far: the
// player's order to walk (event 0x11), the walk, and a military
// building's call (event 1): to its door and in.
//
// Not yet: fighting (the enemy search of CWarriorBehavior, states 0x10 and
// 0x22, 0x0045B8C0's attack branch), a tower or a ship at an order's
// target (0x00454700, 0x00452E80), patrols (goal 0x11 with
// flags bit 0), healing (types 0x23-0x25), CSquadLeaderRole's own parts.
#ifndef S4MAIN_MAPOBJECTS_SETTLER_SOLDIERROLE_H
#define S4MAIN_MAPOBJECTS_SETTLER_SOLDIERROLE_H

#include <deque>

#include "MapObjects/Settler/SettlerRole.h"

class CSoldierRole;

// CWarriorBehavior: walking to a target with the look-out for enemies on
// the way.
class CWarriorBehavior {
public:
    CWarriorBehavior();
    // vtable +0x00 (0x0047B350): the target and the walk's mode (flags
    // 0x700000: 0x100000 an order, 0x200000 an order to stand, 0x500000
    // ...); without a mode no target.
    void SetTarget(CSoldierRole &role, CSettler &settler, int target, unsigned int flags);
    // 0x0047B780: the behavior's update at tick.
    void Update(CSoldierRole &role, CSettler &settler, unsigned int tick);

    unsigned char m_nMode;             // +0x08: 0/1 walk, 4 walk to stand, 8 arrived
    unsigned char m_nFlags;            // +0x09
    unsigned short m_nEnemy;           // +0x0A
    int m_nTarget;                     // +0x0C
    unsigned int m_nWalkFlags;         // +0x10
    unsigned int m_nNextSearch;        // +0x14: the tick of the next enemy search
};

class CSoldierRole : public ISettlerRole {
public:
    CSoldierRole();
    void MakeWalking(CSettler &settler);                                     // +0x14, 0x0045CFF0
    void Init(CSettler &settler);                                            // +0x2C, 0x0045B7D0
    void Update(CSettler &settler);                                          // +0x1C, 0x0045B8C0
    void UpdateJob(CSettler &settler);                                       // +0x20, 0x0045BE40
    void ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event); // +0x38, 0x0045C600
    // +0x24 (0x0045C550): on to the next goal.
    void NextGoal(CSettler &settler);
    // 0x0045CCD0: to building id's door and into it.
    void GoToBuilding(CSettler &settler, unsigned short id);
    // +0x28 (0x0045C1E0): starts the current goal.
    void StartGoal(CSettler &settler);
    // 0x0045BF10: walk to (x, y) with the order's flags (bit 1: after the
    // current goals, bit 2: to stand, bit 3: ...); true when it started.
    bool WalkTo(CSettler &settler, int x, int y, unsigned int flags);
    // 0x0045CC70: the step's result: the next update after the step's
    // ticks, or the next tick without a step.
    void StepDone(CSettler &settler, unsigned int result);
    // CWarriorBehavior vtable +0x04 (0x0045CD60): one step on the way.
    unsigned int Step(CSettler &settler);
    // CWarriorBehavior vtable +0x10 (0x0045CF80): arrived.
    void Arrived(CSettler &settler);

    CWarriorBehavior m_behavior;       // +0x30
    bool m_bRestart;                   // +0x50: start the current goal again
    std::deque<SSettlerGoal> m_goals;  // +0x54, count +0x5C
    unsigned int m_nCurrent;           // the settler's +0x5C: index into m_goals
};

#endif
