// S4_Main.exe: the workers without a house (WorkerRoles.h; file name
// inferred).

#include "win32.h"
#include "s4_platform.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Settler/WorkerRoles.h"
#include "MapObjects/Building/Building.h"
#include "MapObjects/Pile/Pile.h"
#include "MapObjects/DecoObject.h"
#include "MapObjects/Settler/SettlerRole.h"
#include "MapObjects/Settler/JobInfo.h"
#include "Pathing/Walking.h"
#include "Pathing/TilesAndLinks.h"
#include "Economy/EcoSector.h"
#include "BB_Support/BBSupport.h"
#include "S4Main.h"
#include "MapObjects/Vehicle/Vehicle.h"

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

void CPriestRole::MakeWalking(CSettler &settler)
{
    settler.m_pWalking = new CWalkingNormal(0, settler.m_nOwner >> 4);
    settler.m_pWalking->SetTarget(-1, 0);
}

// 0x004520D0
void CPriestRole::Init(CSettler &settler)
{
    CIdleWorkerRole::Init(settler);
    settler.m_nFlags |= 0x32000;
}

// 0x004521E0: walking to the destination (7), by the goal's offset (0xA)
// or back to the origin (0xE), standing (0x11). Not yet: the spells (+0x3C:
// the mana checks in 0xA, the cast in 0x10 by 0x004B6E50) and entering a
// ship (0x18).
void CPriestRole::StartGoal(CSettler &settler)
{
    if (StartWalkGoal(settler))
        return;
    TakeGoal(settler, settler.CurrentGoal());
    switch (m_nState) {
    case 7:
        settler.m_nFrame = 1;
        if ((short)m_nX > 0 || (short)m_nY > 0)
            SetDestination(settler, (unsigned int)(unsigned short)m_nY << 16 | (unsigned short)m_nX);
        settler.m_pWalking->SetTarget((int)m_nDestination, 0);
        m_nState = 6;
        settler.m_nAction = 5;
        UpdateWalk(settler);
        return;
    case 0xA:
        settler.m_nFrame = 1;
        m_nDestination = (m_nDestination & 0xFFFF) + (unsigned int)(((short)m_nY + ((int)m_nDestination >> 16)) << 16) +
                         (unsigned int)(int)(short)m_nX;
        settler.m_pWalking->SetTarget((int)m_nDestination, 0);
        m_nState = 6;
        settler.m_nAction = 5;
        if (!settler.m_events.empty()) {
            m_nResult = 0x88;
            settler.Schedule(1);
            return;
        }
        UpdateWalk(settler);
        return;
    case 0xE:
        settler.m_nFrame = 1;
        settler.m_pWalking->SetTarget((int)m_nOrigin, 0);
        m_nState = 6;
        settler.m_nAction = 5;
        UpdateWalk(settler);
        return;
    case 0x10:
        settler.AssignJob();
        return;
    case 0x11:
        settler.m_nAction = 0;
        settler.Schedule((int)(g_gameLogic.Random() & 0xF) + 1);
        return;
    case 0x18:
        S4Log("unported: priest goal 0x18, entering a ship (0x004521E0)");
        return;
    }
}

// 0x00452130: walking (state 6); at the walk's end (0x10) the type's own
// list again. Not yet: a spell's target (+0x3C, the mana check
// 0x004B6D30/0x0051BCA0).
void CPriestRole::Update(CSettler &settler)
{
    if (m_nState == 6) {
        settler.m_nProgress = 0;
        UpdateWalk(settler);
    } else if (m_nState == 0x10) {
        settler.SetJob(GetJobList(settler.m_nOwner & 0xF, settler.m_nType), settler.m_nType);
    }
}

