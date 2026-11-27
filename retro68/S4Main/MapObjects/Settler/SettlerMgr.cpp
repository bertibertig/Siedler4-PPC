// S4_Main.exe: CSettlerMgr (MapObjects\Settler\SettlerMgr.cpp), the
// settlers of the map (Settler.h).

#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "MapObjects/Building/Building.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Settler/CarrierRole.h"
#include "MapObjects/Settler/PioneerRole.h"
#include "MapObjects/Settler/GeologistRole.h"
#include "MapObjects/Settler/SoldierRole.h"
#include "MapObjects/Settler/TowerRoles.h"
#include "MapObjects/Settler/WorkerRoles.h"
#include "MapObjects/Settler/JobInfo.h"
#include "MapObjects/Vehicle/Vehicle.h"
#include "Pathing/TilesAndLinks.h"
#include "Pathing/Walking.h"
#include "BB_Support/BBSupport.h"
#include "Main/InputProcessor.h"

namespace {

int gSettlers;                         // +0x18: at most 0x7FFF
unsigned int gRoleReported;            // port: the role kinds logged as unported, a bit each
// +0x1C: per player and type the first settler with a class (a soldier;
// linked through the entities' +0x28/+0x2A), +0x12F4 their counts
unsigned short gSoldierHead[9][0x43];
int gSoldierCount[9][0x43];
int gPlayerSettlers[9][0x43];          // 0x0072CDD8 (the manager's +0x988)

CSettler *SettlerOf(unsigned int id)
{
    IEntity *entity = GetEntity(id);

    return entity != NULL && entity->m_nKind == 1 ? static_cast<CSettler *>(entity) : NULL;
}

}  // namespace

void SettlerMgrInit()
{
    gSettlers = 0;
    memset(gSoldierHead, 0, sizeof(gSoldierHead));
    memset(gSoldierCount, 0, sizeof(gSoldierCount));
    memset(gPlayerSettlers, 0, sizeof(gPlayerSettlers));
}

// 0x00455740
void ListSoldier(CSettler *settler)
{
    int player = settler->m_nOwner >> 4, type = settler->m_nType;
    unsigned short head = gSoldierHead[player][type];

    settler->m_nFlags = (settler->m_nFlags & ~0x40u) | 0x40000000;
    ++gSoldierCount[player][type];
    gSoldierHead[player][type] = settler->m_nId;
    settler->m_nSectorPrev = 0;
    settler->m_nSectorNext = head;
    if (head != 0)
        SettlerOf(head)->m_nSectorPrev = settler->m_nId;
}

// 0x004557C0
void UnlistSoldier(CSettler *settler)
{
    int player = settler->m_nOwner >> 4, type = settler->m_nType;
    unsigned short prev = settler->m_nSectorPrev, next = settler->m_nSectorNext;

    settler->m_nFlags &= 0xBFFFFFBF;
    if (gSoldierCount[player][type] > 0)
        --gSoldierCount[player][type];
    if (prev == 0)
        gSoldierHead[player][type] = next;
    else
        SettlerOf(prev)->m_nSectorNext = next;
    if (next != 0)
        SettlerOf(next)->m_nSectorPrev = prev;
    settler->m_nSectorPrev = settler->m_nSectorNext = 0;
}

// 0x00455720
unsigned int SoldierListHead(int player, int type)
{
    return gSoldierHead[player][type];
}

namespace {

unsigned int GroundSectorOf(unsigned int position)
{
    unsigned int tile = (position >> 16) * (unsigned int)g_nMapSize + (position & 0xFFFF);

    return RegionGround(g_pTileRegions[g_pTileLayer[0][tile]]);
}

// The rest of 0x004558E0 and 0x00455B50: the soldier is the building's
// and goes there (event 1, CSoldierRole). Not yet: out of the player's
// selection (0x004AF230) and the group bar (0x00472A30).
void SendSoldier(CBuilding *building, CSettler *soldier)
{
    soldier->m_nFlags &= ~0x2000u;
    building->Link(soldier->m_nId);
    SEntityEvent event;
    event.event = 1;
    event.type = 0;
    event.data[0] = building->m_nId;
    event.data[1] = event.data[2] = 0;
    soldier->SetEvent(event);
}

}  // namespace

