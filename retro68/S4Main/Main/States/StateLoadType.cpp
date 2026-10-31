// S4_Main.exe: CStateLoadType (Main\States\StateLoadType.cpp, inferred;
// vtable 0x005D8F84 region), "Spiel laden": dialog 5 of the start screens
// chooses which saved games to list - the campaigns (the settlers), the
// free games (the map) or the network games (the computers) - and
// CStateLoadGame lists them.

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "StringEngineEx.h"
#include "GuiEngine2/GuiEngine.h"
#include "GfxEngine/GfxEngine.h"
#include "Main/GameState.h"

namespace {

// The screen's events (the dialog callback sends them to the state).
enum { kCampaignGames = 0x5A, kFreeGames = 0x5B, kNetworkGames = 0x5C, kBack = 0x5D };

// Controls of dialog 5.
enum { kCtrlTitle = 0x954, kCtrlBack = 0x955, kCtrlMap = 0x956, kCtrlComputers = 0x957, kCtrlSettlers = 0x95F };

DWORD gLastFrame;                      // 0x007B93E8 region (inferred)

class CStateLoadType : public CGameState {
public:
    CStateLoadType();                  // 0x004CB990
    ~CStateLoadType();                 // 0x004CBA20
    bool Update();                     // 0x004CBCF0 (inferred)
    bool OnEvent(CEvn_Event &event);   // 0x004CBA70

private:
    void Init();                       // 0x004CBD70
};

void SendLoadTypeEvent(unsigned int type)
{
    CEvn_Event event(type, 0, 0, 0);

    g_pEventEngine->SendAMessage(event);
}

// 0x0053C680: dialog 5's callback.
bool LoadTypeCallback(int event, int control, int value)
{
    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    // 0x0053C650: the title.
    case 0:
        if (g_pStringEngine != NULL)
            g_pGuiEngine->SetText(5, kCtrlTitle, g_pStringEngine->GetString(0x4D0));
        break;
    case 1:
        PlayGuiSound((control & 0x10000) ? 1 : 0);
        break;
    case 3:
        switch (control & 0xFFFF) {
        case kCtrlBack:
            PlayGuiSound(2);
            SendLoadTypeEvent(kBack);
            break;
        case kCtrlMap:
            PlayGuiSound(2);
            SendLoadTypeEvent(kFreeGames);
            break;
        case kCtrlComputers:
            PlayGuiSound(2);
            SendLoadTypeEvent(kNetworkGames);
            break;
        case kCtrlSettlers:
            PlayGuiSound(2);
            SendLoadTypeEvent(kCampaignGames);
            break;
        }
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

CStateLoadType::CStateLoadType()
{
    if (g_pGfxEngine == NULL || !g_pGfxEngine->IsGuiMode())
        S4Log("unported: switch GfxEngine to GUI mode (0x004ECC90)");
    Init();
}

CStateLoadType::~CStateLoadType()
{
    g_pGuiEngine->CloseDialog(5);
}

void CStateLoadType::Init()
{
    g_pGuiEngine->OpenDialog(5, LoadTypeCallback);
}

// The GUI is drawn and shown at most every 30 ms.
bool CStateLoadType::Update()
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

// Escape (key down) goes back; the three kinds list their saved games
// (CStateLoadGame 1 campaigns, 2 free games, 3 network games; event 0x59
// would list kind 0).
bool CStateLoadType::OnEvent(CEvn_Event &event)
{
    switch (event.m_event.type) {
    case kEvnKeyDown:
        if ((event.m_event.flags & 0xFFFF) != 0x1B)
            return false;
        SendLoadTypeEvent(kBack);
        return true;
    case 0x59:
        RequestGameState(CreateStateLoadGame, 0);
        return true;
    case kCampaignGames:
        RequestGameState(CreateStateLoadGame, 1);
        return true;
    case kFreeGames:
        RequestGameState(CreateStateLoadGame, 2);
        return true;
    case kNetworkGames:
        RequestGameState(CreateStateLoadGame, 3);
        return true;
    case kBack:
        RequestGameState(CreateStateMainMenu, 0);
        return true;
    }
    return false;
}

}  // namespace

// 0x004CB930
CGameState *CreateStateLoadType(int)
{
    return new CStateLoadType;
}
