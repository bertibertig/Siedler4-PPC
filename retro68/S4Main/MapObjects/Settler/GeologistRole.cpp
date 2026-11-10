// S4_Main.exe: CGeologistRole (GeologistRole.h).
#include "win32.h"
#include "s4_platform.h"
#include "BB_Support/BBSupport.h"
#include "MapObjects/DecoObject.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Settler/GeologistRole.h"
#include "MapObjects/Settler/JobInfo.h"
#include "Pathing/TilesAndLinks.h"
#include "Pathing/Walking.h"

namespace {

unsigned int TileSector(unsigned int x, unsigned int y)
{
    return g_pTileRegions[g_pTileLayer[0][y * (unsigned int)g_nMapSize + x]].sectors & 0xFFFF;
}

}  // namespace

bool GeologistCanSign(unsigned int x, unsigned int y, bool strict)
{
    unsigned int size = (unsigned int)g_nMapSize;

    if (x >= size || y >= size)
        return false;
    int tile = (int)(y * size + x);

    if ((gLandscape[tile].type & 0xF0) != 0x20)
        return false;
    static const int kAround[7][2] = {{0, 0}, {-1, 0}, {1, 0}, {0, -1}, {0, 1}, {-1, -1}, {1, 1}};

    for (int i = 0; i < 7; ++i) {
        if (g_pFixedLayer[tile + kAround[i][1] * (int)size + kAround[i][0]] != 0)
            return false;
    }
    if (strict && (g_pBlocking[tile] & 0x20) == 0)
        return false;
    return (g_pBlocking[tile] & (strict ? 0x59 : 0x79)) == 0 && (strict || g_pMovingLayer[tile] == 0);
}

CGeologistRole::CGeologistRole()
    : m_nCentreX(0), m_nCentreY(0), m_nTries(0), m_nSpiral(0), m_nChecks(0), m_nLastSign(0xC1)
{
    m_nDestination = 0;
}

CGeologistRole::~CGeologistRole()
{
    if (g_pBlocking != NULL)
        ClearMarks();
}

void CGeologistRole::MakeWalking(CSettler &settler)
{
    settler.m_pWalking = new CWalkingNormal(0, settler.m_nOwner >> 4);
    settler.m_pWalking->SetTarget(-1, 0);
}

void CGeologistRole::Init(CSettler &settler)
{
    m_nSelf = settler.m_nId;
    m_nDestination = 0;
    settler.m_nFlags |= 0x32000;
    BlockListAdd(&settler);
    m_nCentreX = m_nCentreY = 0;
    m_nTries = m_nSpiral = m_nChecks = 0;
    m_nLastSign = 0xC1;
}

void CGeologistRole::Update(CSettler &settler)
{
    switch (m_nState) {
    case 6:
        settler.m_nProgress = 0;
        UpdateWalk(settler);
        return;
    case 0xD:
        NextGoal(settler);
        return;
    case 0x10:
        if (m_nDestination != 0) {
            PlaceSign(settler);
            ClearMarks();
        }
        NextGoal(settler);
        return;
    case 0x1F:
        NextGoal(settler);
        return;
    default:
        return;
    }
}

void CGeologistRole::NextGoal(CSettler &settler)
{
    if (++settler.m_nGoal >= settler.m_pGoals->size())
        settler.m_nGoal = 0;
    StartGoal(settler);
}

void CGeologistRole::StartGoal(CSettler &settler)
{
    if (StartWalkGoal(settler))
        return;
    TakeGoal(settler, settler.CurrentGoal());
    switch (m_nState) {
    case 7:
    case 0xA:
        settler.m_nFrame = 1;
        if ((short)m_nX > 0 || (short)m_nY > 0)
            SetDestination(settler, (unsigned int)(short)m_nY << 16 | (unsigned short)m_nX);
        settler.m_pWalking->SetTarget((int)m_nDestination, 0);
        m_nState = 6;
        settler.m_nAction = 5;
        UpdateWalk(settler);
        return;
    case 0xD:
        if (FindTile(settler)) {
            NextGoal(settler);
            return;
        }
        m_nSpiral += 0x40;
        if (++m_nTries > 0x38) {
            // 0x0044D530
            m_nState = 0x11;
            settler.Schedule(1);
            return;
        }
        // again from the list's second goal: the work in between waits
        settler.m_nFrame = 0;
        settler.m_nGoal = 1;
        NextGoal(settler);
        return;
    case 0x10:
        settler.m_nAction = 10;
        settler.Schedule(m_nStepTicks);
        return;
    case 0x11:
        settler.m_nAction = 0;
        settler.Schedule(1);
        return;
    case 0x18:
        BBSupportTracePrintF(1, "unported: geologist into entity %u (0x0044CF40)", m_nHome);
        return;
    case 0x1F: {
        if (++m_nChecks > 5)
            m_nChecks = 0;
        unsigned int x = settler.m_nPosition & 0xFFFF, y = settler.m_nPosition >> 16;

        if (GeologistCanSign(x, y, true) && GeologistCanSign(x, y - 1, true)) {
            settler.m_nAction = 10;
            settler.Schedule(m_nStepTicks);
            return;
        }
        ClearMarks();
        ++settler.m_nGoal;
        NextGoal(settler);
        return;
    }
    default:
        return;
    }
}

