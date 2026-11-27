// S4_Main.exe: the map scripts' functions that put goods, settlers and
// buildings on the map and ask about the players (Lua tables Goods,
// Settlers, Buildings, Game; file name inferred). So far what
// Script\Internal\StartResources.txt (the free game's start goods) uses.

#include "win32.h"
#include "s4_platform.h"
#include "Script/GameScriptManager.h"
#include "MapObjects/MapObjectMgr.h"
#include "Economy/EcoSector.h"
#include "Main/InputProcessor.h"
#include "MapObjects/Building/Building.h"
#include "MapObjects/Pile/Pile.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Vehicle/Vehicle.h"
#include "Pathing/TilesAndLinks.h"

// 0x00485670: Goods.AddPileEx(x, y, good, count): good 1-0x2A, count 1-8.
void LuaGoodsAddPileEx()
{
    unsigned int x = (unsigned int)ScriptArgInt(1), y = (unsigned int)ScriptArgInt(2);
    int good = ScriptArgInt(3), count = ScriptArgInt(4);

    if (x < (unsigned int)g_nMapSize && y < (unsigned int)g_nMapSize && good > 0 && good < 0x2B && count > 0 &&
        count < 9)
        AddPilesAround((int)x, (int)y, good, count);
}

// 0x0047FAE0: Settlers.AddSettlers(x, y, player, type, count): type
// 1-0x42, count 1-1000.
void LuaSettlersAddSettlers()
{
    unsigned int x = (unsigned int)ScriptArgInt(1), y = (unsigned int)ScriptArgInt(2);
    int player = ScriptArgInt(3), type = ScriptArgInt(4), count = ScriptArgInt(5);

    if (x < (unsigned int)g_nMapSize && y < (unsigned int)g_nMapSize && PlayerExists(player) && type > 0 &&
        type < 0x43 && count > 0 && count < 0x3E9)
        AddSettlersAround((int)x, (int)y, player, type, count);
}

// 0x00482E60: Buildings.AddBuildingEx(x, y, player, type): type 1-0x52;
// returns the building's id or 0.
void LuaBuildingsAddBuildingEx()
{
    unsigned int x = (unsigned int)ScriptArgInt(1), y = (unsigned int)ScriptArgInt(2);
    int player = ScriptArgInt(3), type = ScriptArgInt(4);
    int id = 0;

    if (x < (unsigned int)g_nMapSize && y < (unsigned int)g_nMapSize && PlayerExists(player) && type > 0 &&
        type < 0x53)
        id = AddBuildingAround((int)x, (int)y, player, type, -1);
    ScriptReturnNumber(id);
}

// 0x004844A0: Game.LocalPlayer().
void LuaGameLocalPlayer()
{
    ScriptReturnNumber(g_nLocalPlayer);
}

// 0x00485750: Goods.Amount(player, good): 1-0x2A. Port: the sum of the player's sectors'
// stock (the original's statistics table, 0x004B8F00).
void LuaGoodsAmount()
{
    int player = ScriptArgInt(1), good = ScriptArgInt(2), amount = 0;

    if (PlayerExists(player) && good > 0 && good < 0x2B)
        amount = EcoStockOfPlayer(player, good);
    ScriptReturnNumber(amount);
}

// 0x00482F80: Buildings.Amount(player, type, which): which 0 the sites,
// 1 the finished buildings, 2 both (player 1-8, type 1-0x52).
void LuaBuildingsAmount()
{
    int player = ScriptArgInt(1), type = ScriptArgInt(2), which = ScriptArgInt(3), amount = 0;

    if ((unsigned int)(player - 1) < 8 && PlayerExists(player) && type > 0 && type < 0x53 && which >= 0 &&
        which <= 2)
        amount = BuildingAmount(player, type, which);
    ScriptReturnNumber(amount);
}

// 0x00483560: Buildings.CheckBuildingInhabitants(player, type): 1 when
// every building of the type is inhabited, 0 without one (unchecked args).
void LuaBuildingsCheckBuildingInhabitants()
{
    ScriptReturnNumber(AllBuildingsInhabited(ScriptArgInt(1), ScriptArgInt(2)) ? 1 : 0);
}

// 0x00483440: Buildings.IsSelected(type): 1 when a building of the type
// is selected.
void LuaBuildingsIsSelected()
{
    int type = ScriptArgInt(1);

    for (int i = 0; i < InputSelectionCount(); ++i) {
        IEntity *entity = GetEntity(InputSelectionId(i));
        if (entity != NULL && entity->m_nKind == 8 && static_cast<CBuilding *>(entity)->m_nType == type) {
            ScriptReturnNumber(1);
            return;
        }
    }
    ScriptReturnNumber(0);
}

