// S4_Main.exe: CCarrierRole (CarrierRole.h; file name inferred).

#include "win32.h"
#include "MapObjects/Settler/CarrierRole.h"
#include "MapObjects/Settler/Settler.h"
#include "Pathing/Walking.h"

CCarrierRole::CCarrierRole()
    : m_nIdleTimer(0), m_nIdleAfter((unsigned short)(g_gameLogic.Random() % 300 + 300))
{
}

// 0x00445450. Not yet: the sector's carrier count.
void CCarrierRole::Init(CSettler &settler)
{
    m_nSelf = settler.m_nId;
    settler.m_nFlags &= 0xFFFCDDFF;
}

void CCarrierRole::MakeWalking(CSettler &settler)
{
    settler.m_pWalking = new CWalkingNormal(1, settler.m_nOwner >> 4);
    settler.m_pWalking->SetTarget(-1, 0);
}

// 0x00445510: after a step, every 300-600 such updates, one of the idle
// jobs (JOB_CARRIER_IDLE1-3). The strike's jobs 0x30 and 0x31 stay.
void CCarrierRole::LogicUpdate(CSettler &settler)
{
    if (m_nState != 0x11) {
        Update(settler);
        return;
    }
    ISettlerRole::LogicUpdate(settler);
    if ((m_nResult & 8) == 0 || settler.m_nJob == 0x30 || settler.m_nJob == 0x31)
        return;
    if (++m_nIdleTimer < m_nIdleAfter)
        return;
    m_nIdleTimer = 0;
    m_nIdleAfter = (unsigned short)(g_gameLogic.Random() % 300 + 300);
    int index = (int)(g_gameLogic.Random() % 3) + 0x9A;
    settler.SetJob(GetJobList(settler.m_nOwner & 0xF, index), index);
}

// 0x004455F0. Not yet: the transports' states.
void CCarrierRole::Update(CSettler &settler)
{
    switch (m_nState) {
    case 6:
        settler.m_nProgress = 0;
        UpdateWalk(settler);
        return;
    case 0x10:
        NextGoal(settler);
        return;
    default:
        return;
    }
}

// 0x00445DC0
void CCarrierRole::NextGoal(CSettler &settler)
{
    ++settler.m_nGoal;
    if (settler.m_nGoal >= settler.m_pGoals->size()) {
        Abort(settler);
        return;
    }
    StartGoal(settler);
}

// 0x00445880. Not yet: the transports' goals.
void CCarrierRole::StartGoal(CSettler &settler)
{
    settler.m_nFlags &= 0xFFEFFFFF;
    TakeGoal(settler, settler.CurrentGoal());
    switch (m_nState) {
    case 0x10:
        settler.m_nAction = 10;
        settler.m_nFrame = 0;
        settler.Schedule(m_nStepTicks);
        return;
    case 0x11:
        settler.m_nAction = 0;
        settler.Schedule((int)(g_gameLogic.Random() & 3) + 1);
        return;
    default:
        settler.Schedule(3);
        return;
    }
}
