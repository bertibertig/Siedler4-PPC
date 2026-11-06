// S4_Main.exe: CSoldierRole and CWarriorBehavior (SoldierRole.h; file
// name inferred).

#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "GfxManager.h"
#include "BB_Support/BBSupport.h"
#include "MapObjects/Building/Building.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Settler/SoldierRole.h"
#include "Pathing/Walking.h"

extern CGfxManager *g_pGfxManager;

namespace {

SSettlerGoal Goal(int type, int x, int y, int job, int frames)
{
    SSettlerGoal goal;

    memset(&goal, 0, sizeof(goal));
    goal.type = (unsigned char)type;
    goal.direction = -1;
    goal.stepTicks = -1;
    goal.frames = (unsigned char)frames;
    goal.x = (unsigned short)x;
    goal.y = (unsigned short)y;
    goal.job = (unsigned short)job;
    goal.shown = 1;
    goal.frameZero = 1;
    return goal;
}

}  // namespace

CWarriorBehavior::CWarriorBehavior()
    : m_nMode(0), m_nFlags(0), m_nEnemy(0), m_nTarget(-1), m_nWalkFlags(0), m_nNextSearch(0)
{
}

// 0x0047B350. Not yet: the enemy search's table per settler type
// (0x00778A68 + class * 100 into +0x04), mode 0x700000 (an enemy as the
// target).
void CWarriorBehavior::SetTarget(CSoldierRole &, CSettler &settler, int target, unsigned int flags)
{
    if ((flags & 0x700000) == 0)
        target = -1;
    m_nTarget = target;
    m_nWalkFlags = (unsigned int)(settler.m_nOwner >> 4) | (flags & 0xFFFFFFF0u);
    switch (flags & 0x700000) {
    case 0x100000: m_nMode = 1; break;
    case 0x200000: case 0x300000: m_nMode = 4; break;
    case 0x500000: m_nMode = 6; break;
    case 0x600000: m_nMode = 7; break;
    default: m_nMode = 0; break;
    }
    m_nFlags = 0;
    m_nEnemy = 0;
    m_nNextSearch = 0;
    if (settler.m_pWalking != NULL)
        settler.m_pWalking->SetTarget(target, (m_nWalkFlags & 0x1060) | 0x2000);
}

// 0x0047B780. Not yet: the enemy search every 30 ticks (the table's +0x00
// / +0x08 / +0x0C, 0x0047CE60, 0x0047C010) and the attack (+0x0C) in
// modes 0, 1 and 6; modes 6 and 7.
void CWarriorBehavior::Update(CSoldierRole &role, CSettler &settler, unsigned int tick)
{
    switch (m_nMode) {
    case 0:
    case 1: {
        if (tick >= m_nNextSearch) {
            m_nFlags &= ~2;
            m_nNextSearch = tick + 30;
        }
        unsigned int result = role.Step(settler);
        if ((result & kWalkDone) == 0 || m_nTarget == -1)
            return;
        if (settler.m_pWalking != NULL && m_nTarget != settler.m_pWalking->GetTarget()) {
            settler.m_pWalking->SetTarget(m_nTarget, (m_nWalkFlags & 0x1060) | 0x2000);
            return;
        }
        m_nMode = 8;
        return;
    }
    case 4:
        if ((role.Step(settler) & kWalkDone) != 0)
            m_nMode = 8;
        return;
    default:
        m_nMode = 0;
        role.Arrived(settler);
        return;
    }
}

CSoldierRole::CSoldierRole()
    : m_bRestart(false), m_nCurrent(0)
{
}

// 0x0045CFF0: the walking, without a Reset.
void CSoldierRole::MakeWalking(CSettler &settler)
{
    settler.m_pWalking = new CWalkingNormal(0, settler.m_nOwner >> 4);
}

// 0x0045B7D0. Not yet: +0x60, the type's values.
void CSoldierRole::Init(CSettler &settler)
{
    m_nSelf = settler.m_nId;
    m_bRestart = false;
    settler.m_nFlags |= 0x32000 | (unsigned int)SettlerClass(settler.m_nType);
    BlockListRemove(&settler);
    BlockListAdd(&settler);
    m_behavior.SetTarget(*this, settler, -1, 0);
    m_nState = 0x1B;
}

