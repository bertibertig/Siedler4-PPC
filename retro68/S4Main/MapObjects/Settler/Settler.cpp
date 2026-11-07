// S4_Main.exe: CSettler (Settler.h; file name inferred).

#include "win32.h"
#include "s4_platform.h"
#include "s4_trace.h"
#include "CGameType.h"
#include "ExeData.h"
#include "GfxManager.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Settler/SettlerRole.h"
#include "MapObjects/Pile/Pile.h"
#include "Economy/EcoSector.h"
#include "Pathing/Walking.h"

extern CGfxManager *g_pGfxManager;

int PlayerTribe(int player)
{
    if (g_pGameSettings == NULL || player < 1 || player > kSettingsPlayers)
        return 0;
    int tribe = g_pGameSettings->m_nTribe[player - 1];
    return tribe >= 0 && tribe < 5 ? tribe : 0;
}

// The class of a settler type (S4ExeData.dat "settlerclasses", 0x00454A30
// copies it to 0x0072E0B4): 2 a soldier for the ground places, 3 one for
// the top places; 0 a civilian.
int SettlerClass(int type)
{
    unsigned int size;
    const unsigned char *table = GetExeTable("settlerclasses", &size);

    for (unsigned int at = 0; table != NULL && at + 4 <= size && table[at] != 0; at += 4) {
        if (table[at] == type)
            return table[at + 1];
    }
    return 0;
}

bool PlayerExists(int player)
{
    return player >= 1 && player <= 8 && (g_pGameSettings == NULL || player <= g_pGameSettings->m_nPlayerSlots);
}

int PlayerTeam(int player)
{
    if (g_pGameSettings == NULL || player < 1 || player > kSettingsPlayers)
        return player;
    return g_pGameSettings->m_nTeam[player - 1];
}

int PlayerColour(int player)
{
    if (player < 1 || player > kSettingsPlayers)
        return 0;
    if (g_pGameSettings == NULL)
        return player - 1;
    return g_pGameSettings->m_nColour[player - 1] & 7;
}

// 0x00453180. Not yet: a civilian (class 0) counted to its territory's
// settlement (0x0049A910, 0x0049A730), +0x21 from the type's table.
CSettler::CSettler(int x, int y, int type, int player, int id, ISettlerRole *role)
    : IEntity(id), m_nOwner(0), m_nFrame(0), m_nJob(0), m_nAnimTick(0), m_nDirection(0), m_nProgress(0),
      m_nAction(0), m_nListIndex(0), m_pWalking(NULL), m_pGoals(NULL), m_nGoal(0), m_pRole(role)
{
    m_nPosition = (unsigned int)(y << 16 | x);
    m_nKind = 1;
    m_nType = (unsigned short)type;
    m_nDirection = (unsigned char)(g_gameLogic.Random() % 6);
    m_nOwner = (unsigned char)(player << 4 | PlayerTribe(player));
    S4TRACE("CSettler::CSettler(): entity id %u, player %u, settler type %u, position (%u, %u)", id, player, type, x, y);
    m_nFlags = (m_nFlags & 0xFFFFD7FF) | 0x2001100;
    m_nFlags |= (unsigned int)SettlerClass(type);
    if ((m_nFlags & 0xF) == 0) {
        CEcoSector *sector = EcoSectorOfPlayer(m_nPosition, player);

        if (sector != NULL) {
            sector->AddSettlerCount(type, 1);
            if (type != 1)
                sector->ListSettler(type, id);
        }
    }
    g_pMovingLayer[y * g_nMapSize + x] = (unsigned short)id;
    m_fInsideX = m_fInsideY = 0.0f;
    if (m_pRole == NULL) {
        // Port: a role not reconstructed yet stands with its first picture.
        m_nJob = (unsigned short)g_pGfxManager->GetSettlerFirstJob(m_nOwner & 0xF, type);
        return;
    }
    m_pRole->MakeWalking(*this);
    m_pRole->Init(*this);
    AssignJob();
}

