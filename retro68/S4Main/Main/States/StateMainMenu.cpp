// S4_Main.exe: CStateMainMenu (Main\States\StateMainMenu.cpp, inferred),
// reconstructed in part: the main menu dialog's callback and its set-up
// (button texts by product, version, copyright, logo). The state object
// itself (0x004D59C0, 0x004D6050) is still a stand-in in Unported.cpp.

#include <stdio.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "ExtraCD.h"
#include "StringEngineEx.h"
#include "GuiEngine2/GuiEngine.h"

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
void MainMenuInit(IGuiEngine *gui)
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
// 16, value). Event 3 (a click) sends the button's state through the event
// engine (IEventEngine::SendAMessage) in the original; until the front-end
// states exist (Phase 3) the port only ends the game on "Beenden". Not yet:
// 1 (button sound, 0x005723D0), 8 (tooltips).
bool MainMenuCallback(int event, int control, int value)
{
    extern IGuiEngine g_GuiEngine;

    switch (event) {
    case 0:
        MainMenuInit(&g_GuiEngine);
        break;
    case 3:
        for (int slot = 0; slot < kSlots; ++slot)
            if (kSlotControl[slot] == (control & 0xFFFF)) {
                int action = gButtons[slot][gVariant].action;

                S4Log("main menu: button 0x%x, action 0x%x", control & 0xFFFF, action);
                if (action == kQuit)
                    PostQuitMessage(0);
                else
                    S4Log("unported: front-end state 0x%x (Phase 3)", action);
            }
        break;
    case 1:
    case 8:
        S4Log("unported: main menu event %d, control 0x%x", event, control & 0xFFFF);
        break;
    }
    return true;
}