// 0x00452510, so far the order to go (event 0x11 type 0xD): to the
// formation place (data[1]) with job list 0xFC. Not yet: a ferry or ship
// there (0x00452E80), the spells (3), the work's end (7, the AI event 0x15),
// entering (0x18) and leaving (0x19) a ship; other events set flag
// 0x80000000.
void CPriestRole::ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event)
{
    switch (event.event) {
    case 0x11:
        if (event.type == 0xD) {
            SetDestination(settler, event.data[1]);
            settler.SetJob(GetJobList(settler.m_nOwner & 0xF, 0xFC), 0xFC);
        }
        return;
    case 3: case 7: case 0x18: case 0x19:
        S4Log("unported: priest event %u (0x00452510)", event.event);
        return;
    default:
        settler.m_nFlags |= 0x80000000;
        return;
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
    case 0: {
        // GO_VIRTUAL: to the goal's place in the house (x * 24 - y * 12, y * 12
        // from the building's tile), 9 ticks per step of the longer axis; the
        // x87 arithmetic of the original (truncating _ftol, a float temporary)
        if (!CheckHome(settler))
            return;
        settler.m_nAction = 10;
        double a = (double)(short)m_nY * 12.0, b = (double)(short)m_nX * 24.0;
        float dx = (float)(b - a - (double)settler.m_fInsideX);
        double dy = a - (double)settler.m_fInsideY;
        int stepsY = (int)dy, stepsX = (int)((double)dx - dy);

        stepsY = (int)((double)(stepsY < 0 ? -stepsY : stepsY) * (double)0.0833333358f + 0.5);
        stepsX = (int)((double)(stepsX < 0 ? -stepsX : stepsX) * (double)0.0416666679f + 0.5);
        int ticks = (stepsX < stepsY ? stepsY : stepsX) * 9;

        m_nStepTicks = (signed char)ticks;
        if (ticks > 0) {
            double step = 1.0 / (double)ticks;

            m_fStepX = (float)(step * (double)dx);
            m_fStepY = (float)(step * dy);
            settler.Schedule(9);
        } else {
            m_fStepX = m_fStepY = 0.0f;
            settler.Schedule(1);
        }
        return;
    }
    case 1:
    case 3:
        // WORK_VIRTUAL, PRODUCE_VIRTUAL
        if (CheckHome(settler))
            settler.Schedule(m_nFrames - 1);
        return;
    case 2:
        // WAIT_VIRTUAL
        if (CheckHome(settler))
            settler.Schedule(m_nStepTicks > 0x1F ? 0x1F : m_nStepTicks);
        return;
    case 4:
        // PUT_GOOD_VIRTUAL
        if (!CheckHome(settler))
            return;
        settler.m_nFrame = (unsigned char)(m_nFrames - 1);
        settler.Schedule(m_nStepTicks / 2);
        return;
    case 5:
        // GET_GOOD_VIRTUAL
        if (CheckHome(settler))
            settler.Schedule(m_nStepTicks / 2);
        return;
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

// 0x0044A580. Not yet: the states 0, 2, 4, 5, 0x16, 0xD, 0x1E, 0x19, 0x1C,
// 0x1D.
void CFreeWorkerRole::Update(CSettler &settler)
{
    if (!CheckHome(settler))
        return;
    Animate(settler);
    switch (m_nState) {
    case 6:
        settler.m_nProgress = 0;
        UpdateWalk(settler);
        return;
    case 1:
    case 0x10: {
        // the work: then the place is free again
        int ticks = m_nStepTicks <= (int)m_nFrames ? m_nStepTicks : m_nFrames;

        m_nStepTicks = (signed char)(m_nStepTicks - ticks);
        if (m_nStepTicks > 0) {
            settler.Schedule(ticks);
            return;
        }
        if (m_nDestination != 0)
            g_pBlocking[(int)(m_nDestination >> 16) * g_nMapSize + (int)(m_nDestination & 0xFFFF)] &= 0xDF;
        NextGoal(settler);
        return;
    }
    case 0x19: {
        // the plant at the place the search found (less its offset)
        int ticks = m_nStepTicks <= (int)m_nFrames ? m_nStepTicks : m_nFrames;

        m_nStepTicks = (signed char)(m_nStepTicks - ticks);
        if (m_nStepTicks > 0) {
            settler.Schedule(ticks);
            return;
        }
        int tribe = settler.m_nOwner & 0xF, dx, dy;

        SearchOffset(SettlerSearch(tribe, settler.m_nType, 1), dx, dy);
        g_landscapeObjects.PlaceObject((int)(settler.m_nPosition & 0xFFFF) - dx, (int)(settler.m_nPosition >> 16) - dy,
                                       m_nPlant, 0, false);
        m_nPlant = 0;
        NextGoal(settler);
        return;
    }
    case 0x15: {
        // the good onto the home's pile halfway through the picture
        int half = m_nFrames >> 1;

        m_nStepTicks = (signed char)(m_nStepTicks - half);
        if (m_nStepTicks < half) {
            NextGoal(settler);
            return;
        }
        CPile *pile = HomePile(m_nCarried);

        if (pile != NULL)
            pile->AddGoods(1);
        m_nCarried = 0;
        settler.Schedule(half - 1);
        return;
    }
    case 0:
        // GO_VIRTUAL, 9 ticks a step
        m_nStepTicks = (signed char)(m_nStepTicks - 9);
        if (m_nStepTicks < 1)
            NextGoal(settler);
        else
            settler.Schedule(9);
        return;
    case 2:
        NextGoal(settler);
        return;
    case 0x1C:
    case 0x1D: {
        // WORK_ON_ENTITY: the target gets the stroke, the place is free again
        int ticks = m_nStepTicks <= (int)m_nFrames ? m_nStepTicks : m_nFrames;

        m_nStepTicks = (signed char)(m_nStepTicks - ticks);
        if (m_nStepTicks > 0) {
            settler.Schedule(ticks);
            return;
        }
        IEntity *target = GetEntity(m_nTarget);

        if (target != NULL)
            target->WorkDone(1);
        if (m_nDestination != 0)
            g_pBlocking[(int)(m_nDestination >> 16) * g_nMapSize + (int)(m_nDestination & 0xFFFF)] &= 0xDF;
        NextGoal(settler);
        return;
    }
    case 0xD:
    case 0x1E: {
        // RESOURCE_GATHERING: the target's good into the hands
        int ticks = m_nStepTicks <= (int)m_nFrames ? m_nStepTicks : m_nFrames;

        m_nStepTicks = (signed char)(m_nStepTicks - ticks);
        if (m_nStepTicks > 0) {
            settler.Schedule(ticks);
            return;
        }
        IEntity *target = GetEntity(m_nTarget);

        m_nCarried = target != NULL ? target->ResourceGood() : 0;
        if (m_nCarried > 0x2A)
            m_nCarried = 0;
        m_nTarget = 0;
        m_bWorking = false;
        if ((int)m_nDestination >= 0)
            g_pBlocking[(int)(m_nDestination >> 16) * g_nMapSize + (int)(m_nDestination & 0xFFFF)] &= 0xDF;
        if (m_nCarried != 0) {
            target->TakeResource(1);
            NextGoal(settler);
            return;
        }
        S4Log("unported: free worker %u got no good (0x0044A580, back to the default list)", settler.m_nId);
        return;
    }
    default:
        return;
    }
}

// 0x0044AA70 (from Animate): a GO_VIRTUAL's picture and its step per tick
// (role +0x24/+0x28, the settler's inside offset in the port), the
// pictures of PUT_GOOD (backwards) and GET_GOOD.
void CFreeWorkerRole::UpdateJob(CSettler &settler)
{
    switch (m_nState) {
    case 0:
        if (m_nFrames == 0) {
            settler.m_nFrame = 0;
        } else {
            unsigned int frame = ((unsigned int)m_nTicks + settler.m_nFrame) % m_nFrames;

            settler.m_nFrame = frame == 0 && m_nFrames > 1 ? 1 : (unsigned char)frame;
        }
        for (unsigned int i = m_nTicks; i != 0; --i) {
            settler.m_fInsideX = settler.m_fInsideX + m_fStepX;
            settler.m_fInsideY = settler.m_fInsideY + m_fStepY;
        }
        return;
    case 4:
    case 0x15:
        if (m_nTicks < settler.m_nFrame) {
            settler.m_nFrame = (unsigned char)(settler.m_nFrame - m_nTicks);
            return;
        }
        settler.m_nFrame = 0;
        return;
    case 5:
    case 0x16: {
        unsigned int frame = (unsigned int)m_nTicks + settler.m_nFrame;

        if (frame < m_nFrames)
            settler.m_nFrame = (unsigned char)frame;
        else
            settler.m_nFrame = m_nFrames != 0 ? (unsigned char)(m_nFrames - 1) : 0;
        return;
    }
    default:
        return;
    }
}

// 0x0044B0E0: event 5 {0, value, place} from the building's search sends
// the worker there with his second job list (the WORK one), event 6 {0,
// plant, place} with his third (the PLANT one); the value is his target
// (role +0x34, 0x00444AA0) but for the fisher and the water worker. Not
// yet: event 9.
void CFreeWorkerRole::ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event)
{
    if (event.event != 5 && event.event != 6) {
        CHomeWorkerRole::ConvertEventIntoGoal(settler, event);
        return;
    }
    if (!CheckHome(settler))
        return;
    if (event.event == 6)
        m_nPlant = (unsigned short)event.data[1];
    SetDestination(settler, event.data[2]);
    if (event.event == 5 && settler.m_nType != 10 && settler.m_nType != 9)
        m_nTarget = (unsigned short)event.data[1];
    int index = SettlerAnimList(settler.m_nOwner & 0xF, settler.m_nType, event.event == 6 ? 2 : 1);
    settler.SetJob(GetJobList(settler.m_nOwner & 0xF, index), index);
}

CPile *CFreeWorkerRole::HomePile(int good)
{
    CBuilding *home = static_cast<CBuilding *>(GetEntity(m_nHome));
    int id = home != NULL ? home->m_pRole->InputPile(good) : 0;

    return id != 0 ? static_cast<CPile *>(GetEntity((unsigned int)id)) : NULL;
}

CPile *CHouseWorkerRole::HomePile(int good)
{
    CBuilding *home = static_cast<CBuilding *>(GetEntity(m_nHome));
    int id = home != NULL ? home->m_pRole->InputPile(good) : 0;

    return id != 0 ? static_cast<CPile *>(GetEntity((unsigned int)id)) : NULL;
}

// 0x0044F070. Not yet: state 1's settler type 0x14 (its target's +0x18).
void CHouseWorkerRole::Update(CSettler &settler)
{
    if (!CheckHome(settler))
        return;
    Animate(settler);
    switch (m_nState) {
    case 0:
        m_nStepTicks = (signed char)(m_nStepTicks - 9);
        if (m_nStepTicks > 0) {
            settler.Schedule(9);
            return;
        }
        break;
    case 1: {
        int ticks = m_nStepTicks <= (int)m_nFrames ? m_nStepTicks : m_nFrames;

        m_nStepTicks = (signed char)(m_nStepTicks - ticks);
        if (m_nStepTicks > 0) {
            settler.Schedule(ticks);
            return;
        }
        break;
    }
    case 2:
        m_nStepTicks = (signed char)(m_nStepTicks - 0x1F);
        if (m_nStepTicks > 0) {
            settler.Schedule(m_nStepTicks > 0x1F ? 0x1F : m_nStepTicks);
            return;
        }
        break;
    case 3: {
        // PRODUCE_VIRTUAL: the good built into the target vehicle at the end
        // (the vehicle maker). The original takes the next step's frames from
        // the current goal's +0x10; port: the goal's frames.
        int ticks = m_nStepTicks <= (int)m_nFrames ? m_nStepTicks : m_nFrames;

        m_nStepTicks = (signed char)(m_nStepTicks - ticks);
        if (m_nStepTicks > 0) {
            m_nFrames = settler.CurrentGoal().frames;
            settler.Schedule(ticks);
            return;
        }
        if (m_nTarget <= (unsigned int)HighestEntityId()) {
            IEntity *target = GetEntity(m_nTarget);

            if (target != NULL && (target->m_nKind == 4 || target->m_nKind == 2))
                static_cast<CVehicle *>(target)->AddGood(m_nGood);
        }
        m_nGood = 0;
        break;
    }
    case 4:
    case 5: {
        // the good onto or from the home's pile halfway through the picture
        int half = m_nFrames >> 1;

        m_nStepTicks = (signed char)(m_nStepTicks - half);
        if (half > m_nStepTicks)
            break;
        // the smith (settler type 0xF) puts down what his building makes
        if (m_nState == 4 && settler.m_nType == 0xF) {
            CBuilding *home = static_cast<CBuilding *>(GetEntity(m_nHome));

            m_nGood = static_cast<CWorkBuildingRole *>(home->m_pRole)->Product();
        }
        CPile *pile = HomePile(m_nGood);

        if (m_nState == 4) {
            if (pile != NULL)
                pile->AddGoods(1);
            m_nGood = 0;
            settler.Schedule(half - 1);
        } else {
            if (pile != NULL)
                pile->TakeGoods(1);
            settler.Schedule(half);
        }
        return;
    }
    case 6:
        settler.m_nProgress = 0;
        UpdateWalk(settler);
        return;
    default:
        return;
    }
    NextGoal(settler);
}

// 0x0044F300 (from Animate): the picture of the virtual states, and the
// walk in the house a step per tick.
void CHouseWorkerRole::UpdateJob(CSettler &settler)
{
    switch (m_nState) {
    case 0:
        settler.m_nFrame = (unsigned char)((settler.m_nFrame + m_nTicks) % (m_nFrames != 0 ? m_nFrames : 1));
        if (settler.m_nFrame == 0 && m_nFrames > 1)
            settler.m_nFrame = 1;
        for (unsigned int i = m_nTicks; i != 0; --i) {
            settler.m_fInsideX = settler.m_fInsideX + m_fStepX;
            settler.m_fInsideY = settler.m_fInsideY + m_fStepY;
        }
        return;
    case 4:
        settler.m_nFrame = m_nTicks < settler.m_nFrame ? (unsigned char)(settler.m_nFrame - m_nTicks) : 0;
        return;
    case 5: {
        unsigned int frame = (unsigned int)m_nTicks + settler.m_nFrame;

        if (frame < m_nFrames)
            settler.m_nFrame = (unsigned char)frame;
        else
            settler.m_nFrame = m_nFrames != 0 ? (unsigned char)(m_nFrames - 1) : 0;
        return;
    }
    default:
        return;
    }
}

// 0x0044F720: events 3 {0, job, target} and 4 (the same, the target
// first) give the worker his work. Not yet: event 9.
void CHouseWorkerRole::ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event)
{
    if (event.event != 3 && event.event != 4) {
        CHomeWorkerRole::ConvertEventIntoGoal(settler, event);
        return;
    }
    if (!CheckHome(settler))
        return;
    int job = (int)event.data[1];

    if (event.event == 4)
        m_nTarget = (unsigned short)event.data[2];
    settler.SetJob(GetJobList(settler.m_nOwner & 0xF, job), job);
    if (event.event == 3)
        m_nTarget = (unsigned short)event.data[2];
}

