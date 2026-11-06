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
#include "MapObjects/Building/Building.h"
#include "MapObjects/Settler/Settler.h"
#include "Main/InputProcessor.h"

namespace {

enum { kBuildMenu = 9, kCtrlCounter = 0x18E, kBuildPages = 5 };
// The tutorial window (GUI manager +0x38) and its two text lines.
enum { kTextWindow = 0x42, kCtrlTextLine0 = 0x6AF, kCtrlTextLine1 = 0x6B0 };
// The build menu's page buttons (dialog 3).
enum { kPageDialog = 3, kCtrlFirstPage = 0x218 };

// A building's button in a build dialog: its building type and its two
// labels (the count, "+n" the sites). From the dialogs' callbacks (event 3
// and 7) and their label functions (0x00554920 and the like).
struct SBuildControl {
    short control, type, count, sites;
};
const SBuildControl kPage0[] = {
    {0x175, 3, 0x176, 0x183}, {0x177, 2, 0x178, 0x184}, {0x179, 4, 0x17A, 0x186},
    {0x17B, 1, 0x17C, 0x185}, {0x17D, 0x28, 0x182, 0x189}, {0x17E, 0x29, 0x180, 0x187},
    {0x17F, 0x2A, 0x181, 0x188}, {0x191, 0xE, 0x192, 0x193}, {0, 0, 0, 0}};
const SBuildControl kPage1[] = {
    {0x1AC, 0xC, 0x1AF, 0x1B9}, {0x1AE, 8, 0x1B7, 0x1BD}, {0x1B0, 0xB, 0x1B1, 0x1BA},
    {0x1B2, 9, 0x1AD, 0x1B8}, {0x1B3, 6, 0x1B5, 0x1BB}, {0x1B4, 7, 0x1B6, 0x1BC},
    {0x1BE, 5, 0x1BF, 0x1C0}, {0x1C3, 0xA, 0x1C1, 0x1C2}, {0x1C8, 0x24, 0x1C4, 0x1C5},
    {0x1C9, 0x25, 0x1C6, 0x1C7}, {0x7F3, 0x23, 0x7F1, 0x7F2}, {0xB3C, 0x52, 0xB3A, 0xB3B},
    {0xB3D, 0x51, 0xB3E, 0xB3F}, {0xB54, 0x26, 0xB50, 0xB51}, {0xB55, 0x27, 0xB52, 0xB53},
    {0, 0, 0, 0}};
const SBuildControl kPage2[] = {
    {0x1DA, 0xF, 0x1DD, 0x1E7}, {0x1DC, 0x14, 0x1E5, 0x1EB}, {0x1DE, 0x11, 0x1DF, 0x1E8},
    {0x1E0, 0x10, 0x1DB, 0x1E6}, {0x1E1, 0x13, 0x1E3, 0x1E9}, {0x1E2, 0x15, 0x1E4, 0x1EA},
    {0x1EC, 0x16, 0x1ED, 0x1EE}, {0x1F2, 0x12, 0x1F0, 0x1F1}, {0xB58, 0x19, 0xB56, 0xB57},
    {0, 0, 0, 0}};
const SBuildControl kPage3[] = {
    {0x21D, 0x21, 0x220, 0x227}, {0x21F, 0x1F, 0x225, 0x229}, {0x221, 0x22, 0x222, 0x228},
    {0x223, 0xD, 0x21E, 0x226}, {0x22C, 0x20, 0x22A, 0x22B}, {0x22D, 0x2B, 0x22F, 0x230},
    {0x22E, 0x2C, 0x231, 0x232}, {0, 0, 0, 0}};
const SBuildControl kPage4[] = {
    {0x1F9, 0x2E, 0x1FC, 0x206}, {0x1FB, 0x30, 0x204, 0x20A}, {0x1FD, 0x18, 0x1FE, 0x207},
    {0x1FF, 0x2F, 0x1FA, 0x205}, {0x200, 0x1C, 0x202, 0x208}, {0x201, 0x1B, 0x203, 0x209},
    {0x20D, 0x2D, 0x20B, 0x20C}, {0x20E, 0x17, 0x20F, 0x210}, {0, 0, 0, 0}};

// The pages' dialogs (0x00560D90), their buttons, the sector button the
// label functions select and the radio group event 0x259 resets.
struct SBuildDialog {
    int dialog;
    const SBuildControl *controls;
    int sectorButton, radioGroup;
};
const SBuildDialog kBuildDialogs[kBuildPages] = {
    {9, kPage0, 0x18A, 0x177}, {0xB, kPage1, 0x1CA, 0x1B3}, {0xA, kPage2, 0x1EF, 0x1EC},
    {0xC, kPage3, 0x233, 0x221}, {0xD, kPage4, 0x211, 0x1F9}};

SBuildPage gBuildPage;                 // 0x00793FA8
int gBuildDialog = -1;                 // the GUI manager's +0x1C: the open build dialog
bool gUpdating;                        // 0x00A1820C (0x00A18218 and the like for the other pages)

void Send(unsigned int type, unsigned int wParam, unsigned int lParam)
{
    CEvn_Event message(type, wParam, lParam, 0);

    g_pEventEngine->SendAMessage(message);
}

// 0x00554890 (and the other pages' copies): a building's two labels.
void ShowButtonCounts(int dialog, unsigned int count, unsigned int sites, int countId, int sitesId)
{
    char text[52];

    sprintf(text, "%u", count);
    g_pGuiEngine->SetText(dialog, countId, text);
    sprintf(text, "+%u", sites);
    g_pGuiEngine->SetText(dialog, sitesId, text);
    g_pGuiEngine->SetControlVisibility(dialog, sitesId, (int)sites > 0);
}

// 0x00554920, 0x00555CA0, 0x00557C60, 0x0055A4B0, 0x00559150: the sector
// button and the labels of the page's buildings.
void UpdatePageLabels(int page)
{
    if (g_pGuiEngine == NULL || page < 0 || page >= kBuildPages)
        return;
    const SBuildDialog &dialog = kBuildDialogs[page];

    gUpdating = true;
    g_pGuiEngine->SelectControl(dialog.dialog, dialog.sectorButton, !gBuildPage.sector);
    for (int i = 0; i < kBuildButtons; ++i) {
        const SBuildButton &button = gBuildPage.button[i];

        for (const SBuildControl *control = dialog.controls; control->control != 0; ++control)
            if (control->type == button.type) {
                ShowButtonCounts(dialog.dialog, button.count, button.sites, control->count, control->sites);
                break;
            }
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

// The build dialogs' callbacks (0x00554B10 and the others), the parts
// they share: the labels at the start, the sounds, a building's button
// pressed (event 0x1B5 with its type: placing it) or let go (0x191), the
// other click (event 7: 0x1E6 with 0x10001, else 0x1B6). Not yet: the
// hover counters (event 5) of pages 1-4, the tooltips (8, 9), the sector
// button (0x18A and the like), dialog 0xC's 0x224 (event 0x1CA).
bool BuildDialogEvent(int page, int event, int control, int value)
{
    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    case 0:
        UpdatePageLabels(page);
        if (page == 0)
            UpdateCounters(-1, true);
        break;
    case 6:
        if (page == 0)
            UpdateCounters(-1, true);
        break;
    case 1:
        PlayGuiSound((control >> 16) & 1);
        break;
    case 3:
    case 7:
        for (const SBuildControl *button = kBuildDialogs[page].controls; button->control != 0; ++button) {
            if (button->control != (control & 0xFFFF))
                continue;
            if (event == 7)
                Send(value == 0x10001 ? 0x1E6 : 0x1B6, 0, (unsigned int)button->type);
            else if ((control >> 16) & 1)
                Send(0x1B5, 0, (unsigned int)button->type);
            else
                Send(0x191, 0, 0);
            break;
        }
        break;
    }
    return true;
}

bool BuildDialog1Callback(int event, int control, int value)  // 0x00555F30, dialog 0xB
{
    return BuildDialogEvent(1, event, control, value);
}

bool BuildDialog2Callback(int event, int control, int value)  // 0x00557E30, dialog 0xA
{
    return BuildDialogEvent(2, event, control, value);
}

bool BuildDialog3Callback(int event, int control, int value)  // 0x0055A680, dialog 0xC
{
    return BuildDialogEvent(3, event, control, value);
}

bool BuildDialog4Callback(int event, int control, int value)  // 0x00559330, dialog 0xD
{
    return BuildDialogEvent(4, event, control, value);
}

GuiDialogCallback BuildDialogCallback(int page)
{
    switch (page) {
    case 1: return BuildDialog1Callback;
    case 2: return BuildDialog2Callback;
    case 3: return BuildDialog3Callback;
    case 4: return BuildDialog4Callback;
    }
    return BuildMenuCallback;
}

// 0x0056DB80's page contents: the building types of each page; the
// tribes' own buildings on pages 1, 2 and 4.
void SetPageTypes(int page)
{
    static const int kTypes[kBuildPages][kBuildButtons] = {
        {3, 2, 4, 1, 0x28, 0x29, 0x2A, 0xE, 0, 0},
        {0xB, 0xC, 9, 10, 8, 6, 7, 5, 0, 0},
        {0xF, 0x14, 0x11, 0x10, 0x12, 0x13, 0x15, 0x16, 0, 0},
        {0x22, 0x21, 0xD, 0x20, 0x1F, 0x1E, 0x2B, 0x2C, 0, 0},
        {0x18, 0x2E, 0x2F, 0x2D, 0x30, 0x1B, 0x17, 0, 0, 0},
    };
    int tribe = PlayerTribe(g_nLocalPlayer);

    gBuildPage.page = (signed char)page;
    gBuildPage.kind = kBuildPageKind;
    for (int i = 0; i < kBuildButtons; ++i)
        gBuildPage.button[i].type = kTypes[page][i];
    switch (page) {
    case 1:
        gBuildPage.button[8].type = tribe == 1 ? 0x26 : tribe == 2 ? 0x24 : tribe == 4 ? 0x52 : 0x23;
        gBuildPage.button[9].type = tribe == 1 ? 0x27 : tribe == 2 ? 0x25 : tribe == 4 ? 0x51 : 0;
        break;
    case 2:
        if (tribe == 1)
            gBuildPage.button[8].type = 0x19;
        break;
    case 4:
        if (tribe != 1)
            gBuildPage.button[9].type = 0x1C;
        break;
    }
}

}  // namespace

// The build menu at the start (the GUI manager's event 0x27 opens dialog
// 9). Port: after dialog 3's start (its selection of page 0x218 runs the
// page click), the basic page's numbers once more (0x25C) and counted as
// the open page; the original's +0x1C stays -1. A variant that only reset
// +0x1C to -1 placed Tutorial 5's tower later (not explained yet).
void ShowBasicBuildPage()
{
    gBuildPage.sector = false;
    SetPageTypes(0);
    gBuildDialog = kBuildMenu;
    FillBuildPage(gBuildPage, true, false);
}

// 0x0056DB80 (dialog 3): the page buttons 0x218-0x21C. A new page: the
// input state machine's selection and placement end (0x1CC, 0x192), the
// object dialog closes (0x260), and the page goes to the logic for its
// numbers (0x1AC), which answers with 0x25A to the GUI manager. Not yet:
// the tooltips (8, 9).
bool BuildPagesCallback(int event, int control, int)
{
    static const int kPageOf[kBuildPages] = {0, 2, 1, 3, 4};  // 0x218-0x21C

    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    case 0:
        g_pGuiEngine->SelectControl(kPageDialog, kCtrlFirstPage, true);
        break;
    case 1:
        PlayGuiSound((control >> 16) & 1);
        break;
    case 3: {
        int index = (control & 0xFFFF) - kCtrlFirstPage;

        if (index < 0 || index >= kBuildPages)
            break;
        int page = kPageOf[index];
        if (gBuildDialog == kBuildDialogs[page].dialog)
            return true;
        Send(0x1CC, 0, 0);
        Send(0x260, 0, 0);
        PlayGuiSound(2);
        SetPageTypes(page);
        Send(0x192, 0, 0);
        Send(0x1AC, 0, (unsigned int)&gBuildPage);
        break;
    }
    }
    return true;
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
    case 0x259:
        // The build buttons let go.
        if (gBuildDialog >= kBuildMenu && gBuildDialog <= 0xD && g_pGuiEngine != NULL) {
            for (int page = 0; page < kBuildPages; ++page)
                if (kBuildDialogs[page].dialog == gBuildDialog)
                    g_pGuiEngine->ResetRadioGroup(gBuildDialog, kBuildDialogs[page].radioGroup);
            return true;
        }
        break;
    case 0x25A: {
        // 0x00560D90, a build page (kind 0x1C): its dialog instead of the
        // open one. Not yet: the other kinds (the object dialogs).
        const SBuildPage *page = (const SBuildPage *)event.m_event.position;

        if (page == NULL || g_pGuiEngine == NULL)
            return true;
        if (page->kind != kBuildPageKind || page->page < 0 || page->page >= kBuildPages) {
            S4Log("unported: GUI manager event 0x25A kind %d (0x00560D90)", page->kind);
            return true;
        }
        if (gBuildDialog != -1)
            g_pGuiEngine->CloseDialog(gBuildDialog);
        gBuildDialog = kBuildDialogs[page->page].dialog;
        g_pGuiEngine->OpenDialog(gBuildDialog, BuildDialogCallback(page->page));
        return true;
    }
    case 0x25C:
        // 0x005618F0: the open page's numbers again.
        if (gBuildDialog != -1)
            UpdatePageLabels(gBuildPage.page);
        return true;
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

// 0x004BC040, so far the text window's lines (0x275, 0x276) and the
// build menu (0x192, 0x1AC, 0x1B5, 0x25A). Not yet: the build menu's
// other events (0x1AD-0x1CB), the selection and command events (9, 0xB,
// 0x14, 0x6A, 0x193-0x1A3, 0x25D, 0x1389, 0x138B) with their script
// events. Never takes the event.
bool CScriptEventsHandle::OnEvent(CEvn_Event &event)
{
    if (g_pScriptManager == NULL)
        return false;
    switch (event.m_event.type) {
    case 0x1AC:
        // A build page asked for: gActiveMenu 0xD60 + its page.
        g_pScriptManager->SetGlobal("gActiveMenu", 0xD60 + gBuildPage.page);
        break;
    case 0x192:
    case 0x25A:
        if (g_pScriptManager->Wants(kScriptCommand))
            g_pScriptManager->SendEvent(kScriptCommand, 0);
        break;
    case 0x1B5:
        // A building chosen for placing: DRAG_BUILDING with its type.
        if (g_pScriptManager->Wants(kScriptDragBuilding))
            g_pScriptManager->SendEvent(kScriptDragBuilding, (int)event.m_event.position);
        break;
    case 0x275:
        if (g_pScriptManager->Wants(kScriptCommand))
            g_pScriptManager->SendEvent(kScriptCommand, kCtrlTextLine1);
        break;
    case 0x276:
        if (g_pScriptManager->Wants(kScriptCommand))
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

// 0x00554B10
bool BuildMenuCallback(int event, int control, int value)
{
    return BuildDialogEvent(0, event, control, value);
}
