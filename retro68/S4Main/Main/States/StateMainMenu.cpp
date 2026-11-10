// S4_Main.exe: CStateMainMenu (Main\States\StateMainMenu.cpp, vtable
// 0x005D9904), reconstructed in part: the state (start-up, frame, events),
// the main menu dialog's callback and its set-up (button texts by
// product, version, copyright, logo). The states behind most buttons are
// still stand-ins (S4Main/Unported.cpp).

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "ExtraCD.h"
#include "StringEngineEx.h"
#include "GuiEngine2/GuiEngine.h"
#include "GfxEngine/GfxEngine.h"
#include "BaseLib/FileEx.h"
#include "Main/GameState.h"

// 0x007B8B30: the network could be started (0x0057E5D0, in the set-up
// 0x004E2A70). The port has no network until Phase 10.
bool g_bNetworkAvailable;

namespace {

// One button slot of the main menu for one product combination: the
// action (the state it leads to), its text and whether it is shown.
struct SMenuButton {
    int action;
    int text;
    bool visible;
};

enum { kSlots = 12, kVariants = 16 };

SMenuButton gButtons[kSlots][kVariants];   // 0x00A158A8 (slot * 16 + variant) * 12
int gVariant;                              // 0x00A161A8

// The buttons' controls in dialog 0, slot by slot from the top.
const int kSlotControl[kSlots] = {0x9E7, 0x9F4, 0x9E3, 0x9E4, 0x9E6, 0x9E8,
                                  0x9E9, 0x9EA, 0x9E5, 0x9F5, 0x9F6, 0x9F7};

// Actions and text ids of the buttons.
enum {
    kSingle = 0x2B, kMulti = 0x2C, kQuit = 0x2D, kLoad = 0x2E, kTutorial = 0x2F,
    kCredits = 0x31, kManual = 0x32, kTips = 0x33,
    kMissionCD = 0x1B59, kAddOn = 0x1F41, kNewWorld = 0x2329, kCampaigns = 0x251D,
};
enum {
    kTextTutorial = 0x835, kTextSingle = 0x817, kTextMulti = 0x809, kTextManual = 0x7F0,
    kTextTips = 0x81C, kTextLoad = 0x7EE, kTextCredits = 0x7D0, kTextQuit = 0x7E0,
    kTextMissionCD = 0xBA0, kTextAddOn = 0x2F, kTextNewWorld = 0xA15, kTextCampaigns = 0xEAA,
    kTextCopyright = 0x466,
};

void Set(int slot, int variant, int action, int text, bool visible)
{
    gButtons[slot][variant].action = action;
    gButtons[slot][variant].text = text;
    gButtons[slot][variant].visible = visible;
}

// The buttons of the eight product combinations (0 = base game; bits:
// 1 Mission CD, 2 add-on, 4 Mission CD 2) top down, then the same with
// "Große Feldzüge" before Einzelspieler for Mission CD 3 (+8).
void InitButtonTable()
{
    static const SMenuButton kBase[8][kSlots - 1] = {
        {{kTutorial, kTextTutorial, 0}, {kTutorial, kTextTutorial, 1}, {kSingle, kTextSingle, 1},
         {kMulti, kTextMulti, 1}, {kManual, kTextManual, 1}, {kTips, kTextTips, 1},
         {kLoad, kTextLoad, 1}, {kCredits, kTextCredits, 1}, {kQuit, kTextQuit, 1},
         {kQuit, kTextQuit, 0}, {kQuit, kTextQuit, 0}},
        {{kTutorial, kTextTutorial, 1}, {kMissionCD, kTextMissionCD, 1}, {kSingle, kTextSingle, 1},
         {kMulti, kTextMulti, 1}, {kManual, kTextManual, 1}, {kTips, kTextTips, 1},
         {kLoad, kTextLoad, 1}, {kCredits, kTextCredits, 1}, {kQuit, kTextQuit, 1},
         {kQuit, kTextQuit, 0}, {kQuit, kTextQuit, 0}},
        {{kTutorial, kTextTutorial, 1}, {kAddOn, kTextAddOn, 1}, {kSingle, kTextSingle, 1},
         {kMulti, kTextMulti, 1}, {kManual, kTextManual, 1}, {kTips, kTextTips, 1},
         {kLoad, kTextLoad, 1}, {kCredits, kTextCredits, 1}, {kQuit, kTextQuit, 1},
         {kQuit, kTextQuit, 0}, {kQuit, kTextQuit, 0}},
        {{kTutorial, kTextTutorial, 1}, {kAddOn, kTextAddOn, 1}, {kMissionCD, kTextMissionCD, 1},
         {kSingle, kTextSingle, 1}, {kMulti, kTextMulti, 1}, {kManual, kTextManual, 1},
         {kTips, kTextTips, 1}, {kLoad, kTextLoad, 1}, {kCredits, kTextCredits, 1},
         {kQuit, kTextQuit, 1}, {kNewWorld, kTextAddOn, 0}},
        {{kTutorial, kTextTutorial, 1}, {kNewWorld, kTextNewWorld, 1}, {kSingle, kTextSingle, 1},
         {kMulti, kTextMulti, 1}, {kManual, kTextManual, 1}, {kTips, kTextTips, 1},
         {kLoad, kTextLoad, 1}, {kCredits, kTextCredits, 1}, {kQuit, kTextQuit, 1},
         {kQuit, kTextQuit, 0}, {kQuit, kTextQuit, 0}},
        {{kTutorial, kTextTutorial, 1}, {kMissionCD, kTextMissionCD, 1},
         {kNewWorld, kTextNewWorld, 1}, {kSingle, kTextSingle, 1}, {kMulti, kTextMulti, 1},
         {kManual, kTextManual, 1}, {kTips, kTextTips, 1}, {kLoad, kTextLoad, 1},
         {kCredits, kTextCredits, 1}, {kQuit, kTextQuit, 1}, {kNewWorld, kTextAddOn, 0}},
        {{kTutorial, kTextTutorial, 1}, {kAddOn, kTextAddOn, 1}, {kNewWorld, kTextNewWorld, 1},
         {kSingle, kTextSingle, 1}, {kMulti, kTextMulti, 1}, {kManual, kTextManual, 1},
         {kTips, kTextTips, 1}, {kLoad, kTextLoad, 1}, {kCredits, kTextCredits, 1},
         {kQuit, kTextQuit, 1}, {kNewWorld, kTextNewWorld, 0}},
        {{kTutorial, kTextTutorial, 1}, {kAddOn, kTextAddOn, 1}, {kMissionCD, kTextMissionCD, 1},
         {kNewWorld, kTextNewWorld, 1}, {kSingle, kTextSingle, 1}, {kMulti, kTextMulti, 1},
         {kManual, kTextManual, 1}, {kTips, kTextTips, 1}, {kLoad, kTextLoad, 1},
         {kCredits, kTextCredits, 1}, {kQuit, kTextQuit, 1}},
    };
    int variant, slot;

    for (variant = 0; variant < 8; ++variant)
        for (slot = 0; slot < kSlots - 1; ++slot)
            gButtons[slot][variant] = kBase[variant][slot];
    for (variant = 0; variant < kVariants; ++variant)
        Set(kSlots - 1, variant, kQuit, kTextQuit, false);
    // Variants 8-15: variant-8 shifted down by one from Einzelspieler on,
    // "Große Feldzüge" in its place.
    for (variant = 8; variant < kVariants; ++variant) {
        slot = kSlots - 1;
        do {
            gButtons[slot][variant] = gButtons[slot - 1][variant - 8];
            slot--;
        } while (gButtons[slot][variant - 8].action != kSingle);
        Set(slot, variant, kCampaigns, kTextCampaigns, true);
        while (slot > 0) {
            slot--;
            gButtons[slot][variant] = gButtons[slot][variant - 8];
        }
    }
}

int SelectVariant()
{
    bool missionCD = g_pMissionCD->IsAvailable();
    bool addOn = g_pAddOn->IsAvailable();
    bool missionCD2 = g_pMissionCD2->IsAvailable();
    int variant;

    if (missionCD && addOn && missionCD2)
        variant = 7;
    else if (!missionCD2)
        variant = (addOn ? 2 : 0) + (missionCD ? 1 : 0);
    else if (missionCD)
        variant = 5;
    else
        variant = addOn ? 6 : 4;
    if (g_pMissionCD3->IsAvailable())
        variant += 8;
    return variant;
}

}  // namespace