// 0x0044AB80. Not yet: the goals 0 (virtual walk), 1, 2, 0xD, 0x1E (the
// fisher's direction), 4, 5, 0x16, 0x19 (planting), 0x1C, 0x1D.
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
    case 0xE:
        // home to the door
        if (!CheckHome(settler))
            return;
        settler.m_nFrame = 0;
        settler.m_pWalking->SetTarget((int)static_cast<CBuilding *>(GetEntity(m_nHome))->m_nDoorPosition, 0);
        m_nState = 6;
        settler.m_nAction = 5;
        UpdateWalk(settler);
        return;
    case 0x10:
        if (!CheckHome(settler))
            return;
        settler.m_nAction = 10;
        settler.Schedule(m_nFrames < 2 ? 1 : m_nFrames - 1);
        return;
    case 0x13: {
        if (!CheckHome(settler))
            return;
        CPile *pile = HomePile(m_nCarried);

        settler.m_pWalking->SetTarget(pile != NULL ? (int)pile->m_nPosition : -1, 0x1000);
        m_nState = 6;
        settler.m_nAction = 5;
        UpdateWalk(settler);
        return;
    }
    case 0x19:
        if (!CheckHome(settler))
            return;
        settler.m_nAction = 10;
        settler.Schedule(m_nFrames - 1);
        return;
    case 0: {
        // GO_VIRTUAL: to the goal's offset on the tile (255 units per tile,
        // half a row per y), 9 ticks per step of the longer axis; the x87
        // arithmetic of the original (truncating _ftol, a float temporary)
        if (!CheckHome(settler))
            return;
        settler.m_nAction = 10;
        double y = (double)(short)m_nY * 255.0, x = (double)(short)m_nX * 255.0;
        float dx = (float)(x - y * 0.5 - ((double)settler.m_fInsideX + 127.5));
        double dy = y - ((double)settler.m_fInsideY + 255.0);
        int stepsY = (int)dy, stepsX = (int)((double)dx - dy * 0.5);

        stepsY = (int)((double)(stepsY < 0 ? -stepsY : stepsY) * (double)0.003921568859368563f + 0.5);
        stepsX = (int)((double)(stepsX < 0 ? -stepsX : stepsX) * (double)0.003921568859368563f + 0.5);
        int ticks = (stepsX < stepsY ? stepsY : stepsX) * 9;

        m_nStepTicks = (signed char)ticks;
        if (ticks > 0) {
            double step = 1.0 / (double)ticks;

            m_fStepX = (float)(step * (double)dx);
            m_fStepY = (float)(step * dy);
            settler.Schedule(9);
        } else {
            m_fStepX = m_fStepY = 0.0f;
            settler.Schedule(1);
        }
        return;
    }
    case 1:
    case 2:
    case 0xD:
    case 0x1E:
        if (!CheckHome(settler))
            return;
        settler.m_nAction = 10;
        settler.Schedule(m_nFrames < 2 ? 1 : m_nFrames - 1);
        return;
    case 0x1C:
    case 0x1D: {
        // WORK_ON_ENTITY: the target must be where the search found it
        if (!CheckHome(settler))
            return;
        int tribe = settler.m_nOwner & 0xF, dx, dy;

        SearchOffset(SettlerSearch(tribe, settler.m_nType, 0), dx, dy);
        int x = (int)(settler.m_nPosition & 0xFFFF) - dx, y = (int)(settler.m_nPosition >> 16) - dy;

        if (g_pFixedLayer[y * g_nMapSize + x] != m_nTarget) {
            S4Log("unported: free worker %u lost its target %u (0x0044AB80, back to the default list)", settler.m_nId,
                  m_nTarget);
            return;
        }
        m_bWorking = true;
        settler.m_nAction = 10;
        settler.Schedule(m_nFrames - 1);
        return;
    }
    case 0x15:
        if (!CheckHome(settler))
            return;
        settler.m_nAction = 10;
        settler.m_nFrame = (unsigned char)(m_nFrames - 1);
        settler.Schedule(m_nStepTicks / 2);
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

