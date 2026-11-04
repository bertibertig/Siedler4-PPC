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

// 0x00484170: Game.PlayerRace(player): the player's tribe (the player
// table 0x007D19B4, unchecked).
void LuaGamePlayerRace()
{
    ScriptReturnNumber(PlayerTribe(ScriptArgInt(1)));
}
