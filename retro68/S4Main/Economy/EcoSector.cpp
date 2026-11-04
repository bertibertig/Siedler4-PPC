// S4_Main.exe: CEcoSector (EcoSector.h; file name inferred).

#include <string.h>

#include "win32.h"
#include "MapObjects/MapObjectMgr.h"
#include "MapObjects/Building/Building.h"
#include "MapObjects/Pile/Pile.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Settler/SettlerRole.h"
#include "s4_platform.h"
#include "Pathing/TilesAndLinks.h"
#include "Pathing/Tiling.h"
#include "Economy/EcoSector.h"

namespace {

enum { kSettlerCarrier = 1, kSettlerDigger = 2, kSettlerBuilder = 3, kGoodHammer = 0x12, kGoodShovel = 0x1F };

enum { kSectors = 0x4000, kSettlerTypes = 0x43, kGoods = 0x2B };

CEcoSector *gSectors[kSectors];        // 0x007798A4
int gSearchFrom;                       // +4
bool gMerging;                         // +0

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

// 0x0049B870
int CEcoSector::NearestSettler(int type, int x, int y) const
{
    unsigned int best = 0xFFFFFFFF;
    int found = 0;

    for (unsigned int id = m_settlerHead[type]; id != 0;) {
        IEntity *entity = GetEntity(id);

        if ((entity->m_nFlags & 0x1000) != 0) {
            unsigned int distance = (unsigned int)TileDistance(x - (int)(entity->m_nPosition & 0xFFFF),
                                                               y - (int)(entity->m_nPosition >> 16));
            if (distance < best) {
                best = distance;
                found = (int)id;
            }
        }
        id = entity->m_nSectorNext;
    }
    return found;
}

// 0x0049B9B0. Not yet: the messages to the local player (no carrier, 0x99B
// with 0x004F5E80; no tool, 0x0049BD40).
int CEcoSector::RequestWorker(CBuilding *building, int type)
{
    if (SettlerClass(type) != 0)
        return 0;
    int x = (int)(building->m_nPosition & 0xFFFF), y = (int)(building->m_nPosition >> 16);
    int id = NearestSettler(type, x, y);
    SEntityEvent event;

    event.type = 0;
    if (id != 0) {
        UnlistSettler(id);
        building->Link((unsigned short)id);
        event.event = 1;
        event.data[0] = building->m_nId;
        event.data[1] = 0;
        event.data[2] = 0;
        GetEntity((unsigned int)id)->SetEvent(event);
        return id;
    }
    if ((int)m_nKeepCarriers >= (int)m_settlerCount[kSettlerCarrier] - (int)m_nWorkersOnWay)
        return 0;
    int tool = SettlerTool(building->m_nOwner & 0xF, type);

    if (tool == 0) {
        id = NearestSettler(kSettlerCarrier, x, y);
        if (id == 0)
            return 0;
        StartWorker(id, type);
        building->Link((unsigned short)id);
        event.event = 0x16;
        event.data[0] = type;
        event.data[1] = building->m_nId;
        event.data[2] = 0;
        GetEntity((unsigned int)id)->SetEvent(event);
        return id;
    }
    int pile = NearestPile(tool, x, y);

    if (pile == 0)
        return 0;
    CPile *source = static_cast<CPile *>(GetEntity((unsigned int)pile));
    id = NearestSettler(kSettlerCarrier, (int)(source->m_nPosition & 0xFFFF), (int)(source->m_nPosition >> 16));
    if (id == 0)
        return 0;
    StartWorker(id, type);
    source->Reserve((unsigned short)id, kRoleSlotPile);
    building->Link((unsigned short)id);
    event.event = 0x17;
    event.data[0] = type;
    event.data[1] = pile;
    event.data[2] = building->m_nId;
    GetEntity((unsigned int)id)->SetEvent(event);
    return id;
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

// 0x004A0F30
void CEcoSector::TakeOver(CEcoSector &other)
{
    for (int type = 0; type < kSettlerTypes; ++type) {
        while (other.m_settlerHead[type] != 0) {
            int id = other.m_settlerHead[type];

            other.UnlistSettler(id);
            ListSettler(type, id);
        }
        m_settlerCount[type] = (unsigned short)(m_settlerCount[type] + other.m_settlerCount[type]);
    }
    for (int good = 0; good < kGoods; ++good) {
        while (other.m_pileHead[good] != 0) {
            int id = other.m_pileHead[good];

            other.UnlistPile(good, id);
            ListPile(good, id);
        }
    }
    m_nWorkersOnWay = (unsigned short)(m_nWorkersOnWay + other.m_nWorkersOnWay);
    for (int i = 0; i < 2; ++i) {
        if (m_workerRequest[i] < other.m_workerRequest[i])
            m_workerRequest[i] = other.m_workerRequest[i];
    }
}

CEcoSector *EcoSectorAt(unsigned int position)
{
    if (g_pTileRegions == NULL)
        return NULL;
    int x = (int)(position & 0xFFFF), y = (int)position >> 16;

    if ((unsigned int)x >= (unsigned int)g_nMapSize || (unsigned int)y >= (unsigned int)g_nMapSize)
        return NULL;
    unsigned int sector = RegionEco(g_pTileRegions[g_pTileLayer[0][y * g_nMapSize + x]]);

    return sector != 0 ? gSectors[sector] : NULL;
}

CEcoSector *EcoSectorOfPlayer(unsigned int position, int player)
{
    CEcoSector *sector = EcoSectorAt(position);

    return sector != NULL && sector->m_nPlayer == player ? sector : NULL;
}

int EcoSectorCreate(int player)
{
    int sector = gSearchFrom < 1 ? 1 : gSearchFrom;

    while (sector < kSectors && gSectors[sector] != NULL)
        ++sector;
    gSearchFrom = sector;
    if (sector >= kSectors) {
        S4Log("EcoSector: out of sectors");
        return 0;
    }
    gSectors[sector] = new CEcoSector(player);
    return sector;
}

int EcoStockOfPlayer(int player, int good)
{
    int amount = 0;

    for (int sector = 0; sector < kSectors; ++sector)
        if (gSectors[sector] != NULL && gSectors[sector]->Player() == player)
            amount += gSectors[sector]->Stock(good);
    return amount;
}

void EcoSectorDestroy(int sector)
{
    if (sector > 0 && sector < kSectors && gSectors[sector] != NULL) {
        delete gSectors[sector];
        gSectors[sector] = NULL;
        if (sector < gSearchFrom)
            gSearchFrom = sector;
    }
}

void EcoSectorTileChanged(int tile, int from, int to)
{
    CEcoSector *oldSector = from != 0 ? gSectors[from] : NULL, *newSector = to != 0 ? gSectors[to] : NULL;
    IEntity *fixed = g_pFixedLayer[tile] != 0 ? GetEntity(g_pFixedLayer[tile]) : NULL;

    if (fixed != NULL && fixed->m_nKind == 0x10)
        static_cast<CPile *>(fixed)->SectorChanged(oldSector, newSector);
    if (oldSector == NULL || (newSector != NULL && (gMerging || oldSector->m_nPlayer != newSector->m_nPlayer)))
        return;
    IEntity *moving = g_pMovingLayer[tile] != 0 ? GetEntity(g_pMovingLayer[tile]) : NULL;

    if (moving == NULL || moving->m_nKind != 1 || (moving->m_nFlags & 0xF) != 0)
        return;
    CSettler *settler = static_cast<CSettler *>(moving);

    if ((settler->m_nOwner >> 4) != oldSector->m_nPlayer)
        return;
    bool listed = (settler->m_nFlags & 0x40) != 0;

    if (listed)
        oldSector->UnlistSettler(settler->m_nId);
    oldSector->AddSettlerCount(settler->m_nType, -1);
    if (newSector != NULL) {
        newSector->AddSettlerCount(settler->m_nType, 1);
        if (listed)
            newSector->ListSettler(settler->m_nType, settler->m_nId);
    }
}

void EcoSectorMergeStart()
{
    gMerging = true;
}

void EcoSectorMerge(int keep, int gone)
{
    gMerging = false;
    gSectors[keep]->TakeOver(*gSectors[gone]);
}

void EcoSectorSplit(int sector, int other)
{
}

void EcoSectorsInit()
{
    for (int i = 1; i < kSectors; ++i) {
        delete gSectors[i];
        gSectors[i] = NULL;
    }
    gSearchFrom = 0;
    gMerging = false;
}

// 0x004A1F30
void EcoSectorsStart()
{
    for (int i = 1; i < kSectors; ++i) {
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
    for (int i = 1; i < kSectors; ++i) {
        if (gSectors[i] != NULL)
            gSectors[i]->UpdateWorkers();
    }
}
