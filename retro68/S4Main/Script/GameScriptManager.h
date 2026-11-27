// S4_Main.exe: CGameScriptManager (class name from RTTI, file name
// inferred; vtable 0x005CC810, 0x63C bytes): the map's Lua 3.2.1 script
// (map chunk 0x10). The script registers the functions it wants called
// (register_functions / reg_func) and asks for game events with them
// (request_event); the game sends the events (TICK every tick, COMMAND,
// SPACE, ...) to every function that asked. The game's API is a set of
// Lua tables (Buildings, Tutorial, ...): their constants and function
// names come from the user's exe (S4ExeData.dat "lua.consts"/"lua.funcs",
// tools/lua_tables.py); functions not reconstructed yet log and return
// nothing.
#ifndef S4MAIN_SCRIPT_GAMESCRIPTMANAGER_H
#define S4MAIN_SCRIPT_GAMESCRIPTMANAGER_H

// The events a script can ask for (Lua table Events, 0x0062FE08).
enum {
    kScriptFirstTickOfNewGame = 1, kScriptFirstTickOfNewOrLoadedGame = 2,
    kScriptVictoryConditionCheck = 3, kScriptTick = 4, kScriptFiveTicks = 5,
    kScriptSpace = 7, kScriptDragBuilding = 8, kScriptWarriorSent = 9, kScriptCommand = 0x10,
    kScriptGoodArrive = 0x11,
    kScriptEvents = 0x17,
};

class CGameScriptManager {
public:
    CGameScriptManager();              // 0x0047D740
    virtual ~CGameScriptManager();

    // 0x0047DB10: the script's text (copied) is run once; the event
    // requests are cleared.
    bool LoadScript(const unsigned char *data, unsigned int size);
    // 0x0047DB40: the game starts: the script runs again, then
    // register_functions and (a new game) new_game.
    void StartGame();
    // 0x0047DB80: Script\Internal\StartResources.txt run in the map's
    // Lua state, then CreateStartResourcesFew/Medium/Many (level 1-3)
    // with (x, y, player, AI).
    void CreateStartResources(int level, int x, int y, int player, int ai);
    // 0x0047DD10: one game tick.
    void Tick(unsigned int tick);
    bool Wants(int event) const;       // the event's slot is not empty
    void SendEvent(int event);                     // 0x0047DDF0
    void SendEvent(int event, int value);          // 0x0047DE90
    void SendEvent(int event, int a, int b);       // 0x0047DF60
    void SendEvent(int event, int a, int b, int c);  // 0x0047E050
    void SetGlobal(const char *name, int value);   // 0x0047DCD0

    // The functions the script registered (0x00487C60, an object of its
    // own in the original, 0x110 bytes).
    enum { kFunctions = 0x40 };
    int FindFunction(int object);      // 0x00487CF0: index or -1 (a lua_Object)
    void RegisterFunction();           // 0x00487D50: reg_func's argument
    void RequestEvent(int function, int event);    // 0x0047D620
    void UnrequestEvent(int function, int event);  // 0x0047D690

private:
    struct SSlot {                     // +0x1C + event * 0x44
        int count;
        unsigned char function[kFunctions];  // 0xFF: free
    };
    void ClearEvents();                // 0x0047D910
    bool RunScript();                  // 0x0047DA20
    void CallGlobal(const char *name); // 0x0047DA40 / 0x0047DAB0

    int m_nState;                      // +0x04: 1 new game, 3 running
    int m_nPrevState;                  // +0x08
    unsigned char *m_pScript;          // +0x14
    unsigned int m_nScriptSize;        // +0x18
    SSlot m_slot[kScriptEvents];       // +0x1C
    int m_ref[kFunctions];             // the registry's +0x0C: lua_ref per function
    int m_nRefs;                       // +0x08
    bool m_bRegistering;               // +0x10C: inside register_functions
};

extern CGameScriptManager *g_pScriptManager;  // 0x007792A4

// Lua helpers for the game's API functions (0x0047F840 and the Lua
// library calls they make): the argument n as number (MSVC _ftol, 0 when
// missing) or string (NULL when missing).
int ScriptArgInt(int n);
const char *ScriptArgString(int n);
bool ScriptHasArg(int n);
// lua_pushnumber: the function's result.
void ScriptReturnNumber(double value);

// ScriptObjects.cpp
void LuaGoodsAddPileEx();              // 0x00485670
void LuaSettlersAddSettlers();         // 0x0047FAE0
void LuaBuildingsAddBuildingEx();      // 0x00482E60
void LuaGameLocalPlayer();             // 0x004844A0
void LuaGoodsAmount();                 // 0x00485750
void LuaBuildingsAmount();             // 0x00482F80
void LuaBuildingsCheckBuildingInhabitants();  // 0x00483560
void LuaBuildingsIsSelected();         // 0x00483440
void LuaBuildingsExistsBuildingInArea();  // 0x00483070
void LuaGamePlayerRace();              // 0x00484170
void LuaSettlersAmount();              // 0x00480010
void LuaSettlersAmountInArea();        // 0x00480480
void LuaSettlersIsSelected();          // 0x00480750
void LuaVehiclesAmount();              // 0x00480BB0
void LuaVehiclesAmountInArea();        // 0x00480CD0
void LuaVehiclesIsSelected();          // 0x004814D0
void LuaGameIsAreaOwned();             // 0x00484380
void LuaBuildingsGetFirstBuilding();   // 0x00483720
void LuaBuildingsCrushBuilding();      // 0x00482E00

// The reconstructed functions of the game's Lua tables, by table and
// name (ScriptTutorial.cpp, ...); NULL: a logging stand-in.
typedef void (*ScriptFunction)();
ScriptFunction FindScriptFunction(const char *table, const char *name);

#endif
