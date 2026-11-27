// S4_Main.exe: the game GUI's dialog callbacks, see GameGui.h. So far the
// start of the build menu (dialog 9): the selected page button, the
// buildings' counters of the basic page and the three goods counters.

#include <stdio.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "ExeData.h"
#include "GfxEngine/GfxEngine.h"
#include "GuiEngine2/GuiEngine.h"
#include "Gui/GameGui.h"
#include "StringEngineEx.h"
#include "EventEngine/EventEngine.h"
#include "Main/GameState.h"
#include "Script/GameScriptManager.h"
#include "MapObjects/Building/Building.h"
#include "Economy/EcoSector.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Vehicle/Vehicle.h"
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
SEyeCatcherBar gEyeCatcherBar;         // 0x007943E0
int gBuildDialog = -1;                 // the GUI manager's +0x1C: the open build or object dialog
int gSideDialog = -1;                  // +0x20: the open bar beside the panel (0x34 the eye catchers)
int gTabDialog = -1;                   // +0x28: the main panel's tab dialog (3 the build pages)
int gMarkerDialog = -1;                // +0x48: the tutorial's yellow arrow (dialog 0x39)
bool gMarkerOut;                       // 0x00A30E2E: the arrow moved out (up and left)
int gMarkerWait = 3;                   // 0x0066197C: timer events to its next step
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

// 0x0055A680's button 0x224 (the town page): pressed, the eye catcher bar
// with types 0x40-0x4B goes to the input state machine (0x1CA); let go,
// the selection and the bar end (0x1CC, 0x260, 0x191).
void EyeCatcherButton(int control)
{
    if (((control >> 16) & 1) == 0) {
        Send(0x1CC, 0, 0);
        Send(0x260, 0, 0);
        Send(0x191, 0, 0);
        return;
    }
    gEyeCatcherBar.kind = kEyeCatcherBarKind;
    for (int i = 0; i < kEyeCatcherButtons; ++i)
        gEyeCatcherBar.button[i].type = 0x40 + i;
    Send(0x1CA, 0, (unsigned int)&gEyeCatcherBar);
}

