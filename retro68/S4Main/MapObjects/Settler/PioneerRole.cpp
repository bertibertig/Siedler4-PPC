// S4_Main.exe: CPioneerRole (PioneerRole.h).
#include "win32.h"
#include "s4_platform.h"
#include "BB_Support/BBSupport.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Settler/PioneerRole.h"
#include "Pathing/TilesAndLinks.h"
#include "Pathing/Tiling.h"
#include "Pathing/Walking.h"
#include "Main/InputProcessor.h"
#include "MapObjects/Vehicle/Vehicle.h"

namespace {

const STileRegion &TileRegion(unsigned int x, unsigned int y)
{
    return g_pTileRegions[g_pTileLayer[0][y * (unsigned int)g_nMapSize + x]];
}

// The settler's goal pointer one on (the list's end, the index past the
// last goal, comes before its first).
void StepGoal(CSettler &settler)
{
    settler.m_nGoal = settler.m_nGoal >= settler.m_pGoals->size() ? 0 : settler.m_nGoal + 1;
}

} // namespace

// 0x00451BA0
bool PioneerCanClaim(int x, int y, const CSettler &settler, bool strict)
{
    unsigned int size = (unsigned int)g_nMapSize;
    unsigned int sx = settler.m_nPosition & 0xFFFF, sy = settler.m_nPosition >> 16;

    if (sy >= size || sx >= size)
        return false;
    unsigned int tile = (unsigned int)y * size + (unsigned int)x;
    const STileRegion &there = g_pTileRegions[g_pTileLayer[0][tile]];

    if (((TileRegion(sx, sy).sectors ^ there.sectors) & 0xFFFF) != 0)
        return false;
    if ((g_pBlocking[tile] & (strict ? 0xB9 : 0x99)) != 0)
        return false;
    if (strict && g_pMovingLayer[tile] != 0)
        return false;
    int owner = (int)(there.flags & 0xF);

    if (owner == 0)
        return true;
    if (PlayerTeam(owner) == PlayerTeam(settler.m_nOwner >> 4))
        return false;
    return (gLandscape[tile].light & 0x80) != 0;
}

CPioneerRole::CPioneerRole()
    : m_nCentreX(-1), m_nCentreY(-1), m_nTries(0), m_nSpiral(0)
{
    m_nDestination = 0;
}

// Port: the original takes a living settler out of its block's list here
// too; the port's callers do that (ChangeType, KillEntity), and at the map's
// shutdown the neighbours in the list are gone already.
CPioneerRole::~CPioneerRole()
{
    if (m_nDestination != 0 && g_pBlocking != NULL)
        g_pBlocking[(m_nDestination >> 16) * (unsigned int)g_nMapSize + (m_nDestination & 0xFFFF)] &= 0xDF;
}

void CPioneerRole::MakeWalking(CSettler &settler)
{
    settler.m_pWalking = new CWalkingNormal(0, settler.m_nOwner >> 4);
    settler.m_pWalking->SetTarget(-1, 0);
}

void CPioneerRole::Init(CSettler &settler)
{
    m_nSelf = settler.m_nId;
    settler.m_nFlags |= 0x32000;
    BlockListAdd(&settler);
}

void CPioneerRole::Update(CSettler &settler)
{
    switch (m_nState) {
    case 6:
        settler.m_nProgress = 0;
        UpdateWalk(settler);
        return;
    case 0x0D:
        settler.m_nGoal = 0;
        NextGoal(settler);
        return;
    case 0x10:
        ClaimTile(settler);
        StepGoal(settler);
        NextGoal(settler);
        return;
    case 0x1F:
        NextGoal(settler);
        return;
    }
}

void CPioneerRole::NextGoal(CSettler &settler)
{
    StepGoal(settler);
    if (settler.m_nGoal == settler.m_pGoals->size())
        StepGoal(settler);
    StartGoal(settler);
}

void CPioneerRole::StartGoal(CSettler &settler)
{
    unsigned int flags = settler.m_nFlags;

    settler.m_nFlags &= 0xFFEFFFFF;
    if (StartWalkGoal(settler))
        return;
    TakeGoal(settler, settler.CurrentGoal());
    switch (m_nState) {
    case 7:
        settler.m_nFrame = 1;
        if ((short)m_nX > 0 || (short)m_nY > 0)
            SetDestination(settler, (unsigned int)m_nY << 16 | m_nX);
        settler.m_pWalking->SetTarget((int)m_nDestination, 0);
        m_nState = 6;
        settler.m_nAction = 5;
        UpdateWalk(settler);
        return;
    case 0x0A:
    case 0x25:
        settler.m_nFrame = 1;
        settler.m_pWalking->SetTarget((int)m_nDestination, (flags & 0x100000) != 0 || m_nState == 0x25 ? 0x2000 : 0);
        m_nState = 6;
        settler.m_nAction = 5;
        UpdateWalk(settler);
        return;
    case 0x0D:
        if (FindTile(settler)) {
            NextGoal(settler);
            return;
        }
        m_nSpiral += 0x20;
        if (++m_nTries > 0x1C) {
            // 0x00451960: the type's list
            settler.SetJob(GetJobList(settler.m_nOwner & 0xF, settler.m_nType), settler.m_nType);
            return;
        }
        break;
    case 0x11:
        settler.m_nAction = 0;
        break;
    case 0x18: {
        // CHECKIN: aboard the vehicle (its +0x80)
        if (m_nHome == 0)
            return;
        settler.m_nAction = 10;
        IEntity *home = GetEntity(m_nHome);

        if (home != NULL)
            static_cast<CVehicle *>(home)->PassengerArrived(settler.m_nId);
        return;
    }
    case 0x1F:
        if (!PioneerCanClaim((int)(settler.m_nPosition & 0xFFFF), (int)(settler.m_nPosition >> 16), settler, false)) {
            ClearMark();
            StepGoal(settler);
            NextGoal(settler);
            return;
        }
        // fall through
    case 0x10:
        settler.m_nAction = 10;
        settler.Schedule(m_nStepTicks);
        return;
    default:
        return;
    }
    settler.Schedule(1);
}

