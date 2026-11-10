// S4_Main.exe: CGameScriptManager, see GameScriptManager.h.

#include <stdio.h>
#include <string.h>

#include <string>

#include "win32.h"
#include "s4_platform.h"
#include "ExeData.h"
#include "BaseLib/FileEx.h"
#include "Script/GameScriptManager.h"

extern "C" {
#include "lua.h"
#include "lualib.h"
#include "luadebug.h"
#include "lapi.h"
}

CGameScriptManager *g_pScriptManager;

namespace {

lua_State *gState;                     // the manager's +0x0C (0x0047F060)

// 0x0047F060: Lua with the libraries S4 links (io, string; lua_open has
// the built-in functions), debug information on.
lua_State *OpenLua()
{
    lua_state = NULL;
    lua_open();
    lua_iolibopen();
    lua_strlibopen();
    lua_setdebug(1);
    return lua_state;
}

// 0x0047F3C0
void Register(lua_CFunction function, const char *name)
{
    lua_state = gState;
    lua_pushcfunction(function);
    lua_setglobal((char *)name);
}

// 0x0047F4D0: table[key] = value, the global table made on first use.
void SetConstant(const char *table, const char *key, double value)
{
    lua_state = gState;
    lua_beginblock();
    lua_Object object = lua_getglobal((char *)table);
    if (lua_isnil(object)) {
        object = lua_createtable();
        lua_pushobject(object);
        lua_setglobal((char *)table);
    }
    lua_pushobject(object);
    lua_pushstring((char *)key);
    lua_pushnumber(value);
    lua_settable();
    lua_endblock();
}

// Port: a function not reconstructed yet logs its name (once); a C
// closure with the qualified name as its upvalue (Lua 3.2 passes the
// upvalues as the first arguments).
void UnportedFunction()
{
    const char *name = lua_getstring(lua_getparam(1));
    static std::string logged;

    if (name != NULL && logged.find(std::string("|") + name + "|") == std::string::npos) {
        logged += std::string("|") + name + "|";
        S4Log("unported: Lua %s", name);
    }
}

// 0x0047F3F0: table[name] = function, the global table made on first
// use.
void SetFunction(const char *table, const char *name, unsigned int address)
{
    ScriptFunction function = FindScriptFunction(table, name);

    lua_state = gState;
    lua_beginblock();
    lua_Object object = lua_getglobal((char *)table);
    if (lua_isnil(object)) {
        object = lua_createtable();
        lua_pushobject(object);
        lua_setglobal((char *)table);
    }
    lua_pushobject(object);
    lua_pushstring((char *)name);
    if (function != NULL) {
        lua_pushcfunction(function);
    } else {
        char text[96];

        sprintf(text, "%s.%s (0x%08X)", table, name, address);
        lua_pushstring(text);
        lua_pushcclosure(UnportedFunction, 1);
    }
    lua_settable();
    lua_endblock();
}

// An IEEE double, little-endian on disk.
double ReadDouble(const unsigned char *bytes)
{
    const unsigned int one = 1;
    unsigned int low = S4ReadLE32(bytes), high = S4ReadLE32(bytes + 4);
    union {
        double value;
        unsigned int word[2];
    } number;

    number.word[*(const unsigned char *)&one ? 0 : 1] = low;
    number.word[*(const unsigned char *)&one ? 1 : 0] = high;
    return number.value;
}

// 0x004875F0 / 0x00487750: the game's tables from S4ExeData.dat
// (records table NUL key NUL double, table NUL name NUL u32 address).
void RegisterTables()
{
    unsigned int size, at = 0;
    const unsigned char *data = GetExeTable("lua.consts", &size);

    if (data == NULL)
        S4LogAlways("script: no Lua constants (S4ExeData.dat, tools/make_exedata.py)");
    while (data != NULL && at < size) {
        const char *table = (const char *)data + at;
        const char *key = table + strlen(table) + 1;
        const unsigned char *bytes = (const unsigned char *)key + strlen(key) + 1;
        SetConstant(table, key, ReadDouble(bytes));
        at = (unsigned int)(bytes + 8 - data);
    }
    at = 0;
    data = GetExeTable("lua.funcs", &size);
    if (data == NULL)
        S4LogAlways("script: no Lua functions (S4ExeData.dat, tools/make_exedata.py)");
    while (data != NULL && at < size) {
        const char *table = (const char *)data + at;
        const char *name = table + strlen(table) + 1;
        const unsigned char *address = (const unsigned char *)name + strlen(name) + 1;

        SetFunction(table, name, S4ReadLE32(address));
        at = (unsigned int)(address + 4 - data);
    }
}

// 0x0047F840: the original asks the debug interface for the caller here
// (lua_stackedfunction, lua_nups); the result is not used.
lua_Object Arg(int n)
{
    lua_state = gState;
    return lua_getparam(n);
}

// 0x0047E2C0: request_event(function, event)
void RequestEventLua()
{
    int function = g_pScriptManager->FindFunction((int)Arg(1));

    if (function != -1) {
        int event = ScriptArgInt(2);

        if (event < kScriptEvents && event > 0)
            g_pScriptManager->RequestEvent(function, event);
    }
}

// 0x0047E350: request_events(function, event, ...)
void RequestEventsLua()
{
    int function = g_pScriptManager->FindFunction((int)Arg(1));

    if (function == -1)
        return;
    for (int n = 2; Arg(n) != LUA_NOOBJECT; ++n) {
        int event = ScriptArgInt(n);

        if (event < kScriptEvents && event > 0)
            g_pScriptManager->RequestEvent(function, event);
    }
}

// 0x0047E410: unrequest_event(function, event)
void UnrequestEventLua()
{
    int function = g_pScriptManager->FindFunction((int)Arg(1));

    if (function != -1) {
        int event = ScriptArgInt(2);

        if (event < kScriptEvents && event > 0)
            g_pScriptManager->UnrequestEvent(function, event);
    }
}

// 0x0047E4A0: unrequest_events(function, event, ...)
void UnrequestEventsLua()
{
    int function = g_pScriptManager->FindFunction((int)Arg(1));

    if (function == -1)
        return;
    for (int n = 2; Arg(n) != LUA_NOOBJECT; ++n) {
        int event = ScriptArgInt(n);

        if (event < kScriptEvents && event > 0)
            g_pScriptManager->UnrequestEvent(function, event);
    }
}

// 0x0047E560: _ERRORMESSAGE, the message (control characters as blanks)
// with the call stack. Port: into the log.
void ErrorMessageLua()
{
    const char *message = ScriptArgString(1);
    char text[0x400];

    strncpy(text, message != NULL ? message : "", sizeof(text) - 1);
    text[sizeof(text) - 1] = 0;
    for (char *c = text; *c != 0; ++c)
        if ((unsigned char)*c < 0x20)
            *c = ' ';
    S4LogAlways("script error: %s", text);
    lua_state = gState;
    for (int level = 1;; ++level) {
        lua_Function function = lua_stackedfunction(level);
        char *source, *name;
        int line;

        if (function == LUA_NOOBJECT)
            break;
        lua_funcinfo(function, &source, &line);
        const char *kind = lua_getobjname(function, &name);
        S4LogAlways("script error:   %s %s, line %d", *kind ? kind : "function",
                    *kind ? name : "?", lua_currentline(function));
    }
}

// 0x00487DE0: reg_func(function)
void RegFuncLua()
{
    if (g_pScriptManager != NULL)
        g_pScriptManager->RegisterFunction();
}

}  // namespace