// The build dialogs' callbacks (0x00554B10 and the others), the parts
// they share: the labels at the start, the sounds, a building's button
// pressed (event 0x1B5 with its type: placing it) or let go (0x191), the
// other click (event 7: 0x1E6 with 0x10001, else 0x1B6). Not yet: the
// hover counters (event 5) of pages 1-4, the tooltips (8, 9), the sector
// button (0x18A and the like).
bool BuildDialogEvent(int page, int event, int control, int value)
{
    if (g_pEventEngine == NULL)
        return false;
    if (page == 3 && event == 3 && (control & 0xFFFF) == 0x224) {
        EyeCatcherButton(control);
        return true;
    }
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

// The eye catcher bar (dialog 0x34): its buttons with their types and
// labels (0x0054E250's jump tables, 0x0054E140), and the bar's three
// goods counters (0x0054E080).
enum { kEyeCatcherDialog = 0x34, kCtrlEyeCatcherCounter = 0x2BE, kCtrlEyeCatcherGroup = 0x2A0 };
const SBuildControl kEyeCatcherControls[] = {
    {0x2A4, 0x40, 0x2A5, 0x2AE}, {0x2A0, 0x41, 0x2A3, 0x2AD}, {0x2A6, 0x42, 0x2A1, 0x2AC},
    {0x2B7, 0x43, 0x2B5, 0x2B6}, {0x2A2, 0x44, 0x2AB, 0x2B1}, {0x2A7, 0x45, 0x2A9, 0x2AF},
    {0x2A8, 0x46, 0x2AA, 0x2B0}, {0x2B2, 0x47, 0x2B3, 0x2B4}, {0x2BA, 0x48, 0x2B8, 0x2B9},
    {0x2C1, 0x49, 0x2C4, 0x2C5}, {0x2C2, 0x4A, 0x2C6, 0x2C7}, {0x2C3, 0x4B, 0x2C8, 0x2C9},
    {0, 0, 0, 0}};

const SBuildControl *EyeCatcherControl(int control)
{
    for (const SBuildControl *button = kEyeCatcherControls; button->control != 0; ++button)
        if (button->control == control)
            return button;
    return NULL;
}

// 0x0054E080: the counters of the bar's entry index, or 0.
void UpdateEyeCatcherCounters(int index, bool none)
{
    char text[52];

    for (int i = 0; i < 3; ++i) {
        int count = none || index < 0 || index >= kEyeCatcherButtons ? 0
                    : (signed char)gEyeCatcherBar.button[index].costs[i];

        sprintf(text, "%u", (unsigned int)count);
        g_pGuiEngine->SetText(kEyeCatcherDialog, kCtrlEyeCatcherCounter + i, text);
    }
}

// 0x0054E140 (0x0054DFF0 per entry)
void UpdateEyeCatcherLabels()
{
    for (int i = 0; i < kEyeCatcherButtons; ++i) {
        const SBuildButton &entry = gEyeCatcherBar.button[i];

        for (const SBuildControl *button = kEyeCatcherControls; button->control != 0; ++button)
            if (button->type == entry.type) {
                ShowButtonCounts(kEyeCatcherDialog, entry.count, entry.sites, button->count, button->sites);
                break;
            }
    }
}

// 0x0054E250 (dialog 0x34): the labels and counters, the sounds, the
// counters of the entry under the pointer (5), an eye catcher's button
// pressed (0x1B5, placing it) or let go (0x191), the other click (7:
// 0x1B6). Not yet: the tooltips (8, 9).
bool EyeCatcherBarCallback(int event, int control, int)
{
    if (g_pEventEngine == NULL)
        return false;
    const SBuildControl *button = EyeCatcherControl(control & 0xFFFF);

    switch (event) {
    case 0:
        UpdateEyeCatcherLabels();
        UpdateEyeCatcherCounters(-1, true);
        break;
    case 6:
        UpdateEyeCatcherCounters(-1, true);
        break;
    case 1:
        PlayGuiSound((control >> 16) & 1);
        break;
    case 3:
        if (button == NULL)
            break;
        if ((control >> 16) & 1)
            Send(0x1B5, 0, (unsigned int)button->type);
        else
            Send(0x191, 0, 0);
        break;
    case 5:
        UpdateEyeCatcherCounters(button != NULL ? button->type - 0x40 : -1, button == NULL);
        break;
    case 7:
        if (button != NULL)
            Send(0x1B6, 0, (unsigned int)button->type);
        break;
    }
    return true;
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
    gTabDialog = kPageDialog;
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

namespace {

// The selected military building's window (dialog 0x10) and the
// demolish question (dialog 0x2B).
enum { kMilitaryDialog = 0x10, kDemolishDialog = 0x2B, kCtrlBuildTab = 0x25E, kCtrlFigureTab = 0x25F };

// 0x005FA3E4 / 0x005FA434: per soldier entry its picture button and its
// health bar, top places and ground places.
const short kTopSoldierControls[kMilitaryWindowSoldiers][2] = {
    {0x3E9, 0x3D3}, {0x3EA, 0x3D4}, {0x3EB, 0x3D5}, {0x3EC, 0x3D6}, {0x3ED, 0x3D7},
    {0x3EE, 0x3D8}, {0x3EF, 0x3D9}, {0x3F0, 0x3DA}, {0x3F1, 0x3DB}, {0x3F2, 0x3DC}};
const short kGroundSoldierControls[kMilitaryWindowSoldiers][2] = {
    {0x3F3, 0x3DD}, {0x3F4, 0x3DE}, {0x3F5, 0x3DF}, {0x3F6, 0x3E0}, {0x3F7, 0x3E1},
    {0x3F8, 0x3E2}, {0x3F9, 0x3E3}, {0x3FA, 0x3E4}, {0x3FB, 0x3E5}, {0x3FC, 0x3E6}};

// 0x005FA000 (200 bytes per tribe, 0x14 per kind): a soldier kind's
// pictures (normal, pressed) and tooltips. Kinds: settler types 0x1D-0x22
// (swordsmen and bowmen 1-3), 0x26/0x29, 0x27/0x2A, 0x28/0x2B (the tribes'
// special soldiers 1-3) and 0x2C.
struct SSoldierPicture {
    short image, pressed, tooltip, tooltip2;
};
const SSoldierPicture kSoldierPictures[5][10] = {
    {{0x280, 0x27F, 0x547, 0x548}, {0x27D, 0x28C, 0x549, 0x54A}, {0x27B, 0x27C, 0x54B, 0x54C},
     {0x284, 0x285, 0x535, 0x536}, {0x283, 0x282, 0x537, 0x538}, {0x287, 0x281, 0x539, 0x53A},
     {0x27A, 0x288, 0x53D, 0x53E}, {0x28D, 0x27E, 0x53F, 0x540}, {0x28B, 0x28A, 0x541, 0x542},
     {0x289, 0x286, 0x545, 0x546}},
    {{0x28D, 0x28E, 0x547, 0x548}, {0x28B, 0x28C, 0x549, 0x54A}, {0x29C, 0x28A, 0x54B, 0x54C},
     {0x29B, 0x289, 0x535, 0x536}, {0x299, 0x29A, 0x537, 0x538}, {0x297, 0x298, 0x539, 0x53A},
     {0x293, 0x294, 0x529, 0x52A}, {0x291, 0x292, 0x52B, 0x52C}, {0x28F, 0x290, 0x52D, 0x52E},
     {0x295, 0x296, 0x545, 0x546}},
    {{0x28D, 0x28E, 0x547, 0x548}, {0x28B, 0x28C, 0x549, 0x54A}, {0x29C, 0x28A, 0x54B, 0x54C},
     {0x29B, 0x289, 0x535, 0x536}, {0x299, 0x29A, 0x537, 0x538}, {0x297, 0x298, 0x539, 0x53A},
     {0x293, 0x294, 0x52F, 0x530}, {0x291, 0x292, 0x531, 0x532}, {0x28F, 0x290, 0x533, 0x534},
     {0x295, 0x296, 0x545, 0x546}},
    {},
    {{0x2E3, 0x2E2, 0x547, 0x548}, {0x2E6, 0x2E5, 0x549, 0x54A}, {0x2E9, 0x2E8, 0x54B, 0x54C},
     {0x285, 0x284, 0x535, 0x536}, {0x288, 0x287, 0x537, 0x538}, {0x28B, 0x28A, 0x539, 0x53A},
     {0x2D6, 0x2D5, 0xF4, 0xF5}, {0x2D9, 0x2D8, 0xF6, 0xF7}, {0x2DC, 0x2DB, 0xF8, 0xF9},
     {0x2B2, 0x2B1, 0x545, 0x546}}};

int SoldierPictureKind(int type)
{
    if (type >= 0x1D && type <= 0x22)
        return type - 0x1D;
    switch (type) {
    case 0x26: case 0x29: return 6;
    case 0x27: case 0x2A: return 7;
    case 0x28: case 0x2B: return 8;
    case 0x2C: return 9;
    }
    return -1;
}

// 0x005706B0 / 0x00571A90 (their switches over the 0x52 types), the types
// with a window in the port so far: the name's text and the picture per
// tribe (Romans and the Dark Tribe, Vikings, Mayas, Trojans).
struct SBuildingPicture {
    short type, name, pictures[4];
};
const SBuildingPicture kBuildingPictures[] = {
    {0x0F, 0x414, {0x395, 0x38A, 0x395, 0x399}},  // iron mine
    {0x10, 0x406, {0x37B, 0x370, 0x37A, 0x38D}},  // gold mine
    {0x11, 0x3B2, {0x380, 0x375, 0x37F, 0x385}},  // coal mine
    {0x13, 0x408, {0x38D, 0x382, 0x38B, 0x3B4}},  // gold smelter
    {0x14, 0x416, {0x38C, 0x381, 0x38A, 0x3D3}},  // iron smelter
    {0x15, 0x43C, {0x389, 0x37E, 0x39A, 0x3C0}},  // toolsmith
    {0x16, 0x448, {0x384, 0x36A, 0x396, 0x3C8}},  // weaponsmith
    {0x17, 0x444, {0x387, 0x36F, 0x399, 0x3C4}},  // vehicle hall
    {0x2E, 0x442, {0x37E, 0x368, 0x374, 0x391}},  // small tower
    {0x2F, 0x43E, {0x397, 0x38C, 0x393, 0x38F}},  // big tower
    {0x30, 0x3AE, {0x398, 0x38D, 0x397, 0x383}},  // castle
    {0, 0, {0, 0, 0, 0}}};

const SBuildingPicture *FindBuildingPicture(int type)
{
    for (const SBuildingPicture *entry = kBuildingPictures; entry->type != 0; ++entry)
        if (entry->type == type)
            return entry;
    return NULL;
}

// 0x005706B0: a building's picture for the tribe. Port: 0 for the types
// not in the table yet.
int BuildingPicture(int tribe, int type)
{
    const SBuildingPicture *entry = FindBuildingPicture(type);

    if (entry == NULL)
        return 0;
    int column = tribe == 1 ? 1 : tribe == 2 ? 2 : tribe == 4 ? 3 : 0;
    return entry->pictures[column];
}

// 0x00571A90: a building's name.
const char *BuildingName(int type)
{
    const SBuildingPicture *entry = FindBuildingPicture(type);

    return entry != NULL && g_pStringEngine != NULL ? g_pStringEngine->GetString(entry->name) : "";
}

// The goods' GUI entries (0x005FAE30, S4ExeData "goodsgui"): field 0 the
// picture (0x00572190), 3 and 4 the tooltip's texts; 0 without the table.
int GoodGui(int good, int field)
{
    unsigned int size;
    const unsigned char *table = GetExeTable("goodsgui", &size);

    if (table == NULL || good < 0 || (unsigned int)(good * 20 + field * 4 + 4) > size)
        return 0;
    return (int)S4ReadLE32(table + good * 20 + field * 4);
}

const SMilitaryWindow *gMilitaryWindow;
int gWindowTribe;                      // 0x00A094E0: the local player's tribe

// 0x00528AC0's soldier entry: 0xFE a place wanted (picture 0x9E), 0xFF a
// soldier called (0x9F), else the soldier's picture and tooltip.
void ShowSoldierEntry(const short *controls, const unsigned char *entry)
{
    int type = entry[0];

    if (type == 0xFE || type == 0xFF) {
        g_pGuiEngine->SetImages(kMilitaryDialog, controls[0], type == 0xFE ? 0x9E : 0x9F, 0);
    } else if (type > 0 && type < 0x80) {
        int kind = SoldierPictureKind(type);
        if (kind >= 0 && gWindowTribe >= 0 && gWindowTribe < 5) {
            const SSoldierPicture &picture = kSoldierPictures[gWindowTribe][kind];
            g_pGuiEngine->SetImages(kMilitaryDialog, controls[0], picture.image, picture.pressed);
            g_pGuiEngine->SetTooltipID(kMilitaryDialog, controls[0], picture.tooltip, picture.tooltip2);
        }
    }
    g_pGuiEngine->SetSliderPosition(kMilitaryDialog, controls[1], (signed char)entry[1]);
    g_pGuiEngine->SetControlVisibility(kMilitaryDialog, controls[0], type != 0);
    g_pGuiEngine->SetControlVisibility(kMilitaryDialog, controls[1], type != 0 && type < 0x80);
}

// 0x00528AC0: the window from the building's data (0x00794250): the
// picture, the name, the counts (finished, "+n" sites), the work button
// (0x3CC, shown with +0x0B, pressed when not working) and the soldiers.
void FillMilitaryWindow()
{
    const SMilitaryWindow *window = gMilitaryWindow;
    char text[52];

    if (g_pGuiEngine == NULL || window == NULL)
        return;
    g_pGuiEngine->SetImages(kMilitaryDialog, 0x3D0, BuildingPicture(gWindowTribe, window->type), 0);
    g_pGuiEngine->SetText(kMilitaryDialog, 0x3CD, BuildingName(window->type));
    sprintf(text, "%u", (unsigned int)window->finished);
    g_pGuiEngine->SetText(kMilitaryDialog, 0x3CE, text);
    if ((signed char)window->sites > 0) {
        sprintf(text, "+%u", (unsigned int)window->sites);
        g_pGuiEngine->SetText(kMilitaryDialog, 0x3CF, text);
        g_pGuiEngine->SetControlVisibility(kMilitaryDialog, 0x3CF, true);
    } else {
        g_pGuiEngine->SetControlVisibility(kMilitaryDialog, 0x3CF, false);
    }
    g_pGuiEngine->SelectControl(kMilitaryDialog, 0x3CC, !window->working);
    g_pGuiEngine->SetControlVisibility(kMilitaryDialog, 0x3CC, window->unknown0B != 0);
    for (int i = 0; i < kMilitaryWindowSoldiers; ++i) {
        ShowSoldierEntry(kTopSoldierControls[i], window->top[i]);
        ShowSoldierEntry(kGroundSoldierControls[i], window->ground[i]);
    }
}

// 0x00529560 (dialog 0x10): the next building of the type (0x3CA, event
// 0x198), the bomb (0x3CB, 0x194), work on/off (0x3CC, 0x196), the
// soldiers out (999 0x1BB, 1000 0x1BC -1; 0x3E9-0x3F2 top and 0x3F3-
// 0x3F7 ground ones 0x1BC). Not yet: the tooltips (8, 9).
bool MilitaryWindowCallback(int event, int control, int)
{
    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    case 0:
        gWindowTribe = PlayerTribe(g_nLocalPlayer);
        FillMilitaryWindow();
        break;
    case 1:
        PlayGuiSound((control >> 16) & 1);
        break;
    case 3: {
        int id = control & 0xFFFF;

        if (id == 0x3CA) {
            Send(0x198, 0, 0);
        } else if (id == 0x3CB) {
            Send(0x194, 0, 0);
        } else if (id == 0x3CC) {
            Send(0x196, 0, (control >> 16) & 1 ? 0 : 1);
        } else if (id == 999) {
            Send(0x1BB, 0, 0xFFFFFFFF);
        } else if (id == 1000) {
            Send(0x1BC, 0, 0xFFFFFFFF);
        } else if (id >= 0x3E9 && id <= 0x3F2) {
            Send(0x1BC, 1, (unsigned int)(id - 0x3E9));
        } else if (id >= 0x3F3 && id <= 0x3F7) {
            Send(0x1BC, 0, (unsigned int)(id - 0x3F3));
        } else if (id >= 0x3F8 && id <= 0x3FC) {
            S4Log("unported: military window control 0x%X (0x00529560)", id);
        } else {
            break;
        }
        PlayGuiSound(2);
        break;
    }
    }
    return true;
}

const SDemolishQuestion *gDemolishQuestion;

// 0x0052F840 (dialog 0x2B): the question's text (0x706: 0x7B3, or 0x9F6
// for the last military building) and title (0x704: 0x58D) at the start
// (0x0052F7C0); thumb up (0x707) and down (0x708) answer with 0x195.
// Not yet: the tooltips (8, 9).
bool DemolishQuestionCallback(int event, int control, int)
{
    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    case 0:
        if (g_pStringEngine != NULL && g_pGuiEngine != NULL) {
            bool last = gDemolishQuestion != NULL && gDemolishQuestion->lastMilitary == 1;
            g_pGuiEngine->SetText(kDemolishDialog, 0x706, g_pStringEngine->GetString(last ? 0x9F6 : 0x7B3));
            g_pGuiEngine->SetText(kDemolishDialog, 0x704, g_pStringEngine->GetString(0x58D));
        }
        break;
    case 1:
        PlayGuiSound((control >> 16) & 1);
        break;
    case 3:
        if ((control & 0xFFFF) == 0x707)
            Send(0x195, 1, 0);
        else if ((control & 0xFFFF) == 0x708)
            Send(0x195, 0, 0);
        else
            break;
        PlayGuiSound(2);
        break;
    }
    return true;
}

// A production building's window (dialog 0x13) and the smiths' bars
// (dialogs 0x2F tools, 0x2E weapons).
enum { kResourceDialog = 0x13, kToolDialog = 0x2F, kWeaponDialog = 0x2E };
const SResourceWindow *gResourceWindow;
bool gResourceFilling;                 // 0x00A094F0: the window being filled
// 0x005FB18C / 0x005FB1B4: per pile entry its count text and its picture.
const short kInputPileControls[kResourceWindowPiles][2] = {
    {0x468, 0x45D}, {0x469, 0x45E}, {0x46E, 0x46B}, {0x46F, 0x46C}, {0x470, 0x46D}};
const short kOutputPileControls[kResourceWindowPiles][2] = {
    {0x45F, 0x454}, {0x460, 0x455}, {0x450, 0x44F}, {0x461, 0x456}, {0x462, 0x457}};

void ShowPileEntries(const unsigned char (*entries)[2], const short (*controls)[2], int count = kResourceWindowPiles,
                     int dialog = kResourceDialog)
{
    char text[52];

    for (int i = 0; i < count; ++i) {
        int good = (signed char)entries[i][0], count = (signed char)entries[i][1];
        bool shown = good > 0;

        if (shown) {
            sprintf(text, "%u", (unsigned int)(count < 0 ? -count : count));
            g_pGuiEngine->SetText(dialog, controls[i][0], text);
            g_pGuiEngine->SetImages(dialog, controls[i][1], GoodGui(good, 0), 0);
            g_pGuiEngine->SetTooltipID(dialog, controls[i][1], GoodGui(good, 3), GoodGui(good, 4));
        }
        g_pGuiEngine->SetControlVisibility(dialog, controls[i][0], shown);
        g_pGuiEngine->SetControlVisibility(dialog, controls[i][1], shown);
        if (shown)
            g_pGuiEngine->SetFontTemplate(dialog, controls[i][0], count >= 0 ? 1 : 2);
    }
}

// 0x0052B670. Not yet: the sidebar button pressed again after a refresh
// (0x00A094F1).
void FillResourceWindow()
{
    const SResourceWindow *window = gResourceWindow;
    char text[52];

    if (g_pGuiEngine == NULL || window == NULL)
        return;
    gResourceFilling = true;
    g_pGuiEngine->SetImages(kResourceDialog, 0x452, BuildingPicture(window->tribe, window->type), 0);
    g_pGuiEngine->SetText(kResourceDialog, 0x44C, BuildingName(window->type));
    sprintf(text, "%u", (unsigned int)window->finished);
    g_pGuiEngine->SetText(kResourceDialog, 0x44D, text);
    if ((signed char)window->sites > 0) {
        sprintf(text, "+%u", (unsigned int)window->sites);
        g_pGuiEngine->SetText(kResourceDialog, 0x44E, text);
    }
    g_pGuiEngine->SetControlVisibility(kResourceDialog, 0x44E, (signed char)window->sites > 0);
    g_pGuiEngine->SetControlVisibility(kResourceDialog, 0x453, window->flag);
    if (window->slider != 0xFF)
        g_pGuiEngine->SetSliderPosition(kResourceDialog, 0x471, (signed char)window->slider);
    g_pGuiEngine->SetControlVisibility(kResourceDialog, 0x471, window->slider != 0xFF);
    g_pGuiEngine->SelectControl(kResourceDialog, 0x44B, !window->working);
    g_pGuiEngine->SetControlVisibility(kResourceDialog, 0x44B, window->stop != 0);
    ShowPileEntries(window->inputs, kInputPileControls);
    ShowPileEntries(window->outputs, kOutputPileControls);
    g_pGuiEngine->SetControlVisibility(kResourceDialog, 0x472, window->type == 0x15 || window->type == 0x16);
    gResourceFilling = false;
}

// 0x0052BAA0 (dialog 0x13): the next building (0x449, event 0x198), the
// bomb (0x44A, 0x194), work on/off (0x44B, 0x196), the smiths' bar
// (0x472: 0x1C4 tools, 0x1C5 weapons; let go 0x1CC and 0x260). Not yet:
// the tooltips (8, 9).
bool ResourceWindowCallback(int event, int control, int)
{
    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    case 0:
        gResourceFilling = false;
        FillResourceWindow();
        break;
    case 1:
        PlayGuiSound((control >> 16) & 1);
        break;
    case 3: {
        int id = control & 0xFFFF;
        bool pressed = ((control >> 16) & 1) != 0;

        if (id == 0x449) {
            Send(0x198, 0, 0);
        } else if (id == 0x44A) {
            Send(0x194, 0, 0);
        } else if (id == 0x44B && !gResourceFilling) {
            Send(0x196, 0, pressed ? 0 : 1);
        } else if (id == 0x472 && !gResourceFilling && gResourceWindow != NULL) {
            if (!pressed) {
                Send(0x1CC, 0, 0);
                Send(0x260, 0, 0);
            } else if (gResourceWindow->type == 0x15) {
                Send(0x1C4, 0, 0);
            } else if (gResourceWindow->type == 0x16) {
                Send(0x1C5, 0, 0);
            }
        } else {
            break;
        }
        PlayGuiSound(2);
        break;
    }
    }
    return true;
}

