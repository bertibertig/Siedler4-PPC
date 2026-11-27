// S4_Main.exe: the map scripts' Lua table Tutorial (0x00630038; file name
// inferred) and the lookup of the reconstructed API functions by name
// (GameScriptManager.h). So far ShowText, DisableExcept, RWM, PressButton,
// SetZoom and Map.SetScreenPos.

#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "ExeData.h"
#include "Gui/GameGui.h"
#include "GuiEngine2/GuiEngine.h"
#include "Script/GameScriptManager.h"
#include "StringEngineEx.h"
#include "Main/GameState.h"
#include "Effects.h"
#include "MapObjects/MapObjectMgr.h"
#include "Pathing/Fogging.h"
#include "GfxEngine/GfxEngine.h"

// The world cursor's effect (the object 0x004BC880 works on, its +8).
unsigned int g_nWorldCursor;

namespace {

enum { kEvnTutorialText = 0x263, kNoText = 0xEFC };

// 0x00484B90: a text's id by its name (the table 0x005CC9D8, S4ExeData.dat
// "scripttexts"); 0xEFC when unknown.
int FindScriptText(const char *name)
{
    unsigned int size, at = 0;
    const unsigned char *table = GetExeTable("scripttexts", &size);

    if (name == NULL || name[0] == 0 || table == NULL)
        return kNoText;
    while (at + 5 <= size) {
        const char *entry = (const char *)table + at + 4;

        if (strcmp(name, entry) == 0)
            return (int)S4ReadLE32(table + at);
        at += 4 + (unsigned int)strlen(entry) + 1;
    }
    return kNoText;
}

// 0x00486D80: Tutorial.ShowText(name, line): the text into line 0 or 1
// of the tutorial window (event 0x263 to the GUI manager).
void ShowText()
{
    const char *name = ScriptArgString(1);
    int line = ScriptArgInt(2);

    if (line < 0 || line > 1 || name == NULL || name[0] == 0)
        return;
    int id = FindScriptText(name);
    if (id == kNoText)
        return;
    if (g_pEventEngine != NULL) {
        CEvn_Event event(kEvnTutorialText, (unsigned int)id, (unsigned int)line, 0);

        g_pEventEngine->SendAMessage(event);
    }
    S4Log("Tutorial.ShowText %s: %s", name, g_pStringEngine->GetString(id));
    g_pGuiEngine->Resize(-1, -1, -1, -1);
}

// 0x00486F80: Tutorial.DisableExcept(control, ...): every control locked
// but the listed ones (and those the lock always leaves).
void DisableExcept()
{
    GuiLockExcept();
    for (int n = 1; ScriptHasArg(n); ++n) {
        int control = ScriptArgInt(n);

        if (control > 0 && control < 0xB8B)
            GuiLockAllow(control);
    }
    GuiLockRefresh();
}

// 0x00487110: Tutorial.SelectNextBuilding(type): event 0x198 with the
// type (1-0x52) to the input machine, which selects the player's next
// building of it and moves the camera there.
void SelectNextBuilding()
{
    int type = ScriptArgInt(1);

    if (type > 0 && type < 0x53 && g_pEventEngine != NULL) {
        CEvn_Event event(0x198, 0, (unsigned int)type, 0);

        g_pEventEngine->SendAMessage(event);
    }
}

// 0x00486F70: Tutorial.EnableAllControls(): nothing locked (0x004BC6D0).
void EnableAllControls()
{
    GuiLockReset();
}

// 0x00486AA0: Tutorial.RWM(on): 1 the whole map without fog (CFogging
// vtable +0x28; shown from the fog's next round).
void RevealWorldMap()
{
    if (g_pFogging != NULL)
        g_pFogging->SetNoFog(ScriptArgInt(1) == 1);
}

// 0x00486EF0: Tutorial.PressButton(dialog, control): the control as if
// clicked (a page button calls its dialog's callback).
void PressButton()
{
    int dialog = ScriptArgInt(1), control = ScriptArgInt(2);

    S4Log("Tutorial.PressButton %d 0x%X", dialog, control);
    if (dialog >= 0 && dialog < 0x4E && control > 0 && control < 0xB8B)
        g_pGuiEngine->SelectControl(dialog, control, true);
}

// 0x004871E0: Tutorial.SetZoom(level), 1-99: event 0x12 to the game.
void SetZoom()
{
    int level = ScriptArgInt(1);

    if (level > 0 && level < 100) {
        CEvn_Event event(0x12, 0, (unsigned int)level, 0);

        g_pEventEngine->SendAMessage(event);
    }
}

// 0x00486AE0: Tutorial.Won(): event 0x37 (the game's end) with wParam 1,
// the winning team.
void Won()
{
    CEvn_Event event(0x37, 1, 0, 0);

    g_pEventEngine->SendAMessage(event);
}

// 0x00486B60: Tutorial.Exit(): event 0x17, the game ends at its next tick.
void Exit()
{
    CEvn_Event event(0x17, 0, 0, 0);

    g_pEventEngine->SendAMessage(event);
}

// 0x00486060: Map.SetScreenPos(x, y): event 0x13, the tile to the middle
// of the screen.
void SetScreenPos()
{
    int x = ScriptArgInt(1), y = ScriptArgInt(2);

    if (g_pEventEngine != NULL) {
        CEvn_Event event(0x13, (unsigned int)y, (unsigned int)x, 0);

        g_pEventEngine->SendAMessage(event);
    }
}

// 0x00486C10: Tutorial.SetMarker(x, y): the yellow arrow at screen
// position (x, y), event 0x26E (wParam x << 16 | y, lParam 1) to the GUI
// manager (GameGuiOnEvent).
void SetMarker()
{
    unsigned int x = (unsigned int)ScriptArgInt(1) & 0xFFFF, y = (unsigned int)ScriptArgInt(2) & 0xFFFF;

    if (g_pEventEngine != NULL) {
        CEvn_Event event(0x26E, x << 16 | y, 1, 0);

        g_pEventEngine->SendAMessage(event);
    }
}

// 0x00486D00: Tutorial.ClearMarker(): event 0x26E (wParam 0x10001,
// lParam 0): the arrow away.
void ClearMarker()
{
    if (g_pEventEngine != NULL) {
        CEvn_Event event(0x26E, 0x10001, 0, 0);

        g_pEventEngine->SendAMessage(event);
    }
}

// 0x00487310: Tutorial.DeleteWorldCursor(): 0x004BC8C0, the cursor's
// effect away.
void DeleteWorldCursor()
{
    if (g_nWorldCursor != 0 && g_pEffects != NULL)
        g_pEffects->Remove(g_nWorldCursor);
    g_nWorldCursor = 0;
}

// 0x00487290: Tutorial.SetWorldCursor(x, y), inside the map: 0x004BC880,
// the red arrow over the tile (the effect objects' type 0x39, Gfx file
// 6), the last one away first.
void SetWorldCursor()
{
    int x = ScriptArgInt(1), y = ScriptArgInt(2);

    if ((unsigned int)x >= (unsigned int)g_nMapSize || (unsigned int)y >= (unsigned int)g_nMapSize ||
        g_pEffects == NULL)
        return;
    if (g_nWorldCursor != 0)
        g_pEffects->Remove(g_nWorldCursor);
    g_nWorldCursor = g_pEffects->AddObjectEffect(0x39, x, y);
}

// 0x00485FA0: Map.PointIsOnScreen(x, y): 1 when the tile is in the game
// picture, 0 when not (GfxEngine's GetScreenOffsetsByMapIndices 3).
void PointIsOnScreen()
{
    int x = ScriptArgInt(1), y = ScriptArgInt(2), screenX, screenY;

    ScriptReturnNumber(IGfxEngine::GetScreenOffsetsByMapIndices(x, y, screenX, screenY) == 3 ? 1 : 0);
}

struct SFunction {
    const char *table, *name;
    ScriptFunction function;
};

const SFunction kFunctions[] = {
    {"Tutorial", "ShowText", ShowText},
    {"Tutorial", "DisableExcept", DisableExcept},
    {"Tutorial", "EnableAllControls", EnableAllControls},
    {"Tutorial", "SelectNextBuilding", SelectNextBuilding},
    {"Tutorial", "RWM", RevealWorldMap},
    {"Tutorial", "PressButton", PressButton},
    {"Tutorial", "SetZoom", SetZoom},
    {"Tutorial", "Won", Won},
    {"Tutorial", "Exit", Exit},
    {"Map", "SetScreenPos", SetScreenPos},
    {"Map", "PointIsOnScreen", PointIsOnScreen},
    {"Buildings", "GetFirstBuilding", LuaBuildingsGetFirstBuilding},
    {"Buildings", "CrushBuilding", LuaBuildingsCrushBuilding},
    {"Tutorial", "SetMarker", SetMarker},
    {"Tutorial", "SetWorldCursor", SetWorldCursor},
    {"Tutorial", "ClearMarker", ClearMarker},
    {"Tutorial", "DeleteWorldCursor", DeleteWorldCursor},
    {"Goods", "AddPileEx", LuaGoodsAddPileEx},
    {"Goods", "Amount", LuaGoodsAmount},
    {"Game", "LocalPlayer", LuaGameLocalPlayer},
    {"Settlers", "AddSettlers", LuaSettlersAddSettlers},
    {"Buildings", "AddBuildingEx", LuaBuildingsAddBuildingEx},
    {"Buildings", "Amount", LuaBuildingsAmount},
    {"Buildings", "CheckBuildingInhabitants", LuaBuildingsCheckBuildingInhabitants},
    {"Buildings", "IsSelected", LuaBuildingsIsSelected},
    {"Buildings", "ExistsBuildingInArea", LuaBuildingsExistsBuildingInArea},
    {"Game", "PlayerRace", LuaGamePlayerRace},
    {"Game", "IsAreaOwned", LuaGameIsAreaOwned},
    {"Settlers", "Amount", LuaSettlersAmount},
    {"Settlers", "AmountInArea", LuaSettlersAmountInArea},
    {"Settlers", "IsSelected", LuaSettlersIsSelected},
    {"Vehicles", "Amount", LuaVehiclesAmount},
    {"Vehicles", "AmountInArea", LuaVehiclesAmountInArea},
    {"Vehicles", "IsSelected", LuaVehiclesIsSelected},
};

}  // namespace

ScriptFunction FindScriptFunction(const char *table, const char *name)
{
    for (unsigned int i = 0; i < sizeof(kFunctions) / sizeof(kFunctions[0]); ++i)
        if (strcmp(kFunctions[i].table, table) == 0 && strcmp(kFunctions[i].name, name) == 0)
            return kFunctions[i].function;
    return NULL;
}