// 0x00455CD0: the nearest free settler (flag 0x2000) of type of the
// vehicle's player in the ground sector of its tile is called into it
// (event 0x18); its id or 0.
int CallSettlerToVehicle(unsigned short vehicleId, int type)
{
    IEntity *vehicle = GetEntity(vehicleId);

    if (vehicle == NULL || (vehicle->m_nKind != 2 && vehicle->m_nKind != 4))
        return 0;
    unsigned int sector = GroundSectorOf(vehicle->m_nPosition);
    int player = static_cast<CVehicle *>(vehicle)->m_nOwner >> 4;
    int x = (int)(vehicle->m_nPosition & 0xFFFF), y = (int)vehicle->m_nPosition >> 16;
    unsigned int found = 0, best = 0xFFFFFFFFu;

    for (unsigned int id = SoldierListHead(player, type); id != 0;) {
        CSettler *settler = SettlerOf(id);

        if ((settler->m_nFlags & 0x2000) != 0 && GroundSectorOf(settler->m_nPosition) == sector) {
            unsigned int distance = (unsigned int)HexDistance(x - (int)(settler->m_nPosition & 0xFFFF),
                                                              y - ((int)settler->m_nPosition >> 16));
            if (distance < best) {
                found = id;
                best = distance;
            }
        }
        id = settler->m_nSectorNext;
    }
    if (found == 0)
        return 0;
    CSettler *settler = SettlerOf(found);

    settler->m_nFlags &= ~0x2000u;
    if (player == g_nLocalPlayer)
        InputDeselectEntity(found);
    SEntityEvent event = {0x18, 0, {vehicleId, 0, 0}};
    settler->SetEvent(event);
    return (int)found;
}

// 0x004558E0: the nearest free soldier (flag 0x2000) of type of the
// building's player within radius in the ground sector of its flag; its
// id or 0.
unsigned int CallSoldier(unsigned short buildingId, int type, unsigned int radius)
{
    CBuilding *building = static_cast<CBuilding *>(GetEntity(buildingId));
    unsigned int sector = GroundSectorOf(building->m_nFlagPosition);
    unsigned int found = 0, best = 0xFFFFFFFFu;
    int x = (int)(building->m_nPosition & 0xFFFF), y = (int)building->m_nPosition >> 16;

    for (unsigned int id = SoldierListHead(building->m_nOwner >> 4, type); id != 0;) {
        CSettler *settler = SettlerOf(id);

        if ((settler->m_nFlags & 0x2000) != 0 && GroundSectorOf(settler->m_nPosition) == sector) {
            unsigned int distance = (unsigned int)HexDistance(x - (int)(settler->m_nPosition & 0xFFFF),
                                                              y - ((int)settler->m_nPosition >> 16));
            if (distance < radius && distance < best) {
                found = id;
                best = distance;
            }
        }
        id = settler->m_nSectorNext;
    }
    if (found == 0)
        return 0;
    SendSoldier(building, SettlerOf(found));
    return found;
}

// 0x00455B50: the building's soldier of class at its door. Port: always
// 0; the settler it looks at (through the building's +0x10, a pointer
// whose +2 is the id) is not identified yet.
unsigned int CallDoorSoldier(unsigned short, int)
{
    return 0;
}

bool PlaceSettlerNear(unsigned int id, int x, int y)
{
    int dx, dy;

    for (int entry = 0; entry < 1000 && SpiralOffset(entry, dx, dy); ++entry) {
        unsigned int tx = (unsigned int)(x + dx), ty = (unsigned int)(y + dy);

        if (tx >= (unsigned int)g_nMapSize || ty >= (unsigned int)g_nMapSize)
            continue;
        unsigned int position = ty << 16 | tx;
        if (g_pMovingLayer[ty * (unsigned int)g_nMapSize + tx] != 0 || GroundSectorOf(position) == 0)
            continue;
        g_pMovingLayer[ty * (unsigned int)g_nMapSize + tx] = (unsigned short)id;
        CSettler *settler = SettlerOf(id);
        settler->m_nPosition = position;
        settler->SetJob(GetJobList(settler->m_nOwner & 0xF, settler->m_nType), settler->m_nType);
        return true;
    }
    return false;
}

// Not yet: a settler without a class: its sector's lists and counts
// (0x0049A7E0, 0x0049A910), the selected settler (0x00629BC8).
void RemoveSettler(CSettler *settler)
{
    if (settler->m_nType < 0x43 && (settler->m_nFlags & 0xF) != 0)
        UnlistSoldier(settler);
    PlayerSettlerRemoved(settler->m_nOwner >> 4, settler->m_nType);
    --gSettlers;
}

