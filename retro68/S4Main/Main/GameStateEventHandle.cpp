// S4_Main.exe: CGameStateEventHandle (Main\GameStateEventHandle.cpp,
// inferred; vtable 0x005DC640), the event handle the state loop registers
// with the event engine. It takes the game-wide events (window, hotkeys,
// quit) and passes everything else to the current state. Reconstructed
// in part: the hotkeys and window events are logged stand-ins that only
// take an event where the original does.

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "Main/GameState.h"

namespace {

class CGameStateEventHandle : public IEvn_Handle {
public:
    bool OnEvent(CEvn_Event &event);   // 0x004E9F30
};

bool ToState(CEvn_Event &event)
{
    return g_pGameState != NULL && g_pGameState->OnEvent(event);
}

bool StandIn(const char *what, CEvn_Event &event)
{
    S4Log("unported: CGameStateEventHandle %s (event 0x%x)", what, event.m_event.type);
    return true;
}

}  // namespace

bool CGameStateEventHandle::OnEvent(CEvn_Event &event)
{
    switch (event.m_event.type) {
    case kEvnCommand:
        if ((event.m_event.flags & 0xFFFF) == 0x9C49)
            S4Log("unported: CGameStateEventHandle command 0x9C49 (0x004EBF70)");
        break;
    case kEvnMove:
    case kEvnSize:
    case 0x11:
    case 0x19:
        S4Log("unported: CGameStateEventHandle event 0x%x (window/engine)", event.m_event.type);
        break;
    case kEvnDestroy:
        PostQuitMessage(0);
        return true;
    // F1: the key help; Ctrl+F1: the about box.
    case kEvnKeyDown:
        if (event.m_event.flags == 0x70)
            return StandIn((event.m_event.position & 8) ? "about box" : "key help (0x004D56C0)", event);
        break;
    // '?': the key help.
    case kEvnChar:
        if (event.m_event.flags == '?')
            return StandIn("key help (0x004D56C0)", event);
        break;
    // Print: a screenshot; with shift the screenshot series.
    case kEvnKeyUp:
        if (event.m_event.flags == 0x2C) {
            if (event.m_event.position & 4) {
                S4Log("unported: screenshot series toggled");
                return true;
            }
            return StandIn("screenshot", event);
        }
        break;
    case kEvnActivateApp:
        S4Log("CGameStateEventHandle: application %s", event.m_event.flags ? "active" : "inactive");
        return true;
    case 0x6C:
        g_bQuitGame = true;
        return true;
    case 0x76:
        return true;
    }
    return ToState(event);
}

// The registration in StartGameStates (0x004EADF0, global 0x007B8EC8).
IEvn_Handle *CreateGameStateEventHandle()
{
    return new CGameStateEventHandle;
}