// 0x0053F1D0: the main menu dialog is opened.
static void MainMenuInit(IGuiEngine *gui)
{
    char line[64];
    int slot;

    InitButtonTable();
    gVariant = SelectVariant();
    if (g_pStringEngine == NULL)
        return;
    for (slot = 0; slot < kSlots; ++slot)
        gui->SetText(0, kSlotControl[slot], g_pStringEngine->GetString(gButtons[slot][gVariant].text));
    for (slot = 0; slot < kSlots; ++slot)
        gui->SetControlVisibility(0, kSlotControl[slot], gButtons[slot][gVariant].visible);
    wsprintfA(line, " V%d.%02d.%d", g_nVersionMajor, g_nVersionMinor, g_nVersionBuild);
    gui->SetText(0, 0x9EB, line);
    _snprintf(line, sizeof(line), "\xa9 %s", g_pStringEngine->GetString(kTextCopyright));
    line[sizeof(line) - 1] = 0;
    gui->SetText(0, 0x9F3, line);
    // The logo: German or the international one.
    gui->SetImages(0, 0x9EC, g_nLanguage == 1 ? 0x82 : 0x83, 0);
}

// 0x00540420: the main menu's dialog callback (event, control | flags <<
// 16, value). A click sends the button's action as an event to the
// state (CStateMainMenu::OnEvent).
bool MainMenuCallback(int event, int control, int value)
{
    int slot;

    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    case 0:
        MainMenuInit(g_pGuiEngine);
        break;
    case 1:
        PlayGuiSound((control >> 16) & 1);
        break;
    case 3:
        PlayGuiSound(2);
        // The original switches over the control ids; each case reads the
        // slot of kSlotControl.
        for (slot = 0; slot < kSlots; ++slot)
            if (kSlotControl[slot] == (control & 0xFFFF)) {
                CEvn_Event click((unsigned int)gButtons[slot][gVariant].action, 0, 0, 0);

                g_pEventEngine->SendAMessage(click);
            }
        break;
    case 8:
        g_pGuiEngine->SetTooltip(value == -1 ? "" : g_pStringEngine->GetString(value));
        break;
    }
    return true;
}