// A storage's window (dialog 0x17, 0x0052E060 / 0x0052E300) and its side
// bar (dialog 0x32, 0x0054B260 / 0x0054B200 / 0x0054B4E0).
enum { kStorageDialog = 0x17, kStorageBarDialog = 0x32 };
const SStorageWindow *gStorageWindow;
bool gStorageFilling;                  // 0x00A09508
// 0x005FC368: per pile entry its count text and its picture.
const short kStoragePileControls[kStorageWindowPiles][2] = {
    {0x653, 0x64F}, {0x654, 0x650}, {0x64C, 0x64B}, {0x655, 0x651}, {0x656, 0x652},
    {0x65D, 0x658}, {0x65E, 0x659}, {0x65F, 0x65A}, {0x660, 0x65B}, {0x661, 0x65C}};

// 0x0052E060. Not yet: the side bar button pressed again (0x00A0950B).
void FillStorageWindow()
{
    const SStorageWindow *window = gStorageWindow;
    char text[52];

    if (g_pGuiEngine == NULL || window == NULL)
        return;
    gStorageFilling = true;
    g_pGuiEngine->SetImages(kStorageDialog, 0x64E, BuildingPicture(window->tribe, window->type), 0);
    g_pGuiEngine->SetText(kStorageDialog, 0x648, BuildingName(window->type));
    sprintf(text, "%u", (unsigned int)window->finished);
    g_pGuiEngine->SetText(kStorageDialog, 0x649, text);
    if ((signed char)window->sites > 0) {
        sprintf(text, "+%u", (unsigned int)window->sites);
        g_pGuiEngine->SetText(kStorageDialog, 0x64A, text);
    }
    g_pGuiEngine->SetControlVisibility(kStorageDialog, 0x64A, (signed char)window->sites > 0);
    g_pGuiEngine->SelectControl(kStorageDialog, 0x647, !window->working);
    g_pGuiEngine->SetControlVisibility(kStorageDialog, 0x647, window->stop != 0);
    ShowPileEntries(window->piles, kStoragePileControls, kStorageWindowPiles, kStorageDialog);
    gStorageFilling = false;
}

// 0x0052E300: the next building (0x645, event 0x198), the bomb (0x646,
// 0x194), work on/off (0x647, 0x196), the side bar (0x657: 0x1C9; let go
// 0x1CC and 0x260). Not yet: the tooltips (8, 9).
bool StorageWindowCallback(int event, int control, int)
{
    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    case 0:
        gStorageFilling = false;
        FillStorageWindow();
        break;
    case 1:
        PlayGuiSound((control >> 16) & 1);
        break;
    case 3: {
        int id = control & 0xFFFF;
        bool pressed = ((control >> 16) & 1) != 0;

        if (id == 0x645) {
            Send(0x198, 0, 0);
        } else if (id == 0x646) {
            Send(0x194, 0, 0);
        } else if (id == 0x647) {
            if (gStorageFilling)
                return true;
            Send(0x196, 0, pressed ? 0 : 1);
        } else if (id == 0x657) {
            if (pressed) {
                Send(0x1C9, 0, 0);
            } else {
                Send(0x1CC, 0, 0);
                Send(0x260, 0, 0);
            }
        } else {
            break;
        }
        PlayGuiSound(2);
        break;
    }
    }
    return true;
}

const SStorageBar *gStorageBar;
bool gStorageBarFilling;               // 0x00A17AA4
int gStorageBarTribe;                  // 0x00A17AA0

// 0x0054B260 / 0x0054B4E0: the side bar's button of good for the tribe,
// -1 none.
int StorageBarControl(int good, int tribe)
{
    static const short kCommon[][2] = {
        {0x16, 0xBD}, {7, 0xBE}, {0x20, 0xBF}, {0x15, 0xC0}, {0x14, 0xC1}, {0xF, 0xC2}, {0xE, 0xC3},
        {10, 0xC4}, {4, 0xC5}, {0x12, 0xC6}, {0x19, 0xC7}, {0x1B, 0xC8}, {0x1D, 0xC9}, {0x1F, 0xCA},
        {0x1C, 0xCB}, {0x22, 0xCC}, {8, 0xCD}, {3, 0xCE}, {0x21, 0xCF}, {9, 0xD1}, {0xB, 0xD2},
        {0x18, 0xD3}, {0xC, 0xD4}, {0x10, 0xD5}, {0x24, 0xD6}};
    // Romans (and the default), Mayans (2), Trojans (4); the Vikings' (1)
    // only 0xDB (good 5) so far.
    static const short kTribe0[][2] = {{2, 0xD0}, {0x25, 0xDA}};
    static const short kTribe1[][2] = {{5, 0xDB}};
    static const short kTribe2[][2] = {{6, 0xDB}, {0x11, 0xD0}, {0x23, 0xDA}, {1, 0xDC}};
    static const short kTribe4[][2] = {{0x26, 0xDB}, {0x28, 0xD0}, {0x29, 0xDA}, {0x2A, 0xDC}};

    for (size_t i = 0; i < sizeof(kCommon) / sizeof(kCommon[0]); ++i)
        if (kCommon[i][0] == good)
            return kCommon[i][1];
    const short (*list)[2] = tribe == 1 ? kTribe1 : tribe == 2 ? kTribe2 : tribe == 4 ? kTribe4 : kTribe0;
    size_t count = tribe == 1 ? 1 : tribe == 2 || tribe == 4 ? 4 : 2;

    for (size_t i = 0; i < count; ++i)
        if (list[i][0] == good)
            return list[i][1];
    return -1;
}