// 0x004534D0
CSettler::CSettler(int x, int y, int player, int id, ISettlerRole *role)
    : IEntity(id), m_nOwner(0), m_nFrame(0), m_nJob(0), m_nAnimTick(0), m_nDirection(0), m_nProgress(0),
      m_nAction(10), m_nListIndex(0), m_pWalking(NULL), m_pGoals(NULL), m_nGoal(0), m_pRole(role)
{
    m_nPosition = (unsigned int)(y << 16 | x);
    g_pMovingLayer[y * g_nMapSize + x] = (unsigned short)id;
    m_nKind = 1;
    m_nType = 0x45;
    m_nOwner = (unsigned char)(player << 4 | PlayerTribe(player));
    m_nFlags = (m_nFlags & 0xFFFDD6FF) | 0x201000D;
    m_fInsideX = m_fInsideY = 0.0f;
    m_pRole->Init(*this);
    SetJob(GetJobList(m_nOwner & 0xF, 1), 1);
}

CSettler::~CSettler()
{
    delete m_pRole;
    delete m_pWalking;
}

// 0x00454510. Flag 0x80 (the role's check +0x3C first) is not set by
// anything reconstructed yet.
void CSettler::LogicUpdate()
{
    if ((m_nFlags & 0x4000000) != 0 || m_pRole == NULL)
        return;
    if (!ProcessEvents())
        m_pRole->LogicUpdate(*this);
}

// 0x00471130
void CSettler::SetEvent(const SEntityEvent &event)
{
    S4TRACE("SetEvent(): id %u, event %u, type %u", m_nId, event.event, event.type);
    if ((m_nFlags & 0x20000000) == 0)
        Schedule(1);
    m_events.push_back(event);
}

// 0x00470CD0. The role marks an event it took with flag 0x80000000.
bool CSettler::ProcessEvents()
{
    bool left = false;

    while (!m_events.empty()) {
        SEntityEvent event = m_events.front();
        m_events.pop_front();
        m_nFlags &= 0x7FFFFFFF;
        S4TRACE("ConvertEventIntoGoal(): event %u, type %u, data %u, %u, %u", event.event, event.type, event.data[0], event.data[1], event.data[2]);
        if (m_pRole != NULL)
            m_pRole->ConvertEventIntoGoal(*this, event);
        left = (m_nFlags & 0x80000000) == 0;
    }
    return left;
}

// 0x00454590. Not yet: the fog of war at the new tile (0x00526060).
unsigned int CSettler::Step(unsigned int direction)
{
    if ((m_nFlags & 0x4000000) != 0)
        return 0xFFFFFFFF;
    unsigned int step = direction & 0xF;
    if (step >= 6)
        return direction;
    int x = (int)(m_nPosition & 0xFFFF), y = (int)(m_nPosition >> 16);
    int here = y * g_nMapSize + x;
    unsigned int position = m_nPosition + (unsigned int)kDirectionStep[step];
    int next = (int)(position >> 16) * g_nMapSize + (int)(position & 0xFFFF);
    // 0x0047A050, 0x0047A040: the walking's +0x14 and +0x18
    if (m_pWalking == NULL || !m_pWalking->Allowed(next) || !m_pWalking->Free(next))
        return direction | 0x88;
    g_pMovingLayer[here] = 0;
    g_pMovingLayer[next] = m_nId;
    m_nDirection = (unsigned char)step;
    m_nPosition = position;
    m_nProgress = 0xFF;
    BlockListMove(this);
    if (m_nType == 1 && (direction & 0x10) == 0)
        WearPath(next);
    return direction;
}

unsigned int CSettler::WalkStep()
{
    if ((m_nFlags & 0x4000000) != 0)
        return 0xFFFFFFFF;
    if (m_pWalking == NULL)
        return 0x48;
    return Step(m_pWalking->Walk(m_nPosition));
}

void CSettler::Schedule(int ticks)
{
    m_nUpdateSlot = RegisterForLogicUpdate(ticks, m_nId);
}

// 0x00453FB0
void CSettler::SetJob(const SSettlerGoalList *list, int index)
{
    if ((m_nFlags & 0x4000000) != 0)
        return;
    if (list == NULL) {
        AssignJob();
        return;
    }
    m_pGoals = list;
    m_nListIndex = (unsigned short)index;
    m_nGoal = 0;
    m_pRole->StartGoal(*this);
}

// 0x00454010. Port: a type without a list (0x00585FC0 found no job) stays
// as it is; the original would go on with a NULL list.
void CSettler::AssignJob()
{
    const SSettlerGoalList *list = GetJobList(m_nOwner & 0xF, m_nType);

    if (list != NULL)
        SetJob(list, m_nType);
}

// 0x00453AF0
void CSettler::ReplaceRole(ISettlerRole *role)
{
    delete m_pRole;
    delete m_pWalking;
    m_pWalking = NULL;
    m_pRole = role;
    m_pRole->MakeWalking(*this);
    m_pRole->Init(*this);
}

