// S4_Main.exe: CStateTutorial (Main\States\StateTutorial.cpp, inferred;
// vtable 0x005DA494), "Einführung": dialog 0xB lists the twelve tutorials.
// A click loads Map\Tutorial\TutorialNN.map into new game settings, makes
// the local network engine and starts the game (CStateGame).

#include <stdio.h>
#include <string>

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "CGameType.h"
#include "StringEngineEx.h"
#include "BB_Support/BBSupport.h"
#include "GuiEngine2/GuiEngine.h"
#include "GfxEngine/GfxEngine.h"
#include "Main/GameState.h"
#include "Net/NetworkEngine.h"

namespace {

enum { kDialog = 0xB, kMessageDialog = 0x14, kTextMapError = 0x966 };

// The screen's events (the dialog callback sends them to the state):
// 0x68 start the tutorial in wParam (0-based), 0x69 back, 0x72 reopen.
enum { kStart = 0x68, kBack = 0x69, kReopen = 0x72 };

// Controls of dialog 0xB: the title, back, the twelve tutorials and the
// description of the one under the pointer.
enum { kCtrlTitle = 0xAEC, kCtrlBack = 0xAED, kCtrlFirst = 0xAEE, kCtrlLast = 0xAF9,
       kCtrlDescription = 0xB03 };
enum { kTutorials = 12 };

// 0x005431F0: the buttons' names (the tutorials 10-12 come first in the
// text database) and 0x00543497: their descriptions.
const unsigned short kNameText[kTutorials] = {0x82B, 0x82C, 0x82D, 0x82E, 0x82F, 0x830,
                                              0x831, 0x832, 0x833, 0x829, 0x82A, 0x834};
const unsigned short kDescriptionText[kTutorials] = {0x820, 0x821, 0x822, 0x823, 0x824, 0x825,
                                                     0x826, 0x827, 0x828, 0x81D, 0x81E, 0x81F};

// 0x004DCF20 (static initialiser): the maps' file name pattern (0x007B8934).
const char kTutorialMap[] = "Map\\Tutorial\\Tutorial%02i.map";

DWORD gLastFrame;                      // 0x007B894C

class CStateTutorial : public CGameState {
public:
    CStateTutorial();                  // 0x004DD0C0
    ~CStateTutorial();                 // 0x004DD160
    bool Update();                     // 0x004DD6E0
    bool OnEvent(CEvn_Event &event);   // 0x004DD1B0

private:
    void Start(int tutorial);          // 0x004DD27C (part of OnEvent)
    void ShowMessage();
};

void SendTutorialEvent(unsigned int type, unsigned int wParam)
{
    CEvn_Event event(type, wParam, 0, 0);

    g_pEventEngine->SendAMessage(event);
}

// 0x005433B0: dialog 0xB's callback.
bool TutorialCallback(int event, int control, int value)
{
    if (g_pEventEngine == NULL)
        return false;
    int id = control & 0xFFFF;

    switch (event) {
    // 0x005431F0: the title and the buttons' names.
    case 0:
        if (g_pStringEngine == NULL)
            break;
        g_pGuiEngine->SetText(kDialog, kCtrlTitle, g_pStringEngine->GetString(0x835));
        for (int i = 0; i < kTutorials; i++)
            g_pGuiEngine->SetText(kDialog, kCtrlFirst + i, g_pStringEngine->GetString(kNameText[i]));
        break;
    case 1:
        PlayGuiSound((control & 0x10000) ? 1 : 0);
        break;
    case 3:
        if (id == kCtrlBack) {
            PlayGuiSound(2);
            SendTutorialEvent(kBack, 0);
        } else if (id >= kCtrlFirst && id <= kCtrlLast) {
            PlayGuiSound(2);
            SendTutorialEvent(kStart, id - kCtrlFirst);
        }
        break;
    // The pointer enters a tutorial: its description; leaves: empty.
    case 5:
        if (id >= kCtrlFirst && id <= kCtrlLast)
            g_pGuiEngine->SetText(kDialog, kCtrlDescription,
                                  g_pStringEngine->GetString(kDescriptionText[id - kCtrlFirst]));
        break;
    case 6:
        if (id >= kCtrlFirst && id <= kCtrlLast)
            g_pGuiEngine->SetText(kDialog, kCtrlDescription, "");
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

// The constructor also notes the screen for the music and the menus'
// return path (0x007B8940 = 9, 0x007B8944 = 0x007B8C60; not used yet).
CStateTutorial::CStateTutorial()
{
    if (g_pGfxEngine == NULL || !g_pGfxEngine->IsGuiMode())
        S4Log("unported: switch GfxEngine to GUI mode (0x004ECC90)");
    g_pGuiEngine->OpenDialog(kDialog, TutorialCallback);   // 0x004DD750
}

CStateTutorial::~CStateTutorial()
{
    g_pGuiEngine->CloseDialog(kDialog);
}

// The GUI is drawn and shown at most every 30 ms.
bool CStateTutorial::Update()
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

// The tutorial's map into new game settings; a missing map or one that is
// an editor or campaign map shows the message dialog 0x14 (text 0x966). Then the
// player logos are compiled into Gfx\1.* (0x004D0670; on failure the
// error state 0x004DC020 with text 0x95E), the local network engine
// (0x0057C6B0) replaces any old one, every slot is free, the local
// address is 127.0.0.1, the game kind 4 (tutorial) and the engine is
// initialised (0x0057C730) before the game starts.
void CStateTutorial::Start(int tutorial)
{
    char path[MAX_PATH];

    sprintf(path, kTutorialMap, tutorial + 1);
    delete g_pGameSettings;
    g_pGameSettings = new CGameSettings;
    if (!g_pGameSettings->LoadMap(path, true, 0, false, 0)) {
        ShowMessage();
        BBSupportTracePrintF(3, "Tutorial Map '%s' not found!", path);
        return;
    }
    if (g_pGameSettings->m_bEditor || g_pGameSettings->m_bCampaign) {
        ShowMessage();
        BBSupportTracePrintF(3, "Tutorial Map '%s' is not a Release Map!", path);
        g_pGfxEngine->SetCursorShape(true, 0);
        return;
    }
    g_pGfxEngine->SetCursorShape(true, 4);
    g_pGuiEngine->EnableEventInput(false);
    if (!CopyDefaultLogos()) {
        RequestGameState(CreateStateMessageBox, 0x95E);
        return;
    }
    delete g_pNetworkEngine;
    g_pNetworkEngine = new INetworkEngine(false);
    g_pGameSettings->m_nPlayerSlots = g_pGameSettings->m_nPlayers;
    for (int i = 0; i < g_pGameSettings->m_nPlayerSlots && i < kSettingsPlayers; i++)
        g_pGameSettings->m_bFree[i] = false;
    // A network engine would give its own address (0x0057B320); this one
    // is local.
    g_pGameSettings->m_nAddress[0] = 0x0100007F;
    g_pGameSettings->m_nGameKind = 4;
    g_pNetworkEngine->Init(true, 1, g_pGameSettings->m_nPlayerSlots, 0);
    RequestGameState(CreateStateGame, 0);
}

// 0x004DD323 and 0x004DD587: the message dialog 0x14 with text 0x966
// instead of the list until its "OK" (event 0x72).
void CStateTutorial::ShowMessage()
{
    g_messageText = g_pStringEngine->GetString(kTextMapError);
    g_pGuiEngine->CloseDialog(kDialog);
    g_pGuiEngine->OpenDialog(kMessageDialog, MessageDialogCallback);
}

bool CStateTutorial::OnEvent(CEvn_Event &event)
{
    switch (event.m_event.type) {
    case kEvnChar:
        if (event.m_event.flags == 0x1B)
            SendTutorialEvent(kBack, 0);
        return true;
    case kStart:
        Start(event.m_event.flags);
        return true;
    case kBack:
        RequestGameState(CreateStateMainMenu, 0);   // 0x004BE800
        return true;
    // "OK" of the message dialog (0x004DD628): the list again.
    case kReopen:
        g_pGuiEngine->CloseDialog(kMessageDialog);
        g_pGuiEngine->OpenDialog(kDialog, TutorialCallback);   // 0x004DD750
        return true;
    }
    return false;
}

}  // namespace

// 0x004DD060
CGameState *CreateStateTutorial(int)
{
    return new CStateTutorial;
}