// 0x0054B200
void FillStorageBar()
{
    if (g_pGuiEngine == NULL || gStorageBar == NULL)
        return;
    gStorageBarFilling = true;
    for (int i = 0; i < 0x2B; ++i) {
        int id = StorageBarControl((signed char)gStorageBar->goods[i][0], gStorageBarTribe);

        if (id >= 0)
            g_pGuiEngine->SelectControl(kStorageBarDialog, id, gStorageBar->goods[i][1] != 0);
    }
    gStorageBarFilling = false;
}

// 0x0054B4E0 (dialog 0x32): a good's button sends event 0x1D4 with the good
// and its state. Not yet: the tooltips (8, 9).
bool StorageBarCallback(int event, int control, int)
{
    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    case 0:
        gStorageBarFilling = false;
        gStorageBarTribe = PlayerTribe(g_nLocalPlayer);
        FillStorageBar();
        break;
    case 1:
        PlayGuiSound((control >> 16) & 1);
        break;
    case 3: {
        if (gStorageBarFilling)
            return true;
        int id = control & 0xFFFF;

        for (int good = 1; good < 0x2B; ++good)
            if (StorageBarControl(good, gStorageBarTribe) == id) {
                Send(0x1D4, (unsigned int)good, (control >> 16) & 1);
                PlayGuiSound(2);
                break;
            }
        break;
    }
    }
    return true;
}

// 0x0054CDD0 / 0x00552FF0: an order's label in a bar: its number, "E"
// without end; hidden without an order.
void ShowOrder(int dialog, int id, int order)
{
    char text[52];

    if (order <= 0)
        strcpy(text, "0");
    else if (order >= 100)
        strcpy(text, "E");
    else
        sprintf(text, "%u", (unsigned int)order);
    g_pGuiEngine->SetText(dialog, id, text);
    g_pGuiEngine->SetControlVisibility(dialog, id, order > 0);
}

const SToolBar *gToolBar;
int gSelectedTool;                     // 0x00A17B54: the tool chosen, 0 none

// 0x0054CE70
void FillToolBar()
{
    const SToolBar *bar = gToolBar;

    if (g_pGuiEngine == NULL || bar == NULL)
        return;
    ShowOrder(kToolDialog, 0xEA, bar->hammer);
    ShowOrder(kToolDialog, 0xEB, bar->shovel);
    ShowOrder(kToolDialog, 0xEC, bar->axe);
    ShowOrder(kToolDialog, 0xED, bar->saw);
    ShowOrder(kToolDialog, 0xEE, bar->scythe);
    ShowOrder(kToolDialog, 0xEF, bar->pickaxe);
    ShowOrder(kToolDialog, 0xF0, bar->rod);
}

// 0x0054CF00 (dialog 0x2F): a tool chosen (0xE3-0xE9: axe, hammer,
// pickaxe, rod, scythe, shovel, saw; let go none), the chosen one's order
// (event 0x1CE with the good and the amount: 0xDD without end, 0xDE none,
// 0xDF/0xE0 +-5, 0xE1/0xE2 +-1). Not yet: the tooltips (8, 9).
bool ToolBarCallback(int event, int control, int)
{
    static const int kTools[7] = {4, 0x12, 0x19, 0x1B, 0x1D, 0x1F, 0x1C};
    static const int kAmounts[6] = {100, 0, 5, -5, 1, -1};

    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    case 0:
        gSelectedTool = 0;
        FillToolBar();
        g_pGuiEngine->SelectControl(kToolDialog, 0xE4, true);
        break;
    case 1:
        PlayGuiSound((control >> 16) & 1);
        break;
    case 3: {
        int id = control & 0xFFFF;

        if (id >= 0xE3 && id <= 0xE9)
            gSelectedTool = (control >> 16) & 1 ? kTools[id - 0xE3] : 0;
        else if (id >= 0xDD && id <= 0xE2 && gSelectedTool != 0)
            Send(0x1CE, (unsigned int)gSelectedTool, (unsigned int)kAmounts[id - 0xDD]);
        else if (id < 0xDD || id > 0xE2)
            break;
        PlayGuiSound(2);
        break;
    }
    }
    return true;
}

const SWeaponBar *gWeaponBar;
int gSelectedWeapon;                   // 0x00A1813C
bool gWeaponFilling;                   // 0x00A18140

// 0x005532D0's entries by good: the order's label, the percentage's
// slider and text, the selection button.
struct SWeaponControls {
    int good;
    short label, slider, percent, button;
};
const SWeaponControls kWeaponControls[] = {
    {0x22, 0x6ED, 0x6F7, 0x6FF, 0x6EF},  // sword
    {8, 0x6EE, 0x6F8, 0x700, 0x6F0},     // bow
    {3, 0x6EC, 0x6F9, 0x701, 0x6F1},     // armor
    {6, 0x6FD, 0x6FB, 0x702, 0x6FC},     // blowgun
    {5, 0xB61, 0x6FB, 0x702, 0xB60},     // battle axe
    {0x26, 0xB49, 0x6FB, 0x702, 0},
    {0, 0, 0, 0, 0}};

// 0x005532D0's start: the mode, per weapon its order, percentage slider
// (pictures 0x11F, 0x151) and text; the sword chosen. Not yet: the
// controls enabled by the mode (0x005530C0).
void FillWeaponBar()
{
    const SWeaponBar *bar = gWeaponBar;
    char text[52];

    if (g_pGuiEngine == NULL || bar == NULL)
        return;
    gWeaponFilling = true;
    g_pGuiEngine->SelectControl(kWeaponDialog, 0x6F2, !bar->percentages);
    for (int i = 0; i < kWeaponBarWeapons; ++i) {
        const SWeaponBar::SWeapon &weapon = bar->weapons[i];

        for (const SWeaponControls *entry = kWeaponControls; entry->good != 0; ++entry) {
            if (entry->good != weapon.good)
                continue;
            ShowOrder(kWeaponDialog, entry->label, weapon.order);
            g_pGuiEngine->SetImages(kWeaponDialog, entry->slider, 0x11F, 0x151);
            g_pGuiEngine->SetSliderPosition(kWeaponDialog, entry->slider, weapon.percent);
            sprintf(text, "%u%%", (unsigned int)weapon.percent);
            g_pGuiEngine->SetText(kWeaponDialog, entry->percent, text);
            break;
        }
    }
    gWeaponFilling = false;
    gSelectedWeapon = 0;
    g_pGuiEngine->SelectControl(kWeaponDialog, 0x6EF, true);
}

// 0x005530C0 (the refresh) as far as the port has it: the orders' labels.
// Not yet: the controls enabled by the mode.
void UpdateWeaponOrders()
{
    const SWeaponBar *bar = gWeaponBar;

    for (int i = 0; bar != NULL && i < kWeaponBarWeapons; ++i)
        for (const SWeaponControls *entry = kWeaponControls; entry->good != 0; ++entry)
            if (entry->good == bar->weapons[i].good) {
                ShowOrder(kWeaponDialog, entry->label, bar->weapons[i].order);
                break;
            }
}

// 0x005532D0 (dialog 0x2E): a weapon chosen (its button; let go none), its
// order (0x1CE like the tools': 0x6E6 without end, 0x6E7 none, 0x6E8/
// 0x6E9 +-5, 0x6EA/0x6EB +-1). Not yet: the mode (0x6F2) and the
// percentages (0x6F7-0x6FB, event 0x1CF), the tooltips (8, 9).
bool WeaponBarCallback(int event, int control, int)
{
    static const int kAmounts[6] = {100, 0, 5, -5, 1, -1};

    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    case 0:
        FillWeaponBar();
        break;
    case 1:
        PlayGuiSound((control >> 16) & 1);
        break;
    case 3: {
        int id = control & 0xFFFF;

        if (id >= 0x6E6 && id <= 0x6EB) {
            Send(0x1CE, (unsigned int)gSelectedWeapon, (unsigned int)kAmounts[id - 0x6E6]);
            PlayGuiSound(2);
            break;
        }
        for (const SWeaponControls *entry = kWeaponControls; entry->good != 0; ++entry) {
            if (entry->button == id && !gWeaponFilling) {
                gSelectedWeapon = (control >> 16) & 1 ? entry->good : 0;
                PlayGuiSound(2);
                return true;
            }
        }
        if (id == 0x6F2 || (id >= 0x6F7 && id <= 0x6FB))
            S4Log("unported: weapon bar control 0x%X (0x005532D0)", id);
        break;
    }
    }
    return true;
}

// The vehicles' GUI entries (S4ExeData "vehiclegui" 0x005FB2D8, "vehiclebar"
// 0x005FFF04, 0x14 bytes per tribe * 7 + type): the u32 at offset; 0
// without the table.
int VehicleGui(const char *table, int offset)
{
    unsigned int size;
    const unsigned char *data = GetExeTable(table, &size);

    if (data == NULL || offset < 0 || (unsigned int)(offset + 4) > size)
        return 0;
    return (int)S4ReadLE32(data + offset);
}

// The vehicle bar's button: image, pressed image, tooltip and its second
// text at the entry's +0, +4, +8, +0xC.
void ShowVehicleButton(int id, int tribe, int entry)
{
    int at = tribe * 0x8C + entry * 0x14;

    g_pGuiEngine->SetImages(0x33, id, VehicleGui("vehiclebar", at), VehicleGui("vehiclebar", at + 4));
    g_pGuiEngine->SetTooltipID(0x33, id, VehicleGui("vehiclebar", at + 8), VehicleGui("vehiclebar", at + 0xC));
}

// A workshop's window (dialog 0x18, 0x0052C0B0 / 0x0052C460).
enum { kWorkshopDialog = 0x18, kVehicleBarDialog = 0x33 };
const SWorkshopWindow *gWorkshopWindow;
bool gWorkshopFilling;                 // 0x00A094F4
// 0x005FB8F0: per pile entry its count text and its picture.
const short kWorkshopPileControls[kWorkshopWindowPiles][2] = {
    {0x561, 0x55D}, {0x562, 0x55E}, {0x55A, 0x559}, {0x563, 0x55F}, {0x564, 0x560}};