// Not yet: the sector count flag 0x10000000, the role's vtable +0x40
// (settler, -1), the death's sound for a visible one (0x29 with a random
// variant; it draws from the generator: settlers without a class, or the
// role kind 0x12).
void CSettler::OnKilled()
{
    // 0x004729F0, 0x004729B0
    if ((m_nFlags & 0x8000) == 0) {
        m_nFlags |= 0x8000;
        g_pMovingLayer[(m_nPosition >> 16) * (unsigned int)g_nMapSize + (m_nPosition & 0xFFFF)] = 0;
    }
    UnregisterLogicUpdate(m_nUpdateSlot, m_nId);
    if (m_nType < 0x43 && (m_nFlags & 0xF) != 0 && (m_nFlags & 0x100) != 0)
        S4Log("unported: a killed soldier's sound and its draw (0x004539D0)");
    RemoveSettler(this);
}

// 0x00453C50
void CSettler::ChangeType(int type, bool assign, bool list)
{
    if ((m_nFlags & 0x4000000) != 0)
        return;
    CEcoSector *sector = EcoSectorOfPlayer(m_nPosition, m_nOwner >> 4);

    if (sector == NULL)
        return;
    if (type == 1 && SettlerTool(m_nOwner & 0xF, m_nType) != 0)
        AddPilesAround((int)(m_nPosition & 0xFFFF), (int)(m_nPosition >> 16), SettlerTool(m_nOwner & 0xF, m_nType), 1);
    if ((m_nFlags & 0xF) != 0)
        UnlistSoldier(this);
    PlayerSettlerRemoved(m_nOwner >> 4, m_nType);
    if ((m_nFlags & 0xF) == 0)
        sector->AddSettlerCount(m_nType, -1);
    BlockListRemove(this);
    m_nType = (unsigned short)type;
    m_nFlags = (unsigned int)SettlerClass(type) | (m_nFlags & 0xEFFFFFF0);
    BlockListAdd(this);
    ISettlerRole *role = MakeSettlerRole(m_nOwner & 0xF, type);
    ReplaceRole(role);
    if (assign)
        AssignJob();
    PlayerSettlerAdded(m_nOwner >> 4, type);
    if ((m_nFlags & 0xF) != 0)
        ListSoldier(this);
    if ((m_nFlags & 0xF) == 0) {
        sector->AddSettlerCount(type, 1);
        if (list)
            sector->ListSettler(type, m_nId);
    }
}

// 0x00479FF0
void CSettler::ProgressDown(unsigned int amount)
{
    unsigned char progress = m_nProgress;

    if (progress <= amount)
        m_nProgress = 0;
    else if (progress != 0xFF)
        m_nProgress = (unsigned char)(progress - amount);
    else
        m_nProgress = (unsigned char)(0 - amount);
}

// 0x004544B0. Not yet: the role's update before (0x00458CE0).
void CSettler::GetInsideGfxInfo(SGfxObjectPart *part)
{
    if ((m_nFlags & 0x100) == 0)
        return;
    SGfxGuiImage image;
    g_pGfxManager->GetSettlerFrame(&image, m_nOwner & 0xF, m_nJob, m_nFrame, (signed char)m_nDirection);
    part->image = image.image;
    part->palette = image.palette;
    // ftol: toward zero
    part->x = (int)m_fInsideX;
    part->y = (int)m_fInsideY;
}

// 0x004540A0, the common branch.
SGfxObjectInfo *CSettler::GetGfxInfo()
{
    if ((m_nFlags & 0x4000000) != 0 || !Shown())
        return NULL;
    if (m_pRole != NULL)
        m_pRole->Animate(*this);
    SGfxGuiImage image;
    g_pGfxManager->GetSettlerImage(&image, m_nOwner & 0xF, m_nJob, m_nFrame, (signed char)m_nDirection);
    g_gfxInfo.image = image.image;
    g_gfxInfo.palette = image.palette;
    g_gfxInfo.direction = (m_nFlags & 0x800) ? 0xFF : m_nDirection;
    g_gfxInfo.icon[2] = 0;
    g_gfxInfo.progress = m_nProgress;
    g_gfxInfo.colour = (unsigned char)PlayerColour(m_nOwner >> 4);
    g_gfxInfo.visible = Shown();
    g_gfxInfo.kind = m_nKind;
    return &g_gfxInfo;
}
