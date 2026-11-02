// S4_Main.exe: CStateBriefing (Main\States\StateBriefing.cpp, inferred;
// vtable 0x005D8A54), the mission briefing (dialog 0xA of the start
// screens): title, goal, the description in a scrolling text box, the
// tips with the map's preview (free game) or the mission's picture
// (campaign) behind the "?", and the speech of a campaign mission. The
// argument is mission << 16 | campaign (0: the free game, whose texts
// CGameSettings::LoadMap read; 1-3 Romans, Vikings, Mayas, 4 the Dark
// Tribe). Back returns to the campaign screens or the game settings;
// start loads the campaign map and starts the game (CStateGame, a
// stand-in like the network host the original creates for both).

#include <stdio.h>
#include <string>

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "CGameType.h"
#include "ExeData.h"
#include "BaseLib/LibManager.h"
#include "BB_Support/BBSupport.h"
#include "StringEngineEx.h"
#include "GuiEngine2/GuiEngine.h"
#include "GfxEngine/GfxEngine.h"
#include "Main/GameState.h"
#include "Main/TextBox.h"
#include "Net/GameHost.h"
#include "Net/NetworkEngine.h"

std::string g_goal;                    // 0x007B43FC: the mission goal (the game shows it)

namespace {

enum { kBack = 0x70, kStart = 0x71, kReopen = 0x72, kRedrawPreview = 0x78 };
enum { kMessageDialog = 0x14, kTextMissing = 0x95A };
enum { kDialog = 0xA };
enum {
    kCtrlTitle = 0x806, kCtrlBack = 0x807, kCtrlStart = 0x808, kCtrlDescription = 0x809,
    kCtrlTips = 0x80A, kCtrlMapTitle = 0x814, kCtrlGoal = 0x815, kCtrlUp = 0x816, kCtrlDown = 0x817,
    kCtrlMeasure = 0x818, kCtrlShowTips = 0x819, kCtrlPicture = 0x81A, kCtrlPreview = 0x81B,
};

bool gCampaign;                        // 0x007B4424
bool gTipsShown;                       // 0x007B4425
int gCampaignIndex;                    // 0x007B441C
int gMission;                          // 0x007B4420
std::string gTitle;                    // 0x007B43DC
std::string gDescription;              // 0x007B43EC
std::string gTips;                     // 0x007B440C
DWORD gLastFrame;                      // 0x007B43D0
// 0x00534420: the description box (measured in 0x818, shown in 0x809,
// 7 lines).
CTextBox gTextBox(kDialog, kCtrlMeasure, kDialog, kCtrlDescription, 7);  // 0x00A0A548

// 0x004C0F20, 0x004C1120: the campaigns' maps and speech, by campaign 1-5.
const char *const kCampaignMap[6] = {
    "", "Map\\Campaign\\roman%02i.map", "Map\\Campaign\\viking%02i.map", "Map\\Campaign\\maya%02i.map",
    "Map\\Campaign\\dark%02i.map", "Map\\Campaign\\troja%02i.map",
};
const char *const kCampaignSpeech[6] = {
    "", "Snd\\Campaign\\roman%02i.mp3", "Snd\\Campaign\\viking%02i.mp3", "Snd\\Campaign\\maya%02i.mp3",
    "Snd\\Campaign\\dark%02i.mp3", "Snd\\Campaign\\troja%02i.mp3",
};

void SendBriefingEvent(unsigned int type)
{
    CEvn_Event event(type, 0, 0, 0);

    g_pEventEngine->SendAMessage(event);
}

// The exe's table (S4ExeData.dat "campaignbrief", 0x00651C58): Romans,
// Vikings and Mayas have 3 missions per field, the Dark Tribe 12; the
// fields are goal, description, tips, title.
int CampaignText(int campaign, int field, int mission)
{
    unsigned int size, at;
    const unsigned char *table = GetExeTable("campaignbrief", &size);

    if (table == NULL)
        return -1;
    if (campaign >= 1 && campaign <= 3)
        at = (unsigned int)((campaign - 1) * 0x30 + field * 0xC + mission * 4);
    else
        at = (unsigned int)(0x90 + field * 0x30 + mission * 4);
    return at + 4 <= size ? (int)S4ReadLE32(table + at) : -1;
}

// 0x004C2420: a campaign mission's texts.
void LoadCampaignTexts(int campaign, int mission)
{
    gCampaignIndex = campaign;
    gMission = mission;
    if (campaign < 1 || campaign > 4)
        return;
    g_goal = g_pStringEngine->GetString(CampaignText(campaign, 0, mission));
    gDescription = g_pStringEngine->GetString(CampaignText(campaign, 1, mission));
    gTips = g_pStringEngine->GetString(CampaignText(campaign, 2, mission));
    gTitle = g_pStringEngine->GetString(CampaignText(campaign, 3, mission));
}

// 0x005FD844 (S4ExeData.dat "campaignimages"): a mission's picture.
int CampaignImage(int campaign, int mission)
{
    unsigned int size, at = (unsigned int)((mission + campaign * 12) * 4);
    const unsigned char *table = GetExeTable("campaignimages", &size);

    return table != NULL && at + 4 <= size ? (int)S4ReadLE32(table + at) : 0;
}

// The original asks its file finder (0x0065380C, flags 0x300004): the
// file on the disk or in the archives.
bool FileFound(const char *path)
{
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES || LibFind(path) != NULL;
}

// 0x00534460: the dialog's texts.
void InitBriefing()
{
    g_pGuiEngine->SetControlVisibility(kDialog, kCtrlMeasure, false);
    gTextBox.SetText(gDescription.c_str());
    if (g_pStringEngine == NULL)
        return;
    g_pGuiEngine->SetText(kDialog, kCtrlTitle, g_pStringEngine->GetString(0x370));
    g_pGuiEngine->SetText(kDialog, kCtrlMapTitle, gTitle.c_str());
    g_pGuiEngine->SetText(kDialog, kCtrlGoal, g_goal.c_str());
    g_pGuiEngine->SetControlVisibility(kDialog, kCtrlPicture, false);
    g_pGuiEngine->SetControlVisibility(kDialog, kCtrlPreview, false);
    g_pGuiEngine->SetImages(kDialog, kCtrlPicture, CampaignImage(gCampaignIndex, gMission), 0);
    g_pGuiEngine->SetText(kDialog, kCtrlTips, "");
}

// 0x00534570: dialog 0xA's callback.
bool BriefingCallback(int event, int control, int value)
{
    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    case 0:
        InitBriefing();
        break;
    case 1:
        PlayGuiSound((control & 0x10000) ? 1 : 0);
        break;
    case 3:
        switch (control & 0xFFFF) {
        case kCtrlBack:
            PlayGuiSound(2);
            SendBriefingEvent(kBack);
            break;
        case kCtrlStart:
            PlayGuiSound(2);
            SendBriefingEvent(kStart);
            break;
        case kCtrlUp:
            gTextBox.ScrollUp();
            break;
        case kCtrlDown:
            gTextBox.ScrollDown();
            break;
        // The "?" shows the tips with the preview (free game) or the
        // mission's picture.
        case kCtrlShowTips: {
            bool shown = (control & 0x10000) != 0;

            g_pGuiEngine->SetText(kDialog, kCtrlTips, shown ? gTips.c_str() : "");
            if (!gCampaign) {
                g_pGuiEngine->SetControlVisibility(kDialog, kCtrlPreview, shown);
                gTipsShown = shown;
            } else {
                g_pGuiEngine->SetControlVisibility(kDialog, kCtrlPicture, shown);
            }
            break;
        }
        }
        break;
    case 8:
        g_pGuiEngine->SetTooltip(value == -1 ? "" : g_pStringEngine->GetString(value));
        break;
    case 9:
        g_pGuiEngine->SetTooltipExt(value == -1 ? "" : g_pStringEngine->GetString(value));
        break;
    // The mouse wheel scrolls the description.
    case 0xA:
        if ((short)(control >> 16) != 0 && control >= 0)
            gTextBox.ScrollUp();
        else if (control < 0)
            gTextBox.ScrollDown();
        break;
    case 0xB:
        SendBriefingEvent(kRedrawPreview);
        break;
    }
    return true;
}