// 0x0052C0B0. Not yet: the side bar button pressed again (0x00A094F1).
void FillWorkshopWindow()
{
    const SWorkshopWindow *window = gWorkshopWindow;
    char text[52];

    if (g_pGuiEngine == NULL || window == NULL)
        return;
    gWorkshopFilling = true;
    g_pGuiEngine->SetImages(kWorkshopDialog, 0x55C, BuildingPicture(window->tribe, window->type), 0);
    g_pGuiEngine->SetText(kWorkshopDialog, 0x556, BuildingName(window->type));
    sprintf(text, "%u", (unsigned int)window->finished);
    g_pGuiEngine->SetText(kWorkshopDialog, 0x557, text);
    if ((signed char)window->sites > 0) {
        sprintf(text, "+%u", (unsigned int)window->sites);
        g_pGuiEngine->SetText(kWorkshopDialog, 0x558, text);
    }
    g_pGuiEngine->SetControlVisibility(kWorkshopDialog, 0x558, (signed char)window->sites > 0);
    g_pGuiEngine->SelectControl(kWorkshopDialog, 0x555, !window->working);
    g_pGuiEngine->SetControlVisibility(kWorkshopDialog, 0x555, window->stop != 0);
    g_pGuiEngine->SetControlVisibility(kWorkshopDialog, 0x56A, window->inhabited);
    ShowPileEntries(window->piles, kWorkshopPileControls, kWorkshopWindowPiles, kWorkshopDialog);
    bool building = window->vehicle > 0;
    if (building) {
        int at = (window->tribe * 7 + window->vehicle) * 0x14;

        g_pGuiEngine->SetImages(kWorkshopDialog, 0x569, VehicleGui("vehiclegui", at), 0);
        g_pGuiEngine->SetTooltipID(kWorkshopDialog, 0x569, VehicleGui("vehiclegui", at + 0xC),
                                   VehicleGui("vehiclegui", at + 0x10));
    }
    g_pGuiEngine->SetControlVisibility(kWorkshopDialog, 0x569, building);
    g_pGuiEngine->SetControlVisibility(kWorkshopDialog, 0x567, building);
    if (window->progress > 0)
        g_pGuiEngine->SetSliderPosition(kWorkshopDialog, 0x568, window->progress);
    g_pGuiEngine->SetControlVisibility(kWorkshopDialog, 0x568, window->progress > 0);
    gWorkshopFilling = false;
}

// 0x0052C460: the next building (0x553, event 0x198), the bomb (0x554,
// 0x194), work on/off (0x555, 0x196), the vehicle bar (0x565: 0x1CB; let
// go 0x1CC and 0x260), the vehicle being built destroyed (0x567, 0x1BF).
// Not yet: the tooltips (8, 9).
bool WorkshopWindowCallback(int event, int control, int)
{
    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    case 0:
        gWorkshopFilling = false;
        FillWorkshopWindow();
        break;
    case 1:
        PlayGuiSound((control >> 16) & 1);
        break;
    case 3: {
        int id = control & 0xFFFF;
        bool pressed = ((control >> 16) & 1) != 0;

        if (id == 0x553) {
            Send(0x198, 0, 0);
        } else if (id == 0x554) {
            Send(0x194, 0, 0);
        } else if (id == 0x555) {
            if (gWorkshopFilling)
                return true;
            Send(0x196, 0, pressed ? 0 : 1);
        } else if (id == 0x565) {
            if (pressed) {
                Send(0x1CB, 0, 0);
            } else {
                Send(0x1CC, 0, 0);
                Send(0x260, 0, 0);
            }
        } else if (id == 0x567) {
            Send(0x1BF, 0, 0);
        } else {
            break;
        }
        PlayGuiSound(2);
        break;
    }
    }
    return true;
}

// A cart's window (dialog 0x29, 0x0052E850 / 0x0052ECC0). Not yet: the
// ferries' (kind 0x16) and the other vehicles' (0x18) forms.
enum { kCartDialog = 0x29 };
const SCartWindow *gCartWindow;

// 0x0052E850 for kind 0x15
void FillCartWindow()
{
    const SCartWindow *window = gCartWindow;
    char text[52];

    if (g_pGuiEngine == NULL || window == NULL)
        return;
    int tribe = PlayerTribe(g_nLocalPlayer);

    g_pGuiEngine->SetControlVisibility(kCartDialog, 0x6B5, window->unload);
    g_pGuiEngine->SetControlVisibility(kCartDialog, 0x6D6, true);
    if (window->canMorph)
        g_pGuiEngine->SetImages(kCartDialog, 0x6D6, 0x110, 0x111);
    else
        g_pGuiEngine->SetImages(kCartDialog, 0x6D6, 0x112, 0x113);
    g_pGuiEngine->SetControlVisibility(kCartDialog, 0x6D7, window->loaded);
    g_pGuiEngine->SetImages(kCartDialog, 0x6B4, VehicleGui("vehiclewindow", tribe * 0x8C + 0x50), 0);
    if (g_pStringEngine != NULL)
        g_pGuiEngine->SetText(kCartDialog, 0x6B2, g_pStringEngine->GetString(window->foundation ? 0x373 : 0x8B6));
    g_pGuiEngine->SetControlVisibility(kCartDialog, 0x6D8, true);
    // 0x005FCAA4: per goods entry its text and picture
    for (int i = 0; i < kCartWindowGoods; ++i) {
        int good = window->goods[i][0], label = 0x6B6 + i, picture = 0x6C6 + i;

        if (good < 1) {
            g_pGuiEngine->SetControlVisibility(kCartDialog, label, false);
            g_pGuiEngine->SetControlVisibility(kCartDialog, picture, false);
            continue;
        }
        if (!window->foundation)
            sprintf(text, "%u", (unsigned int)window->goods[i][1]);
        else
            sprintf(text, "%u/%u", (unsigned int)window->goods[i][1], (unsigned int)window->goods[i][2]);
        g_pGuiEngine->SetText(kCartDialog, label, text);
        g_pGuiEngine->SetImages(kCartDialog, picture, GoodGui(good, 0), 0);
        g_pGuiEngine->SetTooltipID(kCartDialog, picture, GoodGui(good, 3), GoodGui(good, 4));
        g_pGuiEngine->SetControlVisibility(kCartDialog, label, true);
        g_pGuiEngine->SetControlVisibility(kCartDialog, picture, true);
    }
    if (!window->foundation)
        sprintf(text, "%u", (unsigned int)window->passengers);
    else
        sprintf(text, "%u/%u", (unsigned int)window->passengers, (unsigned int)window->wanted);
    g_pGuiEngine->SetText(kCartDialog, 0x6C5, text);
    g_pGuiEngine->SetControlVisibility(kCartDialog, 0x6C5, true);
    g_pGuiEngine->SetControlVisibility(kCartDialog, 0x6D5, true);
}

// 0x0052ECC0: the next vehicle (0x6B1, event 0x1AB), unload (0x6B5,
// 0x1A1), the foundation cart (0x6D6, 0x1A3), VILLAGE (0x6D7, 0x1A5),
// 0x6D8 (0x1C0). Not yet: the tooltips (8, 9).
bool CartWindowCallback(int event, int control, int)
{
    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    case 0:
        FillCartWindow();
        break;
    case 1:
        PlayGuiSound((control >> 16) & 1);
        break;
    case 3: {
        static const short kEvents[][2] = {
            {0x6B1, 0x1AB}, {0x6B5, 0x1A1}, {0x6D6, 0x1A3}, {0x6D7, 0x1A5}, {0x6D8, 0x1C0}};
        int id = control & 0xFFFF;
        size_t i = 0;

        while (i < sizeof(kEvents) / sizeof(kEvents[0]) && kEvents[i][0] != id)
            ++i;
        if (i == sizeof(kEvents) / sizeof(kEvents[0]))
            break;
        Send((unsigned int)kEvents[i][1], 0, 0);
        PlayGuiSound(2);
        break;
    }
    }
    return true;
}

// The vehicle bar (dialog 0x33, 0x0054D7A0).
const SVehicleBar *gVehicleBar;
int gVehicleBarType;                   // 0x00A17B6C: the type chosen, 0 none
bool gVehicleBarShips;                 // 0x00A17B70
int gVehicleBarEntry[3];               // 0x00A17B5C: per button its bar entry

// 0x0054D600: an order's label in the vehicle bar ("0", the number, "E").
void ShowVehicleOrder(int id, int order)
{
    char text[52];

    if (order < 1)
        strcpy(text, "0");
    else if (order < 100)
        sprintf(text, "%u", (unsigned int)order);
    else
        strcpy(text, "E");
    g_pGuiEngine->SetText(kVehicleBarDialog, id, text);
    g_pGuiEngine->SetControlVisibility(kVehicleBarDialog, id, true);
}

// 0x0054D6A0: the orders' labels, and which entry each button stands for
// (the hall's buttons 0 and 1 both the war machine's, as in the original).
void FillVehicleOrders()
{
    const SVehicleBar *bar = gVehicleBar;

    if (g_pGuiEngine == NULL || bar == NULL)
        return;
    if (!gVehicleBarShips) {
        gVehicleBarEntry[1] = 0;
        for (int i = 0; i < 3; ++i) {
            if (bar->entries[i].type == kVehicleWarMachine) {
                ShowVehicleOrder(0xF3, bar->entries[i].order);
                gVehicleBarEntry[1] = i;
            } else if (bar->entries[i].type == kVehicleCart) {
                ShowVehicleOrder(0xFB, bar->entries[i].order);
                gVehicleBarEntry[2] = i;
            } else {
                ShowVehicleOrder(0xFC, 0);
            }
        }
        return;
    }
    for (int i = 0; i < 3; ++i) {
        if (bar->entries[i].type == kVehicleWarShip) {
            ShowVehicleOrder(0xF3, bar->entries[i].order);
            gVehicleBarEntry[0] = i;
        } else if (bar->entries[i].type == kVehicleFerry) {
            ShowVehicleOrder(0xFC, bar->entries[i].order);
            gVehicleBarEntry[2] = i;
        } else if (bar->entries[i].type == kVehicleTransportShip) {
            ShowVehicleOrder(0xFB, bar->entries[i].order);
            gVehicleBarEntry[1] = i;
        }
    }
}