// 0x00483070: Buildings.ExistsBuildingInArea(player, type, x, y, radius
// [, which]): 1 when a building of player's type stands within the hex
// distance radius of (x, y); which 1 (the default) only those on the map
// (flag 0x2000000), 0 only those not, 2 all.
void LuaBuildingsExistsBuildingInArea()
{
    int player = ScriptArgInt(1), type = ScriptArgInt(2);
    unsigned int x = (unsigned int)ScriptArgInt(3), y = (unsigned int)ScriptArgInt(4);
    int radius = ScriptArgInt(5), which = ScriptHasArg(6) ? ScriptArgInt(6) : 1;

    if (x >= (unsigned int)g_nMapSize || y >= (unsigned int)g_nMapSize || !PlayerExists(player)) {
        ScriptReturnNumber(0);
        return;
    }
    for (unsigned int id = FirstBuilding(player, type); id != 0; id = GetEntity(id)->m_nSectorNext) {
        CBuilding *building = static_cast<CBuilding *>(GetEntity(id));
        int dx = (int)(building->m_nPosition & 0xFFFF) - (int)x, dy = (int)(building->m_nPosition >> 16) - (int)y;
        if (HexDistance(dx, dy) <= radius &&
            (which == 2 || ((building->m_nFlags >> 25) & 1) == (unsigned int)(which == 1))) {
            ScriptReturnNumber(1);
            return;
        }
    }
    ScriptReturnNumber(0);
}

// 0x00480010: Settlers.Amount(player, type): the player's settlers of the
// type (0x0072CDD8[player * 0x43 + type]).
void LuaSettlersAmount()
{
    int player = ScriptArgInt(1), type = ScriptArgInt(2), amount = 0;

    if (PlayerExists(player))
        amount = PlayerSettlers(player, type);
    ScriptReturnNumber(amount);
}

// 0x00480480: Settlers.AmountInArea(player, type, x, y, radius): the
// player's settlers of the type (0x446 any) on the map within the spiral's
// ring radius around (x, y) (0x00434140).
void LuaSettlersAmountInArea()
{
    int player = ScriptArgInt(1), type = ScriptArgInt(2);
    unsigned int x = (unsigned int)ScriptArgInt(3), y = (unsigned int)ScriptArgInt(4);
    int radius = ScriptArgInt(5), amount = 0;

    if (x >= (unsigned int)g_nMapSize || y >= (unsigned int)g_nMapSize || !PlayerExists(player)) {
        ScriptReturnNumber(0);
        return;
    }
    int last = SpiralLimit(radius * 2 - 3);

    for (int entry = 0; entry <= last; ++entry) {
        int dx, dy;

        if (!SpiralOffset(entry, dx, dy))
            break;
        unsigned int tx = x + (unsigned int)dx, ty = y + (unsigned int)dy;

        if (tx >= (unsigned int)g_nMapSize || ty >= (unsigned int)g_nMapSize)
            continue;
        unsigned short id = g_pMovingLayer[ty * (unsigned int)g_nMapSize + tx];
        IEntity *entity = id != 0 ? GetEntity(id) : NULL;

        if (entity == NULL || entity->m_nKind != 1)
            continue;
        const CSettler *settler = static_cast<const CSettler *>(entity);

        if ((settler->m_nFlags & 0x2000000) != 0 && settler->m_nOwner >> 4 == player &&
            (type == 0x446 || settler->m_nType == type))
            ++amount;
    }
    ScriptReturnNumber(amount);
}

// 0x00480750: Settlers.IsSelected(type, count): 1 when count settlers of
// the type are selected (the count is checked at every selected settler).
void LuaSettlersIsSelected()
{
    int type = ScriptArgInt(1), count = ScriptArgInt(2);

    for (int i = 0; i < InputSelectionCount(); ++i) {
        IEntity *entity = GetEntity(InputSelectionId(i));

        if (entity == NULL || entity->m_nKind != 1)
            continue;
        if (entity->m_nType == type)
            --count;
        if (count == 0) {
            ScriptReturnNumber(1);
            return;
        }
    }
    ScriptReturnNumber(0);
}