// ---------------------------------------------------------------------
// The state.

unsigned char *g_pStartScreensGuiSet;

namespace {

class CStateMainMenu : public CGameState {
public:
    explicit CStateMainMenu(int mode);
    ~CStateMainMenu();
    bool Update();
    bool OnEvent(CEvn_Event &event);

private:
    void Init();

    int m_nMode;                       // +0x04: where the menu was entered from
    bool m_bQuit;                      // +0x08
    int m_nCheckKeys;                  // +0x0C: Ctrl+Shift+B, B, C
};

DWORD gLastFrame;                      // 0x007B8758

// 0x004D6050: the GUI engine with the main menu dialog.
bool InitGuiEngine(unsigned char *guiSet)
{
    if (g_pGuiEngine != NULL)
        return false;
    if (GetGuiInterfaceVersion() != 0x78) {
        MessageBoxA(g_hMainWindow, "Wrong version of GUI engine!", "Error:", MB_ICONWARNING);
        return false;
    }
    g_pGuiEngine = new IGuiEngine;
    g_pGuiEngine->Init(g_pGfxEngine, g_pGfxManager, guiSet, 0, MainMenuCallback, g_nLanguage);
    // Not yet: IGuiEngine::Resize to the window's client rectangle.
    return true;
}

}  // namespace

// 0x004D4AA0. Mode 0 is the main menu itself; the others come back from a
// game or a campaign and go straight on to the state they name (so far 3).
CStateMainMenu::CStateMainMenu(int mode)
{
    m_nCheckKeys = 0;
    m_nMode = mode;
    if (g_pGfxEngine == NULL || !g_pGfxEngine->IsGuiMode())
        S4Log("unported: switch GfxEngine to GUI mode (0x004ECC90)");
    Init();
    g_pGfxEngine->SetCursorShape(true, 0);
    // The state the mode names is requested at once (0x004BF960 with
    // argument 0); so far 3, the tutorial list after a tutorial.
    if (mode == 3)
        RequestGameState(CreateStateTutorial, 0);
    else if (mode != 0)
        S4Log("unported: main menu mode %d (state after a game)", mode);
    // The menu music: a random Snd\Romans*.mp3 through the sound manager.
    StartMenuMusic();
    m_bQuit = false;
}