int ScriptArgInt(int n)
{
    return (int)lua_getnumber(Arg(n));
}

const char *ScriptArgString(int n)
{
    return lua_getstring(Arg(n));
}

bool ScriptHasArg(int n)
{
    return Arg(n) != LUA_NOOBJECT;
}

void ScriptReturnNumber(double value)
{
    lua_state = gState;
    lua_pushnumber(value);
}

// 0x0047D740 / 0x0047D7F0
CGameScriptManager::CGameScriptManager()
    : m_nState(0), m_nPrevState(0), m_pScript(NULL), m_nScriptSize(0), m_nRefs(0),
      m_bRegistering(false)
{
    g_pScriptManager = this;
    ClearEvents();
    gState = OpenLua();
    Register(RegFuncLua, "reg_func");
    Register(RequestEventLua, "request_event");
    Register(RequestEventsLua, "request_events");
    Register(UnrequestEventLua, "unrequest_event");
    Register(UnrequestEventsLua, "unrequest_events");
    Register(ErrorMessageLua, "_ERRORMESSAGE");
    // The scripts' own variables (0x0062CB38): an empty table "Vars".
    lua_state = gState;
    lua_pushobject(lua_createtable());
    lua_setglobal((char *)"Vars");
    RegisterTables();
}

CGameScriptManager::~CGameScriptManager()
{
    lua_state = gState;
    lua_close();
    lua_state = NULL;
    gState = NULL;
    delete[] m_pScript;
    if (g_pScriptManager == this)
        g_pScriptManager = NULL;
}