// 0x00484380: Game.IsAreaOwned(player, x, y, radius 1-0x4A): 1 when the
// player owns all land (terrain type > 8) within the spiral's ring radius
// around (x, y) (0x0051DF30).
void LuaGameIsAreaOwned()
{
    int player = ScriptArgInt(1);
    unsigned int x = (unsigned int)ScriptArgInt(2), y = (unsigned int)ScriptArgInt(3);
    int radius = ScriptArgInt(4);
    bool owned = false;

    if ((unsigned int)(player - 1) < 8 && PlayerExists(player) && x < (unsigned int)g_nMapSize &&
        y < (unsigned int)g_nMapSize && radius > 0 && radius < 0x4B) {
        int last = SpiralLimit(radius * 2 - 3);

        owned = true;
        for (int entry = 0; entry <= last && owned; ++entry) {
            int dx, dy;

            if (!SpiralOffset(entry, dx, dy))
                break;
            unsigned int tx = x + (unsigned int)dx, ty = y + (unsigned int)dy;

            if (tx >= (unsigned int)g_nMapSize || ty >= (unsigned int)g_nMapSize)
                continue;
            unsigned int tile = ty * (unsigned int)g_nMapSize + tx;

            if (gLandscape[tile].type > 8 && (int)(g_pTileRegions[g_pTileLayer[0][tile]].flags & 0xF) != player)
                owned = false;
        }
    }
    ScriptReturnNumber(owned ? 1 : 0);
}

// 0x00484170: Game.PlayerRace(player): the player's tribe (the player
// table 0x007D19B4, unchecked).
void LuaGamePlayerRace()
{
    ScriptReturnNumber(PlayerTribe(ScriptArgInt(1)));
}

// 0x00483720: Buildings.GetFirstBuilding(player, type): the id of the
// first building in the player's list of type, 0 none.
void LuaBuildingsGetFirstBuilding()
{
    int player = ScriptArgInt(1), type = ScriptArgInt(2);

    ScriptReturnNumber((double)FirstBuilding(player, type));
}

// 0x00482E00: Buildings.CrushBuilding(id): a building (kind 8, not dying,
// flag 0x4000000) is demolished (0x0041FA60).
void LuaBuildingsCrushBuilding()
{
    int id = ScriptArgInt(1);
    IEntity *entity = id > 0 ? GetEntity((unsigned int)id) : NULL;

    if (entity != NULL && entity->m_nKind == 8 && (entity->m_nFlags & 0x4000000) == 0)
        static_cast<CBuilding *>(entity)->Demolish();
}

// 0x00480BB0: Vehicles.Amount(player, type[, which]): which 0 (the
// default) those under construction and the ready ones, 1 or 2 those
// alone; 0 for a player not in the game or a type outside 1-5.
void LuaVehiclesAmount()
{
    int player = ScriptArgInt(1), type = ScriptArgInt(2), which = ScriptArgInt(3), amount = 0;

    if (which >= 0 && which <= 2 && PlayerExists(player) && type >= 1 && type <= 5)
        amount = which == 0 ? VehicleCount(player, type, 1) + VehicleCount(player, type, 2)
                            : VehicleCount(player, type, which);
    ScriptReturnNumber(amount);
}

// 0x00480CD0: Vehicles.AmountInArea(player, type, x, y, radius): the
// player's vehicles of the type (those under construction too) within
// the hex distance radius (0-50) of (x, y).
void LuaVehiclesAmountInArea()
{
    int player = ScriptArgInt(1), type = ScriptArgInt(2), x = ScriptArgInt(3), y = ScriptArgInt(4);
    int radius = ScriptArgInt(5), amount = 0;

    if (!PlayerExists(player) || type < 1 || type > 5 || (unsigned int)x >= (unsigned int)g_nMapSize ||
        (unsigned int)y >= (unsigned int)g_nMapSize || radius < 0 || radius > 50) {
        ScriptReturnNumber(0);
        return;
    }
    for (unsigned int id = VehicleListHead(player, type); id != 0;) {
        IEntity *vehicle = GetEntity(id);

        if (vehicle == NULL || (vehicle->m_nKind != 4 && vehicle->m_nKind != 2))
            break;
        if (HexDistance((int)(vehicle->m_nPosition & 0xFFFF) - x, (int)(vehicle->m_nPosition >> 16) - y) <= radius)
            ++amount;
        id = vehicle->m_nSectorNext;
    }
    ScriptReturnNumber(amount);
}

// 0x004814D0: Vehicles.IsSelected(type, count): 1 when count vehicles of
// the type are selected.
void LuaVehiclesIsSelected()
{
    int type = ScriptArgInt(1), count = ScriptArgInt(2);

    for (int i = 0; i < InputSelectionCount(); ++i) {
        IEntity *entity = GetEntity(InputSelectionId(i));

        if (entity == NULL || (entity->m_nKind != 4 && entity->m_nKind != 2))
            continue;
        if (entity->m_nType == type)
            --count;
        if (count == 0) {
            ScriptReturnNumber(1);
            return;
        }
    }
    ScriptReturnNumber(0);
}