class CStateBriefing : public CGameState {
public:
    explicit CStateBriefing(unsigned int argument);  // 0x004C1310
    ~CStateBriefing();                 // 0x004C15F0
    bool Update();                     // 0x004C1EE0
    bool OnEvent(CEvn_Event &event);   // 0x004C1640

private:
    void OpenBriefing();               // 0x004C2030
    void ShowMessage(const char *text);
    void DrawPreview(bool draw);       // 0x004C1F70
    void Start();

    int m_nCampaign;                   // +0x04
    int m_nMission;                    // +0x08
    bool m_bPreviewDrawn;              // +0x0C
};

CStateBriefing::CStateBriefing(unsigned int argument)
    : m_nCampaign((int)(argument & 0xFFFF)), m_nMission((int)(argument >> 16) & 0xFFFF), m_bPreviewDrawn(false)
{
    StopMusic();
    if (g_pGfxEngine == NULL || !g_pGfxEngine->IsGuiMode())
        S4Log("unported: switch GfxEngine to GUI mode (0x004ECC90)");
    gCampaign = m_nCampaign != 0;
    gTipsShown = false;
    if (gCampaign) {
        LoadCampaignTexts(m_nCampaign, m_nMission);
    } else if (g_pGameSettings != NULL) {
        gDescription = g_pGameSettings->m_description;
        gTips = g_pGameSettings->m_tips;
        gTitle = g_pGameSettings->m_title;
        g_goal = g_pGameSettings->m_goal;
    }
    OpenBriefing();
    g_pGfxEngine->SetCursorShape(true, 0);
    if (m_nCampaign == 0)
        return;
    // The mission's speech.
    char path[0x100];

    _snprintf(path, sizeof(path) - 1, kCampaignSpeech[m_nCampaign <= 5 ? m_nCampaign : 0], m_nMission + 1);
    path[sizeof(path) - 1] = 0;
    if (FileFound(path)) {
        PlaySoundFile(path, 100, 0x40);
    } else {
        ShowMessage(g_pStringEngine->GetString(kTextMissing));
    }
}