namespace {

// The site of the digger's home building, NULL when it is none (any more).
CBuildingSiteRole *HomeSite(unsigned short home, CBuilding *&building)
{
    building = static_cast<CBuilding *>(GetEntity(home));
    if (building == NULL || building->m_nKind != 8)
        return NULL;
    return dynamic_cast<CBuildingSiteRole *>(building->m_pRole);
}

// The levelling's rule for one step at the tile: lowering needs no
// neighbour above-left 7 or below-right 5 higher than the tile now,
// raising none 5 / 7 lower.
bool StepAllowed(int x, int y, int height, bool lower)
{
    int above = lower ? height + 7 : height - 5, below = lower ? height + 5 : height - 7;

    return gLandscape[(y - 1) * g_nMapSize + x - 1].height != above &&
           gLandscape[(y - 1) * g_nMapSize + x].height != above &&
           gLandscape[(y + 1) * g_nMapSize + x].height != below &&
           gLandscape[(y + 1) * g_nMapSize + x + 1].height != below;
}

}  // namespace

void CDiggerRole::ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event)
{
    if (event.event == 1) {
        m_bDigging = false;
        IEntity *building = GetEntity(event.data[0]);

        if (building != NULL && (building->m_nFlags & 0x1000) != 0) {
            SetDestination(settler, building->m_nPosition);
            settler.SetJob(GetJobList(settler.m_nOwner & 0xF, 0x44), 0x44);
        }
        return;
    }
    if (event.event == 7 || event.event == 9) {
        Abort(settler);
        return;
    }
    if ((settler.m_nFlags & 0x20000000) == 0)
        settler.Schedule(1);
}

