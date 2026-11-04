// S4_Main.exe: CSettlerMgr (MapObjects\Settler\SettlerMgr.cpp), the
// settlers of the map (Settler.h).

#include "win32.h"
#include "s4_platform.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Settler/CarrierRole.h"
#include "MapObjects/Settler/SoldierRole.h"
#include "MapObjects/Settler/TowerRoles.h"
#include "MapObjects/Settler/WorkerRoles.h"
#include "Pathing/Walking.h"
#include "BB_Support/BBSupport.h"

namespace {

int gSettlers;                         // +0x18: at most 0x7FFF
unsigned int gRoleReported;            // port: the role kinds logged as unported, a bit each

}  // namespace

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
    case kRolePriest:
        return new CPriestRole;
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
// 0x00449C20), the player's settler counts (0x00455740, 0x00455860).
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
    new CSettler(x, y, type, player, id, role);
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
            S4Log("unported: vehicle %d of player %d at (%d, %d) (0x0046BD00)", type - 200, player, x, y);
        else if (type < 0x43)
            AddSettler(x, y, player, type);
    }
}
