// S4_Main.exe: the settlers a military building keeps: CDoorRole (vtable
// 0x005C6EA4, 0x2C bytes, a door is a hidden settler of type 0x45) and
// CTowerSoldierRole (vtable 0x005C9A1C, constructor 0x0045E820, 0x34
// bytes; class and file names inferred).
//
// Not yet: the door's health regeneration (+0x18, 0x00449AE0), the tower
// soldiers' enemy search (0x0045F230, 0x0045F320: no enemies are found) and
// shots (state 0x10, 0x00454040), leaving the tower (0x0045EF30).
#ifndef S4MAIN_MAPOBJECTS_SETTLER_TOWERROLES_H
#define S4MAIN_MAPOBJECTS_SETTLER_TOWERROLES_H

#include "MapObjects/Settler/SettlerRole.h"

class CDoorRole : public ISettlerRole {
public:
    void LogicUpdate(CSettler &) {}
    void Init(CSettler &settler);                  // +0x2C, 0x00449A90
};

class CTowerSoldierRole : public ISettlerRole {
public:
    CTowerSoldierRole();
    void MakeWalking(CSettler &settler);           // +0x14, 0x0045EA90
    void LogicUpdate(CSettler &settler);           // +0x18, 0x0045EB00
    void StartGoal(CSettler &settler);             // +0x28, 0x0045EAC0
    void Init(CSettler &settler);                  // +0x2C, 0x0045EA70
    // 0x0045F540: place in the building; kind 0 at its foot, 1 or 2 on top,
    // 3 before the door.
    void SetPlace(int place, int kind, int direction);

    unsigned char m_nPlace;            // +0x2C
    unsigned char m_nPlaceKind;        // +0x2D
    unsigned char m_nPlaceDirection;   // +0x2E
    unsigned int m_nPlaceTick;         // +0x30: kind 3's start
};

#endif