// 0x004558A0. Not yet: the statistics (0x004B90B0).
void PlayerSettlerRemoved(int player, int type)
{
    if ((unsigned int)player < 9 && (unsigned int)type < 0x43 && gPlayerSettlers[player][type] > 0)
        --gPlayerSettlers[player][type];
}

// 0x00455860. Not yet: the statistics (0x004B9020).
void PlayerSettlerAdded(int player, int type)
{
    if ((unsigned int)player < 9 && (unsigned int)type < 0x43)
        ++gPlayerSettlers[player][type];
}

int PlayerSettlers(int player, int type)
{
    return (unsigned int)player < 9 && (unsigned int)type < 0x43 ? gPlayerSettlers[player][type] : 0;
}

// 0x00455E70. It runs before the settler gets its slot: the carrier's
// constructor draws from the random generator.
ISettlerRole *MakeSettlerRole(int tribe, int type)
{
    int kind = SettlerRoleKind(tribe, type);

    switch (kind) {
    case kRoleCarrier:
        return new CCarrierRole;
    case kRoleDigger:
        return new CDiggerRole;
    case kRoleBuilder:
        return new CBuilderRole;
    case kRoleHouseWorker:
        return new CHouseWorkerRole;
    case kRoleFreeWorker:
        return new CFreeWorkerRole;
    case kRoleHunter:
        return new CHunterRole;
    case kRolePriest:
        return new CPriestRole;
    case kRolePioneer:
        return new CPioneerRole;
    case kRoleGeologist:
        return new CGeologistRole;
    case kRoleSoldier:
    case kRoleSquadLeader:
        return new CSoldierRole;
    default:
        if (kind > 0 && (gRoleReported & (1u << (kind & 31))) == 0) {
            gRoleReported |= 1u << (kind & 31);
            S4Log("unported: settler role %d (type %d, 0x00455E70)", kind, type);
        }
        return NULL;
    }
}

// 0x004551D0. Not yet: a carrier outside its player's land flees (the role
// 0x00449C20).
int AddSettler(int x, int y, int player, int type)
{
    if (gSettlers >= 0x7FFF)
        return 0;
    ++gSettlers;
    ISettlerRole *role = MakeSettlerRole(PlayerTribe(player), type);
    int id = GetFreeSlot();
    if (id <= 0) {
        delete role;
        return 0;
    }
    CSettler *settler = new CSettler(x, y, type, player, id, role);
    if (SettlerClass(type) != 0)
        ListSoldier(settler);
    PlayerSettlerAdded(player, type);
    return id;
}

// 0x00455420
int AddDoor(int x, int y, int player)
{
    if (gSettlers >= 0x7FFF)
        return 0;
    ++gSettlers;
    ISettlerRole *role = new CDoorRole;
    int id = GetFreeSlot();
    if (id <= 0) {
        delete role;
        return 0;
    }
    new CSettler(x, y, player, id, role);
    return id;
}

// 0x00455370: count settlers of type for player on the free tiles
// nearest (x, y) (the spiral, every entry): no settler there, the tile
// walkable (blocking & 0x39 clear). The original's last argument (1) goes
// to 0x004551D0.
void AddSettlersAround(int x, int y, int player, int type, int count)
{
    int dx, dy;

    for (int entry = 0; count != 0 && SpiralOffset(entry, dx, dy); ++entry) {
        unsigned int tx = (unsigned int)(x + dx), ty = (unsigned int)(y + dy);

        if (tx >= (unsigned int)g_nMapSize || ty >= (unsigned int)g_nMapSize)
            continue;
        int tile = (int)ty * g_nMapSize + (int)tx;
        if (g_pMovingLayer[tile] != 0 || (g_pBlocking[tile] & 0x39) != 0)
            continue;
        if (AddSettler((int)tx, (int)ty, player, type) != 0)
            --count;
    }
}

// 0x00457220
void LoadSettlers(const unsigned char *chunk, unsigned int size)
{
    gRoleReported = 0;
    for (unsigned int at = 0; chunk != NULL && at + 6 <= size; at += 6) {
        int x = S4ReadLE16(chunk + at), y = S4ReadLE16(chunk + at + 2);
        int type = chunk[at + 4], player = chunk[at + 5];

        if (x >= g_nMapSize || y >= g_nMapSize)
            continue;
        if (type >= 200)
            AddVehicle(x, y, player, type - 200, -1, false);
        else if (type < 0x43)
            AddSettler(x, y, player, type);
    }
}
