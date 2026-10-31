// S4_Main.exe: CStateLocalType (Main\States\StateLocalType.cpp, inferred;
// vtable 0x005D9808), the single player screen: dialog 7 of the start
// screens' GUI set with the Roman/Dark Tribe campaigns, the free game,
// the difficulty and the way back. Reconstructed; the states it leads to
// are stand-ins (S4Main/Unported.cpp).

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "StringEngineEx.h"
#include "GuiEngine2/GuiEngine.h"
#include "GfxEngine/GfxEngine.h"
#include "Main/GameState.h"

namespace {

// The screen's events (the dialog callback sends them to the state).
enum { kDarkTribe = 0x60, kCampaigns = 0x61, kFreeGame = 0x62, kBack = 0x63 };

// Controls of dialog 7.
enum {
    kCtrlDarkTribe = 0x960, kCtrlCampaigns = 0x961, kCtrlTitle = 0x962, kCtrlBack = 0x963,
    kCtrlFreeGame = 0x964, kCtrlDifficultyTitle = 0x965, kCtrlEasy = 0x96D, kCtrlHard = 0x96E,
};

int gDifficulty;                       // 0x007B874C: 0 easy, 1 hard (the screen's copy)
DWORD gLastFrame;                      // 0x007B8740

class CStateLocalType : public CGameState {
public:
    CStateLocalType();                 // 0x004D45C0
    ~CStateLocalType();                // 0x004D4650
    bool Update();                     // 0x004D4930
    bool OnEvent(CEvn_Event &event);   // 0x004D46A0

private:
    void Init();                       // 0x004D49A0
    void Leave(GameStateFactory next);
};

// 0x0053CA30: the dialog is opened: titles, and the difficulty selected.
void LocalTypeInit()
{
    if (g_pStringEngine == NULL)
        return;
    g_pGuiEngine->SetText(7, kCtrlDifficultyTitle, g_pStringEngine->GetString(0x378));
    g_pGuiEngine->SetText(7, kCtrlTitle, g_pStringEngine->GetString(0x817));
    g_pGuiEngine->ResetRadioGroup(7, kCtrlHard);
    g_pGuiEngine->SelectControl(7, gDifficulty == 0 ? kCtrlEasy : kCtrlHard, true);
}

void SendLocalTypeEvent(unsigned int type)
{
    CEvn_Event event(type, 0, 0, 0);

    g_pEventEngine->SendAMessage(event);
}

// 0x0053CAD0: dialog 7's callback.
bool LocalTypeCallback(int event, int control, int value)
{
    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    case 0:
        LocalTypeInit();
        break;
    case 1:
        PlayGuiSound((control & 0x10000) ? 1 : 0);
        break;
    case 3:
        switch (control & 0xFFFF) {
        case kCtrlDarkTribe:
            PlayGuiSound(2);
            SendLocalTypeEvent(kDarkTribe);
            break;
        case kCtrlCampaigns:
            PlayGuiSound(2);
            SendLocalTypeEvent(kCampaigns);
            break;
        case kCtrlBack:
            PlayGuiSound(2);
            SendLocalTypeEvent(kBack);
            break;
        case kCtrlFreeGame:
            PlayGuiSound(2);
            SendLocalTypeEvent(kFreeGame);
            break;
        case kCtrlEasy:
            PlayGuiSound(2);
            gDifficulty = 0;
            break;
        case kCtrlHard:
            PlayGuiSound(2);
            gDifficulty = 1;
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

CStateLocalType::CStateLocalType()
{
    if (g_pGfxEngine == NULL || !g_pGfxEngine->IsGuiMode())
        S4Log("unported: switch GfxEngine to GUI mode (0x004ECC90)");
    gDifficulty = g_nDifficulty;
    Init();
}

CStateLocalType::~CStateLocalType()
{
    g_pGuiEngine->CloseDialog(7);
}

void CStateLocalType::Init()
{
    g_pGuiEngine->OpenDialog(7, LocalTypeCallback);
}

// The GUI is drawn and shown at most every 30 ms.
bool CStateLocalType::Update()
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

// The chosen difficulty is kept (and the settings saved, 0x004BF870)
// before the next state.
void CStateLocalType::Leave(GameStateFactory next)
{
    if (gDifficulty != g_nDifficulty) {
        g_nDifficulty = gDifficulty;
        SaveGameSettings();
    }
    RequestGameState(next, 0);
}

bool CStateLocalType::OnEvent(CEvn_Event &event)
{
    switch (event.m_event.type) {
    // Escape goes back.
    case kEvnChar:
        if (event.m_event.flags == 0x1B)
            SendLocalTypeEvent(kBack);
        return true;
    case kDarkTribe:
        Leave(CreateStateCampaignDark);
        return true;
    case kCampaigns:
        Leave(CreateStateCampaign3X3);
        return true;
    case kFreeGame:
        Leave(CreateStateLobbyMapSettings);
        return true;
    case kBack:
        Leave(CreateStateMainMenu);
        return true;
    }
    return false;
}

}  // namespace

// 0x004D4560
CGameState *CreateStateLocalType(int)
{
    return new CStateLocalType;
}