CStateBriefing::~CStateBriefing()
{
    g_pGuiEngine->CloseDialog(kDialog);
}

// The GUI set and engine exist already in the front end; the original
// creates them here when the game was started into a briefing.
// 0x004C14F0, 0x004C19C0, 0x004C1D40: the message dialog 0x14 instead
// of the briefing until its "OK" (event 0x72).
void CStateBriefing::ShowMessage(const char *text)
{
    g_messageText = text;
    g_pGuiEngine->CloseDialog(kDialog);
    g_pGuiEngine->OpenDialog(kMessageDialog, MessageDialogCallback);
}

void CStateBriefing::OpenBriefing()
{
    g_pGuiEngine->OpenDialog(kDialog, BriefingCallback);
}

// The free game's preview with the start numbers, drawn once.
void CStateBriefing::DrawPreview(bool draw)
{
    if (!draw) {
        g_pGuiEngine->EraseOwnerImage(kDialog, kCtrlPreview);
        return;
    }
    if (g_pGameSettings == NULL || g_pGameSettings->m_pPreview == NULL)
        return;
    RECT rect;
    unsigned short *pixels = NULL;
    unsigned int pitch = 0;

    g_pGuiEngine->LockOwnerImage(kDialog, kCtrlPreview, rect, pixels, pitch);
    if (pixels == NULL)
        return;
    DrawMapPreview(g_pGameSettings->m_pPreview, pixels, pitch, g_pGameSettings->m_nPreviewWidth,
                   g_pGameSettings->m_nPreviewHeight);
    g_pGuiEngine->UnlockOwnerImage(kDialog, kCtrlPreview);
}