// 0x0047D910
void CGameScriptManager::ClearEvents()
{
    for (int event = 0; event < kScriptEvents; ++event) {
        m_slot[event].count = 0;
        memset(m_slot[event].function, 0xFF, sizeof(m_slot[event].function));
    }
}

// 0x0047D9A0 + 0x0047DB10
bool CGameScriptManager::LoadScript(const unsigned char *data, unsigned int size)
{
    delete[] m_pScript;
    m_pScript = NULL;
    m_nScriptSize = 0;
    if (data != NULL && size != 0) {
        m_pScript = new unsigned char[size];
        memcpy(m_pScript, data, size);
        m_nScriptSize = size;
        RunScript();
    }
    ClearEvents();
    m_nState = 1;
    return m_pScript != NULL;
}

// 0x0047DA20 (0x0047F100: lua_dobuffer, 0 is success)
bool CGameScriptManager::RunScript()
{
    if (m_pScript == NULL || m_nScriptSize == 0)
        return false;
    lua_state = gState;
    return lua_dobuffer((char *)m_pScript, (int)m_nScriptSize, NULL) == 0;
}

// 0x0047DA40 / 0x0047DAB0: the script's function if it has one.
void CGameScriptManager::CallGlobal(const char *name)
{
    lua_state = gState;
    if (lua_isnil(lua_getglobal((char *)name)))
        return;
    lua_state = gState;
    lua_Object function = lua_getglobal((char *)name);
    if (lua_isfunction(function))
        lua_callfunction(function);
}

void CGameScriptManager::CreateStartResources(int level, int x, int y, int player, int ai)
{
    static const char *const kFunction[3] = {
        "CreateStartResourcesFew", "CreateStartResourcesMedium", "CreateStartResourcesMany",
    };
    unsigned int size;
    // 0x004878D0: the file read and run (lua_dobuffer).
    unsigned char *text = FileExLoad("Script\\Internal\\StartResources.txt", &size);

    lua_state = gState;
    if (text != NULL) {
        lua_dobuffer((char *)text, (int)size, NULL);
        delete[] text;
    } else {
        S4LogAlways("script: Script\\Internal\\StartResources.txt missing");
    }
    if (level < 1 || level > 3)
        return;
    lua_state = gState;
    lua_beginblock();
    lua_pushnumber(x);
    lua_pushnumber(y);
    lua_pushnumber(player);
    lua_pushnumber(ai);
    lua_Object function = lua_getglobal((char *)kFunction[level - 1]);
    if (!lua_isnil(function) && lua_isfunction(function))
        lua_callfunction(function);
    lua_endblock();
}

// 0x0047DB40
void CGameScriptManager::StartGame()
{
    if (m_pScript != NULL) {
        RunScript();
        m_bRegistering = true;
        CallGlobal("register_functions");
        m_bRegistering = false;
        if (m_nState == 1)
            CallGlobal("new_game");
    }
    m_nPrevState = m_nState;
    m_nState = 3;
}

bool CGameScriptManager::Wants(int event) const
{
    return event > 0 && event < kScriptEvents && m_slot[event].count > 0;
}

// 0x0047DD10. Not yet: the victory check's game callback (+0x638) and
// the default check 0x00485460 (no victory function asked for).
void CGameScriptManager::Tick(unsigned int tick)
{
    if (m_nPrevState == 1) {
        if (Wants(kScriptFirstTickOfNewGame))
            SendEvent(kScriptFirstTickOfNewGame);
    } else if (m_nPrevState != 2) {
        goto ticks;
    }
    if (Wants(kScriptFirstTickOfNewOrLoadedGame))
        SendEvent(kScriptFirstTickOfNewOrLoadedGame);
    m_nPrevState = 3;
ticks:
    if (Wants(kScriptTick))
        SendEvent(kScriptTick);
    if (tick % 5 == 0 && Wants(kScriptFiveTicks))
        SendEvent(kScriptFiveTicks);
    if (tick > 0x8C && (tick & 7) == 0 && Wants(kScriptVictoryConditionCheck))
        SendEvent(kScriptVictoryConditionCheck);
}

