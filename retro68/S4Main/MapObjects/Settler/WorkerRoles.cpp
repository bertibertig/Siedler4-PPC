// S4_Main.exe: the workers without a house (WorkerRoles.h; file name
// inferred).

#include "win32.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Settler/WorkerRoles.h"
#include "Pathing/Walking.h"

// 0x00444CC0, 0x004477F0, 0x0044AB80's neighbour: the block's list.
void CIdleWorkerRole::Init(CSettler &settler)
{
    m_nSelf = settler.m_nId;
    BlockListRemove(&settler);
    BlockListAdd(&settler);
}

void CIdleWorkerRole::MakeWalking(CSettler &settler)
{
    settler.m_pWalking = new CWalkingNormal(1, settler.m_nOwner >> 4);
    settler.m_pWalking->SetTarget(-1, 0);
}

// The end of the list wraps to its start.
void CIdleWorkerRole::NextGoal(CSettler &settler)
{
    if (++settler.m_nGoal >= settler.m_pGoals->size())
        settler.m_nGoal = 0;
    StartGoal(settler);
}

void CIdleWorkerRole::StartGoal(CSettler &settler)
{
    TakeGoal(settler, settler.CurrentGoal());
    if (m_nState == 0x11) {
        settler.m_nAction = 0;
        settler.Schedule(1);
    }
}

// 0x0044F3D0, state 0x11: the next update at 1-4 ticks.
void CHouseWorkerRole::StartGoal(CSettler &settler)
{
    settler.m_nAnimTick = g_gameLogic.tick;
    TakeGoal(settler, settler.CurrentGoal());
    if (m_nState == 0x11) {
        settler.m_nAction = 0;
        settler.Schedule((int)(g_gameLogic.Random() & 3) + 1);
    }
}

// 0x0044AB80: the free worker's picture restarts from now.
void CFreeWorkerRole::StartGoal(CSettler &settler)
{
    settler.m_nAnimTick = g_gameLogic.tick;
    CIdleWorkerRole::StartGoal(settler);
}
