// S4_Main.exe: CStateCampaign3X3 (Main\States\StateCampaign3X3.cpp,
// inferred; vtable 0x005D8B38), "Die drei Völker": dialog 8 of the start
// screens' GUI set, three missions each for the Romans, Vikings and
// Mayans, the later ones enabled by the campaign progress. Reconstructed;
// the briefing it leads to is a stand-in.

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "StringEngineEx.h"
#include "GuiEngine2/GuiEngine.h"
#include "GfxEngine/GfxEngine.h"
#include "Main/GameState.h"

int g_nCampaignScreen;

namespace {

enum { kMission = 0x66, kBack = 0x67 };

int gProgress[3];                      // 0x007B44F8: Romans, Vikings, Mayans
DWORD gLastFrame;                      // 0x007B455C

class CStateCampaign3X3 : public CGameState {
public:
    CStateCampaign3X3();               // 0x004C2A70
    ~CStateCampaign3X3();              // 0x004C2B10
    bool Update();                     // 0x004C2CE0
    bool OnEvent(CEvn_Event &event);   // 0x004C2B60

private:
    void Init();                       // 0x004C2D50
};

void SetString(int id, int text)
{
    g_pGuiEngine->SetText(8, id, g_pStringEngine->GetString(text));
}

// 0x00533BF0: titles and mission names; the missions after the ones won
// are disabled.
void Campaign3X3Init()
{
    if (g_pStringEngine == NULL)
        return;
    SetString(0x7F4, 0x914);
    SetString(0x7F6, 0x837);
    SetString(0x7F7, 0x838);
    SetString(0x7F8, 0x839);
    SetString(0x7F9, 0x7F4);
    SetString(0x7FA, 0x7F5);
    SetString(0x7FB, 0x7F6);
    SetString(0x7FC, 0x811);
    SetString(0x7FD, 0x812);
    SetString(0x7FE, 0x813);
    // The switches fall through: progress 0 disables missions 2 and 3.
    switch (gProgress[0]) {
    case 0: g_pGuiEngine->EnableControl(8, 0x7FD, false);  // fall through
    case 1: g_pGuiEngine->EnableControl(8, 0x7FE, false);
    }
    switch (gProgress[2]) {
    case 0: g_pGuiEngine->EnableControl(8, 0x7FA, false);  // fall through
    case 1: g_pGuiEngine->EnableControl(8, 0x7FB, false);
    }
    switch (gProgress[1]) {
    case 0: g_pGuiEngine->EnableControl(8, 0x7F7, false);  // fall through
    case 1: g_pGuiEngine->EnableControl(8, 0x7F8, false);
    }
}

void SendCampaignEvent(unsigned int type, unsigned int mission, unsigned int tribe)
{
    CEvn_Event event(type, mission, tribe, 0);

    g_pEventEngine->SendAMessage(event);
}

// 0x00533DE0: dialog 8's callback. A mission button sends event 0x66 with
// the mission (0-2) and the tribe (0 Romans, 1 Vikings, 2 Mayans).
bool Campaign3X3Callback(int event, int control, int value)
{
    static const struct {
        int control;
        unsigned int mission, tribe;
    } kMissions[] = {
        {0x7F6, 0, 1}, {0x7F7, 1, 1}, {0x7F8, 2, 1}, {0x7F9, 0, 2}, {0x7FA, 1, 2},
        {0x7FB, 2, 2}, {0x7FC, 0, 0}, {0x7FD, 1, 0}, {0x7FE, 2, 0},
    };

    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    case 0:
        Campaign3X3Init();
        break;
    case 1:
        PlayGuiSound((control & 0x10000) ? 1 : 0);
        break;
    case 3:
        if ((control & 0xFFFF) == 0x7F5) {
            PlayGuiSound(2);
            SendCampaignEvent(kBack, 0, 0);
            break;
        }
        for (unsigned int i = 0; i < sizeof(kMissions) / sizeof(kMissions[0]); ++i)
            if (kMissions[i].control == (control & 0xFFFF)) {
                PlayGuiSound(2);
                SendCampaignEvent(kMission, kMissions[i].mission, kMissions[i].tribe);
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

CStateCampaign3X3::CStateCampaign3X3()
{
    g_nCampaignScreen = 8;
    gProgress[0] = GetCampaignProgress(1);
    gProgress[1] = GetCampaignProgress(2);
    gProgress[2] = GetCampaignProgress(3);
    Init();
}

CStateCampaign3X3::~CStateCampaign3X3()
{
    g_pGuiEngine->CloseDialog(8);
}

void CStateCampaign3X3::Init()
{
    g_pGuiEngine->OpenDialog(8, Campaign3X3Callback);
}

// The GUI is drawn and shown at most every 30 ms.
bool CStateCampaign3X3::Update()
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

// Escape (key down) goes back; a mission opens its briefing with
// mission << 16 | campaign (1 Romans, 2 Vikings, 3 Mayans).
bool CStateCampaign3X3::OnEvent(CEvn_Event &event)
{
    switch (event.m_event.type) {
    case kEvnKeyDown:
        if ((event.m_event.flags & 0xFFFF) != 0x1B)
            return false;
        SendCampaignEvent(kBack, 0, 0);
        return true;
    case kMission: {
        int campaign;

        switch (event.m_event.position) {
        case 1: campaign = 2; break;
        case 2: campaign = 3; break;
        default: campaign = 1; break;
        }
        RequestGameState(CreateStateBriefing, (int)(event.m_event.flags << 16) | campaign);
        return true;
    }
    case kBack:
        RequestGameState(CreateStateLocalType, 0);
        return true;
    }
    return false;
}

}  // namespace

// 0x004C2A10
CGameState *CreateStateCampaign3X3(int)
{
    return new CStateCampaign3X3;
}