void CPioneerRole::ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event)
{
    switch (event.event) {
    case 7:
        // Not yet: the AI's event 0x15
        settler.m_nFlags = (settler.m_nFlags & 0xFFFF7FFF) | 0x2000;
        settler.AssignJob();
        return;
    case 9:
        settler.m_nFlags |= 0x2000;
        Abort(settler);
        return;
    case 0x11: {
        ClearMark();
        if (event.type != 0xD)
            return;
        // 0x00452E80 with the target (data[2]): an own ship there, or the
        // ferry the pioneer is on (home), takes the order. Not yet: ships
        // (0x0046C610 finds none in the port).
        if ((int)event.data[2] > 0 && m_nHome != 0)
            BBSupportTracePrintF(1, "unported: pioneer order from a ferry (0x00452E80)");
        int x = (int)(event.data[1] & 0xFFFF), y = (int)event.data[1] >> 16;
        int index;

        if ((event.data[0] & 4) == 0) {
            m_nTries = 0;
            m_nSpiral = 0;
            m_nCentreX = x;
            m_nCentreY = y;
            index = 0xC0;
        } else {
            index = 0xC1;
        }
        SetDestination(settler, (unsigned int)y << 16 | (unsigned int)x);
        settler.SetJob(GetJobList(settler.m_nOwner & 0xF, index), index);
        return;
    }
    case 0x18:
        // into the vehicle data[0]. Not yet: out of the hotkey groups
        // (0x00474900), the AI's event 0x12. As in the original, a tile's
        // claim mark (m_nDestination) is not cleared.
        if (!IntoVehicle(settler, event.data[0])) {
            settler.m_nFlags |= 0x2000;
            settler.SetJob(GetJobList(settler.m_nOwner & 0xF, settler.m_nType), settler.m_nType);
            return;
        }
        if (settler.m_nOwner >> 4 == g_nLocalPlayer)
            InputDeselectEntity(settler.m_nId);
        static_cast<CVehicle *>(GetEntity(event.data[0]))->Link(settler.m_nId);
        settler.m_nFlags &= ~0x2200u;
        return;
    case 0x19:
        // out of the vehicle onto the tile data[1]. Not yet: the AI's
        // event 0x15.
        PlaceSettlerNear(settler.m_nId, (int)(event.data[1] & 0xFFFF), (int)event.data[1] >> 16);
        BlockListAdd(&settler);
        settler.m_nFlags = (settler.m_nFlags & 0xFFFF7FFF) | 0x2100;
        settler.AssignJob();
        return;
    default:
        if ((settler.m_nFlags & 0x20000000) == 0)
            settler.Schedule(1);
        return;
    }
}

// 0x00451990
bool CPioneerRole::FindTile(CSettler &settler)
{
    unsigned int size = (unsigned int)g_nMapSize;
    unsigned int sx = settler.m_nPosition & 0xFFFF, sy = settler.m_nPosition >> 16;
    unsigned int sector = TileRegion(sx, sy).sectors & 0xFFFF;
    unsigned int best = 0xFFFFFFFF, bestX = 0xFFFFFFFF, bestY = 0xFFFFFFFF;
    int hits = 0;

    for (int entry = m_nSpiral; entry < m_nSpiral + 0x20; ++entry) {
        int dx = 0, dy = 0;

        if (!SpiralOffset(entry, dx, dy))
            return false;
        unsigned int x = sx + (unsigned int)dx, y = sy + (unsigned int)dy;

        if (x >= size || y >= size)
            return false;
        if ((TileRegion(x, y).sectors & 0xFFFF) == sector && PioneerCanClaim((int)x, (int)y, settler, true)) {
            ++hits;
            unsigned int cy = y - (unsigned int)m_nCentreY, ty = y - sy;
            unsigned int a = cy * 0x57, b = ((x - (unsigned int)m_nCentreX) * 2 - cy) * 0x32;
            unsigned int c = ty * 0x57, d = ((x - sx) * 2 - ty) * 0x32;
            unsigned int score = (c * c + d * d) * 3 + a * a + b * b;

            if (score < best) {
                best = score;
                bestX = x;
                bestY = y;
            }
        }
        if (hits > 0x10)
            break;
    }
    if (bestX == 0xFFFFFFFF)
        return false;
    g_pBlocking[bestY * size + bestX] |= 0x20;
    m_nDestination = bestY << 16 | bestX;
    m_nTries = 0;
    m_nSpiral %= 6;
    return true;
}

// 0x00451CC0: the pioneer stands on the tile.
void CPioneerRole::ClaimTile(CSettler &settler)
{
    int x = (int)(settler.m_nPosition & 0xFFFF), y = (int)(settler.m_nPosition >> 16);

    g_pTiling->SetOwner(x, y, settler.m_nOwner >> 4);
    g_pBlocking[y * g_nMapSize + x] &= 0xDF;
}

void CPioneerRole::ClearMark()
{
    if (m_nDestination == 0)
        return;
    g_pBlocking[(m_nDestination >> 16) * (unsigned int)g_nMapSize + (m_nDestination & 0xFFFF)] &= 0xDF;
    m_nDestination = 0;
}