void CDiggerRole::Abort(CSettler &settler)
{
    // the site role's +0x70 (0x0042A8F0) is always 0
    CBuilding *building;
    CBuildingSiteRole *site = m_nHome != 0 ? HomeSite(m_nHome, building) : NULL;

    if (site != NULL)
        site->WorkerLeft(settler.m_nType);
    m_bDigging = false;
    LeaveWork(settler);
}

void CDiggerRole::StartGoal(CSettler &settler)
{
    TakeGoal(settler, settler.CurrentGoal());
    switch (m_nState) {
    case 7:
    case 0xA:
        settler.m_nFrame = 1;
        settler.m_pWalking->SetTarget((int)m_nDestination, 0);
        m_nState = 6;
        settler.m_nAction = 5;
        UpdateWalk(settler);
        return;
    case 0x10: {
        m_bDigging = true;
        CBuilding *building;
        CBuildingSiteRole *site = HomeSite(m_nHome, building);
        unsigned char *record = site != NULL ? LevelRecord(settler.m_nOwner >> 4, site->m_nSlot) : NULL;
        if (record == NULL)
            return;
        int dx = (int)(settler.m_nPosition & 0xFFFF) - (int)(building->m_nPosition & 0xFFFF);
        int dy = (int)(settler.m_nPosition >> 16) - (int)(building->m_nPosition >> 16);
        m_nHeight = record[1 + (15 + dx) * 0x20 + 15 + dy];
        if (Dig(settler)) {
            settler.m_nAction = 10;
            settler.Schedule(m_nStepTicks);
        }
        return;
    }
    case 0x11:
        settler.m_nAction = 0;
        settler.Schedule(1);
        return;
    case 0x18: {
        // at the site: its work list
        settler.m_nAction = 10;
        CBuilding *building = static_cast<CBuilding *>(GetEntity(m_nHome));
        if (building != NULL && building->m_pRole != NULL)
            building->m_pRole->Enter(building, settler.m_nId);
        settler.SetJob(GetJobList(settler.m_nOwner & 0xF, 0xA1), 0xA1);
        return;
    }
    }
}

void CDiggerRole::Update(CSettler &settler)
{
    if (m_nState == 6) {
        settler.m_nProgress = 0;
        UpdateWalk(settler);
    } else if (m_nState == 0x10) {
        // the list node's +0x10: the goal's frames
        m_nFrames = settler.CurrentGoal().frames;
        if (Dig(settler))
            settler.Schedule(m_nFrames);
    }
}