// 0x0054D570: the costs of the button's entry, cleared without one.
void ShowVehicleCosts(int button, bool clear)
{
    char text[52];
    int boards = 0, ironbars = 0;

    if (g_pGuiEngine == NULL)
        return;
    if (!clear && gVehicleBar != NULL && button >= 0 && button < 3) {
        int entry = gVehicleBarEntry[button];

        boards = (signed char)gVehicleBar->entries[entry].boards;
        ironbars = (signed char)gVehicleBar->entries[entry].ironbars;
    }
    sprintf(text, "%d", boards);
    g_pGuiEngine->SetText(kVehicleBarDialog, 0x102, text);
    sprintf(text, "%d", ironbars);
    g_pGuiEngine->SetText(kVehicleBarDialog, 0x103, text);
}

// 0x0054D7A0: the types' buttons (the hall's 0xFD war machine, 0xFE cart;
// a shipyard's 0xFD war ship, 0xFE transport ship, 0xFF ferry), the
// chosen type's order (event 0x1D5 with the type and the amount: 0xF4
// without end, 0xF5 none, 0xF6/0xF7 +-5, 0xF8/0xF9 +-1), the costs of
// the button under the pointer (5, 6). Not yet: the tooltips (8, 9).
bool VehicleBarCallback(int event, int control, int)
{
    static const int kAmounts[6] = {100, 0, 5, -5, 1, -1};

    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    case 0: {
        gVehicleBarType = 0;
        int tribe = PlayerTribe(g_nLocalPlayer);
        int first = gVehicleBar != NULL ? gVehicleBar->entries[0].type : 0;

        gVehicleBarShips = first != kVehicleWarMachine && first != kVehicleCart;
        g_pGuiEngine->SetControlVisibility(kVehicleBarDialog, 0xFF, gVehicleBarShips);
        if (!gVehicleBarShips) {
            ShowVehicleButton(0xFD, tribe, 3);
            ShowVehicleButton(0xFE, tribe, 4);
        } else {
            ShowVehicleButton(0xFD, tribe, 0);
            ShowVehicleButton(0xFE, tribe, 2);
            ShowVehicleButton(0xFF, tribe, 1);
        }
        g_pGuiEngine->SelectControl(kVehicleBarDialog, 0xFD, true);
        FillVehicleOrders();
        ShowVehicleCosts(-1, true);
        break;
    }
    case 1:
        PlayGuiSound((control >> 16) & 1);
        break;
    case 3: {
        int id = control & 0xFFFF;
        bool pressed = ((control >> 16) & 1) != 0;

        if (id >= 0xF4 && id <= 0xF9) {
            if (gVehicleBarType != 0)
                Send(0x1D5, (unsigned int)gVehicleBarType, (unsigned int)kAmounts[id - 0xF4]);
        } else if (id == 0xFD) {
            gVehicleBarType = !pressed ? 0 : gVehicleBarShips ? kVehicleWarShip : kVehicleWarMachine;
        } else if (id == 0xFE) {
            gVehicleBarType = !pressed ? 0 : gVehicleBarShips ? kVehicleTransportShip : kVehicleCart;
        } else if (id == 0xFF) {
            gVehicleBarType = !pressed ? 0 : gVehicleBarShips ? kVehicleFerry : 0;
        } else {
            break;
        }
        PlayGuiSound(2);
        break;
    }
    case 5: {
        int id = control & 0xFFFF;

        if (id >= 0xFD && id <= 0xFF) {
            ShowVehicleCosts(id - 0xFD, false);
            break;
        }
        ShowVehicleCosts(-1, true);
        break;
    }
    case 6:
        ShowVehicleCosts(-1, true);
        break;
    }
    return true;
}

// The settler menu: the main panel's figures tab (dialog 4, 0x0056E9E0)
// and its specialists' page (dialog 0x1E, 0x00567D90) with the data of
// 0x00457620 (kind 0x1E).
enum { kFigureDialog = 4, kSpecialistDialog = 0x1E };

const SSpecialistMenu *gSpecialistMenu;
int gSpecialistType;                   // 0x00A30CB8: the chosen specialist

// 0x00567A40: per type its count, request and tools labels, the tools'
// picture (with tools, without) beside them.
struct SSpecialistControls {
    int type, count, request, tools, toolPicture, withTools, withoutTools;
};
const SSpecialistControls kSpecialistControls[] = {
    {0x2E, 0x4EC, 0x4FD, 0x502, 0x4F2, 0x1B9, 0x1F5}, {0x2F, 0x4EB, 0x4F9, 0x500, 0x4F1, 0x1B5, 0x1F4},
    {0x30, 0x4EA, 0x4FC, -1, -1, 0, 0},               {0x31, 0x4E9, 0x4FA, 0x4FF, 0x4EF, 0x1BB, 0x1F6},
    {0x32, 0x4E8, 0x4FB, 0x4FE, 0x4F0, 0x1B5, 0x1F4}};

// 0x00567960: up to three numbers: the first unsigned, the second with
// its sign ("+0"), the third plain; -1 no control.
void ShowSpecialistNumbers(int count, unsigned int countValue, int request, int requestValue, int tools,
                           int toolsValue)
{
    char text[52];

    sprintf(text, "%u", countValue);
    g_pGuiEngine->SetText(kSpecialistDialog, count, text);
    if (request > -1) {
        sprintf(text, requestValue < 0 ? "%d" : "+%d", requestValue);
        g_pGuiEngine->SetText(kSpecialistDialog, request, text);
    }
    if (tools > -1) {
        sprintf(text, "%d", toolsValue);
        g_pGuiEngine->SetText(kSpecialistDialog, tools, text);
    }
}

// 0x00567A40
void FillSpecialistMenu()
{
    static const int kChangeButtons[] = {0x4F4, 0x4F5, 0x4F6, 0x4F7, 0x4F8};
    const SSpecialistMenu *menu = gSpecialistMenu;

    if (menu == NULL)
        return;
    for (size_t i = 0; i < sizeof(kChangeButtons) / sizeof(kChangeButtons[0]); ++i)
        g_pGuiEngine->EnableControl(kSpecialistDialog, kChangeButtons[i], menu->enabled);
    ShowSpecialistNumbers(0x4EE, (unsigned int)menu->freeCarriers, -1, 0, -1, 0);
    for (int i = 0; i < kSpecialistMenuTypes; ++i) {
        const SSpecialistMenu::SEntry &entry = menu->entries[i];

        for (size_t c = 0; c < sizeof(kSpecialistControls) / sizeof(kSpecialistControls[0]); ++c) {
            const SSpecialistControls &controls = kSpecialistControls[c];

            if (controls.type != entry.type)
                continue;
            ShowSpecialistNumbers(controls.count, (unsigned int)entry.count, controls.request, entry.request,
                                  controls.tools, entry.toolCount);
            if (controls.toolPicture != -1)
                g_pGuiEngine->SetImages(kSpecialistDialog, controls.toolPicture,
                                        entry.tools ? controls.withTools : controls.withoutTools, 0);
        }
    }
}

// 0x00567D90. Not yet: the hover texts (8, 9); the saboteur's row hidden
// in the game mode 3 (0x00583A00 on 0x00A326C0).
bool SpecialistMenuCallback(int event, int control, int)
{
    // 0x004E3-0x4E7: the types; 0x4F4-0x4F8: the request's change.
    static const int kTypes[] = {0x32, 0x31, 0x2E, 0x2F, 0x30};
    static const int kChanges[] = {0, 5, -5, 1, -1};

    switch (event) {
    case 0:
        // 0x00567CC0
        gSpecialistType = 0;
        g_pGuiEngine->SetControlVisibility(kSpecialistDialog, 0x4F3, false);
        g_pGuiEngine->SetControlVisibility(kSpecialistDialog, 0x501, false);
        g_pGuiEngine->SelectControl(kSpecialistDialog, 0x4E3, true);
        FillSpecialistMenu();
        break;
    case 1:
        PlayGuiSound((control >> 16) & 1);
        break;
    case 3: {
        int id = control & 0xFFFF;

        if (id >= 0x4E3 && id <= 0x4E7) {
            gSpecialistType = kTypes[id - 0x4E3];
        } else if (id >= 0x4F4 && id <= 0x4F8 && gSpecialistMenu != NULL && gSpecialistMenu->enabled) {
            // the change 0 resets the request
            Send(0x1E1, (unsigned int)gSpecialistType, (unsigned int)kChanges[id - 0x4F4]);
        }
        break;
    }
    }
    return true;
}

// The free carriers' menu (dialog 0x20, 0x0055D200) with the data of
// 0x00457800 (kind 0x1F).
enum { kWorkerDialog = 0x20 };

const SWorkerMenu *gWorkerMenu;
int gWorkerType;                       // 0x00A18234: 1 carriers kept, 2 diggers, 3 builders

// 0x0055CE70
void FillWorkerMenu()
{
    const SWorkerMenu *menu = gWorkerMenu;
    char text[52];

    if (menu == NULL)
        return;
    for (int control = 0x2F3; control <= 0x2F7; ++control)
        g_pGuiEngine->EnableControl(kWorkerDialog, control, menu->enabled);
    sprintf(text, "%u", (unsigned int)menu->freeCarriers);
    g_pGuiEngine->SetText(kWorkerDialog, 0x2F0, text);
    g_pGuiEngine->SetControlVisibility(kWorkerDialog, 0x2F0, menu->freeCarriers >= 1);
    sprintf(text, "%u", (unsigned int)menu->diggers);
    g_pGuiEngine->SetText(kWorkerDialog, 0x2FA, text);
    sprintf(text, menu->diggerRequest < 0 ? "%d" : "+%d", menu->diggerRequest);
    g_pGuiEngine->SetText(kWorkerDialog, 0x304, text);
    sprintf(text, "%d", menu->shovelCount);
    g_pGuiEngine->SetText(kWorkerDialog, 0x307, text);
    sprintf(text, "%u", (unsigned int)menu->builders);
    g_pGuiEngine->SetText(kWorkerDialog, 0x2FB, text);
    sprintf(text, menu->builderRequest < 0 ? "%d" : "+%d", menu->builderRequest);
    g_pGuiEngine->SetText(kWorkerDialog, 0x305, text);
    sprintf(text, "%d", menu->hammerCount);
    g_pGuiEngine->SetText(kWorkerDialog, 0x306, text);
    sprintf(text, "%u", (unsigned int)menu->carriers);
    g_pGuiEngine->SetText(kWorkerDialog, 0x2FE, text);
    g_pGuiEngine->SetControlVisibility(kWorkerDialog, 0x2FE, menu->carriers >= 1);
    sprintf(text, "%u", (unsigned int)menu->reservation);
    g_pGuiEngine->SetText(kWorkerDialog, 0x2FF, text);
    g_pGuiEngine->SetControlVisibility(kWorkerDialog, 0x2FF, menu->reservation >= 1);
    g_pGuiEngine->SetImages(kWorkerDialog, 0x2F1, menu->hammers ? 0x1BB : 0x1F6, 0);
    g_pGuiEngine->SetImages(kWorkerDialog, 0x2F2, menu->shovels ? 0x1B5 : 0x1F4, 0);
}

