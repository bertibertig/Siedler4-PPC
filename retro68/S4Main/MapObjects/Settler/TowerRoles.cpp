// S4_Main.exe: CDoorRole and CTowerSoldierRole (TowerRoles.h; file name
// inferred).

#include "win32.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Settler/TowerRoles.h"
#include "Pathing/Walking.h"

void CDoorRole::Init(CSettler &settler)
{
    m_nSelf = settler.m_nId;
}

CTowerSoldierRole::CTowerSoldierRole()
    : m_nPlace(0), m_nPlaceKind(0), m_nPlaceDirection(0), m_nPlaceTick(0)
{
}

void CTowerSoldierRole::Init(CSettler &settler)
{
    m_nSelf = settler.m_nId;
    settler.m_nAction = 10;
    m_nPlace = m_nPlaceKind = m_nPlaceDirection = 0;
}

void CTowerSoldierRole::MakeWalking(CSettler &settler)
{
    settler.m_pWalking = new CWalkingNormal(0, settler.m_nOwner >> 4);
    settler.m_pWalking->SetTarget(-1, 0);
}

void CTowerSoldierRole::StartGoal(CSettler &settler)
{
    TakeGoal(settler, settler.CurrentGoal());
    if (m_nState == 0x10)
        settler.Schedule(m_nStepTicks);
    else if (m_nState == 0x11)
        settler.Schedule(1);
}

void CTowerSoldierRole::SetPlace(int place, int kind, int direction)
{
    m_nPlace = (unsigned char)place;
    m_nPlaceKind = (unsigned char)kind;
    m_nPlaceDirection = (unsigned char)direction;
    m_nPlaceTick = kind == 3 ? g_gameLogic.tick : 0;
}

// 0x0045EB00, without an enemy in reach: a soldier at the tower's foot
// waits to be called, one on top looks out again.
void CTowerSoldierRole::LogicUpdate(CSettler &settler)
{
    if (m_nState != 0x11 || m_nPlaceKind == 0)
        return;
    m_nTarget = 0;
    settler.m_nDirection = m_nPlaceDirection;
    unsigned int random = g_gameLogic.Random();
    settler.Schedule((m_nPlaceKind != 3 ? 0x1B : 0) + 4 - (int)(random & 3));
}