bool CDiggerRole::Dig(CSettler &settler)
{
    int x = (int)(settler.m_nPosition & 0xFFFF), y = (int)(settler.m_nPosition >> 16);
    int tile = y * g_nMapSize + x;
    int height = gLandscape[tile].height, target = m_nHeight;
    CBuilding *building;
    CBuildingSiteRole *site = HomeSite(m_nHome, building);

    if (site == NULL)
        return false;
    if (height == target || target == 0) {
        unsigned char *record = LevelRecord(settler.m_nOwner >> 4, site->m_nSlot);
        int dx = x - (int)(building->m_nPosition & 0xFFFF), dy = y - (int)(building->m_nPosition >> 16);
        if (record != NULL)
            record[1 + (15 + dx) * 0x20 + 15 + dy] = 0;
        g_pBlocking[tile] &= 0xEF;
        g_pBlocking[tile] &= 0xDF;
    } else if (StepAllowed(x, y, height, target < height)) {
        gLandscape[tile].height = (unsigned char)(target < height ? height - 1 : height + 1);
        g_pGfxEngine->UpdateWorldPosition(x, y);
        --site->m_nCost;
        if (g_pGfxEngine->CanChangeGround(x, y, 0x1C)) {
            SetGroundType(x, y, 0x1C);
            g_pGfxEngine->UpdateWorldPosition(x, y);
        }
        return true;
    } else {
        g_pBlocking[tile] &= 0xDF;
    }
    NextTile(settler);
    return false;
}

void CDiggerRole::NextTile(CSettler &settler)
{
    int xi = (int)((g_gameLogic.Random() * 0x1F) >> 16);
    int yi = (int)((g_gameLogic.Random() * 0x1F) >> 16);
    CBuilding *building;
    CBuildingSiteRole *site = HomeSite(m_nHome, building);
    unsigned char *record = site != NULL ? LevelRecord(settler.m_nOwner >> 4, site->m_nSlot) : NULL;

    if (record == NULL) {
        Abort(settler);
        return;
    }
    int bx = (int)(building->m_nPosition & 0xFFFF), by = (int)(building->m_nPosition >> 16);
    for (int count = 1;; ++count) {
        // 13 tiles on in the row, the next row past its end
        xi += 13;
        if (xi > 30) {
            xi -= 31;
            if (++yi > 30)
                yi = 0;
        }
        int target = record[1 + xi * 0x20 + yi];
        if (target != 0) {
            int tx = bx - 15 + xi, ty = by - 15 + yi, tile = ty * g_nMapSize + tx;
            int height = gLandscape[tile].height;

            if (target != height && (g_pBlocking[tile] & 0x20) == 0 &&
                StepAllowed(tx, ty, height, target < height)) {
                if (count >= 0x3C2)
                    break;
                g_pBlocking[tile] |= 0x20;
                // 0x00459000
                m_nOrigin = settler.m_nPosition;
                m_nDestination = (unsigned int)(ty << 16 | tx);
                m_nHeight = (unsigned short)target;
                NextGoal(settler);
                return;
            }
        }
        if (count > 0x3C1)
            break;
    }
    if (site->m_nCalled == 1)
        site->Levelled(building);
    Abort(settler);
}

void CBuilderRole::Init(CSettler &settler)
{
    CIdleWorkerRole::Init(settler);
    m_bWorking = false;
}

void CBuilderRole::ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event)
{
    if (event.event == 1) {
        m_bWorking = false;
        CBuilding *building = static_cast<CBuilding *>(GetEntity(event.data[0]));
        CBuildingSiteRole *site = building != NULL ? dynamic_cast<CBuildingSiteRole *>(building->m_pRole) : NULL;

        if (building != NULL && (building->m_nFlags & 0x1000) != 0 && m_nHome != 0 && site != NULL) {
            int x, y, direction;

            m_nOrigin = settler.m_nPosition;
            site->BuilderPlace(x, y, direction);
            // 0x00459000
            m_nOrigin = settler.m_nPosition;
            m_nDestination = (unsigned int)(y << 16 | x);
            settler.SetJob(GetJobList(settler.m_nOwner & 0xF, 0x95), 0x95);
            m_nDirection = (signed char)direction;
            return;
        }
        Abort(settler);
        return;
    }
    if (event.event == 7 || event.event == 9) {
        Abort(settler);
        return;
    }
    if ((settler.m_nFlags & 0x20000000) == 0)
        settler.Schedule(1);
}

// A builder that was working steps off the building onto a free tile of
// ring 3 (walk flag 0x2000), else he stands.
void CBuilderRole::Abort(CSettler &settler)
{
    CBuilding *building;

    if (m_nHome != 0) {
        CBuildingSiteRole *site = HomeSite(m_nHome, building);
        if (site != NULL)
            site->WorkerLeft(settler.m_nType);
    }
    bool working = m_bWorking;
    if (LeaveWork(settler))
        return;
    if (working && FindFreeTile(settler, 3)) {
        settler.m_nFrame = 1;
        settler.m_pWalking->SetTarget((int)m_nOrigin, 0x2000);
        m_nState = 6;
        settler.m_nAction = 5;
        return;
    }
    settler.m_nFrame = 1;
    m_nState = 0x11;
}

