// S4_Main.exe: the game GUI's dialog callbacks, see GameGui.h. So far the
// start of the build menu (dialog 9): the selected page button and the
// three goods counters.

#include <stdio.h>

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "GuiEngine2/GuiEngine.h"
#include "Gui/GameGui.h"

namespace {

enum { kBuildMenu = 9, kCtrlPageButton = 0x18A, kCtrlCounter = 0x18E };

// 0x00793FB0: the build menu's state (+1: a page other than the first is
// open; the rest, the button table 0x00793FB4, comes with the game logic).
bool gOtherPage;
bool gUpdating;                        // 0x00A1820C

// 0x00554920: the page button selected while the first page is open.
void UpdatePageButtons()
{
    if (g_pGuiEngine == NULL)
        return;
    gUpdating = true;
    g_pGuiEngine->SelectControl(kBuildMenu, kCtrlPageButton, !gOtherPage);
    // Not yet: the page buttons of the table 0x00793FB4 (0x00554890).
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