// 0x0055D200. Not yet: the hover texts (8, 9).
bool WorkerMenuCallback(int event, int control, int)
{
    switch (event) {
    case 0:
        gWorkerType = 0;
        g_pGuiEngine->SetControlVisibility(kWorkerDialog, 0x2F3, false);
        g_pGuiEngine->SelectControl(kWorkerDialog, 0x2FD, true);
        FillWorkerMenu();
        break;
    case 1:
        PlayGuiSound((control >> 16) & 1);
        break;
    case 3:
        switch (control & 0xFFFF) {
        case 0x2F8: gWorkerType = 3; break;
        case 0x2F9: gWorkerType = 2; break;
        case 0x2FD: gWorkerType = 1; break;
        case 0x2F3: case 0x2F7: Send(0x1BA, (unsigned int)gWorkerType, (unsigned int)-1); PlayGuiSound(2); break;
        case 0x2F4: Send(0x1BA, (unsigned int)gWorkerType, 5); PlayGuiSound(2); break;
        case 0x2F5: Send(0x1BA, (unsigned int)gWorkerType, (unsigned int)-5); PlayGuiSound(2); break;
        case 0x2F6: Send(0x1BA, (unsigned int)gWorkerType, 1); PlayGuiSound(2); break;
        }
        break;
    }
    return true;
}

// 0x0056E9E0 (dialog 4, the figures tab): the specialists' button (0x2E9:
// the selection ends, 0x192, and the settler menu's data, 0x1AF), the free
// carriers' button (0x2EA: 0x192 and 0x1AE). Not yet: the statistics
// (0x2EB, data kind 0x1D), 0x2EC (dialog 0x1D, 0x005674E0), the hover
// texts.
bool FigureTabCallback(int event, int control, int)
{
    switch (event) {
    case 0:
        g_pGuiEngine->SelectControl(kFigureDialog, 0x2EB, true);
        break;
    case 1:
        PlayGuiSound((control >> 16) & 1);
        break;
    case 3:
        switch (control & 0xFFFF) {
        case 0x2E9:
            PlayGuiSound(2);
            Send(0x192, 0, 0);
            Send(0x1AF, 0, 0);
            break;
        case 0x2EA:
            PlayGuiSound(2);
            Send(0x192, 0, 0);
            Send(0x1AE, 0, 0);
            break;
        case 0x2EB: case 0x2EC:
            S4Log("unported: figures tab button 0x%X (0x0056E9E0)", control & 0xFFFF);
            break;
        }
        break;
    }
    return true;
}

// 0x00560960: before an object dialog the build menu goes: the input
// state machine's 0x1CC, 0x260, the build tab let go, the object (+0x1C)
// and tab (+0x28) dialogs closed.
void CloseBuildMenu()
{
    Send(0x1CC, 0, 0);
    Send(0x260, 0, 0);
    g_pGuiEngine->ResetRadioGroup(0, kCtrlBuildTab);
    if (gBuildDialog != -1) {
        g_pGuiEngine->CloseDialog(gBuildDialog);
        gBuildDialog = -1;
    }
    if (gTabDialog != -1) {
        g_pGuiEngine->CloseDialog(gTabDialog);
        gTabDialog = -1;
    }
}

enum { kMarkerDialog = 0x39 };

// 0x0056DA60, the marker's dialog. Not yet: the tooltips (8, 9).
bool MarkerCallback(int event, int, int)
{
    if (event == 0)
        gMarkerOut = false;
    return true;
}

// 0x0056D9A0 (the GUI manager's timer event 0x15): every third timer
// event (300 ms) the arrow moves 10 pixels up and left, then back.
void MarkerStep()
{
    SGuiRect rect;

    if (!g_pGuiEngine->GetDialogRect(kMarkerDialog, rect))
        return;
    if (--gMarkerWait > 0)
        return;
    int step = gMarkerOut ? 10 : -10;
    g_pGuiEngine->MoveDialog(kMarkerDialog, rect.left + step, rect.top + step);
    gMarkerOut = !gMarkerOut;
    gMarkerWait = 3;
}

}  // namespace