void CBuilderRole::StartGoal(CSettler &settler)
{
    TakeGoal(settler, settler.CurrentGoal());
    switch (m_nState) {
    case 7:
        settler.m_nFrame = 1;
        settler.m_pWalking->SetTarget((int)m_nDestination, 0);
        m_nState = 6;
        settler.m_nAction = 5;
        UpdateWalk(settler);
        return;
    case 0x10: {
        if (!CheckHome(settler))
            return;
        CBuilding *home = static_cast<CBuilding *>(GetEntity(m_nHome));
        home->m_pRole->Enter(home, settler.m_nId);
        settler.m_nAction = 10;
        settler.Schedule(m_nFrames);
        settler.m_nDirection = (unsigned char)m_nDirection;
        m_bWorking = true;
        return;
    }
    case 0x11:
        settler.m_nAction = 0;
        settler.Schedule(1);
        return;
    }
}

// In state 0x10 a work of the goal's frames, while the site has material.
void CBuilderRole::Update(CSettler &settler)
{
    if (m_nState == 6) {
        settler.m_nProgress = 0;
        UpdateWalk(settler);
        return;
    }
    if (m_nState != 0x10 || !CheckHome(settler))
        return;
    // the list node's +0x10: the goal's frames
    m_nFrames = settler.CurrentGoal().frames;
    settler.Schedule(m_nFrames);
    m_nFrames = 1;
    CBuilding *building;
    CBuildingSiteRole *site = HomeSite(m_nHome, building);
    if (site != NULL && site->HasMaterial()) {
        m_nFrames = settler.CurrentGoal().frames;
        site->Work(m_nFrames);
        return;
    }
    Abort(settler);
}

// 0x0044FA80
void CHunterRole::Init(CSettler &settler)
{
    CIdleWorkerRole::Init(settler);
    m_nCarried = 0;
}

unsigned int CHunterRole::AnimalPosition() const
{
    IEntity *animal = m_nTarget != 0 ? GetEntity(m_nTarget) : NULL;

    return animal != NULL ? animal->m_nPosition : 0;
}

bool CHunterRole::Chasing(CSettler &settler)
{
    if (m_nTarget == 0)
        return false;
    IEntity *animal = GetEntity(m_nTarget);

    if (animal == NULL) {
        BBSupportTracePrintF(3, "No more animal in chasing mode");
        m_nTarget = 0;
        GoHome(settler);
        return false;
    }
    return (animal->m_nFlags & 0x3000000) != 0;
}

void CHunterRole::GoHome(CSettler &settler)
{
    if (!CheckHome(settler))
        return;
    m_nTarget = 0;
    SetDestination(settler, static_cast<CBuilding *>(GetEntity(m_nHome))->m_nDoorPosition);
    settler.SetJob(GetJobList(settler.m_nOwner & 0xF, 0x4D), 0x4D);
}

void CHunterRole::ToPrey(CSettler &settler)
{
    unsigned int position = AnimalPosition();

    if (position == 0 || OutOfLand(m_nDestination, position)) {
        GoHome(settler);
        return;
    }
    SetDestination(settler, position);
    settler.SetJob(GetJobList(settler.m_nOwner & 0xF, 0xB5), 0xB5);
}

// The hi word of the eco sector record of both tiles (0x009040FC).
bool CHunterRole::OutOfLand(unsigned int a, unsigned int b) const
{
    int tileA = (int)(a >> 16) * g_nMapSize + (int)(a & 0xFFFF), tileB = (int)(b >> 16) * g_nMapSize + (int)(b & 0xFFFF);

    return RegionEco(g_pTileRegions[g_pTileLayer[0][tileA]]) != RegionEco(g_pTileRegions[g_pTileLayer[0][tileB]]);
}

CPile *CHunterRole::HomePile(int good)
{
    CBuilding *home = static_cast<CBuilding *>(GetEntity(m_nHome));
    int id = home != NULL ? home->m_pRole->InputPile(good) : 0;

    return id != 0 ? static_cast<CPile *>(GetEntity((unsigned int)id)) : NULL;
}

void CHunterRole::Update(CSettler &settler)
{
    if (!CheckHome(settler))
        return;
    Animate(settler);
    switch (m_nState) {
    case 6:
        // the walk follows the animal while it lives; near enough he shoots
        if (m_nTarget != 0 && GetEntity(m_nTarget) == NULL) {
            Chasing(settler);
            return;
        }
        if (Chasing(settler)) {
            unsigned int position = AnimalPosition();

            if (position == 0 || OutOfLand(position, settler.m_nPosition)) {
                if (position != 0)
                    BBSupportTracePrintF(3, "HunterRole: Animal went out of our land");
                GoHome(settler);
                return;
            }
            int dx = (int)(position & 0xFFFF) - (int)(settler.m_nPosition & 0xFFFF);
            int dy = (int)(position >> 16) - (int)(settler.m_nPosition >> 16);

            if (HexDistance(dx, dy) < 0xC) {
                NextGoal(settler);
                return;
            }
            if (m_nDestination != position) {
                SetDestination(settler, position);
                settler.m_pWalking->SetTarget((int)position, 0);
            }
        }
        settler.m_nProgress = 0;
        UpdateWalk(settler);
        return;
    case 0xD: {
        // the meat of the shot animal into the hands
        unsigned int position = AnimalPosition();

        if (position == 0) {
            GoHome(settler);
            return;
        }
        settler.m_nDirection = (unsigned char)DirectionTo((int)(position & 0xFFFF) - (int)(settler.m_nPosition & 0xFFFF),
                                                          (int)(position >> 16) - (int)(settler.m_nPosition >> 16));
        IEntity *animal = GetEntity(m_nTarget);

        m_nCarried = animal->ResourceGood();
        if (m_nCarried == 0) {
            GoHome(settler);
            return;
        }
        animal->TakeResource(1);
        BBSupportTracePrintF(3, "HunterRole: Hunter %d took animal %d", settler.m_nId, m_nTarget);
        m_nTarget = 0;
        break;
    }
    case 0x15: {
        // the meat onto the hut's pile halfway through the picture
        int half = m_nFrames >> 1;

        m_nStepTicks = (signed char)(m_nStepTicks - half);
        if (half <= m_nStepTicks) {
            CPile *pile = HomePile(m_nCarried);

            if (pile != NULL)
                pile->AddGoods(1);
            m_nCarried = 0;
            settler.Schedule(half - 1);
            return;
        }
        break;
    }
    case 0x1C: {
        // the shot
        if (m_nTarget == 0)
            return;
        IEntity *animal = GetEntity(m_nTarget);

        if (animal == NULL) {
            m_nTarget = 0;
            GoHome(settler);
            return;
        }
        animal->WorkDone(1);
        if ((animal->m_nFlags & 0x3000000) == 0) {
            BBSupportTracePrintF(3, "HunterRole: Hunter %d killed animal %d", settler.m_nId, animal->m_nId);
            ToPrey(settler);
            return;
        }
        BBSupportTracePrintF(3, "HunterRole: Hunter %d missed animal %d", settler.m_nId, animal->m_nId);
        m_nTarget = 0;
        GoHome(settler);
        return;
    }
    default:
        return;
    }
    NextGoal(settler);
}