// 0x004D5150
CStateMainMenu::~CStateMainMenu()
{
    g_pGuiEngine->CloseDialog(0);
}

// 0x004D59C0: the start screens' GUI set (once), then dialog 0.
void CStateMainMenu::Init()
{
    if (g_pStartScreensGuiSet == NULL) {
        unsigned int size;

        g_pStartScreensGuiSet = FileExLoad("Menu\\GUISetStartscreens.dat", &size);
    }
    if (g_pGuiEngine == NULL) {
        if (g_pStartScreensGuiSet == NULL || !InitGuiEngine(g_pStartScreensGuiSet)) {
            MessageBoxA(g_hMainWindow,
                        "Error initializing User Interface!\nFehler beim Erstellen des User Interfaces!",
                        "S4", MB_ICONWARNING);
            exit(0);
        }
    } else {
        g_pGuiEngine->OpenDialog(0, MainMenuCallback);
    }
}

// 0x004D5940: the GUI is drawn and shown at most every 30 ms.
bool CStateMainMenu::Update()
{
    static bool started;

    if (m_nMode == 0) {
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
    }
    return !m_bQuit;
}

// 0x004D51A0: the buttons' actions (the dialog callback sends them).
bool CStateMainMenu::OnEvent(CEvn_Event &event)
{
    unsigned int type = event.m_event.type;

    switch (type) {
    // Ctrl+Shift+B, B, C: the installation check.
    case kEvnChar: {
        bool both = (event.m_event.position & 0xC) == 0xC;

        if (m_nCheckKeys < 2) {
            if (event.m_event.flags == 2 && both)
                m_nCheckKeys++;
            else
                m_nCheckKeys = 0;
        }
        if (event.m_event.flags == 3 && m_nCheckKeys == 2 && both)
            S4Log("unported: installation check (0x00653B1C)");
        return true;
    }
    case kSingle:
        RequestGameState(CreateStateLocalType, 0);
        return true;
    // Without a network (0x007B8B30, from 0x0057E5D0; the port has none
    // until Phase 10) the message dialog says so, in German in every
    // language (0x00652D60).
    case kMulti:
        if (!g_bNetworkAvailable) {
            g_messageText = "Netzwerkfehler! Bitte \xfc" "berpr\xfc" "fen Sie die Netzwerkkonfiguration!";
            g_pGuiEngine->CloseDialog(0);
            g_pGuiEngine->OpenDialog(0x14, MessageDialogCallback);
            return true;
        }
        S4Log("unported: multiplayer lobby (Phase 10)");
        return true;
    case kQuit:
        RequestGameState(CreateStateSlideshow, 1);
        return false;
    case kLoad:
        RequestGameState(CreateStateLoadType, 1);
        return true;
    case kTutorial:
        RequestGameState(CreateStateTutorial, 1);
        return true;
    case kCredits:
        RequestGameState(CreateStateCredits, 1);
        return true;
    // The manual opens in its own application; when that fails the
    // main dialog gives way to the message dialog 0x14 (with whatever text
    // it had last).
    case kManual:
        if (!ShowHtml(g_manualURL, "")) {
            g_pGuiEngine->CloseDialog(0);
            g_pGuiEngine->OpenDialog(0x14, MessageDialogCallback);
        }
        return true;
    case kTips:
        ShowHtml(g_tipsURL, "");
        return true;
    case kEvnMessageOk:
        g_pGuiEngine->CloseDialog(0x14);
        Init();
        return true;
    case kMissionCD:
    case kAddOn:
    case kNewWorld:
    case kCampaigns:
        S4Log("unported: main menu product 0x%x", type);
        return true;
    }
    return false;
}

// 0x004D4A40
CGameState *CreateStateMainMenu(int mode)
{
    return new CStateMainMenu(mode);
}