// 0x0045B8C0. Not yet: the fight states 0x10 and 0x22, the medics'
// healing count (types 0x23-0x25), walking without the behavior when the
// settler has flags 0xC00000 (0x0045B860, the walking's +0x10).
void CSoldierRole::Update(CSettler &settler)
{
    if (m_bRestart) {
        m_bRestart = false;
        StartGoal(settler);
        if (m_nState != 0x1B)
            return;
    }
    if ((settler.m_nFlags & 0xC00000) != 0) {
        settler.Schedule(1);
        return;
    }
    m_behavior.Update(*this, settler, g_gameLogic.tick);
}

// 0x0045BE40. Not yet: the fight states 0x10 and 0x22.
void CSoldierRole::UpdateJob(CSettler &settler)
{
    switch (m_nState) {
    case 0x18:
        return;
    case 0x1B:
        if ((m_nResult & 8) == 0) {
            if (m_nFrames != 0)
                settler.m_nFrame = (unsigned char)((settler.m_nFrame + m_nTicks) % m_nFrames);
            if (settler.m_nFrame == 0)
                settler.m_nFrame = 1;
            if (m_nStepTicks != 0)
                settler.ProgressDown((unsigned int)((int)((unsigned int)m_nTicks << 8) / (int)m_nStepTicks));
        } else {
            settler.m_nFrame = 0;
        }
        return;
    default:
        BBSupportTracePrintF(3, "SoldierRole::UpdateJob unknown task %d", m_nState);
        return;
    }
}

// 0x0045C600, events 1 (a building calls the soldier, 0x004558E0) and
// 0x11 (the player's order, SendSettlers). Not yet: the other events
// (7, 9, 0x18, 0x19, 0x1C), a friendly tower or ship at the target
// (0x00452E80, 0x00454700, 0x0045CCD0).
void CSoldierRole::ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event)
{
    if (event.event == 1) {
        if (m_nHome == 0)
            Abort(settler);
        else
            GoToBuilding(settler, m_nHome);
        return;
    }
    if (event.event != 0x11)
        return;
    if ((settler.m_nFlags & 0x2000) == 0) {
        settler.m_nFlags |= 0x80000000;
        return;
    }
    if (event.type != 0xD)
        return;
    unsigned int place = event.data[1];
    WalkTo(settler, (int)(place & 0xFFFF), (int)place >> 16, event.data[0]);
    settler.m_nFlags |= 0x80000000;
}

// 0x0045CCD0: to the building's door (walk mode 0x200000), then its
// second default list (stand, go in; JobInfo.cpp). Not yet: the AI's
// event 0x12 (not for type 0x18).
void CSoldierRole::GoToBuilding(CSettler &settler, unsigned short id)
{
    CBuilding *building = static_cast<CBuilding *>(GetEntity(id));
    int tribe = settler.m_nOwner & 0xF;
    int index = SettlerAnimList(tribe, settler.m_nType, 0);

    m_behavior.SetTarget(*this, settler, (int)building->m_nDoorPosition, 0x200000);
    // Port: the order's goals give way to the list (one goal list in the
    // original, the settler's +0x58).
    m_goals.clear();
    m_nCurrent = 0;
    settler.SetJob(GetJobList(tribe, index), index);
    settler.m_nFlags &= 0xFFFFDDFF;
}

// 0x0045C550. Not yet: patrols (back to the first goal when the wait goal
// has flags bit 0, more than two goals and the target is more than 3
// tiles away).
void CSoldierRole::NextGoal(CSettler &settler)
{
    if (m_goals.empty()) {
        if (settler.CurrentGoal().type == 0x11) {
            if (m_bRestart) {
                m_bRestart = false;
                StartGoal(settler);
            }
            return;
        }
        ++settler.m_nGoal;
        m_bRestart = false;
        StartGoal(settler);
        return;
    }
    if (m_nCurrent < m_goals.size() && m_goals[m_nCurrent].type == 0x11) {
        if (m_bRestart) {
            m_bRestart = false;
            StartGoal(settler);
        }
        return;
    }
    ++m_nCurrent;
    m_bRestart = false;
    StartGoal(settler);
}

