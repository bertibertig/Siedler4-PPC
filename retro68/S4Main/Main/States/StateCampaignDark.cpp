// S4_Main.exe: CStateCampaignDark (Main\States\StateCampaignDark.cpp,
// inferred; vtable 0x005D8C1C), "Das Dunkle Volk": dialog 9 of the start
// screens' GUI set, twelve missions enabled by the campaign progress.
// Reconstructed; the videos and briefings it leads to are stand-ins.

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "StringEngineEx.h"
#include "GuiEngine2/GuiEngine.h"
#include "GfxEngine/GfxEngine.h"
#include "Main/GameState.h"

namespace {

enum { kMission = 0x64, kBack = 0x65, kFirstMission = 0x821, kMissions = 12 };

int gProgress;                         // 0x007B4504
DWORD gLastFrame;                      // 0x007B4564

class CStateCampaignDark : public CGameState {
public:
    CStateCampaignDark();              // 0x004C2E50
    ~CStateCampaignDark();             // 0x004C2ED0
    bool Update();                     // 0x004C3160
    bool OnEvent(CEvn_Event &event);   // 0x004C2F20

private:
    void Init();                       // 0x004C31D0
};

// 0x00534FB0: title and mission names; the missions after the one to be
// played next are disabled.
void CampaignDarkInit()
{
    static const int kText[kMissions] = {0x318, 0x319, 0x31C, 0x31D, 0x31E, 0x31F,
                                         0xE9B, 0xE9C, 0xE9D, 0xE9E, 0xE9F, 0xEA0};

    if (g_pStringEngine == NULL)
        return;
    g_pGuiEngine->SetText(9, 0x81F, g_pStringEngine->GetString(0x8D8));
    for (int i = 0; i < kMissions; ++i)
        g_pGuiEngine->SetText(9, kFirstMission + i, g_pStringEngine->GetString(kText[i]));
    if ((unsigned int)gProgress <= 10)
        for (int i = gProgress + 1; i < kMissions; ++i)
            g_pGuiEngine->EnableControl(9, kFirstMission + i, false);
}

void SendDarkEvent(unsigned int type, unsigned int mission)
{
    CEvn_Event event(type, mission, 0, 0);

    g_pEventEngine->SendAMessage(event);
}

// 0x00535270: dialog 9's callback; a mission button sends event 0x64
// with the mission 0-11.
bool CampaignDarkCallback(int event, int control, int value)
{
    int id = control & 0xFFFF;

    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    case 0:
        CampaignDarkInit();
        break;
    case 1:
        PlayGuiSound((control & 0x10000) ? 1 : 0);
        break;
    case 3:
        if (id == 0x820) {
            PlayGuiSound(2);
            SendDarkEvent(kBack, 0);
        } else if (id >= kFirstMission && id < kFirstMission + kMissions) {
            PlayGuiSound(2);
            SendDarkEvent(kMission, (unsigned int)(id - kFirstMission));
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

CStateCampaignDark::CStateCampaignDark()
{
    g_nCampaignScreen = 7;
    gProgress = GetCampaignProgress(4);
    Init();
}

CStateCampaignDark::~CStateCampaignDark()
{
    g_pGuiEngine->CloseDialog(9);
}

void CStateCampaignDark::Init()
{
    g_pGuiEngine->OpenDialog(9, CampaignDarkCallback);
}

// The GUI is drawn and shown at most every 30 ms.
bool CStateCampaignDark::Update()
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

// Escape (key down) goes back. A mission opens its briefing (mission << 16
// | 4); missions 1, 3, 5 and 10 show a video first (CStateVideo 2-5) when
// the setting 0x007B8E28 is 1.
bool CStateCampaignDark::OnEvent(CEvn_Event &event)
{
    switch (event.m_event.type) {
    case kEvnKeyDown:
        if ((event.m_event.flags & 0xFFFF) != 0x1B)
            return false;
        SendDarkEvent(kBack, 0);
        return true;
    case kMission: {
        unsigned int mission = event.m_event.flags;

        if (g_bCampaignVideos == 1) {
            if (mission == 0)
                RequestGameState(CreateStateVideo, 2);
            else if (mission == 2)
                RequestGameState(CreateStateVideo, 3);
            else if (mission == 4)
                RequestGameState(CreateStateVideo, 4);
            else if (mission == 9)
                RequestGameState(CreateStateVideo, 5);
        }
        RequestGameState(CreateStateBriefing, (int)(mission << 16) | 4);
        return true;
    }
    case kBack:
        RequestGameState(CreateStateLocalType, 0);
        return true;
    }
    return false;
}

}  // namespace

// 0x004C2DF0
CGameState *CreateStateCampaignDark(int)
{
    return new CStateCampaignDark;
}