void CGeologistRole::ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event)
{
    m_nLastSign = 0xC1;
    switch (event.event) {
    case 0x11: {
        ClearMarks();
        if (event.type != 0xD)
            return;
        if ((int)event.data[2] > 0 && m_nHome != 0)
            BBSupportTracePrintF(1, "unported: geologist order from a ferry (0x00452E80)");
        int x = (int)(event.data[1] & 0xFFFF), y = (int)event.data[1] >> 16;
        int index;

        if ((event.data[0] & 4) == 0) {
            m_nTries = 0;
            m_nSpiral = 0;
            m_nCentreX = x;
            m_nCentreY = y;
            index = 0xB1;
        } else {
            index = 0xB2;
        }
        SetDestination(settler, (unsigned int)y << 16 | (unsigned int)x);
        settler.SetJob(GetJobList(settler.m_nOwner & 0xF, index), index);
        return;
    }
    case 7:
        // Not yet: the AI's event 0x15
        settler.m_nFlags = (settler.m_nFlags & 0xFFFF7FFF) | 0x2000;
        settler.AssignJob();
        return;
    case 0x18:
    case 0x19:
        BBSupportTracePrintF(1, "unported: geologist event %u (0x0044D200)", event.event);
        return;
    default:
        if ((settler.m_nFlags & 0x20000000) == 0)
            settler.Schedule(1);
        return;
    }
}

bool CGeologistRole::FindTile(CSettler &settler)
{
    unsigned int sx = settler.m_nPosition & 0xFFFF, sy = settler.m_nPosition >> 16;

    if (TileSector(sx, sy - 1) != TileSector(sx, sy))
        return false;
    unsigned int best = 0xFFFFFFFF;
    int bestX = -1, bestY = -1, hits = 0;

    for (int entry = m_nSpiral; entry < m_nSpiral + 0x40; ++entry) {
        int dx = 0, dy = 0;

        if (!SpiralOffset(entry, dx, dy))
            break;
        int x = (int)sx + dx, y = (int)sy + dy;

        if (GeologistCanSign((unsigned int)x, (unsigned int)y, false) &&
            GeologistCanSign((unsigned int)x, (unsigned int)(y - 1), false)) {
            ++hits;
            unsigned int cy = (unsigned int)(y - m_nCentreY), ty = (unsigned int)(y - (int)sy);
            unsigned int a = cy * 0x57, b = ((unsigned int)(x - m_nCentreX) * 2 - cy) * 0x32;
            unsigned int c = ty * 0x57, d = ((unsigned int)(x - (int)sx) * 2 - ty) * 0x32;
            unsigned int score = (c * c + d * d) * 3 + a * a + b * b;

            if (score < best) {
                best = score;
                bestX = x;
                bestY = y;
            }
        }
        if (hits > 0x1F)
            break;
    }
    if (bestX < 0)
        return false;
    ClearMarks();
    g_pBlocking[bestY * g_nMapSize + bestX] |= 0x20;
    g_pBlocking[(bestY - 1) * g_nMapSize + bestX] |= 0x20;
    m_nSpiral = 0;
    m_nTries = 0;
    m_nDestination = (unsigned int)bestY << 16 | (unsigned int)bestX;
    return true;
}

// The resource byte (the tile flags: kind << 4 | amount) picks the sign:
// 0xC1 nothing, coal 0xC2, iron 0xC8, gold 0xC5, sulfur 0xCE, stone 0xCB,
// each plus (amount - 1) / 5 for the bigger finds.
void CGeologistRole::PlaceSign(CSettler &settler)
{
    int x = (int)(settler.m_nPosition & 0xFFFF), y = (int)(settler.m_nPosition >> 16) - 1;
    unsigned char resource = g_pObjectFlags[y * g_nMapSize + x];
    int amount = resource & 0xF;

    if (amount != 0)
        --amount;
    int size = amount / 5, sign = 0xC1;

    switch (resource & 0xF0) {
    case 0x10:
        sign = 0xC2 + size;
        break;
    case 0x20:
        sign = 0xC8 + size;
        break;
    case 0x30:
        sign = 0xC5 + size;
        break;
    case 0x40:
        sign = 0xCE + size;
        break;
    case 0x50:
        sign = 0xCB + size;
        break;
    }
    // 0x0040E8D0
    g_landscapeObjects.PlaceObject(x, y, sign, 0, true);
    g_landscapeObjects.Reserve(x, y, sign);
    if (sign != 0xC1 && sign != m_nLastSign)
        m_nLastSign = sign;
}

void CGeologistRole::ClearMarks()
{
    if (m_nDestination == 0)
        return;
    unsigned int x = m_nDestination & 0xFFFF, y = m_nDestination >> 16;

    g_pBlocking[y * (unsigned int)g_nMapSize + x] &= 0xDF;
    g_pBlocking[(y - 1) * (unsigned int)g_nMapSize + x] &= 0xDF;
    m_nDestination = 0;
}
