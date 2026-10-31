// S4_Main.exe: the framework's engine set-up (Main\Framework.cpp,
// inferred from the trace string at 0x005833C0), reconstructed in part.

#include "win32.h"
#include "S4Main.h"
#include "Main/GameState.h"
#include "GuiEngine2/GuiEngine.h"

// 0x00583170: the event engine (global 0x00A32A10), with GuiEngine2's
// event procedure seeing every event first. The original's object is an
// IEventEngine with the game's own vtable (0x00604958).
bool CreateEventEngine()
{
    if (g_pEventEngine != NULL)
        return true;
    if (GetEvnInterfaceVersion() != 5) {
        MessageBoxA(g_hMainWindow, "Wrong version of event engine!", "Error:", MB_ICONWARNING);
        return false;
    }
    g_pEventEngine = new IEventEngine;
    g_pEventEngine->SetGuiEventProc(GuiEngine2_EventProc);
    return true;
}
