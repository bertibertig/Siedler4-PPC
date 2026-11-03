// S4_Main.exe: CSettlerMgr (MapObjects\Settler\SettlerMgr.cpp), the
// settlers of the map (Settler.h).

#include "win32.h"
#include "s4_platform.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Settler/SoldierRole.h"
#include "Pathing/Walking.h"
#include "BB_Support/BBSupport.h"

namespace {

int gSettlers;                         // +0x18: at most 0x7FFF
bool gValuesLoaded;

// 0x00455E70, the roles reconstructed so far. Port: the soldiers' walking
// (+0x54) is made with the role, and the selectable flag 0x2000 set with
// it (where the original sets both is not identified yet).
void MakeRole(CSettler *settler, int type)
{
    int kind = SettlerRoleKind(settler->m_nOwner & 0xF, type);

    if (kind == kRoleSoldier || kind == kRoleSquadLeader) {
        settler->m_pRole = new CSoldierRole;
        settler->m_pWalking = new CWalkingNormal;
        settler->m_nFlags |= 0x2000;
    }
}

}  // namespace

// 0x004551D0. Not yet: the other roles (0x00455E70 / 0x00449C20), the
// player's settler counts (0x00455740, 0x00455860).
int AddSettler(int x, int y, int player, int type)
{
    if (gSettlers >= 0x7FFF)
        return 0;
    ++gSettlers;
    int id = GetFreeSlot();
    if (id <= 0)
        return 0;
    CSettler *settler = new CSettler(x, y, type, player, id);
    MakeRole(settler, type);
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
    if (!gValuesLoaded) {
        LoadSettlerValues();
        gValuesLoaded = true;
    }
    gSettlers = 0;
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
