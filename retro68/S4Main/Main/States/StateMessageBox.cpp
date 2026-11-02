// S4_Main.exe: the message dialog 0x14 of the start screens (callback
// 0x0053EF70: "OK", a title and the text in g_messageText) and
// CStateMessageBox (Main\States\StateMessageBox.cpp, inferred; vtable
// 0x005DA1F8), a state that only shows it. States open the dialog
// themselves where they stay underneath (the main menu after a failed
// manual or without a network); CStateMessageBox comes first in the
// queue where the next state follows the message (a save that did not
// load: the message, then the main menu). "OK" sends event 0x72.

#include <string>

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "StringEngineEx.h"
#include "GuiEngine2/GuiEngine.h"
#include "GfxEngine/GfxEngine.h"
#include "Main/GameState.h"

std::string g_messageText;             // 0x00A15890

namespace {

enum { kDialog = 0x14, kCtrlOk = 0x9CE, kCtrlTitle = 0x9CF, kCtrlText = 0x9D7 };
enum { kTextOk = 0x90D, kTextTitle = 0x94E };
// Below this an argument is a text id, else the text itself.
enum { kFirstPointer = 0xEFC };

DWORD gLastFrame;                      // 0x007B891C

void SendOk()
{
    CEvn_Event event(kEvnMessageOk, 0, 0, 0);

    g_pEventEngine->SendAMessage(event);
}

class CStateMessageBox : public CGameState {
public:
    explicit CStateMessageBox(const char *text);  // 0x004DC080
    ~CStateMessageBox();               // 0x004DC260
    bool Update();                     // 0x004DC380
    bool OnEvent(CEvn_Event &event);   // 0x004DC2B0

private:
    void Init();                       // 0x004DC3F0
};

CStateMessageBox::CStateMessageBox(const char *text)
{
    if (g_pGfxEngine == NULL || !g_pGfxEngine->IsGuiMode())
        S4Log("unported: switch GfxEngine to GUI mode (0x004ECC90)");
    g_messageText = text;
    Init();
    g_pGfxEngine->SetCursorShape(true, 1);
}

CStateMessageBox::~CStateMessageBox()
{
    g_pGuiEngine->CloseDialog(kDialog);
}

// The start screens' GUI set and engine are made here when no menu made
// them before (0x004DC690); the port always comes from a menu.
void CStateMessageBox::Init()
{
    if (g_pGuiEngine == NULL || g_pStartScreensGuiSet == NULL) {
        S4Log("unported: GUI engine for the message dialog without a menu (0x004DC690)");
        return;
    }
    g_pGuiEngine->OpenDialog(kDialog, MessageDialogCallback);
}

bool CStateMessageBox::Update()
{
    static bool started;

    if (!started) {
        started = true;
        gLastFrame = timeGetTime();
    }
    if (gLastFrame + 30 < timeGetTime()) {
        gLastFrame = timeGetTime();
        g_pGuiEngine->RenderGui();
        g_pGfxEngine->RenderFrame(false, false);
        g_pGfxEngine->ShowFrame();
    }
    return true;
}

// Escape or space (key down) count as "OK"; "OK" goes on to the next
// state in the queue.
bool CStateMessageBox::OnEvent(CEvn_Event &event)
{
    if (event.m_event.type == kEvnKeyDown) {
        unsigned int key = event.m_event.flags & 0xFFFF;

        if (key == 0x1B || key == 0x20) {
            SendOk();
            return true;
        }
    } else if (event.m_event.type == kEvnMessageOk) {
        RequestGameStateChange();
        return true;
    }
    return false;
}

}  // namespace

// 0x0053EF70
bool MessageDialogCallback(int event, int control, int value)
{
    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    // 0x0053EF00
    case 0:
        if (g_pStringEngine != NULL) {
            g_pGuiEngine->SetText(kDialog, kCtrlOk, g_pStringEngine->GetString(kTextOk));
            g_pGuiEngine->SetText(kDialog, kCtrlTitle, g_pStringEngine->GetString(kTextTitle));
            g_pGuiEngine->SetText(kDialog, kCtrlText, g_messageText.c_str());
        }
        break;
    case 1:
        PlayGuiSound((control & 0x10000) ? 1 : 0);
        break;
    case 3:
        if ((control & 0xFFFF) == kCtrlOk)
            SendOk();
        break;
    case 8:
        g_pGuiEngine->SetTooltip(value == -1 ? "" : g_pStringEngine->GetString(value));
        break;
    case 9:
        g_pGuiEngine->SetTooltipExt(value == -1 ? "" : g_pStringEngine->GetString(value));
        break;
    }
    return true;
}

// 0x004DC020: a text id (below 0xEFC) or the text.
CGameState *CreateStateMessageBox(int text)
{
    if (text < kFirstPointer)
        return new CStateMessageBox(g_pStringEngine->GetString(text));
    return new CStateMessageBox((const char *)(size_t)text);
}
