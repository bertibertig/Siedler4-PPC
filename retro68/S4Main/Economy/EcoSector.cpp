// S4_Main.exe: CEcoSector (EcoSector.h; file name inferred).

#include <string.h>

#include "win32.h"
#include "MapObjects/MapObjectMgr.h"
#include "MapObjects/Pile/Pile.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Settler/SettlerRole.h"
#include "Pathing/Tiling.h"
#include "Economy/EcoSector.h"

namespace {

enum { kSettlerCarrier = 1, kSettlerDigger = 2, kSettlerBuilder = 3, kGoodHammer = 0x12, kGoodShovel = 0x1F };

CEcoSector *gSectors[9];               // port: 0x007798A4 per player

// 0x0064FFE0: {type, request}. The builders come first.
const int kWorkerTypes[2] = {kSettlerBuilder, kSettlerDigger};

int WorkerRequestIndex(int type)
{
    return type == kSettlerBuilder ? 0 : type == kSettlerDigger ? 1 : -1;
}

// 0x0049BCF0: the request's change, down to -count.
int ClampRequest(int count, int request, int delta)
{
    if (delta == 0)
        return 0;
    if (delta != 100) {
        if (delta < 1)
            return count + request + delta >= 0 ? delta + request : -count;
        if (delta + request < 100)
            return delta + request;
    }
    return 99;
}

// 0x0051BCA0
int TileDistance(int dx, int dy)
{
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;

    if ((dx ^ dy) < 0)
        return ay + ax;
    return ay <= ax ? ax : ay;
}

}  // namespace

// 0x004975A0
CEcoSector::CEcoSector(int player)
    : m_nPlayer((unsigned char)player), m_nKeepCarriers(5), m_nWorkersOnWay(0)
{
    memset(m_settlerCount, 0, sizeof(m_settlerCount));
    memset(m_settlerHead, 0, sizeof(m_settlerHead));
    memset(m_pileHead, 0, sizeof(m_pileHead));
    memset(m_workerRequest, 0, sizeof(m_workerRequest));
    memset(m_stock, 0, sizeof(m_stock));
}

// 0x0049A730
void CEcoSector::ListSettler(int type, int id)
{
    IEntity *entity = GetEntity((unsigned int)id);
    unsigned short head = m_settlerHead[type];

    entity->m_nSectorPrev = 0;
    if (head != 0)
        GetEntity(head)->m_nSectorPrev = (unsigned short)id;
    entity->m_nSectorNext = head;
    m_settlerHead[type] = (unsigned short)id;
    entity->m_nFlags |= 0x40;
}

// 0x0049A7E0
void CEcoSector::UnlistSettler(int id)
{
    IEntity *entity = GetEntity((unsigned int)id);

    if (entity->m_nSectorPrev == 0)
        m_settlerHead[entity->m_nType] = entity->m_nSectorNext;
    else
        GetEntity(entity->m_nSectorPrev)->m_nSectorNext = entity->m_nSectorNext;
    if (entity->m_nSectorNext != 0)
        GetEntity(entity->m_nSectorNext)->m_nSectorPrev = entity->m_nSectorPrev;
    entity->m_nSectorNext = 0;
    entity->m_nSectorPrev = 0;
    entity->m_nFlags &= 0xFFFFFFBF;
}

// 0x0049A910
void CEcoSector::AddSettlerCount(int type, int delta)
{
    int count = m_settlerCount[type] + delta;

    m_settlerCount[type] = (unsigned short)(count < 0 ? 0 : count > 0xFFFF ? 0xFFFF : count);
}

// 0x0049A8A0
void CEcoSector::StartWorker(int id, int type)
{
    UnlistSettler(id);
    static_cast<CSettler *>(GetEntity((unsigned int)id))->m_pRole->SetWorkerType(type);
    ++m_nWorkersOnWay;
}

// 0x0049A8D0
void CEcoSector::EndWorker(int id)
{
    static_cast<CSettler *>(GetEntity((unsigned int)id))->m_pRole->SetWorkerType(0);
    if (m_nWorkersOnWay != 0)
        --m_nWorkersOnWay;
}

// 0x0049A9C0
void CEcoSector::ListPile(int good, int id)
{
    IEntity *entity = GetEntity((unsigned int)id);
    unsigned short head = m_pileHead[good];

    entity->m_nSectorPrev = 0;
    if (head != 0)
        GetEntity(head)->m_nSectorPrev = (unsigned short)id;
    entity->m_nSectorNext = head;
    m_pileHead[good] = (unsigned short)id;
    entity->m_nFlags |= 0x40;
}

// 0x0049AA20
void CEcoSector::UnlistPile(int good, int id)
{
    IEntity *entity = GetEntity((unsigned int)id);

    if (entity->m_nSectorPrev == 0)
        m_pileHead[good] = entity->m_nSectorNext;
    else
        GetEntity(entity->m_nSectorPrev)->m_nSectorNext = entity->m_nSectorNext;
    if (entity->m_nSectorNext != 0)
        GetEntity(entity->m_nSectorNext)->m_nSectorPrev = entity->m_nSectorPrev;
    entity->m_nSectorNext = 0;
    entity->m_nSectorPrev = 0;
    entity->m_nFlags &= 0xFFFFFFBF;
}