// 0x0045C1E0. Not yet: goals 0x10 / 0x22 (fight); 0x18 into a ship or a
// vehicle (kinds 2, 4, 0x40).
void CSoldierRole::StartGoal(CSettler &settler)
{
    if (!m_goals.empty() && m_nCurrent >= m_goals.size())
        return;
    const SSettlerGoal &goal = m_goals.empty() ? settler.CurrentGoal() : m_goals[m_nCurrent];
    unsigned short job = settler.m_nJob;
    unsigned char frame = settler.m_nFrame;
    TakeGoal(settler, goal);
    switch (goal.type) {
    case 7:
    case 8:
    case 9: {
        unsigned int mode = goal.type == 9 ? 0x500000 : goal.type == 8 ? 0x200000 : 0x100000;
        m_nState = 0x1B;
        settler.m_nAction = 5;
        if (job == settler.m_nJob && frame != 0 && frame < m_nFrames)
            settler.m_nFrame = frame;
        else
            settler.m_nFrame = 1;
        m_nResult = 0x80;
        // the free place nearest the goal (0x00474440 for one settler)
        unsigned int places[100];
        FormationPlaces(m_nX, m_nY, 1, 1, settler.m_nPosition, places);
        m_nY = (unsigned short)(places[0] >> 16);
        m_nX = (unsigned short)(places[0] & 0xFFFF);
        m_behavior.SetTarget(*this, settler, (int)places[0], mode);
        return;
    }
    case 0x0A:
        // the walk to the target the event set (0x0045CCD0) goes on
        m_nState = 0x1B;
        settler.m_nAction = 5;
        settler.Schedule(1);
        settler.m_nFrame = 1;
        m_nResult = 1;
        return;
    case 0x11:
        m_nState = 0x1B;
        settler.m_nAction = 0;
        settler.Schedule(1);
        m_behavior.SetTarget(*this, settler, -1, 0);
        return;
    case 0x18: {
        // into the home: the building's role takes the settler (and may
        // replace this role, so nothing of it is used afterwards)
        settler.m_nAction = 10;
        UnregisterLogicUpdate(settler.m_nUpdateSlot, settler.m_nId);
        BlockListRemove(&settler);
        g_pMovingLayer[(settler.m_nPosition >> 16) * (unsigned int)g_nMapSize + (settler.m_nPosition & 0xFFFF)] = 0;
        settler.m_nFlags |= 0x8000;
        IEntity *home = GetEntity(m_nHome);
        if (home == NULL) {
            Abort(settler);
            return;
        }
        if (home->m_nKind == 8) {
            CBuilding *building = static_cast<CBuilding *>(home);
            building->m_pRole->Enter(building, settler.m_nId);
        } else {
            BBSupportTracePrintF(1, "unported: soldier into entity kind %d (0x0045C1E0)", home->m_nKind);
        }
        return;
    }
    default:
        BBSupportTracePrintF(3, "SoldierJob::TakeJob unknown task %d", goal.type);
        return;
    }
}

// 0x0045BF10. Not yet: flags bit 0 (a patrol: first a goal at the own
// place, unless the target is nearer than 3 tiles); the settler's +0x48.
bool CSoldierRole::WalkTo(CSettler &settler, int x, int y, unsigned int flags)
{
    bool restart = true;

    flags &= ~1u;
    if (!m_goals.empty()) {
        if ((flags & 2) != 0 && m_nCurrent < m_goals.size() && m_goals[m_nCurrent].type != 0x11 &&
            m_goals.size() > 1) {
            // after the current goals: the wait at their end goes
            if (m_goals.back().type == 0x11)
                m_goals.pop_back();
            restart = false;
        } else {
            m_goals.clear();
        }
    }
    int tribe = settler.m_nOwner & 0xF;
    int job = g_pGfxManager->GetSettlerFirstJob(tribe, settler.m_nType);
    // 0x00585FA0: the frames of direction 2
    int frames = (int)g_pGfxManager->GetJobFrameCount(tribe + 0x14, (unsigned int)job, 2);
    int type = (flags & 8) != 0 ? 9 : (flags & 4) != 0 ? 8 : 7;
    m_goals.push_back(Goal(type, x, y, job, frames));
    m_goals.push_back(Goal(0x11, (int)(flags & 0xFFFF), 0, job, frames));
    if (!restart)
        return false;
    m_nCurrent = 0;
    m_bRestart = false;
    StartGoal(settler);
    return true;
}

void CSoldierRole::StepDone(CSettler &settler, unsigned int result)
{
    m_nResult = (unsigned char)result;
    if ((result & 0xF) < 6) {
        m_nStepTicks = 9;
        if ((settler.m_nFlags & 0xF) == 2)
            m_nStepTicks = 7;
        settler.Schedule(m_nStepTicks);
        settler.m_nProgress = 0xFF;
    } else {
        settler.Schedule(1);
    }
    settler.m_nAction = (result & 0x10) != 0 ? 0 : 5;
}

unsigned int CSoldierRole::Step(CSettler &settler)
{
    unsigned int result = settler.WalkStep();

    StepDone(settler, result);
    return result;
}

void CSoldierRole::Arrived(CSettler &settler)
{
    settler.Schedule(1);
    settler.m_nAction = 0;
    NextGoal(settler);
}
