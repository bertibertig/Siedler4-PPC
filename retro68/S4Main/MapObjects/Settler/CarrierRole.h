// S4_Main.exe: CCarrierRole (vtable 0x005C6904, constructor 0x004450E0,
// 0x38 bytes; class and file names inferred from the role kind). So far a
// carrier without work: it stands, steps aside and now and then plays one
// of its idle jobs.
//
// So far also: fetching a tool from a pile and changing the job (event
// 0x15, list 0x97, goals 0x12, 0x16, 0x1A); a transport from pile to pile
// (event 0x0A, JOB_CARRIER_TRANSPORT_GOOD 0x98: goals 0x12, 0x16, 0x13, 0x15).
//
// Not yet: the other transports (goals 0x0A, 0x14, 0x17, 0x18, 0x26, events
// 0x0B, 0x18, 0x19, 0x1A: storages, vehicles, building sites), the tile
// marks, flags 0x20000, the strike, the settlers' places in a building.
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
    void ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event);  // +0x38, 0x00445FE0
    void Abort(CSettler &settler);                 // +0x40, 0x00445E80
    void ChangeToWorker(CSettler &settler, bool list);
    void GoBack(CSettler &settler);                // 0x00445DF0
    void SetSlot(int slot, unsigned short id);     // +0x50, 0x004465E0
    int WorkerType() const { return m_nWorkerType; }  // +0x70, 0x004466B0
    bool SetWorkerType(int type);                  // +0x74, 0x004466A0

    unsigned short m_nPile;            // +0x14: the pile it takes from
    unsigned char m_nCarried;          // +0x2C: the good it carries
    unsigned char m_nWorkerType;       // +0x2D: the type it will change to
    unsigned short m_nTarget;          // +0x2E: the pile it brings the good to
    unsigned short m_nIdleTimer;       // +0x34
    unsigned short m_nIdleAfter;       // +0x36
};

#endif