void CHunterRole::UpdateJob(CSettler &settler)
{
    if (m_nState != 4 && m_nState != 0x15)
        return;
    settler.m_nFrame = m_nTicks < settler.m_nFrame ? (unsigned char)(settler.m_nFrame - m_nTicks) : 0;
}

void CHunterRole::StartGoal(CSettler &settler)
{
    settler.m_nAnimTick = g_gameLogic.tick;
    TakeGoal(settler, settler.CurrentGoal());
    switch (m_nState) {
    case 4:
    case 0x15:
        if (!CheckHome(settler))
            return;
        settler.m_nAction = 10;
        settler.m_nFrame = (unsigned char)(m_nFrames - 1);
        settler.Schedule(m_nStepTicks / 2);
        return;
    case 7:
    case 0xA:
        settler.m_nFrame = 1;
        settler.m_pWalking->SetTarget((int)m_nDestination, m_nState == 0xA ? 0x1000 : 0);
        m_nState = 6;
        settler.m_nAction = 5;
        UpdateWalk(settler);
        return;
    case 0xD:
        if (!CheckHome(settler))
            return;
        settler.m_nAction = 10;
        settler.Schedule(m_nStepTicks);
        return;
    case 0xE:
        if (!CheckHome(settler))
            return;
        settler.m_nFrame = 0;
        settler.m_pWalking->SetTarget((int)static_cast<CBuilding *>(GetEntity(m_nHome))->m_nDoorPosition, 0);
        m_nState = 6;
        settler.m_nAction = 5;
        UpdateWalk(settler);
        return;
    case 0x10:
        return;
    case 0x11:
        settler.m_nAction = 0;
        settler.Schedule(1);
        return;
    case 0x13: {
        if (!CheckHome(settler))
            return;
        CPile *pile = HomePile(m_nCarried);

        settler.m_pWalking->SetTarget(pile != NULL ? (int)pile->m_nPosition : -1, 0x1000);
        m_nState = 6;
        settler.m_nAction = 5;
        UpdateWalk(settler);
        return;
    }
    case 0x18:
        m_nDestination = 0;
        EnterHome(settler);
        return;
    case 0x1C: {
        settler.m_nAction = 10;
        unsigned int position = AnimalPosition();

        if (position == 0) {
            GoHome(settler);
            return;
        }
        settler.m_nDirection = (unsigned char)DirectionTo((int)(position & 0xFFFF) - (int)(settler.m_nPosition & 0xFFFF),
                                                          (int)(position >> 16) - (int)(settler.m_nPosition >> 16));
        settler.Schedule(m_nStepTicks);
        return;
    }
    default:
        BBSupportTracePrintF(3, "HunterJob::TakeJob unknown task %d", m_nState);
        return;
    }
}

void CHunterRole::ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event)
{
    switch (event.event) {
    case 1:
        CHomeWorkerRole::ConvertEventIntoGoal(settler, event);
        return;
    case 5: {
        SetDestination(settler, event.data[2]);
        g_pBlocking[(int)(m_nDestination >> 16) * g_nMapSize + (int)(m_nDestination & 0xFFFF)] &= 0xDF;
        if (!CheckHome(settler))
            return;
        m_nTarget = (unsigned short)event.data[1];
        int index = SettlerAnimList(settler.m_nOwner & 0xF, settler.m_nType, 1);

        settler.SetJob(GetJobList(settler.m_nOwner & 0xF, index), index);
        return;
    }
    case 9:
        settler.m_nFlags |= 0x100;
        Abort(settler);
        return;
    default:
        if (!CheckHome(settler) || (settler.m_nFlags & 0x20000000) != 0)
            return;
        BBSupportTracePrintF(3, "ConvertEventIntoGoal HunterRole: unknown event %d", event.event);
        settler.Schedule(1);
        return;
    }
}

// 0x00450460: the meat he carries goes onto the ground.
void CHunterRole::Abort(CSettler &settler)
{
    if (m_nCarried != 0)
        AddPilesAround((int)(settler.m_nPosition & 0xFFFF), (int)(settler.m_nPosition >> 16), m_nCarried, 1);
    m_nCarried = 0;
    ISettlerRole::Abort(settler);
}