// 0x0047DDF0
void CGameScriptManager::SendEvent(int event)
{
    const SSlot &slot = m_slot[event];

    lua_state = gState;
    lua_beginblock();
    for (int i = 0; i < slot.count; ++i)
        if (slot.function[i] != 0xFF)
            lua_callfunction(lua_getref(m_ref[slot.function[i]]));
    lua_endblock();
}

// 0x0047DE90
void CGameScriptManager::SendEvent(int event, int value)
{
    const SSlot &slot = m_slot[event];

    lua_state = gState;
    lua_beginblock();
    for (int i = 0; i < slot.count; ++i)
        if (slot.function[i] != 0xFF) {
            lua_pushnumber((double)value);
            lua_callfunction(lua_getref(m_ref[slot.function[i]]));
        }
    lua_endblock();
}

// 0x0047DF60: the event with two numbers (PRODUCTION: the good, the
// amount ordered).
void CGameScriptManager::SendEvent(int event, int a, int b)
{
    const SSlot &slot = m_slot[event];

    lua_state = gState;
    lua_beginblock();
    for (int i = 0; i < slot.count; ++i)
        if (slot.function[i] != 0xFF) {
            lua_pushnumber((double)a);
            lua_pushnumber((double)b);
            lua_callfunction(lua_getref(m_ref[slot.function[i]]));
        }
    lua_endblock();
}

// 0x0047E050: the event with three numbers (GOODARRIVE: the building's
// type, the good, the count).
void CGameScriptManager::SendEvent(int event, int a, int b, int c)
{
    const SSlot &slot = m_slot[event];

    lua_state = gState;
    lua_beginblock();
    for (int i = 0; i < slot.count; ++i)
        if (slot.function[i] != 0xFF) {
            lua_pushnumber((double)a);
            lua_pushnumber((double)b);
            lua_pushnumber((double)c);
            lua_callfunction(lua_getref(m_ref[slot.function[i]]));
        }
    lua_endblock();
}

// 0x0047DCD0: a global number of the script (gActiveMenu).
void CGameScriptManager::SetGlobal(const char *name, int value)
{
    lua_state = gState;
    lua_pushnumber((double)value);
    lua_setglobal((char *)name);
}

// 0x00487CF0 (0x0047F800: the two objects equal)
int CGameScriptManager::FindFunction(int object)
{
    for (int i = 0; i < m_nRefs; ++i) {
        lua_state = gState;
        lua_Object registered = lua_getref(m_ref[i]);
        TObject *a = luaA_Address((lua_Object)object), *b = luaA_Address(registered);

        if (luaO_equalObj(a, b))
            return i;
    }
    return -1;
}

// 0x00487D50: only inside register_functions.
void CGameScriptManager::RegisterFunction()
{
    lua_Object function = Arg(1);

    if (!m_bRegistering || !lua_isfunction(function))
        return;
    if (FindFunction((int)function) == -1 && m_nRefs < kFunctions) {
        lua_state = gState;
        lua_pushobject(function);
        m_ref[m_nRefs++] = lua_ref(1);
    }
}

// 0x0047D620: the first free place, unless the function is there.
void CGameScriptManager::RequestEvent(int function, int event)
{
    SSlot &slot = m_slot[event];
    int free = -1;

    for (int i = 0; i < slot.count; ++i) {
        if (slot.function[i] == function)
            return;
        if (slot.function[i] == 0xFF && free == -1)
            free = i;
    }
    if (free == -1) {
        if (slot.count >= kFunctions)
            return;
        free = slot.count++;
    }
    slot.function[free] = (unsigned char)function;
}

// 0x0047D690: the place freed, the count shortened over free places.
void CGameScriptManager::UnrequestEvent(int function, int event)
{
    SSlot &slot = m_slot[event];

    for (int i = 0; i < slot.count; ++i)
        if (slot.function[i] == function) {
            slot.function[i] = 0xFF;
            while (slot.count > 1 && slot.function[slot.count - 1] == 0xFF)
                --slot.count;
            return;
        }
}
