// S4_Main.exe: the workers without a house (WorkerRoles.h; file name
// inferred).

#include "win32.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Settler/WorkerRoles.h"
#include "MapObjects/Building/Building.h"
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

// 0x004520D0
void CPriestRole::Init(CSettler &settler)
{
    CIdleWorkerRole::Init(settler);
    settler.m_nFlags |= 0x32000;
}

// 0x004521E0. Not yet: the spells' goals.
void CPriestRole::StartGoal(CSettler &settler)
{
    TakeGoal(settler, settler.CurrentGoal());
    if (m_nState == 0x11) {
        settler.m_nAction = 0;
        settler.Schedule((int)(g_gameLogic.Random() & 0xF) + 1);
    }
}

// 0x0044F070, 0x0044A580. Not yet: the work's states (0-5, 0x10).
void CHomeWorkerRole::Update(CSettler &settler)
{
    if (!CheckHome(settler))
        return;
    Animate(settler);
    if (m_nState == 6) {
        settler.m_nProgress = 0;
        UpdateWalk(settler);
    }
}

// 0x0044F6F0, 0x0044B0B0
void CHomeWorkerRole::NextGoal(CSettler &settler)
{
    if (++settler.m_nGoal >= settler.m_pGoals->size()) {
        m_nState = 0x11;
        return;
    }
    StartGoal(settler);
}

// 0x0044F720, 0x0044B0E0. Not yet: the orders of the work (3, 4, 5, 9).
void CHomeWorkerRole::ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event)
{
    if (event.event == 1) {
        if (CheckHome(settler)) {
            IEntity *home = GetEntity(event.data[0]);

            m_nHome = home->m_nId;
            SetDestination(settler, static_cast<CBuilding *>(home)->m_nDoorPosition);
            int index = SettlerAnimList(settler.m_nOwner & 0xF, settler.m_nType, 0);
            settler.SetJob(GetJobList(settler.m_nOwner & 0xF, index), index);
        }
    } else if ((settler.m_nFlags & 0x20000000) == 0) {
        settler.Schedule(1);
    }
}

void CHomeWorkerRole::EnterHome(CSettler &settler)
{
    if (!CheckHome(settler))
        return;
    settler.m_nAction = 10;
    settler.m_nFlags &= 0xFFFFFEFF;
    settler.m_fInsideX = settler.m_fInsideY = 0.0f;
    CBuilding *home = static_cast<CBuilding *>(GetEntity(m_nHome));
    home->m_pRole->Enter(home, settler.m_nId);
}

// 0x0044F3D0. Not yet: the work's goals (0-5). Port: state 0x11 draws 1-4
// ticks; 0xA goes to the goal's offset from the door.
void CHouseWorkerRole::StartGoal(CSettler &settler)
{
    settler.m_nAnimTick = g_gameLogic.tick;
    TakeGoal(settler, settler.CurrentGoal());
    switch (m_nState) {
    case 0xA:
        settler.m_nFrame = 1;
        m_nDestination += ((unsigned int)(short)m_nY << 16) + (unsigned int)(short)m_nX;
        settler.m_pWalking->SetTarget((int)m_nDestination, 0);
        m_nState = 6;
        settler.m_nAction = 5;
        UpdateWalk(settler);
        return;
    case 0x11:
        settler.m_nAction = 0;
        settler.Schedule((int)(g_gameLogic.Random() & 3) + 1);
        return;
    case 0x18:
        EnterHome(settler);
        return;
    default:
        return;
    }
}

// 0x0044AB80. Not yet: the work's goals.
void CFreeWorkerRole::StartGoal(CSettler &settler)
{
    settler.m_nAnimTick = g_gameLogic.tick;
    TakeGoal(settler, settler.CurrentGoal());
    switch (m_nState) {
    case 0xA:
        settler.m_nFrame = 1;
        settler.m_pWalking->SetTarget((int)m_nDestination, 0);
        m_nState = 6;
        settler.m_nAction = 5;
        UpdateWalk(settler);
        return;
    case 0x11:
        settler.m_nAction = 0;
        settler.Schedule(1);
        return;
    case 0x18:
        m_nDestination = 0;
        EnterHome(settler);
        return;
    default:
        return;
    }
}
