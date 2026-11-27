// S4_Main.exe: CEcoSector (EcoSector.h; file name inferred).

#include <string.h>

#include "win32.h"
#include "MapObjects/MapObjectMgr.h"
#include "MapObjects/Building/Building.h"
#include "MapObjects/Pile/Pile.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Settler/SettlerRole.h"
#include "MapObjects/Vehicle/Vehicle.h"
#include "s4_platform.h"
#include "Pathing/TilesAndLinks.h"
#include "Pathing/Tiling.h"
#include "BaseLib/ConfigManager/ConfigManager.h"
#include "Economy/EcoSector.h"
#include "Main/InputProcessor.h"
#include "EventEngine/EventEngine.h"
#include "Main/GameState.h"
#include "Script/GameScriptManager.h"

namespace {

enum { kSettlerCarrier = 1, kSettlerDigger = 2, kSettlerBuilder = 3, kGoodHammer = 0x12, kGoodShovel = 0x1F };
enum { kGoodCoal = 10, kTribeDark = 3 };

enum { kSectors = 0x4000, kSettlerTypes = 0x43, kGoods = 0x2B };

CEcoSector *gSectors[kSectors];        // 0x007798A4
int gSearchFrom;                       // +4
bool gMerging;                         // +0

// 0x0064FFE0: {type, request}. The builders come first.
const int kWorkerTypes[2] = {kSettlerBuilder, kSettlerDigger};

// 0x0064FFB0: the specialists' types by their request (+0x2A4).
const int kSpecialists[5] = {0x30, 0x31, 0x2F, 0x2E, 0x32};

int SpecialistIndex(int type)
{
    for (int i = 0; i < 5; ++i) {
        if (kSpecialists[i] == type)
            return i;
    }
    return -1;
}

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

// The registered TransportPriority values (static objects 0x007938F8..
// 0x00793EF8, registered by 0x004498C0; no file sets them): per tribe
// {good, rank}, read by 0x004A5AE0 (Romans), 0x004A5C20, 0x004A5D70 and
// 0x004A5ED0. The Dark tribe has none.
struct SRank {
    unsigned char good, rank;
};
const SRank kRomanRanks[] = {
    {7, 1}, {32, 2}, {22, 3}, {20, 4}, {21, 5}, {10, 6}, {9, 7}, {11, 8}, {24, 9}, {12, 10},
    {16, 11}, {30, 12}, {36, 13}, {34, 14}, {8, 15}, {3, 16}, {2, 17}, {31, 18}, {18, 19}, {4, 20},
    {25, 21}, {28, 22}, {27, 23}, {29, 24}, {14, 25}, {15, 26}, {37, 27}, {33, 28}, {0, 0}};
const SRank kVikingRanks[] = {
    {7, 1}, {32, 2}, {22, 3}, {20, 4}, {21, 5}, {10, 6}, {9, 7}, {11, 8}, {24, 9}, {12, 10},
    {16, 11}, {26, 12}, {36, 13}, {34, 14}, {8, 15}, {5, 16}, {3, 17}, {31, 18}, {18, 19}, {4, 20},
    {25, 21}, {28, 22}, {27, 23}, {29, 24}, {14, 25}, {15, 26}, {23, 27}, {19, 28}, {33, 29}, {0, 0}};
const SRank kMayaRanks[] = {
    {7, 1}, {32, 2}, {22, 3}, {20, 4}, {21, 5}, {10, 6}, {9, 7}, {11, 8}, {24, 9}, {12, 10},
    {16, 11}, {13, 12}, {36, 13}, {34, 14}, {8, 15}, {6, 16}, {3, 17}, {17, 18}, {33, 19}, {31, 20},
    {18, 21}, {4, 22}, {25, 23}, {28, 24}, {27, 25}, {29, 26}, {14, 27}, {15, 28}, {35, 29}, {1, 30},
    {0, 0}};
const SRank kTrojanRanks[] = {
    {7, 1}, {32, 2}, {22, 3}, {20, 4}, {21, 5}, {10, 6}, {9, 7}, {11, 8}, {24, 9}, {12, 10},
    {16, 11}, {39, 12}, {36, 13}, {34, 14}, {8, 15}, {38, 16}, {3, 17}, {40, 18}, {33, 19}, {31, 20},
    {18, 21}, {4, 22}, {25, 23}, {28, 24}, {27, 25}, {29, 26}, {14, 27}, {15, 28}, {41, 29}, {42, 30},
    {0, 0}};

// The BUILDINGSUPPLYPRIORITY variables (registered by 0x0048B3C0 with six
// zeros; Config\Transport.cfg's arrays: Default and the tribes Roman,
// Viking, Maya, Dark, Trojan) as 0x00488090 puts them into the sector's
// map: {variable, good, building type}.
struct SSupplyName {
    const char *name;
    unsigned char good, building;
};
// 0x00488B30, every tribe but the Dark one, the Default column.
const SSupplyName kCommonSupply[] = {
    {"BREAD_COALMINE", 9, 0x11},  {"MEAT_COALMINE", 0x18, 0x11},  {"FISH_COALMINE", 0xB, 0x11},
    {"BREAD_IRONMINE", 9, 0xF},   {"MEAT_IRONMINE", 0x18, 0xF},   {"FISH_IRONMINE", 0xB, 0xF},
    {"BREAD_GOLDMINE", 9, 0x10},  {"MEAT_GOLDMINE", 0x18, 0x10},  {"FISH_GOLDMINE", 0xB, 0x10},
    {"BREAD_STONEMINE", 9, 0xE},  {"MEAT_STONEMINE", 0x18, 0xE},  {"FISH_STONEMINE", 0xB, 0xE},
    {"BREAD_SULFURMINE", 9, 0x12}, {"MEAT_SULFURMINE", 0x18, 0x12}, {"FISH_SULFURMINE", 0xB, 0x12},
    {"GRAIN_MILL", 0x10, 9},      {"IRONBAR_VEHICLEHALL", 0x14, 0x17}, {NULL, 0, 0}};
// 0x004892A0 (Romans), 0x00489970 (Vikings), 0x0048A290 (Mayas), 0x0048AAF0
// (Trojans), their tribe's column.
const SSupplyName kRomanSupply[] = {
    {"IRONBAR_SHIPYARD", 0x14, 0x1F}, {"COAL_GOLDMELT", 10, 0x13}, {"COAL_IRONMELT", 10, 0x14},
    {"COAL_TOOLSMITH", 10, 0x15}, {"IRONBAR_TOOLSMITH", 0x14, 0x15}, {"COAL_WEAPONSMITH", 10, 0x16},
    {"IRONBAR_WEAPONSMITH", 0x14, 0x16}, {"WATER_BAKERY", 0x24, 10}, {"WATER_ANIMALFARM", 0x24, 0xC},
    {"GRAIN_ANIMALRANCH", 0x10, 0xC}, {"WATER_DONKEYFARM", 0x24, 0xD}, {"GRAIN_DONKEYFARM", 0x10, 0xD},
    {NULL, 0, 0}};
const SSupplyName kVikingSupply[] = {
    {"WATER_MEADMAKERHUT", 0x24, 0x27}, {"IRONBAR_SHIPYARD", 0x14, 0x1F}, {"LOG_CHARCOALMAKER", 0x16, 0x19},
    {"LOG_SAWMILL", 0x16, 3}, {"COAL_GOLDMELT", 10, 0x13}, {"COAL_IRONMELT", 10, 0x14},
    {"COAL_TOOLSMITH", 10, 0x15}, {"IRONBAR_TOOLSMITH", 0x14, 0x15}, {"COAL_WEAPONSMITH", 10, 0x16},
    {"IRONBAR_WEAPONSMITH", 0x14, 0x16}, {"WATER_BAKERY", 0x24, 10}, {"WATER_ANIMALFARM", 0x24, 0xC},
    {"GRAIN_ANIMALRANCH", 0x10, 0xC}, {"WATER_DONKEYFARM", 0x24, 0xD}, {"GRAIN_DONKEYFARM", 0x10, 0xD},
    {NULL, 0, 0}};
const SSupplyName kMayaSupply[] = {
    {"COAL_AMMOMAKERHUT", 10, 0x1C}, {"IRONBAR_SHIPYARD", 0x14, 0x1F}, {"COAL_GOLDMELT", 10, 0x13},
    {"COAL_IRONMELT", 10, 0x14}, {"COAL_TOOLSMITH", 10, 0x15}, {"IRONBAR_TOOLSMITH", 0x14, 0x15},
    {"COAL_WEAPONSMITH", 10, 0x16}, {"IRONBAR_WEAPONSMITH", 0x14, 0x16}, {"WATER_BAKERY", 0x24, 10},
    {"WATER_ANIMALFARM", 0x24, 0xC}, {"GRAIN_ANIMALRANCH", 0x10, 0xC}, {"WATER_DONKEYFARM", 0x24, 0xD},
    {"GRAIN_DONKEYFARM", 0x10, 0xD}, {"WATER_TEQUILAMAKEHUT", 0x24, 0x25}, {NULL, 0, 0}};
const SSupplyName kTrojanSupply[] = {
    {"LOG_AMMOMAKERHUT", 0x16, 0x1C}, {"COAL_AMMOMAKERHUT", 10, 0x1C}, {"LOG_SAWMILL", 0x16, 3},
    {"IRONBAR_SHIPYARD", 0x14, 0x1F}, {"COAL_GOLDMELT", 10, 0x13}, {"COAL_IRONMELT", 10, 0x14},
    {"COAL_TOOLSMITH", 10, 0x15}, {"IRONBAR_TOOLSMITH", 0x14, 0x15}, {"COAL_WEAPONSMITH", 10, 0x16},
    {"IRONBAR_WEAPONSMITH", 0x14, 0x16}, {"WATER_BAKERY", 0x24, 10}, {"WATER_ANIMALFARM", 0x24, 0xC},
    {"GRAIN_ANIMALRANCH", 0x10, 0xC}, {"WATER_DONKEYFARM", 0x24, 0xD}, {"GRAIN_DONKEYFARM", 0x10, 0xD},
    {NULL, 0, 0}};

// 0x0041A760: how much room pile has, the transports' weight.
int PileRoom(const CPile *pile)
{
    return ((8 - (int)pile->m_nCount) * 2 - (int)pile->m_nIncoming) * 4000;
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
    : m_nPlayer((unsigned char)player), m_nKeepDiggers(0), m_nKeepBuilders(0), m_nKeepCarriers(5), m_nWorkersOnWay(0), m_nWeaponMode(100)
{
    memset(m_weaponsMade, 0, sizeof(m_weaponsMade));
    memset(m_settlerCount, 0, sizeof(m_settlerCount));
    memset(m_settlerHead, 0, sizeof(m_settlerHead));
    memset(m_pileHead, 0, sizeof(m_pileHead));
    memset(m_specialistRequest, 0, sizeof(m_specialistRequest));
    memset(m_workerRequest, 0, sizeof(m_workerRequest));
    memset(m_stock, 0, sizeof(m_stock));
    memset(m_transports, 0, sizeof(m_transports));
    memset(m_priority, 0, sizeof(m_priority));
    int tribe = PlayerTribe(player);
    const SRank *ranks = tribe == 0 ? kRomanRanks : tribe == 1 ? kVikingRanks : tribe == 2 ? kMayaRanks
                         : tribe == 4 ? kTrojanRanks : NULL;
    const SSupplyName *supply = tribe == 0 ? kRomanSupply : tribe == 1 ? kVikingSupply : tribe == 2 ? kMayaSupply
                                : tribe == 4 ? kTrojanSupply : NULL;
    // the column of Transport.cfg: Default 0, the tribe's 1 + tribe
    CConfigManager *config = CConfigManager::Instance();

    for (int i = 0; ranks != NULL && ranks[i].good != 0; ++i)
        m_priority[ranks[i].good] = ranks[i].rank;
    for (int part = 0; supply != NULL && part < 2; ++part) {
        const SSupplyName *names = part == 0 ? kCommonSupply : supply;

        for (int i = 0; names[i].name != NULL; ++i) {
            SSupply entry;

            entry.building = names[i].building;
            entry.good = names[i].good;
            entry.percent = config->GetArrayInt("BUILDINGSUPPLYPRIORITY", names[i].name, part == 0 ? 0 : 1 + tribe, 0);
            size_t at = 0;

            while (at < m_supply.size() && (m_supply[at].building < entry.building ||
                                           (m_supply[at].building == entry.building && m_supply[at].good < entry.good)))
                ++at;
            if (at < m_supply.size() && m_supply[at].building == entry.building && m_supply[at].good == entry.good)
                m_supply[at] = entry;
            else
                m_supply.insert(m_supply.begin() + (std::ptrdiff_t)at, entry);
        }
    }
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

// 0x0049A960
int CEcoSector::PileAmount(int good) const
{
    int amount = 0;

    for (unsigned short id = m_pileHead[good]; id != 0; id = GetEntity(id)->m_nSectorNext)
        amount += static_cast<const CPile *>(GetEntity(id))->m_nCount;
    return amount;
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

// 0x0041B630. The distance's correction by the pile's role (+0x2C): a
// building's output counts half (0x0041C230), the map's piles as they are
// (0x004193C0).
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
            if (pile->m_nPileKind == 0)
                distance = (unsigned int)((int)distance / 2);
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

int CEcoSector::CallWorker(CBuilding *building, int type)
{
    int id = NearestSettler(type, (int)(building->m_nPosition & 0xFFFF), (int)(building->m_nPosition >> 16));

    if (id == 0)
        return 0;
    UnlistSettler(id);
    building->Link((unsigned short)id);
    SEntityEvent event;
    event.event = 1;
    event.type = 0;
    event.data[0] = building->m_nId;
    event.data[1] = 0;
    event.data[2] = 0;
    GetEntity((unsigned int)id)->SetEvent(event);
    return id;
}

// 0x0049B9B0. Not yet: the messages to the local player (no carrier, 0x99B
// with 0x004F5E80; no tool, 0x0049BD40).
int CEcoSector::RequestWorker(CBuilding *building, int type)
{
    if (SettlerClass(type) != 0)
        return 0;
    int x = (int)(building->m_nPosition & 0xFFFF), y = (int)(building->m_nPosition >> 16);
    int id = CallWorker(building, type);
    SEntityEvent event;

    event.type = 0;
    if (id != 0)
        return id;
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

// 0x0049C6E0
void CEcoSector::RequestGood(unsigned short building, int good)
{
    if (good > 0 && good < kGoods)
        m_requests[good].push_back(building);
}

// 0x004887F0
int CEcoSector::Distribution(int good, SSupply *out) const
{
    int count = 0;

    for (size_t i = 0; i < m_supply.size(); ++i) {
        if (m_supply[i].good == good)
            out[count++] = m_supply[i];
    }
    return count;
}

// 0x0049C5D0
int CEcoSector::TransportToEntity(unsigned short target, int good)
{
    IEntity *entity = GetEntity(target);
    int pile = NearestPile(good, (int)(entity->m_nPosition & 0xFFFF), (int)(entity->m_nPosition >> 16));

    if (pile <= 0)
        return -1;
    CPile *source = static_cast<CPile *>(GetEntity((unsigned int)pile));
    int carrier = NearestSettler(1, (int)(source->m_nPosition & 0xFFFF), (int)(source->m_nPosition >> 16));

    if (carrier == 0)
        return -1;
    UnlistSettler(carrier);
    source->Reserve((unsigned short)carrier, kRoleSlotPile);
    if (entity->m_nKind == 2 || entity->m_nKind == 4)
        static_cast<CVehicle *>(entity)->Link((unsigned short)carrier);
    SEntityEvent event = {0xB, 0, {1, (unsigned int)pile, target}};
    GetEntity((unsigned int)carrier)->SetEvent(event);
    return carrier;
}

// 0x0049B780
bool CEcoSector::Transport(int source, int target)
{
    if (source == target || source == 0 || target == 0)
        return false;
    CPile *from = static_cast<CPile *>(GetEntity((unsigned int)source));
    int carrier = NearestSettler(kSettlerCarrier, (int)(from->m_nPosition & 0xFFFF), (int)(from->m_nPosition >> 16));

    if (carrier == 0)
        return false;
    UnlistSettler(carrier);
    SEntityEvent event;

    event.event = 0xA;
    event.type = 0;
    event.data[0] = 0;
    event.data[1] = (unsigned int)source;
    event.data[2] = (unsigned int)target;
    GetEntity((unsigned int)carrier)->SetEvent(event);
    from->Reserve((unsigned short)carrier, kRoleSlotPile);
    static_cast<CPile *>(GetEntity((unsigned int)target))->ReserveDelivery((unsigned short)carrier);
    return true;
}

namespace {

int FindStorage(const std::vector<CEcoSector::SStoragePile> &list, unsigned short building, unsigned short pile,
                int good)
{
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i].building == building && list[i].pile == pile && list[i].good == good)
            return (int)i;
    return -1;
}

void AddStorage(std::vector<CEcoSector::SStoragePile> &list, unsigned short building, unsigned short pile, int good)
{
    if (FindStorage(list, building, pile, good) != -1)
        return;
    CEcoSector::SStoragePile entry = {building, pile, good};

    list.push_back(entry);
}

void RemoveStorage(std::vector<CEcoSector::SStoragePile> &list, unsigned short building, unsigned short pile,
                   int good)
{
    int index = FindStorage(list, building, pile, good);

    if (index == -1)
        return;
    list[index] = list.back();
    list.pop_back();
}

CStorageRole *StorageRole(unsigned short building)
{
    IEntity *entity = GetEntity(building);

    if (entity == NULL || entity->m_nKind != 8)
        return NULL;
    IBuildingRole *role = static_cast<CBuilding *>(entity)->m_pRole;

    return role != NULL && role->Kind() == 0xC ? static_cast<CStorageRole *>(role) : NULL;
}

}  // namespace

// 0x0049AB10
void CEcoSector::AddFreeStoragePile(unsigned short building, unsigned short pile)
{
    AddStorage(m_freeStoragePiles, building, pile, 0);
}

// 0x0049AD10
void CEcoSector::RemoveFreeStoragePile(unsigned short building, unsigned short pile)
{
    RemoveStorage(m_freeStoragePiles, building, pile, 0);
}

// 0x0049ADA0
void CEcoSector::AddStoragePile(unsigned short building, unsigned short pile, int good)
{
    AddStorage(m_storagePiles, building, pile, good);
}

// 0x0049B010
void CEcoSector::RemoveStoragePile(unsigned short building, unsigned short pile, int good)
{
    RemoveStorage(m_storagePiles, building, pile, good);
}

// 0x0049B0D0
void CEcoSector::AddStorageGood(unsigned short building, int good)
{
    AddStorage(m_storageGoods, building, 0, good);
}

// 0x0049B2D0
void CEcoSector::RemoveStorageGood(unsigned short building, int good)
{
    RemoveStorage(m_storageGoods, building, 0, good);
}

// 0x0049D980, 0x0049B360. The storages that take the good in list order;
// a nearer one (HexDistance from the pile, strictly less) wins. A pile
// that had no good leaves the free list for the list with goods (0x0049B4E0,
// 0x0049AD10, 0x0049ADA0) and gets the good (0x0043AD30).
void CEcoSector::OfferToStorage(unsigned short pile)
{
    CPile *source = static_cast<CPile *>(GetEntity(pile));
    int good = source->m_nGood, best = 0xFFFF, target = 0;
    unsigned short storage = 0;

    for (size_t i = 0; i < m_storageGoods.size(); ++i) {
        if (m_storageGoods[i].good != good)
            continue;
        CStorageRole *role = StorageRole(m_storageGoods[i].building);

        if (role == NULL)
            continue;
        int candidate = role->InputPile(good);

        if (candidate == 0)
            candidate = role->EmptyPile();
        if (candidate == 0)
            continue;
        const IEntity *to = GetEntity((unsigned int)candidate);
        int distance = HexDistance((int)(to->m_nPosition & 0xFFFF) - (int)(source->m_nPosition & 0xFFFF),
                                   (int)(to->m_nPosition >> 16) - (int)(source->m_nPosition >> 16));

        if (distance < best) {
            storage = m_storageGoods[i].building;
            target = candidate;
            best = distance;
        }
    }
    if (target == 0)
        return;
    if (FindStorage(m_freeStoragePiles, storage, (unsigned short)target, 0) != -1) {
        RemoveFreeStoragePile(storage, (unsigned short)target);
        AddStoragePile(storage, (unsigned short)target, good);
        StorageRole(storage)->AssignPile(good, (unsigned short)target);
    }
    Transport(pile, target);
}


// 0x0049CD00. The ranks run 1-0x2A, each the first good of that rank; coal
// gets a second round with what its first left. Port: a building whose
// role has no input pile for the good scores 0 (the original leaves the
// stack's value).
void CEcoSector::UpdateTransports()
{
    int good = 0;
    bool second = false;

    for (int rank = 1;;) {
        bool distributed = false;

        if (good != kGoodCoal || !second)
            good = 1;
        while (good < kGoods && m_priority[good] != rank)
            ++good;
        if (good < kGoods && !m_requests[good].empty()) {
            std::deque<unsigned short> &requests = m_requests[good];
            SSupply supply[0x53];
            int entries = Distribution(good, supply), chosen = -1, counted = -1;
            unsigned int best = 0xFFFFFFFF;

            // the building type of the distribution that is most behind and
            // has asked
            for (int i = 0; i < entries; ++i) {
                distributed = true;
                unsigned int ratio = supply[i].percent == 0
                                         ? 0xFFFFFFFF
                                         : (unsigned int)(((int)m_transports[supply[i].building] * 0x100 + 0x80) /
                                                          supply[i].percent);

                if (ratio >= best || ratio == 0xFFFFFFFF)
                    continue;
                for (size_t r = 0; r < requests.size(); ++r) {
                    IEntity *entity = GetEntity(requests[r]);

                    if ((entity->m_nFlags & 0x1000) != 0 &&
                        (supply[i].building == 0x54 || entity->m_nType == supply[i].building)) {
                        best = ratio;
                        chosen = supply[i].building;
                        counted = supply[i].building;
                        break;
                    }
                }
            }
            // up to 100 buildings that may have it: all without a
            // distribution, else the chosen type's and the ports and markets
            unsigned short candidates[100];
            int count = 0;

            for (size_t r = 0; r < requests.size() && count != 100; ++r) {
                IEntity *entity = GetEntity(requests[r]);

                if (entity == NULL || entity->m_nKind != 8)
                    return;
                bool active = (entity->m_nFlags & 0x1000) != 0;

                if ((chosen == -1 && !distributed) || ((entity->m_nType == 0x21 || entity->m_nType == 0x20) && active) ||
                    (chosen == 0x54 && active) || ((int)entity->m_nType == chosen && active))
                    candidates[count++] = requests[r];
            }
            if (good != kGoodCoal || second)
                requests.clear();
            else
                requests.pop_back();
            // the weight: the target's room by the distance of the nearest
            // pile, 0x10000 for a building with flag 0x1000000
            unsigned int weights[100];
            int sources[100];

            for (int i = 0; i < count; ++i) {
                CBuilding *building = static_cast<CBuilding *>(GetEntity(candidates[i]));
                int target = candidates[i] != 0 ? building->m_pRole->InputPile(good) : 0;

                weights[i] = 0;
                if (target == 0)
                    continue;
                int x = (int)(building->m_nPosition & 0xFFFF), y = (int)(building->m_nPosition >> 16);
                int source = NearestPile(good, x, y);

                if (source == 0)
                    continue;
                IEntity *pile = GetEntity((unsigned int)source);
                int distance = TileDistance(x - (int)(pile->m_nPosition & 0xFFFF), y - (int)(pile->m_nPosition >> 16));

                sources[i] = source;
                if ((building->m_nFlags & 0x1000000) == 0)
                    weights[i] = (unsigned int)((PileRoom(static_cast<CPile *>(GetEntity((unsigned int)target))) << 16) /
                                                (distance > 0 ? distance : 1));
                else
                    weights[i] = 0x10000;
            }
            unsigned int heaviest = 0;
            int source = 0, receiver = 0;

            for (int i = 0; i < count; ++i) {
                if (heaviest < weights[i] &&
                    static_cast<CBuilding *>(GetEntity(candidates[i]))->m_pRole->DeliveryPile(good) != sources[i]) {
                    heaviest = weights[i];
                    source = sources[i];
                    receiver = candidates[i];
                }
            }
            if (heaviest != 0) {
                int target = static_cast<CBuilding *>(GetEntity((unsigned int)receiver))->m_pRole->DeliveryPile(good);
                CPile *pile = target != 0 ? static_cast<CPile *>(GetEntity((unsigned int)target)) : NULL;

                if (pile != NULL && (int)pile->m_nIncoming + (int)pile->m_nCount < 8 && Transport(source, target) &&
                    counted >= 0 && counted < 0x2A)
                    ++m_transports[counted];
            }
        }
        if (good == kGoodCoal && !second) {
            second = true;
            continue;
        }
        second = false;
        if (++rank > 0x2A)
            return;
    }
}

// 0x0049C310
void CEcoSector::ChangeWorkerRequest(int type, int delta)
{
    int index = WorkerRequestIndex(type);

    if (index >= 0)
        m_workerRequest[index] = (signed char)ClampRequest(m_settlerCount[type], m_workerRequest[index], delta);
}

// 0x0049C2C0
int CEcoSector::WorkerRequest(int type) const
{
    int index = WorkerRequestIndex(type);

    return index >= 0 ? m_workerRequest[index] : 0;
}

// 0x0049C370
void CEcoSector::ChangeWorkers(int type, int change)
{
    if (type == kSettlerCarrier) {
        int kept = (int)m_nKeepCarriers + change;

        if (kept < 6)
            kept = 5;
        else if (kept > 998)
            kept = 999;
        else if (kept > (int)m_settlerCount[kSettlerCarrier])
            kept = m_settlerCount[kSettlerCarrier];
        m_nKeepCarriers = (unsigned short)kept;
    } else if (type == kSettlerDigger || type == kSettlerBuilder) {
        ChangeWorkerRequest(type, change);
    }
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

// 0x0049C3F0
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
        // the script's event 0x12 (a settler trained) with the type
        if (g_pScriptManager != NULL && g_pScriptManager->Wants(0x12))
            g_pScriptManager->SendEvent(0x12, type);
        ChangeWorkerRequest(type, -1);
    }
}

// 0x0049BF00
void CEcoSector::ChangeSpecialistRequest(int type, int delta)
{
    int index = SpecialistIndex(type);

    if (index >= 0)
        m_specialistRequest[index] =
            (signed char)ClampRequest(PlayerSettlers(Player(), type), m_specialistRequest[index], delta);
}

// 0x0049BEB0
int CEcoSector::SpecialistRequest(int type) const
{
    int index = SpecialistIndex(type);

    return index >= 0 ? m_specialistRequest[index] : 0;
}

int CEcoSector::FreeCarriers() const
{
    int free = SettlerCount(kSettlerCarrier) - m_nKeepCarriers;

    return free > 0 ? free : 0;
}

// 0x0049BF80. The new specialist of the local player joins the selection
// when it is empty or holds only carriers on the way to the same type
// (0x004AF1B0). A negative request: the player's specialists of the type
// (0x00455720) in this sector and alive become carriers (0x00453C50) until
// it is met; then it is 0.
void CEcoSector::UpdateSpecialists()
{
    for (int i = 0; i < 5; ++i) {
        int type = kSpecialists[i];

        if (m_specialistRequest[i] == 0)
            continue;
        if (m_specialistRequest[i] < 0) {
            unsigned int id = SoldierListHead(m_nPlayer, type);

            while (id != 0 && m_specialistRequest[i] < 0) {
                CSettler *settler = static_cast<CSettler *>(GetEntity(id));

                id = settler->m_nSectorNext;
                if (EcoSectorAt(settler->m_nPosition) == this && (settler->m_nFlags & 0x8000) == 0) {
                    settler->ChangeType(kSettlerCarrier, true, false);
                    ++m_specialistRequest[i];
                }
            }
            m_specialistRequest[i] = 0;
            continue;
        }
        for (int count = m_specialistRequest[i]; count > 0; --count) {
            if ((int)m_settlerCount[kSettlerCarrier] - (int)m_nWorkersOnWay <= (int)m_nKeepCarriers)
                return;
            unsigned short id = m_settlerHead[kSettlerCarrier];
            int pile = 0;

            if (id == 0)
                continue;
            CSettler *carrier = static_cast<CSettler *>(GetEntity(id));
            int tool = SettlerTool(carrier->m_nOwner & 0xF, type);

            if (tool != 0) {
                pile = NearestPile(tool, (int)(carrier->m_nPosition & 0xFFFF), (int)(carrier->m_nPosition >> 16));
                if (pile == 0)
                    break;
                static_cast<CPile *>(GetEntity((unsigned int)pile))->Reserve(id, kRoleSlotPile);
            }
            if (m_nPlayer == g_nLocalPlayer) {
                bool join = true;

                for (int k = 0; k < InputSelectionCount(); ++k) {
                    IEntity *entity = GetEntity(InputSelectionId(k));

                    if (entity == NULL || entity->m_nKind != 1 || entity->m_nType != kSettlerCarrier ||
                        static_cast<CSettler *>(entity)->m_pRole->WorkerType() != type) {
                        join = false;
                        break;
                    }
                }
                if (join)
                    InputSelectAdd(id);
            }
            StartWorker(id, type);
            SEntityEvent event;
            event.type = 0;
            event.data[0] = type;
            event.data[1] = 0;
            event.data[2] = 0;
            if (type == 0x2E || type == 0x2F || type == 0x31 || type == 0x32) {
                event.event = 0x15;
                event.data[1] = pile;
            } else {
                event.event = 0x14;
            }
            carrier->SetEvent(event);
            // the script's event 0x12 (a settler trained) with the type
            if (g_pScriptManager != NULL && g_pScriptManager->Wants(0x12))
                g_pScriptManager->SendEvent(0x12, type);
            ChangeSpecialistRequest(type, -1);
        }
    }
}

// 0x004A0F30
bool CEcoSector::ChooseProduct(int type, const std::vector<unsigned char> &goods, unsigned char &last,
                               unsigned char &good)
{
    static const unsigned char kPercent[4] = {50, 50, 0, 0};  // 0x0079483C, every 12 bytes
    int count = (int)goods.size();
    std::vector<unsigned char> &orders = type == 0x16 ? m_weaponOrders : m_toolOrders;

    if (type != 0x15 && type != 0x16)
        return false;
    if (orders.size() < goods.size())
        orders.resize(goods.size(), 0);
    if (type == 0x16 && m_weaponPercent.size() < goods.size()) {
        for (size_t i = m_weaponPercent.size(); i < goods.size(); ++i)
            m_weaponPercent.push_back(i < 4 ? kPercent[i] : 0);
    }
    for (int k = 1; k < count + 1; ++k) {
        int index = ((int)last + k) % count;

        if (orders[(size_t)index] == 0)
            continue;
        good = goods[(size_t)index];
        if (orders[(size_t)index] != 100)
            --orders[(size_t)index];
        last = (unsigned char)index;
        return true;
    }
    if (type != 0x16 || m_nWeaponMode != 100)
        return false;
    unsigned int total = m_weaponsMade[0] + m_weaponsMade[1] + m_weaponsMade[2] + m_weaponsMade[3];

    for (int i = 0; i < 3 && i < count; ++i) {
        unsigned int percent = m_weaponPercent[(size_t)i];

        if (percent > 0 && m_weaponsMade[i] <= percent * total / 100) {
            good = goods[(size_t)i];
            ++m_weaponsMade[i];
            return true;
        }
    }
    if (count == 4 && m_weaponPercent[3] > 0) {
        good = goods[3];
        ++m_weaponsMade[3];
    }
    return true;
}

// 0x0049DD80 / 0x0049DC50
void CEcoSector::ChangeOrder(int type, const std::vector<unsigned char> &goods, int good, int amount)
{
    std::vector<unsigned char> &orders = type == 0x16 ? m_weaponOrders : m_toolOrders;
    size_t index = 0;

    while (index < goods.size() && goods[index] != good)
        ++index;
    if (index == goods.size())
        return;
    if (orders.size() < goods.size())
        orders.resize(goods.size(), 0);
    int order = orders[index];

    if (amount == 0)
        order = 0;
    else if (amount == 100 || (amount > 0 && order + amount > 100))
        order = 100;
    else
        order = order + amount < 0 ? 0 : order + amount;
    orders[index] = (unsigned char)order;
}

int CEcoSector::Order(int type, size_t index) const
{
    const std::vector<unsigned char> &orders = type == 0x16 ? m_weaponOrders : m_toolOrders;

    return index < orders.size() ? orders[index] : 0;
}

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

// 0x00458000
int EcoSectorNearCamera()
{
    int x = 0, y = 0;

    CameraTile(x, y);
    for (int entry = 0; entry < 100; ++entry) {
        int dx = 0, dy = 0;

        if (!SpiralOffset(entry, dx, dy))
            break;
        unsigned int tx = (unsigned int)(x + dx), ty = (unsigned int)(y + dy);
        if (tx >= (unsigned int)g_nMapSize || ty >= (unsigned int)g_nMapSize)
            continue;
        unsigned int sector = RegionEco(g_pTileRegions[g_pTileLayer[0][ty * g_nMapSize + tx]]);
        if (sector != 0 && gSectors[sector] != NULL && gSectors[sector]->m_nPlayer == g_nLocalPlayer)
            return (int)sector;
    }
    return 0;
}

// 0x00457800
void ShowWorkerMenu(bool refresh)
{
    static SWorkerMenu menu;
    int number = g_pTileRegions != NULL ? EcoSectorNearCamera() : 0;
    const CEcoSector *sector = number != 0 ? gSectors[number] : NULL;

    memset(&menu, 0, sizeof(menu));
    menu.kind = kWorkerMenuKind;
    if (sector != NULL) {
        menu.carriers = sector->SettlerCount(kSettlerCarrier);
        menu.reservation = sector->KeepCarriers();
        menu.freeCarriers = menu.carriers - menu.reservation;
        menu.diggers = sector->SettlerCount(kSettlerDigger);
        menu.diggerRequest = sector->WorkerRequest(kSettlerDigger);
        menu.shovelCount = sector->PileAmount(kGoodShovel);
        menu.shovels = menu.shovelCount > 0;
        menu.builders = sector->SettlerCount(kSettlerBuilder);
        menu.builderRequest = sector->WorkerRequest(kSettlerBuilder);
        menu.hammerCount = sector->PileAmount(kGoodHammer);
        menu.hammers = menu.hammerCount > 0;
        menu.enabled = true;
    }
    if (g_pEventEngine != NULL) {
        CEvn_Event event(refresh ? 0x25C : 0x25A, 0, (unsigned int)&menu, 0);

        g_pEventEngine->SendAMessage(event);
    }
}

// 0x00457620. Port: the tools are the sector's stock of the tool (the
// original adds up the amounts of the good's piles, 0x0049A960).
void ShowSpecialistMenu(bool refresh)
{
    static const int kTypes[kSpecialistMenuTypes] = {0x30, 0x32, 0x31, 0x2E, 0x2F};
    static SSpecialistMenu menu;
    int number = g_pTileRegions != NULL ? EcoSectorNearCamera() : 0;
    const CEcoSector *sector = number != 0 ? gSectors[number] : NULL;

    memset(&menu, 0, sizeof(menu));
    menu.kind = kSpecialistMenuKind;
    if (sector != NULL) {
        menu.freeCarriers = sector->FreeCarriers();
        for (int i = 0; i < kSpecialistMenuTypes; ++i) {
            SSpecialistMenu::SEntry &entry = menu.entries[i];
            int tool = SettlerTool(PlayerTribe(g_nLocalPlayer), kTypes[i]);

            entry.type = kTypes[i];
            entry.count = PlayerSettlers(g_nLocalPlayer, kTypes[i]);
            entry.request = sector->SpecialistRequest(kTypes[i]);
            entry.toolCount = tool > 0 ? sector->Stock(tool) : 0;
            entry.tools = entry.toolCount > 0;
        }
        menu.enabled = true;
    }
    if (g_pEventEngine != NULL) {
        CEvn_Event event(refresh ? 0x25C : 0x25A, 0, (unsigned int)&menu, 0);

        g_pEventEngine->SendAMessage(event);
    }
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

// 0x004B7B40
CEcoSector *EcoSectorNumber(int sector, int player)
{
    if (sector < 1 || sector >= kSectors || gSectors[sector] == NULL || gSectors[sector]->m_nPlayer != player)
        return NULL;
    return gSectors[sector];
}

// 0x004A1F30
void EcoSectorsStart()
{
    for (int i = 1; i < kSectors; ++i) {
        if (gSectors[i] != NULL)
            gSectors[i]->RequestStartWorkers();
    }
}

// 0x004B2860: 0x004A0920 (the transports), 0x004A0940 (the specialists)
// and 0x004A0960.
void EcoSectorsUpdate()
{
    if ((g_gameLogic.tick & 0xF) != 0xF)
        return;
    for (int i = 1; i < kSectors; ++i) {
        if (gSectors[i] != NULL)
            gSectors[i]->UpdateTransports();
    }
    for (int i = 1; i < kSectors; ++i) {
        if (gSectors[i] != NULL)
            gSectors[i]->UpdateSpecialists();
    }
    for (int i = 1; i < kSectors; ++i) {
        if (gSectors[i] != NULL)
            gSectors[i]->UpdateWorkers();
    }
}
