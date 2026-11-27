// S4_Main.exe: CCarrierRole (CarrierRole.h; file name inferred).

#include "win32.h"
#include "MapObjects/Settler/CarrierRole.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Building/Building.h"
#include "MapObjects/Pile/Pile.h"
#include "Economy/EcoSector.h"
#include "Pathing/Walking.h"
#include "Pathing/Tiling.h"
#include "MapObjects/Vehicle/Vehicle.h"

namespace {

// The new worker's home and its way there (the ends of 0x00445FE0's case
// 0x16 and 0x00445880's case 0x27).
void GoToHome(CSettler &settler, unsigned short home)
{
    settler.m_pRole->SetHome(home);
    SEntityEvent event;

    event.event = 1;
    event.type = 0;
    event.data[0] = home;
    event.data[1] = 0;
    event.data[2] = 0;
    settler.SetEvent(event);
}

}  // namespace

CCarrierRole::CCarrierRole()
    : m_nPile(0), m_nCarried(0), m_nWorkerType(0), m_nTarget(0), m_nIdleTimer(0),
      m_nIdleAfter((unsigned short)(g_gameLogic.Random() % 300 + 300))
{
}

// 0x00445450
void CCarrierRole::Init(CSettler &settler)
{
    m_nSelf = settler.m_nId;
    m_nCarried = 0;
    m_nWorkerType = 0;
    m_nPile = 0;
    m_nTarget = 0;
    BlockListRemove(&settler);
    BlockListAdd(&settler);
    settler.m_nFlags &= 0xFFFCDDFF;
    CEcoSector *sector = EcoSectorOfPlayer(settler.m_nPosition, settler.m_nOwner >> 4);

    if (sector != NULL)
        sector->ListSettler(settler.m_nType, settler.m_nId);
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

// 0x004455F0. Not yet: state 0x14 (a worker's tool).
void CCarrierRole::Update(CSettler &settler)
{
    switch (m_nState) {
    case 0x17: {
        // the good into the vehicle (home)
        if (m_nHome == 0) {
            Abort(settler);
            return;
        }
        CVehicle *vehicle = static_cast<CVehicle *>(GetEntity(m_nHome));

        vehicle->GoodArrived(m_nCarried, 1);
        vehicle->Release(settler.m_nId);
        m_nCarried = 0;
        Abort(settler);
        GoBack(settler);
        return;
    }
    case 0x15: {
        // Half of the picture down, the good on the target, the other half up.
        if (m_nTarget == 0) {
            Abort(settler);
            return;
        }
        int half = m_nFrames >> 1;

        m_nStepTicks = (signed char)(m_nStepTicks - half);
        if (m_nStepTicks < half) {
            Abort(settler);
            GoBack(settler);
            return;
        }
        IEntity *target = GetEntity(m_nTarget);

        if (target != NULL && target->m_nKind == 0x10)
            static_cast<CPile *>(target)->TakeReserved(settler.m_nId);
        m_nCarried = 0;
        settler.Schedule(half - 1);
        return;
    }
    case 6:
        settler.m_nProgress = 0;
        UpdateWalk(settler);
        return;
    case 0x10:
        NextGoal(settler);
        return;
    case 0x16: {
        // Half of the picture down, the good, the other half up.
        int half = m_nFrames >> 1;

        m_nStepTicks = (signed char)(m_nStepTicks - half);
        if (m_nStepTicks < half) {
            NextGoal(settler);
            return;
        }
        if (m_nPile == 0) {
            Abort(settler);
            return;
        }
        CPile *pile = static_cast<CPile *>(GetEntity(m_nPile));
        m_nCarried = pile->m_nGood;
        pile->TakeReserved(settler.m_nId);
        settler.Schedule(half);
        return;
    }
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

// 0x00445880. Not yet: the goals 0x14, 0x26.
void CCarrierRole::StartGoal(CSettler &settler)
{
    settler.m_nFlags &= 0xFFEFFFFF;
    TakeGoal(settler, settler.CurrentGoal());
    switch (m_nState) {
    case 0xA:
    case 0x25:
        // to the goal's offset from the destination (0x25 with flag 0x2000)
        if (m_nCarried != 0)
            settler.m_nJob = (unsigned short)(settler.m_nJob + m_nCarried);
        settler.m_nFrame = 1;
        m_nDestination += ((unsigned int)(short)m_nY << 16) + (unsigned int)(short)m_nX;
        settler.m_pWalking->SetTarget((int)m_nDestination, m_nState == 0x25 ? 0x2000 : 0);
        m_nState = 6;
        settler.m_nAction = 5;
        UpdateWalk(settler);
        return;
    case 0x18: {
        // into the home: a building's +0x4C (a ship's +0x80 is not in yet)
        if (m_nHome == 0)
            return;
        settler.m_nAction = 10;
        settler.m_nFlags &= 0xFFFFFEFF;
        IEntity *home = GetEntity(m_nHome);

        if (home != NULL && home->m_nKind == 8) {
            CBuilding *building = static_cast<CBuilding *>(home);

            building->m_pRole->Enter(building, settler.m_nId);
        } else if (home != NULL && home->m_nKind == 4) {
            static_cast<CVehicle *>(home)->PassengerArrived(settler.m_nId);
        }
        return;
    }
    case 0x17:
        settler.m_nAction = 10;
        settler.Schedule(m_nStepTicks);
        return;
    case 0x13:
        // to the target with the good's walk
        if (m_nTarget == 0 || GetEntity(m_nTarget) == NULL) {
            Abort(settler);
            return;
        }
        settler.m_nJob = (unsigned short)(settler.m_nJob + m_nCarried);
        settler.m_pWalking->SetTarget((int)GetEntity(m_nTarget)->m_nPosition, 0x1000);
        m_nState = 6;
        settler.m_nAction = 5;
        UpdateWalk(settler);
        return;
    case 0x15:
        settler.m_nAction = 10;
        settler.m_nFrame = m_nFrames == 0 ? 0 : (unsigned char)(m_nFrames - 1);
        settler.Schedule(m_nStepTicks / 2);
        return;
    case 0x12:
        if (m_nPile == 0) {
            Abort(settler);
            return;
        }
        m_nOrigin = settler.m_nPosition;
        settler.m_pWalking->SetTarget((int)GetEntity(m_nPile)->m_nPosition, 0x1000);
        m_nState = 6;
        settler.m_nAction = 5;
        UpdateWalk(settler);
        return;
    case 0x16:
        settler.m_nAction = 10;
        settler.Schedule(m_nStepTicks / 2 - 1);
        return;
    case 0x1A:
        if (m_nWorkerType != 0) {
            ChangeToWorker(settler, true);
            return;
        }
        Abort(settler);
        return;
    case 0x27:
        if (m_nWorkerType != 0 && m_nHome != 0) {
            // The role is gone afterwards.
            unsigned short home = m_nHome;

            ChangeToWorker(settler, false);
            GoToHome(settler, home);
            return;
        }
        Abort(settler);
        return;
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

// 0x00445FE0. Not yet: the building sites' transport (0x1A) and the
// strike (0x1B), the AI's events 0x12 and 0x15.
void CCarrierRole::ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event)
{
    switch (event.event) {
    case 0xB: {
        // a good from the pile data[1] to the entity data[2] (list 0x99)
        CPile *pile = static_cast<CPile *>(GetEntity(event.data[1]));
        CVehicle *target = static_cast<CVehicle *>(GetEntity(event.data[2]));
        int good = pile->m_nGood;

        if (m_nHome == 0) {
            Abort(settler);
            target->GoodCancelled(good, 1);
            return;
        }
        if (m_nPile == 0) {
            Abort(settler);
            return;
        }
        unsigned int tile = target->UnloadTile();

        if (tile == 0) {
            Abort(settler);
            target->GoodCancelled(good, 1);
            return;
        }
        SetDestination(settler, tile);
        settler.SetJob(GetJobList(settler.m_nOwner & 0xF, 0x99), 0x99);
        target->GoodRequested(good, 1);
        return;
    }
    case 0x18:
        // into the vehicle data[0] (the carrier stays out of its sector's
        // list when it cannot, as in the original)
        if (!IntoVehicle(settler, event.data[0])) {
            settler.m_nFlags |= 0x2000;
            settler.SetJob(GetJobList(settler.m_nOwner & 0xF, settler.m_nType), settler.m_nType);
            return;
        }
        static_cast<CVehicle *>(GetEntity(event.data[0]))->Link(settler.m_nId);
        settler.m_nFlags &= ~0x2200u;
        return;
    case 0x19: {
        // out of the vehicle onto the tile data[1]
        int x = (int)(event.data[1] & 0xFFFF), y = (int)event.data[1] >> 16;

        PlaceSettlerNear(settler.m_nId, x, y);
        BlockListAdd(&settler);
        settler.m_nFlags = (settler.m_nFlags & 0xFFFF7FFF) | 0x100;
        settler.AssignJob();
        CEcoSector *sector = EcoSectorAt(settler.m_nPosition);

        if (sector != NULL && sector->m_nPlayer == settler.m_nOwner >> 4) {
            sector->ListSettler(1, settler.m_nId);
            sector->AddSettlerCount(1, 1);
            if (g_pTiling->Owner(x, y) != settler.m_nOwner >> 4)
                Abort(settler);
        }
        return;
    }
    case 0xA:
        if (m_nPile == event.data[1] || m_nTarget == event.data[2]) {
            settler.SetJob(GetJobList(settler.m_nOwner & 0xF, 0x98), 0x98);
            return;
        }
        break;
    case 1:
        if (m_nHome == event.data[0]) {
            SetDestination(settler, static_cast<CBuilding *>(GetEntity(m_nHome))->m_nDoorPosition);
            int index = SettlerAnimList(settler.m_nOwner & 0xF, settler.m_nType, 0);
            settler.SetJob(GetJobList(settler.m_nOwner & 0xF, index), index);
            return;
        }
        break;
    case 7:
    case 9:
        if (m_nHome == 0 || event.event != 7)
            Abort(settler);
        else
            settler.Schedule(1);
        return;
    case 0x14:
        if (m_nWorkerType != 0) {
            ChangeToWorker(settler, false);
            return;
        }
        break;
    case 0x15:
        if (m_nWorkerType != 0 && m_nPile != 0) {
            settler.SetJob(GetJobList(settler.m_nOwner & 0xF, 0x97), 0x97);
            return;
        }
        break;
    case 0x16:
        if (m_nWorkerType == event.data[0] && m_nHome == event.data[1]) {
            unsigned short home = m_nHome;

            ChangeToWorker(settler, false);
            GoToHome(settler, home);
            return;
        }
        break;
    case 0x17:
        if (m_nWorkerType == event.data[0] && m_nPile == event.data[1] && m_nHome == event.data[2]) {
            settler.SetJob(GetJobList(settler.m_nOwner & 0xF, 0xF0), 0xF0);
            return;
        }
        break;
    default:
        if ((settler.m_nFlags & 0x20000000) == 0)
            settler.Schedule(1);
        return;
    }
    Abort(settler);
}

// 0x004466C0. The role is gone afterwards.
void CCarrierRole::ChangeToWorker(CSettler &settler, bool list)
{
    int type = m_nWorkerType;
    CEcoSector *sector = EcoSectorAt(settler.m_nPosition);

    if (sector != NULL)
        sector->EndWorker(settler.m_nId);
    m_nWorkerType = 0;
    settler.ChangeType(type, true, list);
}

// 0x00445E80, 0x00459470. Not yet: the strike's list (0x004A16C0), the
// tile marks, a carrier outside its land (0x00449C20).
void CCarrierRole::Abort(CSettler &settler)
{
    // 0x00459470: a vehicle it works for lets it go (its +0x40). Port: a
    // building as the home keeps it, as so far.
    if (m_nHome != 0) {
        IEntity *home = GetEntity(m_nHome);

        if (home != NULL && (home->m_nKind == 2 || home->m_nKind == 4)) {
            static_cast<CVehicle *>(home)->Release(settler.m_nId);
            m_nHome = 0;
        }
    }
    CEcoSector *sector = EcoSectorAt(settler.m_nPosition);

    if (m_nCarried != 0) {
        AddPilesAround((int)(settler.m_nPosition & 0xFFFF), (int)(settler.m_nPosition >> 16), m_nCarried, 1);
        m_nCarried = 0;
    }
    if (m_nWorkerType != 0 && sector != NULL && (m_nWorkerType == 2 || m_nWorkerType == 3))
        sector->ChangeWorkerRequest(m_nWorkerType, 1);
    m_nWorkerType = 0;
    if (m_nTarget != 0)
        static_cast<CPile *>(GetEntity(m_nTarget))->CancelReserved(settler.m_nId);
    if (m_nPile != 0)
        static_cast<CPile *>(GetEntity(m_nPile))->CancelReserved(settler.m_nId);
    if ((settler.m_nFlags & 0x40) == 0 && sector != NULL && sector->m_nPlayer == settler.m_nOwner >> 4)
        sector->ListSettler(settler.m_nType, settler.m_nId);
    settler.AssignJob();
}

// 0x00445DF0: back to where it set out, when that is in the same eco sector.
void CCarrierRole::GoBack(CSettler &settler)
{
    if (EcoSectorAt(m_nOrigin) != EcoSectorAt(settler.m_nPosition))
        return;
    settler.m_nFrame = 1;
    settler.m_pWalking->SetTarget((int)m_nOrigin, 0);
    m_nState = 6;
    settler.m_nAction = 5;
    UpdateWalk(settler);
}

// 0x004465E0
void CCarrierRole::SetSlot(int slot, unsigned short id)
{
    if (slot == kRoleSlotPile)
        m_nPile = id;
    else if (slot == 1)
        m_nTarget = id;
    else
        ISettlerRole::SetSlot(slot, id);
}

// 0x004466A0
bool CCarrierRole::SetWorkerType(int type)
{
    m_nWorkerType = (unsigned char)type;
    return true;
}