// The GUI is drawn and shown at most every 30 ms.
bool CStateBriefing::Update()
{
    static bool started;

    if (!started) {
        started = true;
        gLastFrame = timeGetTime();
    }
    if (!gCampaign && !m_bPreviewDrawn) {
        DrawPreview(true);
        m_bPreviewDrawn = true;
    }
    if (gLastFrame + 30 < timeGetTime()) {
        gLastFrame = timeGetTime();
        g_pGuiEngine->RenderGui();
        g_pGfxEngine->RenderFrame(false, false);
        g_pGfxEngine->ShowFrame();
    }
    return true;
}

// Start (0x004C1817): a campaign mission's map is loaded into new game
// settings (it must be a campaign and no editor map). Not yet: the
// network host (0x0057C6B0), the GUI file reload (0x00587EA0,
// 0x004D0670) and the game itself.
void CStateBriefing::Start()
{
    StopSounds();
    g_pGfxEngine->SetCursorShape(true, 4);
    if (!gCampaign) {
        RequestGameState(CreateStateGame, 0);
        return;
    }
    delete g_pGameSettings;
    g_pGameSettings = new CGameSettings;
    char path[0x100];

    _snprintf(path, sizeof(path) - 1, kCampaignMap[m_nCampaign <= 5 ? m_nCampaign : 0], m_nMission + 1);
    path[sizeof(path) - 1] = 0;
    if (!FileFound(path) || !g_pGameSettings->LoadMap(path, true, 0, true, 0)) {
        ShowMessage(g_pStringEngine->GetString(kTextMissing));
        BBSupportTracePrintF(3, "Campaign map '%s' not found!", path);
    } else if (!g_pGameSettings->m_bCampaign || g_pGameSettings->m_bEditor) {
        ShowMessage("Error reading Campaign Map File!");
        BBSupportTracePrintF(3, "Campaign Map '%s' not Campaign and/or Release Map!", path);
    } else {
        RequestGameState(CreateStateGame, 0);
        return;
    }
    g_pGfxEngine->SetCursorShape(true, 0);
    delete g_pGameSettings;
    g_pGameSettings = NULL;
}

bool CStateBriefing::OnEvent(CEvn_Event &event)
{
    switch (event.m_event.type) {
    case kEvnKeyDown:
        if ((event.m_event.flags & 0xFFFF) != 0x1B)
            return false;
        SendBriefingEvent(kBack);
        return true;
    // Back: the free game returns to its settings with a new local
    // network engine and host, whose players join again (0x004C1717); a
    // campaign to its screen.
    case kBack:
        StopMusic();
        StopSounds();
        if (!gCampaign) {
            delete g_pNetworkEngine;
            g_pNetworkEngine = new INetworkEngine(false);
            g_pNetworkEngine->Init(true, 0, 0, 0);
            RequestGameState(CreateStateLobbyGameSettings, 1);
            SendToHost(kHostJoinPlayers, 0);
            return true;
        }
        delete g_pGameSettings;
        g_pGameSettings = NULL;
        RequestGameState(m_nCampaign == 4 ? CreateStateCampaignDark : CreateStateCampaign3X3, 0);
        return true;
    case kStart:
        Start();
        return true;
    // "OK" of the message dialog: back to the briefing.
    case kReopen:
        g_pGuiEngine->CloseDialog(kMessageDialog);
        OpenBriefing();
        return true;
    case kRedrawPreview:
        m_bPreviewDrawn = false;
        return true;
    }
    return false;
}

}  // namespace

// 0x004C0EB0
CGameState *CreateStateBriefing(int argument)
{
    return new CStateBriefing((unsigned int)argument);
}
