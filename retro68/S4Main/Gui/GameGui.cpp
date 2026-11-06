// S4_Main.exe: the game GUI's dialog callbacks, see GameGui.h. So far the
// start of the build menu (dialog 9): the selected page button, the
// buildings' counters of the basic page and the three goods counters.

#include <stdio.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "GfxEngine/GfxEngine.h"
#include "GuiEngine2/GuiEngine.h"
#include "Gui/GameGui.h"
#include "StringEngineEx.h"
#include "EventEngine/EventEngine.h"
#include "Main/GameState.h"
#include "Script/GameScriptManager.h"

namespace {

enum { kBuildMenu = 9, kCtrlPageButton = 0x18A, kCtrlCounter = 0x18E, kButtons = 10 };
// The tutorial window (GUI manager +0x38) and its two text lines.
enum { kTextWindow = 0x42, kCtrlTextLine0 = 0x6AF, kCtrlTextLine1 = 0x6B0 };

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

// 0x0056D630. Not yet: the hover texts (5, 6, 8, 9), the window's size
// switch (1) and the sound 0x005723D0(0) after a click.
bool TextWindowCallback(int event, int control, int)
{
    switch (event) {
    case 3:
        // A click on a line ("Weiter!"): line 0 sends 0x276, line 1 0x275
        // (the script's COMMAND with the line's id, 0x004BC040).
        if ((control & 0xFFFF) == kCtrlTextLine0 || (control & 0xFFFF) == kCtrlTextLine1) {
            CEvn_Event message((control & 0xFFFF) == kCtrlTextLine0 ? 0x276 : 0x275, 0, 0, 0);

            g_pEventEngine->SendAMessage(message);
            S4Log("unported: text window sound 0x005723D0, line state 0x0056D5F0");
        }
        break;
    case 0:
        // 0x0056D530: the two lines' fonts; then event 0x276 (the
        // script's COMMAND 0x6AF, as a click on line 0).
        g_pGuiEngine->SetFontTemplate(kTextWindow, kCtrlTextLine0, 0xB);
        g_pGuiEngine->SetFontTemplate(kTextWindow, kCtrlTextLine1, 0xE);
        {
            CEvn_Event message(0x276, 0, 0, 0);

            g_pEventEngine->SendAMessage(message);
        }
        break;
    }
    return true;
}

// The GUI manager's (0x0055F7A0) part for the tutorial window: event
// 0x263 (Tutorial.ShowText), wParam the text id, lParam the line; a
// closed window opens first (event 0x269; s4ref: a free game starts
// without it). Not yet: the sound 0x005723D0(1).
bool GameGuiOnEvent(CEvn_Event &event)
{
    switch (event.m_event.type) {
    case 0x263:
        if (g_pGuiEngine == NULL || g_pStringEngine == NULL)
            return true;
        if (g_pGuiEngine->OpenDialog(kTextWindow, TextWindowCallback)) {
            // 0x00561430 (the GUI manager's layout): the text window at
            // the bottom, right of the panel.
            SGuiRect rect;

            if (g_pGuiEngine->GetDialogRect(kTextWindow, rect))
                g_pGuiEngine->MoveDialog(kTextWindow, 0xD1,
                                         (rect.top - rect.bottom) + g_pGfxEngine->GetOutputHeight() - 1);
        }
        g_pGuiEngine->SetText(kTextWindow, event.m_event.position == 0 ? kCtrlTextLine0 : kCtrlTextLine1,
                              g_pStringEngine->GetString((int)event.m_event.flags));
        return true;
    }
    return false;
}

// The tutorial's control lock (0x004BC6D0-0x004BC800, the status
// callback 0x004BBF10; their class is the one taking the script events,
// 0x004BC040, name unknown). A set bit locks a control (by id, 0xB8B
// ids); dialogs and control types with their bit set are never locked.
namespace {
enum { kLockWords = 0x5D };
unsigned int gEnabled[kLockWords];     // 0x007B3FA8: as the GUI has it
unsigned int gLocked[kLockWords];      // 0x007B4120
unsigned int gFreeDialogs[3];          // 0x007B4298
unsigned int gFreeTypes;               // 0x007B42A4

bool IsSet(const unsigned int *bits, unsigned int index, unsigned int words)
{
    return index >> 5 < words && (bits[index >> 5] & 1u << (index & 0x1F)) != 0;
}

void SetBit(unsigned int *bits, unsigned int index, unsigned int words, bool on)
{
    if (index >> 5 >= words)
        return;
    if (on)
        bits[index >> 5] |= 1u << (index & 0x1F);
    else
        bits[index >> 5] &= ~(1u << (index & 0x1F));
}

// 0x004BBF10
bool ControlStatus(int dialog, int id, int type, bool enabled, int reason)
{
    if ((reason & 6) == 0)
        SetBit(gEnabled, (unsigned int)id, kLockWords, enabled);
    if (IsSet(gFreeDialogs, (unsigned int)dialog, 3) || IsSet(&gFreeTypes, (unsigned int)type, 1))
        return true;
    return !IsSet(gLocked, (unsigned int)id, kLockWords);
}
}  // namespace

namespace {
// 0x007B3F98 (vtable 0x005D7FBC): the receiver of the GUI's events for the
// script (name unknown), registered by 0x004BBE30.
class CScriptEventsHandle : public IEvn_Handle {
public:
    bool OnEvent(CEvn_Event &event);
};
CScriptEventsHandle gScriptEvents;

// 0x004BC040, so far the text window's lines (0x275, 0x276). Not yet: the
// build menu (0x1AC-0x1CB), the selection and command events (9, 0xB,
// 0x14, 0x6A, 0x192-0x1A3, 0x25D, 0x1389, 0x138B) with their script
// events. Never takes the event.
bool CScriptEventsHandle::OnEvent(CEvn_Event &event)
{
    switch (event.m_event.type) {
    case 0x275:
        if (g_pScriptManager != NULL && g_pScriptManager->Wants(kScriptCommand))
            g_pScriptManager->SendEvent(kScriptCommand, kCtrlTextLine1);
        break;
    case 0x276:
        if (g_pScriptManager != NULL && g_pScriptManager->Wants(kScriptCommand))
            g_pScriptManager->SendEvent(kScriptCommand, kCtrlTextLine0);
        break;
    }
    return false;
}
}  // namespace

// 0x004BBE30 (in part): the status callback, nothing locked, the script's
// event receiver.
void GuiLockInit()
{
    memset(gEnabled, 0xFF, sizeof(gEnabled));
    g_pGuiEngine->SetDlgToIgnore(0x24, true);
    g_pGuiEngine->SetCtrlStatusCallback(ControlStatus);
    g_pEventEngine->UnRegisterHandle(&gScriptEvents);
    g_pEventEngine->RegisterHandle(&gScriptEvents);
    GuiLockReset();
}

// Port: the game's end takes the receiver back (the original keeps it).
void GuiLockShutdown()
{
    g_pEventEngine->UnRegisterHandle(&gScriptEvents);
}

// 0x004BC6D0
void GuiLockReset()
{
    memset(gLocked, 0, sizeof(gLocked));
    memset(gFreeDialogs, 0, sizeof(gFreeDialogs));
    gFreeTypes = 0;
}

// 0x004BC700: everything locked but the settings and chat dialogs
// (0x24, 0x25, 0x39), the types 4, 6, 9, 0xE, 0xF (texts, ...) and
// the controls 610-612, 930, 1021-1023, 1070-1072, 1711-1712 (options,
// save, quit, the text window's buttons).
void GuiLockExcept()
{
    gFreeDialogs[0] = gFreeDialogs[2] = 0;
    gFreeTypes = 0;
    memset(gLocked, 0xFF, sizeof(gLocked));
    gFreeDialogs[1] = 0x2000030;
    static const int kTypes[] = {4, 6, 9, 0xE, 0xF};
    for (unsigned int i = 0; i < sizeof(kTypes) / sizeof(kTypes[0]); ++i)
        SetBit(&gFreeTypes, (unsigned int)kTypes[i], 1, true);  // 0x004BC7D0 (types < 0x16)
    gLocked[0x13] &= 0xFFFFFFE3;
    gLocked[0x21] &= 0xFFFE3FFF;
    gLocked[0x1D] &= 0xFFFFFFFB;
    gLocked[0x1F] &= 0x1FFFFFFF;
    gLocked[0x35] &= 0xFFFE7FFF;
}

// 0x004BC800
void GuiLockAllow(int id)
{
    if ((unsigned int)id < 0xB8B)
        SetBit(gLocked, (unsigned int)id, kLockWords, false);
}

// 0x004BC020: the GUI asks the status callback again.
void GuiLockRefresh()
{
    g_pGuiEngine->Resize(-1, -1, -1, -1);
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
