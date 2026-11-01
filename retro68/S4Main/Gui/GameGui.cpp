// S4_Main.exe: the game GUI's dialog callbacks, see GameGui.h. So far the
// start of the build menu (dialog 9): the selected page button, the
// buildings' counters of the basic page and the three goods counters.

#include <stdio.h>

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "GuiEngine2/GuiEngine.h"
#include "Gui/GameGui.h"

namespace {

enum { kBuildMenu = 9, kCtrlPageButton = 0x18A, kCtrlCounter = 0x18E, kButtons = 10 };

// 0x00793FA8: the build page the GUI asks the game logic about (event
// 0x1AC) and the logic fills with the local player's numbers.
struct SBuildButton {
    int type;                          // building type, 0: none
    unsigned int count;                // +4: shown at the building
    int extra;                         // +8: "+n" beside it when > 0
    char costs[4];                     // +0xC
};
struct SBuildPage {
    int page;                          // 0x00793FAC
    bool flag;                         // 0x00793FB0
    bool otherPage;                    // 0x00793FB1: not the first page
    SBuildButton button[kButtons];     // 0x00793FB4
};
SBuildPage gBuildPage;
bool gUpdating;                        // 0x00A1820C

// 0x00554890: a building's two labels.
void ShowButtonCounts(unsigned int count, int extra, int countId, int extraId)
{
    char text[52];

    sprintf(text, "%u", count);
    g_pGuiEngine->SetText(kBuildMenu, countId, text);
    sprintf(text, "+%u", (unsigned int)extra);
    g_pGuiEngine->SetText(kBuildMenu, extraId, text);
    g_pGuiEngine->SetControlVisibility(kBuildMenu, extraId, extra > 0);
}

// 0x00554920: the page button and the labels of the page's buildings.
void UpdatePageButtons()
{
    if (g_pGuiEngine == NULL)
        return;
    gUpdating = true;
    g_pGuiEngine->SelectControl(kBuildMenu, kCtrlPageButton, !gBuildPage.otherPage);
    for (int i = 0; i < kButtons; ++i) {
        const SBuildButton &button = gBuildPage.button[i];
        int countId, extraId;

        switch (button.type) {
        case 1: countId = 0x17C; extraId = 0x185; break;
        case 2: countId = 0x178; extraId = 0x184; break;
        case 3: countId = 0x176; extraId = 0x183; break;
        case 4: countId = 0x17A; extraId = 0x186; break;
        case 0xE: countId = 0x192; extraId = 0x193; break;
        case 0x28: countId = 0x182; extraId = 0x189; break;
        case 0x29: countId = 0x180; extraId = 0x187; break;
        case 0x2A: countId = 0x181; extraId = 0x188; break;
        default: continue;
        }
        ShowButtonCounts(button.count, button.extra, countId, extraId);
    }
    gUpdating = false;
}

// 0x00554A50: the three counters of the goods of building type, or 0.
void UpdateCounters(int type, bool none)
{
    char text[52];
    int counts[3] = {0, 0, 0};

    if (!none)
        S4Log("unported: build menu counters of type %d (0x00793FC0)", type);
    for (int i = 0; i < 3; ++i) {
        sprintf(text, "%u", counts[i]);
        g_pGuiEngine->SetText(kBuildMenu, kCtrlCounter + i, text);
    }
}

}  // namespace

// 0x0056DCC6 (0x0056DB80, control 0x218): the basic buildings' page; the
// logic's answer to event 0x1AC (the local player's numbers) is a
// stand-in until the game logic exists: no buildings yet, all 0.
void ShowBasicBuildPage()
{
    static const int kBasic[kButtons] = {3, 2, 4, 1, 0x28, 0x29, 0x2A, 0xE, 0, 0};

    gBuildPage.flag = false;
    gBuildPage.page = 0x1C;
    for (int i = 0; i < kButtons; ++i) {
        gBuildPage.button[i].type = kBasic[i];
        gBuildPage.button[i].count = 0;
        gBuildPage.button[i].extra = 0;
    }
    S4Log("unported: build page event 0x1AC to the game logic (counts stay 0)");
    UpdatePageButtons();
}

bool GameMainCallback(int, int, int)
{
    return true;
}

bool TextWindowCallback(int, int, int)
{
    return true;
}

// 0x00554B10. Not yet: the clicks (event 3: building choice, pages).
bool BuildMenuCallback(int event, int, int)
{
    switch (event) {
    case 0:
        UpdatePageButtons();
        // fall through
    case 6:
        UpdateCounters(-1, true);
        break;
    }
    return true;
}