// 0x00563590 (dialog 0, the main panel), so far the build tab (0x25E):
// unless open, the selection ends (0x192), 0x1CC and 0x260, the open tab
// closes (0x005634D0) and the build pages open (dialog 3). Not yet: the
// other tabs (0x25F-0x261) and buttons, the sounds' hover.
bool GameMainCallback(int event, int control, int)
{
    if (g_pEventEngine == NULL || g_pGuiEngine == NULL)
        return false;
    if (event == 3 && (control & 0xFFFF) == kCtrlBuildTab && gTabDialog != kPageDialog) {
        PlayGuiSound(1);
        Send(0x192, 0, 0);
        Send(0x1CC, 0, 0);
        Send(0x260, 0, 0);
        if (gTabDialog != -1) {
            g_pGuiEngine->CloseDialog(gTabDialog);
            gTabDialog = -1;
        }
        g_pGuiEngine->OpenDialog(kPageDialog, BuildPagesCallback);
        gTabDialog = kPageDialog;
    } else if (event == 3 && (control & 0xFFFF) == kCtrlFigureTab && gTabDialog != kFigureDialog) {
        // the figures tab (0x25F) the same with dialog 4
        PlayGuiSound(1);
        Send(0x192, 0, 0);
        Send(0x1CC, 0, 0);
        Send(0x260, 0, 0);
        if (gTabDialog != -1) {
            g_pGuiEngine->CloseDialog(gTabDialog);
            gTabDialog = -1;
        }
        g_pGuiEngine->OpenDialog(kFigureDialog, FigureTabCallback);
        gTabDialog = kFigureDialog;
    }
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
    case 0x15:
        // 0x0055F860's timer part, so far the marker.
        if (gMarkerDialog == kMarkerDialog && g_pGuiEngine != NULL)
            MarkerStep();
        break;
    case 0x26E:
        // Tutorial.SetMarker (lParam 1, wParam the screen position x << 16
        // | y) and ClearMarker: the yellow arrow (dialog 0x39). Not yet:
        // the manager's +0x50 (taken as set in a game).
        if (g_pGuiEngine == NULL)
            break;
        if (event.m_event.position == 1) {
            if (gMarkerDialog == -1) {
                g_pGuiEngine->OpenDialog(kMarkerDialog, MarkerCallback);
                gMarkerDialog = kMarkerDialog;
            }
            g_pGuiEngine->MoveDialog(kMarkerDialog, (int)(event.m_event.flags >> 16),
                                     (int)(event.m_event.flags & 0xFFFF));
            return true;
        }
        if (gMarkerDialog == kMarkerDialog) {
            g_pGuiEngine->CloseDialog(kMarkerDialog);
            gMarkerDialog = -1;
            return true;
        }
        break;
    case 0x259:
        // The build buttons let go; the eye catcher bar's too, and the bar
        // ends (0x1CC, 0x260).
        if (gSideDialog == kEyeCatcherDialog && g_pGuiEngine != NULL) {
            g_pGuiEngine->ResetRadioGroup(kEyeCatcherDialog, kCtrlEyeCatcherGroup);
            Send(0x1CC, 0, 0);
            Send(0x260, 0, 0);
        }
        if (gBuildDialog >= kBuildMenu && gBuildDialog <= 0xD && g_pGuiEngine != NULL) {
            for (int page = 0; page < kBuildPages; ++page)
                if (kBuildDialogs[page].dialog == gBuildDialog)
                    g_pGuiEngine->ResetRadioGroup(gBuildDialog, kBuildDialogs[page].radioGroup);
            return true;
        }
        break;
    case 0x25A: {
        // 0x00560D90: the open object dialog (+0x1C) closes, then by the
        // data's kind: a build page (0x1C) its dialog, a military building
        // (4) the build menu goes (0x00560960) and dialog 0x10 opens, a
        // production building (3) the same with dialog 0x13, the demolish
        // question (10) dialog 0x2B. Not yet: the other kinds.
        const SBuildPage *page = (const SBuildPage *)event.m_event.position;

        if (page == NULL || g_pGuiEngine == NULL)
            return true;
        if (page->kind != kBuildPageKind && page->kind != kMilitaryWindowKind &&
            page->kind != kDemolishQuestionKind && page->kind != kResourceWindowKind &&
            page->kind != kSpecialistMenuKind && page->kind != kStorageWindowKind &&
            page->kind != kWorkshopWindowKind && page->kind != kCartWindowKind && page->kind != kWorkerMenuKind) {
            S4Log("unported: GUI manager event 0x25A kind %d (0x00560D90)", page->kind);
            return true;
        }
        if (page->kind == kBuildPageKind && (page->page < 0 || page->page >= kBuildPages))
            return true;
        if (gBuildDialog != -1) {
            g_pGuiEngine->CloseDialog(gBuildDialog);
            gBuildDialog = -1;
        }
        if (page->kind == kMilitaryWindowKind) {
            gMilitaryWindow = (const SMilitaryWindow *)event.m_event.position;
            CloseBuildMenu();
            gBuildDialog = kMilitaryDialog;
            g_pGuiEngine->OpenDialog(kMilitaryDialog, MilitaryWindowCallback);
        } else if (page->kind == kResourceWindowKind) {
            gResourceWindow = (const SResourceWindow *)event.m_event.position;
            CloseBuildMenu();
            gBuildDialog = kResourceDialog;
            g_pGuiEngine->OpenDialog(kResourceDialog, ResourceWindowCallback);
        } else if (page->kind == kStorageWindowKind) {
            gStorageWindow = (const SStorageWindow *)event.m_event.position;
            CloseBuildMenu();
            gBuildDialog = kStorageDialog;
            g_pGuiEngine->OpenDialog(kStorageDialog, StorageWindowCallback);
        } else if (page->kind == kCartWindowKind) {
            gCartWindow = (const SCartWindow *)event.m_event.position;
            CloseBuildMenu();
            gBuildDialog = kCartDialog;
            g_pGuiEngine->OpenDialog(kCartDialog, CartWindowCallback);
        } else if (page->kind == kWorkshopWindowKind) {
            gWorkshopWindow = (const SWorkshopWindow *)event.m_event.position;
            CloseBuildMenu();
            gBuildDialog = kWorkshopDialog;
            g_pGuiEngine->OpenDialog(kWorkshopDialog, WorkshopWindowCallback);
        } else if (page->kind == kSpecialistMenuKind) {
            gSpecialistMenu = (const SSpecialistMenu *)event.m_event.position;
            gBuildDialog = kSpecialistDialog;
            g_pGuiEngine->OpenDialog(kSpecialistDialog, SpecialistMenuCallback);
        } else if (page->kind == kWorkerMenuKind) {
            gWorkerMenu = (const SWorkerMenu *)event.m_event.position;
            gBuildDialog = kWorkerDialog;
            g_pGuiEngine->OpenDialog(kWorkerDialog, WorkerMenuCallback);
        } else if (page->kind == kDemolishQuestionKind) {
            gDemolishQuestion = (const SDemolishQuestion *)event.m_event.position;
            gBuildDialog = kDemolishDialog;
            g_pGuiEngine->OpenDialog(kDemolishDialog, DemolishQuestionCallback);
        } else {
            gBuildDialog = kBuildDialogs[page->page].dialog;
            g_pGuiEngine->OpenDialog(gBuildDialog, BuildDialogCallback(page->page));
        }
        return true;
    }
    case 0x25B:
        // 0x00560940: the build tab again (the main panel's 0x25E).
        if (g_pGuiEngine != NULL)
            g_pGuiEngine->SelectControl(0, kCtrlBuildTab, true);
        return true;
    case 0x25C: {
        // 0x005618F0: the open object dialog's data again, by its kind.
        const SBuildPage *page = (const SBuildPage *)event.m_event.position;

        if (gBuildDialog == -1 || page == NULL)
            return true;
        if (page->kind == kMilitaryWindowKind) {
            gMilitaryWindow = (const SMilitaryWindow *)event.m_event.position;
            FillMilitaryWindow();
        } else if (page->kind == kResourceWindowKind) {
            gResourceWindow = (const SResourceWindow *)event.m_event.position;
            FillResourceWindow();
        } else if (page->kind == kStorageWindowKind) {
            gStorageWindow = (const SStorageWindow *)event.m_event.position;
            FillStorageWindow();
        } else if (page->kind == kWorkshopWindowKind) {
            gWorkshopWindow = (const SWorkshopWindow *)event.m_event.position;
            FillWorkshopWindow();
        } else if (page->kind == kCartWindowKind) {
            if (gBuildDialog == kCartDialog) {
                gCartWindow = (const SCartWindow *)event.m_event.position;
                FillCartWindow();
            }
        } else if (page->kind == kSpecialistMenuKind) {
            if (gBuildDialog == kSpecialistDialog) {
                gSpecialistMenu = (const SSpecialistMenu *)event.m_event.position;
                FillSpecialistMenu();
            }
        } else if (page->kind == kWorkerMenuKind) {
            if (gBuildDialog == kWorkerDialog) {
                gWorkerMenu = (const SWorkerMenu *)event.m_event.position;
                FillWorkerMenu();
            }
        } else {
            UpdatePageLabels(gBuildPage.page);
        }
        return true;
    }
    case 0x25E:
        // 0x005618F0 for the open bar: its numbers again (the tools'
        // 0x0054CE70, the weapons' 0x005530C0).
        if (g_pGuiEngine == NULL)
            return gSideDialog != -1;
        if (gSideDialog == kEyeCatcherDialog) {
            UpdateEyeCatcherLabels();
        } else if (gSideDialog == kToolDialog && event.m_event.position != 0) {
            gToolBar = (const SToolBar *)event.m_event.position;
            FillToolBar();
        } else if (gSideDialog == kWeaponDialog && event.m_event.position != 0) {
            gWeaponBar = (const SWeaponBar *)event.m_event.position;
            UpdateWeaponOrders();
        } else if (gSideDialog == kStorageBarDialog && event.m_event.position != 0) {
            gStorageBar = (const SStorageBar *)event.m_event.position;
            FillStorageBar();
        } else if (gSideDialog == kVehicleBarDialog && event.m_event.position != 0) {
            gVehicleBar = (const SVehicleBar *)event.m_event.position;
            FillVehicleOrders();
        }
        return gSideDialog != -1;
    case 0x25F: {
        // 0x00560AA0: the bar of the data's kind opens beside the panel
        // (an open one closes first): the eye catchers (0x1B, dialog 0x34),
        // the tools (0xC, 0x2F), the weapons (0xB, 0x2E). Not yet: the other
        // kinds' bars (0xD-0x11, 0x19, 0x1A: dialogs 0x30-0x38).
        const SEyeCatcherBar *bar = (const SEyeCatcherBar *)event.m_event.position;

        if (bar == NULL || g_pGuiEngine == NULL)
            return true;
        if (gSideDialog != -1) {
            g_pGuiEngine->CloseDialog(gSideDialog);
            gSideDialog = -1;
        }
        if (bar->kind == kToolBarKind) {
            gToolBar = (const SToolBar *)event.m_event.position;
            gSideDialog = kToolDialog;
            g_pGuiEngine->OpenDialog(kToolDialog, ToolBarCallback);
            return true;
        }
        if (bar->kind == kStorageBarKind) {
            gStorageBar = (const SStorageBar *)event.m_event.position;
            gSideDialog = kStorageBarDialog;
            g_pGuiEngine->OpenDialog(kStorageBarDialog, StorageBarCallback);
            return true;
        }
        if (bar->kind == kVehicleBarKind) {
            gVehicleBar = (const SVehicleBar *)event.m_event.position;
            gSideDialog = kVehicleBarDialog;
            g_pGuiEngine->OpenDialog(kVehicleBarDialog, VehicleBarCallback);
            return true;
        }
        if (bar->kind == kWeaponBarKind) {
            gWeaponBar = (const SWeaponBar *)event.m_event.position;
            gSideDialog = kWeaponDialog;
            g_pGuiEngine->OpenDialog(kWeaponDialog, WeaponBarCallback);
            return true;
        }
        if (bar->kind != kEyeCatcherBarKind) {
            S4Log("unported: GUI manager event 0x25F kind %d (0x00560AA0)", bar->kind);
            return true;
        }
        gSideDialog = kEyeCatcherDialog;
        g_pGuiEngine->OpenDialog(kEyeCatcherDialog, EyeCatcherBarCallback);
        return true;
    }
    case 0x260:
        // The bar closes.
        if (gSideDialog == -1 || g_pGuiEngine == NULL)
            break;
        g_pGuiEngine->CloseDialog(gSideDialog);
        gSideDialog = -1;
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
bool gSpaceDown;                       // 0x007B42A8

// 0x004BC040, so far the text window's lines (0x275, 0x276) and the
// build menu (0x192, 0x1AC, 0x1B5, 0x25A), the smiths' orders (0x1CE), the menus and bars asked for
// (0x1AD-0x1CB: gActiveMenu), the space bar (0xB, 0x14), the right button (9). Not yet:
// the selection and command events (0x6A, 0x193-0x1A2, 0x25D, 0x1389, 0x138B) with their script
// events. Never takes the event.
bool CScriptEventsHandle::OnEvent(CEvn_Event &event)
{
    if (g_pScriptManager == NULL)
        return false;
    switch (event.m_event.type) {
    case kEvnKeyDown:
        // The space bar: SPACE once per press (0x007B42A8 until let go).
        if (event.m_event.flags == 0x20 && !gSpaceDown) {
            gSpaceDown = true;
            if (g_pScriptManager->Wants(kScriptSpace))
                g_pScriptManager->SendEvent(kScriptSpace);
        }
        break;
    case kEvnKeyUp:
        if (event.m_event.flags == 0x20)
            gSpaceDown = false;
        break;
    case kEvnRightDown:
        // The right button with a settler (kind 1) selected (0x004BC580):
        // WARRIOR_SENT.
        if (g_pScriptManager->Wants(kScriptWarriorSent)) {
            for (int i = 0; i < InputSelectionCount(); ++i) {
                IEntity *entity = GetEntity(InputSelectionId(i));

                if (entity != NULL && entity->m_nKind == 1) {
                    g_pScriptManager->SendEvent(kScriptWarriorSent);
                    break;
                }
            }
        }
        break;
    case 0x1AC:
        // A build page asked for: gActiveMenu 0xD60 + its page.
        g_pScriptManager->SetGlobal("gActiveMenu", 0xD60 + gBuildPage.page);
        break;
    case 0x1AD: case 0x1AE: case 0x1AF: case 0x1B0: case 0x1B1: case 0x1B2:
    case 0x1C1: case 0x1C2: case 0x1C3: case 0x1C4: case 0x1C5: case 0x1C6:
    case 0x1C7: case 0x1C8: case 0x1C9: case 0x1CA: case 0x1CB:
        // A menu or bar asked for (0x1CA the eye catchers): gActiveMenu
        // the event * 8 (Menu.*). Not yet: the script event 0x13 with the
        // event's data (0x0047E050).
        g_pScriptManager->SetGlobal("gActiveMenu", (int)event.m_event.type * 8);
        if (g_pScriptManager->Wants(0x13))
            S4Log("unported: script event 0x13 for GUI event 0x%X (0x0047E050)", event.m_event.type);
        break;
    case 0x1A3:
        // The cart's morph button (0x004BC1FB): CREATE_FOUNDATION_CART,
        // whether the morph is possible or not.
        if (g_pScriptManager->Wants(0x14))
            g_pScriptManager->SendEvent(0x14);
        break;
    case 0x192:
    case 0x25A:
        if (g_pScriptManager->Wants(kScriptCommand))
            g_pScriptManager->SendEvent(kScriptCommand, 0);
        break;
    case 0x1CE:
        // A smith's order (the tool and weapon bars): PRODUCTION with the
        // good and the amount.
        if (g_pScriptManager->Wants(0x15))
            g_pScriptManager->SendEvent(0x15, (int)event.m_event.flags, (int)event.m_event.position);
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
