// S4_Main.exe: CCarrierRole (vtable 0x005C6904, constructor 0x004450E0,
// 0x38 bytes; class and file names inferred from the role kind). So far a
// carrier without work: it stands, steps aside and now and then plays one
// of its idle jobs.
//
// Not yet: the transports (goals 0x0A, 0x12-0x18, 0x1A, 0x26, 0x27, the
// economy that gives them), the tile marks, flags 0x20000 and the strike.
#ifndef S4MAIN_MAPOBJECTS_SETTLER_CARRIERROLE_H
#define S4MAIN_MAPOBJECTS_SETTLER_CARRIERROLE_H

#include "MapObjects/Settler/SettlerRole.h"

class CCarrierRole : public ISettlerRole {
public:
    CCarrierRole();                                // 0x004450E0
    void MakeWalking(CSettler &settler);           // +0x14, 0x004454E0
    void LogicUpdate(CSettler &settler);           // +0x18, 0x00445510
    void Update(CSettler &settler);                // +0x1C, 0x004455F0
    void NextGoal(CSettler &settler);              // +0x24, 0x00445DC0
    void StartGoal(CSettler &settler);             // +0x28, 0x00445880
    void Init(CSettler &settler);                  // +0x2C, 0x00445450

    unsigned short m_nIdleTimer;       // +0x34
    unsigned short m_nIdleAfter;       // +0x36
};

#endif