// 0x0049DA10
void CEcoSector::AddStock(int good, int delta)
{
    if (good > 0 && good < 0x2B) {
        int stock = m_stock[good] + delta;

        m_stock[good] = (unsigned short)(stock < 0 ? 0 : stock);
    }
}

// 0x0041B630. Port: the distance's correction by the pile's role (+0x2C)
// is empty for the roles of the map's piles (0x004193C0).
int CEcoSector::NearestPile(int good, int x, int y) const
{
    unsigned int best = 0xFFFFFFFF;
    int found = 0;

    for (unsigned int id = m_pileHead[good]; id != 0;) {
        IEntity *entity = GetEntity(id);

        if (entity == NULL || entity->m_nKind != 0x10)
            break;
        CPile *pile = static_cast<CPile *>(entity);
        if (pile->m_nCount != pile->m_nReserved) {
            unsigned int distance = (unsigned int)TileDistance(x - (int)(pile->m_nPosition & 0xFFFF),
                                                               y - (int)(pile->m_nPosition >> 16));
            if (distance < best) {
                best = distance;
                found = (int)id;
            }
        }
        id = pile->m_nSectorNext;
    }
    return found;
}

// 0x0049C310
void CEcoSector::ChangeWorkerRequest(int type, int delta)
{
    int index = WorkerRequestIndex(type);

    if (index >= 0)
        m_workerRequest[index] = (signed char)ClampRequest(m_settlerCount[type], m_workerRequest[index], delta);
}

// 0x0049DAE0
void CEcoSector::RequestStartWorkers()
{
    int free = (int)m_settlerCount[kSettlerCarrier] - (int)m_nWorkersOnWay;

    if (free == m_nKeepCarriers || free - (int)m_nKeepCarriers < 0)
        return;
    int builders = m_settlerCount[kSettlerBuilder] < 5 ? 5 - m_settlerCount[kSettlerBuilder] : 0;
    int diggers = m_settlerCount[kSettlerDigger] < 5 ? 5 - m_settlerCount[kSettlerDigger] : 0;

    if (m_stock[kGoodHammer] < builders)
        builders = m_stock[kGoodHammer];
    if (m_stock[kGoodShovel] < diggers)
        diggers = m_stock[kGoodShovel];
    if (builders > 0)
        ChangeWorkerRequest(kSettlerBuilder, builders);
    if (diggers > 0)
        ChangeWorkerRequest(kSettlerDigger, diggers);
}

// 0x0049C3F0. Not yet: the script's counter of the request (0x0047DE90).
void CEcoSector::UpdateWorkers()
{
    for (int i = 0; i < 2; ++i) {
        if (m_workerRequest[i] == 0)
            continue;
        int type = kWorkerTypes[i];

        if (m_workerRequest[i] < 0) {
            unsigned short id = m_settlerHead[type];

            if (id != 0) {
                UnlistSettler(id);
                static_cast<CSettler *>(GetEntity(id))->ChangeType(kSettlerCarrier, true, false);
                ChangeWorkerRequest(type, 1);
            }
            continue;
        }
        if ((int)m_settlerCount[kSettlerCarrier] - (int)m_nWorkersOnWay <= (int)m_nKeepCarriers)
            return;
        unsigned short id = m_settlerHead[kSettlerCarrier];

        if (id == 0)
            continue;
        CSettler *carrier = static_cast<CSettler *>(GetEntity(id));
        int tool = SettlerTool(carrier->m_nOwner & 0xF, type), pile = 0;

        if (tool != 0) {
            pile = NearestPile(tool, (int)(carrier->m_nPosition & 0xFFFF), (int)(carrier->m_nPosition >> 16));
            if (pile == 0)
                continue;
            static_cast<CPile *>(GetEntity((unsigned int)pile))->Reserve(id, kRoleSlotPile);
        }
        StartWorker(id, type);
        SEntityEvent event;
        event.event = 0x15;
        event.type = 0;
        event.data[0] = type;
        event.data[1] = pile;
        event.data[2] = 0;
        carrier->SetEvent(event);
        ChangeWorkerRequest(type, -1);
    }
}

CEcoSector *EcoSectorAt(unsigned int position)
{
    if (g_pTiling == NULL)
        return NULL;
    int owner = g_pTiling->Owner((int)(position & 0xFFFF), (int)(position >> 16));

    return owner > 0 && owner < 9 ? gSectors[owner] : NULL;
}

CEcoSector *EcoSectorOfPlayer(unsigned int position, int player)
{
    CEcoSector *sector = EcoSectorAt(position);

    return sector != NULL && sector->m_nPlayer == player ? sector : NULL;
}

void EcoSectorsInit()
{
    for (int i = 1; i < 9; ++i) {
        delete gSectors[i];
        gSectors[i] = new CEcoSector(i);
    }
}

// 0x004A1F30
void EcoSectorsStart()
{
    for (int i = 1; i < 9; ++i) {
        if (gSectors[i] != NULL)
            gSectors[i]->RequestStartWorkers();
    }
}

// 0x004B2860: 0x004A0920 (the transports, not yet), 0x004A0940 (the
// specialists, not yet) and 0x004A0960.
void EcoSectorsUpdate()
{
    if ((g_gameLogic.tick & 0xF) != 0xF)
        return;
    for (int i = 1; i < 9; ++i) {
        if (gSectors[i] != NULL)
            gSectors[i]->UpdateWorkers();
    }
}
