// S4_Main.exe: CStateLobbyGameSettings (Main\States\StateLobbyGameSettings.cpp,
// inferred; vtable 0x005D9460), the game settings screen after the map
// selection: the slots with name, team, tribe, colour, logo, readiness and
// kind, the selected slot's choices below, the map's preview. Dialog 0x13
// alone, 4 in a network game. Every change goes to the game host
// (Net/GameHost.cpp) as an event; the host changes g_pGameSettings and the
// screen redraws (0x0057D300). Reconstructed for the game alone; the
// logo compile (RTComp), the chat and the network paths are stand-ins.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "CGameType.h"
#include "ExtraCD.h"
#include "ExeData.h"
#include "StringEngineEx.h"
#include "GuiEngine2/GuiEngine.h"
#include "GfxEngine/GfxEngine.h"
#include "RTComp/RTComp.h"
#include "BB_Support/BBSupport.h"
#include "GfxManager.h"
#include "Main/GameState.h"
#include "Main/RandomMap.h"
#include "Net/GameHost.h"
#include "Net/NetworkEngine.h"

void DrawMapPreview(const unsigned short *preview, unsigned short *pixels, unsigned int pitch,
                    int width, int height);

namespace {

// The screen's events (the dialog callback sends them to the state).
enum {
    kStartGame = 0x18, kChat = 0x26, kBack = 0x4D, kStart = 0x4E, kWait = 0x50, kSwap = 0x51,
    kTeam = 0x52, kTribe = 0x53, kColour = 0x54, kLogo = 0x55, kReady = 0x56, kKind = 0x57,
    kKick = 0x58, kPreview = 0x78, kLost = 0xFA1, kSwapWish = 0x1F58,
};

// Controls of dialogs 0x13 and 4.
enum {
    kCtrlBack = 0x85D, kCtrlStart = 0x85E, kCtrlPlayers = 0x85F, kCtrlHost = 0x860,
    kCtrlGameName = 0x861, kCtrlSize = 0x862, kCtrlChatEdit = 0x869, kCtrlMapName = 0x868,
    kCtrlTribe = 0x883, kCtrlTeamUp = 0x884, kCtrlTeamDown = 0x885, kCtrlTribeUp = 0x886,
    kCtrlTribeDown = 0x887, kCtrlColourUp = 0x888, kCtrlColourDown = 0x889, kCtrlLogoUp = 0x88A,
    kCtrlLogoDown = 0x88B, kCtrlTeam = 0x88C, kCtrlColour = 0x88D, kCtrlChatUp = 0x8BE,
    kCtrlChatDown = 0x8BF, kCtrlChatLine = 0x8C0, kCtrlReady = 0x8C4, kCtrl8C5 = 0x8C5,
    kCtrlPreview = 0x8C6, kCtrlLogo = 0x8D0,
};

enum { kRows = 8 };

// The rows' controls (0x005FDD30, 11 per row, row r is the first row's
// id + r): number, team, name, tribe, colour, logo, the number column,
// ping, ready, kind, kick.
enum {
    kColNumber, kColTeam, kColName, kColTribe, kColColour, kColLogo, kColValue, kColPing,
    kColReady, kColKind, kColKick, kColumns,
};
const int kColumnId[kColumns] = {0x86B, 0x873, 0x8D9, 0x87B, 0x88E, 0x8D1, 0x896, 0x89E, 0x8A6, 0x8AE, 0x8B6};

int RowControl(int row, int column)
{
    return kColumnId[column] + row;
}

// The images (0x005FDE90, S4ExeData.dat "gsimages"): team[8], colour[9],
// tribe[6], ping[4], ready[7], {image, pressed, tooltip} per slot kind.
enum {
    kImgTeam = 0, kImgColour = 8, kImgTribe = 17, kImgPing = 23, kImgReady = 27, kImgKind = 34,
    kImgCount = 46,
};

int Image(int table, int index)
{
    unsigned int size, at = (unsigned int)(table + index) * 4;
    const unsigned char *data = GetExeTable("gsimages", &size);

    return data != NULL && at + 4 <= size ? (int)S4ReadLE32(data + at) : 0;
}

// A slot as the screen shows it (0x838 bytes, eight at state+4).
struct SRow {
    bool free;                         // +0x000
    int team;                          // +0x004
    std::string name;                  // +0x008 (a wide string in the original)
    int colour;                        // +0x018
    int tribe;                         // +0x01C: only while someone is not ready
    int logo;                          // +0x020
    int value;                         // +0x024: settings +0x1D0, "%u" or "-"
    int ping;                          // +0x028: 0 good .. 2 bad
    int ready;                         // +0x02C
    int kind;                          // +0x030
    bool b34;                          // +0x034
    bool enabled;                      // +0x835: the kind button may change it
};

// The screen's view (0x007B7618, filled by 0x004D0EF0 and 0x004CDB60).
std::string gGameName;                 // 0x007B761C
std::string gMapName;                  // 0x007B762C
std::string gHostAddress;              // 0x007B763C
SRow *gRows;                           // 0x007B765C
int gHumans;                           // 0x007B7660
int gSlots;                            // 0x007B7664
int gRowCount;                         // 0x007B7668
int gMapSize;                          // 0x007B766C
bool gTribeFixed;                      // 0x007B7670: the local slot's tribe is the map's
bool gTeamFixed;                       // 0x007B7671: !settings +0x317
bool gHost;                            // 0x007B7672: the state's argument
bool gNetwork;                         // 0x007B7673: !settings +0x2AC
bool gGameCenter;                      // 0x007B7674
unsigned char gGameFlags;              // 0x007B7675
int gLogos[kRows];                     // 0x007B7678
int gLocalLogo;                        // 0x007B7698
int gLocalColour, gLocalTribe, gLocalTeam, gLocalLogo2;  // 0x007B769C-0x007B76A8
bool gStartAllowed;                    // 0x007B76AC: 0x004CF370
bool gB76AD;                           // 0x007B76AD: settings +0x4AD
int gDialog;                           // 0x007B76BC: 0x13, 4 in a network game
bool gLocalReady;                      // 0x007B76C0: the local row is ready (6)
bool gReadyEnabled;                    // 0x007B76C1: 0x004CF410
bool gLocalReady2;                     // 0x007B76C2: the local slot is ready
bool gLobby;                           // 0x007B76C3
bool gBackEnabled;                     // 0x007B76C4: 0x004CE440
DWORD gLastFrame;                      // 0x007B76C8

// The dialog callback's state.
int gSelected = -1;                    // 0x00661518: the row the choices below change
bool gInput;                           // 0x00A15860: clicks are taken
bool gFilling;                         // 0x00A1585A: the callback is filling the dialog

void SendEvent(unsigned int type, unsigned int wParam, unsigned int lParam)
{
    CEvn_Event event(type, wParam, lParam, 0);

    g_pEventEngine->SendAMessage(event);
}

// The Trojans: the add-on or Mission CD 2 or 3 (0x007B8B50-58).
bool TrojansAvailable()
{
    return (g_pAddOn != NULL && g_pAddOn->IsAvailable()) || (g_pMissionCD2 != NULL && g_pMissionCD2->IsAvailable()) ||
           (g_pMissionCD3 != NULL && g_pMissionCD3->IsAvailable());
}

bool IsLocal(unsigned int address)
{
    if (g_pNetworkEngine->m_bNetwork) {
        S4Log("unported: address test 0x0057B360 (Phase 10)");
        return false;
    }
    return address == 0x0100007F;
}

// 0x004CF370: every slot is taken or closed (in a network game every
// taken one ready), and with settings +0x4AD every slot has a human.
bool StartAllowed()
{
    CGameSettings *settings = g_pGameSettings;
    unsigned int humans = 0;

    for (int i = 0; i < settings->m_nPlayers; ++i) {
        if (settings->m_bFree[i] && settings->m_nSlotKind[i] != 0)
            return false;
        if (gNetwork && !settings->m_bFree[i] && gRows[i].ready != 6)
            return false;
        if (settings->m_nSlotKind[i] == 1)
            ++humans;
    }
    return !settings->m_b4AD || humans >= (unsigned int)settings->m_nPlayerSlots;
}

// 0x004CF410: the ready button: the local player is ready, or the colours
// are unique (and in free teams every team has a player).
bool ReadyEnabled()
{
    CGameSettings *settings = g_pGameSettings;
    int local = LocalSlot();

    if (!settings->m_b4A4 && !gLobby)
        return false;
    if (settings->m_nReady[local] == 6)
        return true;
    for (int i = 0; i < settings->m_nPlayers; ++i)
        if (i != local && settings->m_nColour[i] == settings->m_nColour[local] && !settings->m_bFree[i])
            return false;
    if (settings->m_nMode == 3) {
        int *players = new int[settings->m_nTeams]();
        bool full = true;

        for (int i = 0; i < settings->m_nPlayerSlots; ++i) {
            unsigned int team = (unsigned int)settings->m_nTeam[i];

            if (!settings->m_bFree[i] && team < (unsigned int)settings->m_nTeams)
                ++players[team];
        }
        for (int i = 0; i < settings->m_nTeams; ++i)
            if (players[i] < 1)
                full = false;
        delete[] players;
        return full;
    }
    return true;
}

// 0x004CE440: back is possible in the network lobby, else while the local
// row is not ready.
void UpdateBackEnabled()
{
    if (g_pGameSettings->m_nGameKind == 2 && g_pGameSettings->m_bLobby)
        gBackEnabled = true;
    else
        gBackEnabled = gRows[LocalSlot()].ready != 6;
}

// 0x00539320: the row's number button: "a-b" while it and another slot
// want to swap, else its number.
void ShowSwap(int row)
{
    CGameSettings *settings = g_pGameSettings;
    bool wished = false;
    char text[16];

    for (int i = 0; i < kRows; ++i)
        if (settings->m_nSwap[i] >= 0 && settings->m_bFree[settings->m_nSwap[i]])
            settings->m_nSwap[i] = -1;
    for (int i = 0; i < kRows; ++i)
        if (settings->m_nSwap[i] == row)
            wished = true;
    int other = settings->m_nSwap[row];

    if (other == -1) {
        if (!settings->m_bFree[row] && wished)
            return;
    } else if (!settings->m_bFree[row]) {
        sprintf(text, "%u-%u", row + 1, other + 1);
        g_pGuiEngine->SetFontTemplate(gDialog, RowControl(row, kColNumber), 0x12);
        g_pGuiEngine->SetText(gDialog, RowControl(row, kColNumber), text);
        sprintf(text, "%u-%u", other + 1, row + 1);
        g_pGuiEngine->SetFontTemplate(gDialog, RowControl(other, kColNumber), 0x12);
        g_pGuiEngine->SetText(gDialog, RowControl(other, kColNumber), text);
        return;
    }
    sprintf(text, "%u", row + 1);
    g_pGuiEngine->SetFontTemplate(gDialog, RowControl(row, kColNumber), 1);
    g_pGuiEngine->SetText(gDialog, RowControl(row, kColNumber), text);
}

// The chat lines (0x00A0BB90, 0x00538EE0): the history is not ported;
// the four lines stay hidden.
void ShowChat()
{
    for (int i = 0; i < 4; ++i)
        g_pGuiEngine->SetControlVisibility(gDialog, kCtrlChatLine + i, false);
}

// 0x0053A2C0: the dialog's texts.
void InitDialog()
{
    char text[0x20];

    gInput = true;
    gSelected = -1;
    if (g_pStringEngine == NULL)
        return;
    g_pGuiEngine->SetText(gDialog, 0x863, g_pStringEngine->GetString(0x7E6));
    g_pGuiEngine->SetText(gDialog, 0x864, g_pStringEngine->GetString(0x7E4));
    g_pGuiEngine->SetText(gDialog, 0x865, g_pStringEngine->GetString(0x7E7));
    g_pGuiEngine->SetText(gDialog, 0x866, g_pStringEngine->GetString(0x7E2));
    g_pGuiEngine->SetText(gDialog, 0x867, g_pStringEngine->GetString(0x7E5));
    g_pGuiEngine->SetText(gDialog, 0x86A, g_pStringEngine->GetString(0x7E3));
    g_pGuiEngine->SetText(gDialog, kCtrlReady, g_pStringEngine->GetString(0x810));
    if (!gHost)
        for (int row = 0; row < kRows; ++row) {
            g_pGuiEngine->EnableControl(gDialog, RowControl(row, kColKind), false);
            g_pGuiEngine->EnableControl(gDialog, RowControl(row, kColKick), false);
        }
    for (int row = 0; row < kRows; ++row) {
        sprintf(text, "%u", row + 1);
        g_pGuiEngine->SetText(gDialog, RowControl(row, kColNumber), text);
    }
    ShowChat();
    g_pGuiEngine->SetEditProperties(gDialog, kCtrlChatEdit, 0x60, 0x7F);
    g_pGuiEngine->SetUserLogoImage(gDialog, kCtrlLogo, gLocalLogo);
    g_pGuiEngine->SelectControl(gDialog, kCtrlReady, gLocalReady2);
}

// 0x005394C0: the header, the selected slot's choices and the rows.
void ShowRows()
{
    CGameSettings *settings = g_pGameSettings;
    int local = LocalSlot();
    char text[0x100];

    gFilling = true;
    if (gHost && !gNetwork)
        g_pGuiEngine->SetControlVisibility(gDialog, kCtrlReady, false);
    g_pGuiEngine->EnableControl(gDialog, kCtrlReady, gReadyEnabled);
    if (gSelected < 0 || settings->m_nSlotKind[gSelected] == 1 || !gHost)
        gSelected = local;
    g_pGuiEngine->EnableControl(gDialog, kCtrlBack, gBackEnabled);
    g_pGuiEngine->SetControlVisibility(gDialog, kCtrl8C5, gB76AD);
    bool locked = gLocalReady || gLobby;
    bool ai = gSelected >= 0 && (gRows[gSelected].kind == 2 || gRows[gSelected].kind == 3);

    g_pGuiEngine->EnableControl(gDialog, kCtrlTribeDown, !gTribeFixed && !locked);
    g_pGuiEngine->EnableControl(gDialog, kCtrlTribeUp, !gTribeFixed && !locked);
    g_pGuiEngine->EnableControl(gDialog, kCtrlTeamDown, !gTeamFixed && !locked);
    g_pGuiEngine->EnableControl(gDialog, kCtrlTeamUp, !gTeamFixed && !locked);
    g_pGuiEngine->EnableControl(gDialog, kCtrlColourDown, !locked);
    g_pGuiEngine->EnableControl(gDialog, kCtrlColourUp, !locked);
    g_pGuiEngine->EnableControl(gDialog, kCtrlLogoUp, !locked && gSelected >= 0 && !ai);
    g_pGuiEngine->EnableControl(gDialog, kCtrlLogoDown, !locked && gSelected >= 0 && !ai);
    g_pGuiEngine->SetControlVisibility(gDialog, kCtrlStart, gHost);
    g_pGuiEngine->EnableControl(gDialog, kCtrlStart, gStartAllowed);
    if (!gHost)
        g_pGuiEngine->SetControlVisibility(gDialog, kCtrlBack, !gGameCenter);
    g_pGuiEngine->SetText(gDialog, kCtrlGameName, gGameName.c_str());
    g_pGuiEngine->SetText(gDialog, kCtrlMapName, gMapName.c_str());
    sprintf(text, "%u", gMapSize);
    g_pGuiEngine->SetText(gDialog, kCtrlSize, text);
    g_pGuiEngine->SetText(gDialog, kCtrlHost, gHostAddress.c_str());
    sprintf(text, "%u / %u", gHumans, gSlots);
    g_pGuiEngine->SetText(gDialog, kCtrlPlayers, text);
    SRow *selected = gSelected >= 0 ? &gRows[gSelected] : NULL;

    g_pGuiEngine->SetImages(gDialog, kCtrlColour, selected ? Image(kImgColour, selected->colour) : 0, 0);
    g_pGuiEngine->SetImages(gDialog, kCtrlTribe, selected ? Image(kImgTribe, selected->tribe) : 0, 0);
    g_pGuiEngine->SetImages(gDialog, kCtrlTeam, selected ? Image(kImgTeam, selected->team) : 0, 0);
    g_pGuiEngine->SetUserLogoImage(gDialog, kCtrlLogo, selected ? selected->logo : 0);

    for (int row = 0; row < kRows; ++row) {
        SRow &r = gRows[row];

        if (row >= gRowCount) {
            for (int column = 0; column < kColumns; ++column)
                g_pGuiEngine->SetControlVisibility(gDialog, RowControl(row, column), false);
            continue;
        }
        g_pGuiEngine->SetControlVisibility(gDialog, RowControl(row, kColNumber), true);
        // The number button: a swap. While someone wants this player's
        // slot only the two may answer; else a slot that can be taken.
        int wisher = -1;
        bool number;

        for (int i = 0; i < kRows; ++i)
            if (settings->m_nSwap[i] == LocalSlot())
                wisher = i;
        if (wisher != -1) {
            number = settings->m_nReady[LocalSlot()] != 6 && (row == LocalSlot() || row == wisher);
        } else if (settings->m_bLobby || settings->m_bClosed[row] || settings->m_nReady[LocalSlot()] == 6 ||
                   (settings->m_nReady[row] == 6 && settings->m_nSlotKind[row] != 2 &&
                    settings->m_nSlotKind[row] != 3 && !settings->m_bFree[row]) ||
                   (settings->m_bPrefixes && gRows[LocalSlot()].team != r.team)) {
            number = row == LocalSlot();
        } else {
            number = true;
        }
        g_pGuiEngine->EnableControl(gDialog, RowControl(row, kColNumber), number);
        if (r.free) {
            for (int column = kColTeam; column < kColumns; ++column)
                g_pGuiEngine->SetControlVisibility(gDialog, RowControl(row, column), false);
            g_pGuiEngine->SetImages(gDialog, RowControl(row, kColKind), Image(kImgKind, r.kind * 3),
                                    Image(kImgKind, r.kind * 3 + 1));
            g_pGuiEngine->SetTooltipID(gDialog, RowControl(row, kColKind), Image(kImgKind, r.kind * 3 + 2), 0);
            g_pGuiEngine->SetControlVisibility(gDialog, RowControl(row, kColKind), true);
            g_pGuiEngine->EnableControl(gDialog, RowControl(row, kColKind), gHost && r.enabled);
            ShowSwap(row);
            continue;
        }
        // The player's own row (and the host's AIs) can be chosen.
        bool own = false;

        if (gSelected >= 0) {
            if (r.kind == 2 || r.kind == 3)
                own = gHost;
            else if (r.kind == 1)
                own = row == LocalSlot();
        }
        g_pGuiEngine->SetFontTemplate(gDialog, RowControl(row, kColName), row != gSelected && own ? 9 : 7);
        g_pGuiEngine->EnableControl(gDialog, RowControl(row, kColName), own);
        for (int column = 0; column < kColumns; ++column)
            g_pGuiEngine->SetControlVisibility(gDialog, RowControl(row, column), true);
        g_pGuiEngine->SetImages(gDialog, RowControl(row, kColTeam), Image(kImgTeam, r.team), 0);
        g_pGuiEngine->SetText(gDialog, RowControl(row, kColName), r.name.c_str());
        g_pGuiEngine->SetImages(gDialog, RowControl(row, kColTribe), Image(kImgTribe, r.tribe), 0);
        g_pGuiEngine->SetImages(gDialog, RowControl(row, kColColour), Image(kImgColour, r.colour), 0);
        g_pGuiEngine->SetUserLogoImage(gDialog, RowControl(row, kColLogo), gNetwork ? gLogos[row] : row);
        if (r.value == 0)
            strcpy(text, "-");
        else
            sprintf(text, "%u", r.value);
        g_pGuiEngine->SetText(gDialog, RowControl(row, kColValue), text);
        g_pGuiEngine->SetImages(gDialog, RowControl(row, kColPing), Image(kImgPing, r.ping), 0);
        g_pGuiEngine->SetImages(gDialog, RowControl(row, kColReady), Image(kImgReady, r.ready), 0);
        g_pGuiEngine->SetImages(gDialog, RowControl(row, kColKind), Image(kImgKind, r.kind * 3),
                                Image(kImgKind, r.kind * 3 + 1));
        g_pGuiEngine->SetTooltipID(gDialog, RowControl(row, kColKind), Image(kImgKind, r.kind * 3 + 2), 0);
        g_pGuiEngine->EnableControl(gDialog, RowControl(row, kColKind), own && !r.b34 && r.enabled && gHost);
        ShowSwap(row);
        g_pGuiEngine->SetControlVisibility(gDialog, RowControl(row, kColKick), r.kind == 1 && !r.b34 && gHost);
    }
    gFilling = false;
}

// 0x0053A540: dialog 0x13's (and 4's) callback.
bool GameSettingsCallback(int event, int control, int value)
{
    if (g_pEventEngine == NULL)
        return false;
    if (event != 0) {
        if (gSelected < 0) {
            gSelected = LocalSlot();
            if (gSelected >= 0)
                ShowRows();
        }
        if (!gInput)
            return true;
    }
    switch (event) {
    case 0:
        gFilling = true;
        InitDialog();
        ShowRows();
        gFilling = false;
        break;
    case 1:
        if (!gFilling && (control & 0x10000))
            PlayGuiSound(1);
        break;
    case 2:
        if ((control & 0xFFFF) == kCtrlChatEdit)
            PlayGuiSound(1);
        break;
    case 3: {
        int id = control & 0xFFFF;
        int local = LocalSlot();
        CGameSettings *settings = g_pGameSettings;

        if (id >= RowControl(0, kColNumber) && id <= RowControl(7, kColNumber)) {
            int row = id - RowControl(0, kColNumber);
            bool now = false;

            if (row == local) {
                for (int i = 0; i < kRows; ++i)
                    if (settings->m_nSwap[i] == local)
                        settings->m_nSwap[i] = -1;
                settings->m_nSwap[local] = -1;
            } else if (!settings->m_bLobby) {
                // A free slot or an AI's is taken at once.
                now = settings->m_bFree[row] || settings->m_nSlotKind[row] != 1;
                if (!settings->m_bClosed[row])
                    settings->m_nSwap[local] = row;
            }
            if (now || settings->m_nSwap[row] == local) {
                gSelected = row;
                SendEvent(kSwap, (unsigned int)local, (unsigned int)row);
                settings->m_nSwap[local] = -1;
                settings->m_nSwap[row] = -1;
            } else {
                SendEvent(kSwapWish, (unsigned int)local, (unsigned int)row);
                ShowRows();
            }
            PlayGuiSound(2);
            break;
        }
        if (id >= RowControl(0, kColKind) && id <= RowControl(7, kColKind)) {
            SendEvent(kKind, (unsigned int)(id - RowControl(0, kColKind)), 0);
            PlayGuiSound(2);
            break;
        }
        if (id >= RowControl(0, kColKick) && id <= RowControl(7, kColKick)) {
            SendEvent(kKick, (unsigned int)(id - RowControl(0, kColKick)), 0);
            PlayGuiSound(2);
            break;
        }
        if (id >= RowControl(0, kColName) && id <= RowControl(7, kColName)) {
            PlayGuiSound(2);
            gSelected = id - RowControl(0, kColName);
            ShowRows();
            break;
        }
        switch (id) {
        case kCtrlBack:
            PlayGuiSound(2);
            SendEvent(kBack, 0, 0);
            break;
        case kCtrlStart:
            gInput = false;
            g_pGuiEngine->EnableControl(gDialog, kCtrlReady, false);
            for (int row = 0; row < kRows; ++row)
                if (!settings->m_bFree[row]) {
                    g_pGuiEngine->EnableControl(gDialog, RowControl(row, kColKind), false);
                    g_pGuiEngine->EnableControl(gDialog, RowControl(row, kColKick), false);
                }
            PlayGuiSound(2);
            SendEvent(kStart, 0, 0);
            break;
        case kCtrlChatEdit: {
            const char *text = g_pGuiEngine->GetText(gDialog, kCtrlChatEdit);

            if (text != NULL)
                SendEvent(kChat, (unsigned int)(unsigned long)text, 0);
            g_pGuiEngine->SetText(gDialog, kCtrlChatEdit, "");
            g_pGuiEngine->SelectControl(gDialog, kCtrlChatEdit, true);
            break;
        }
        case kCtrlTeamUp: case kCtrlTeamDown:
            SendEvent(kTeam, id == kCtrlTeamUp, (unsigned int)gSelected);
            PlayGuiSound(2);
            break;
        case kCtrlTribeUp: case kCtrlTribeDown:
            SendEvent(kTribe, id == kCtrlTribeUp, (unsigned int)gSelected);
            PlayGuiSound(2);
            break;
        case kCtrlColourUp: case kCtrlColourDown:
            SendEvent(kColour, id == kCtrlColourUp, (unsigned int)gSelected);
            PlayGuiSound(2);
            break;
        case kCtrlLogoUp: case kCtrlLogoDown:
            SendEvent(kLogo, id == kCtrlLogoUp, (unsigned int)gSelected);
            PlayGuiSound(2);
            break;
        case kCtrlChatUp: case kCtrlChatDown:
            PlayGuiSound(2);
            break;
        // Ready: the local player's swap wishes end.
        case kCtrlReady:
            for (int i = 0; i < kRows; ++i)
                if (settings->m_nSwap[i] == local)
                    settings->m_nSwap[i] = -1;
            settings->m_nSwap[local] = -1;
            SendEvent(kSwapWish, (unsigned int)local, (unsigned int)local);
            settings->m_nLocalSlot = (signed char)LocalSlot();
            SendEvent(kReady, (control & 0x10000) ? 1 : 0, 0);
            PlayGuiSound(2);
            break;
        }
        break;
    }
    case 4:
        if ((control & 0xFFFF) == kCtrlChatEdit)
            g_pGuiEngine->SetText(gDialog, kCtrlChatEdit, "");
        break;
    case 8:
        g_pGuiEngine->SetTooltip(value == -1 ? "" : g_pStringEngine->GetString(value));
        break;
    case 9:
        g_pGuiEngine->SetTooltipExt(value == -1 ? "" : g_pStringEngine->GetString(value));
        break;
    // The mouse wheel scrolls the chat (not ported).
    case 0xA:
        break;
    case 0xB:
        SendEvent(kPreview, 0, 0);
        break;
    }
    return true;
}

// The ten files of a Gfx file (0x006527B0-0x006527F8).
const char *const kGfxExtensions[] = {
    ".gfx", ".gil", ".p24", ".p25", ".p26", ".p44", ".p45", ".p46", ".pi2", ".pi4",
};

}  // namespace

// 0x004D0670: Gfx file 1 (the user logos) closed and Gfx\35.* (the
// default logos) copied over Gfx\1.*; false when a copy fails.
bool CopyDefaultLogos()
{
    char current[MAX_PATH];

    g_pGfxManager->DisableGfxFile(1);
    GetCurrentDirectoryA(sizeof(current), current);
    for (unsigned int i = 0; i < sizeof(kGfxExtensions) / sizeof(kGfxExtensions[0]); ++i) {
        std::string from = std::string(current) + "\\GFX\\35" + kGfxExtensions[i];
        std::string to = std::string(current) + "\\GFX\\1" + kGfxExtensions[i];

        if (!SetFileAttributesA(to.c_str(), FILE_ATTRIBUTE_NORMAL))
            BBSupportTracePrintF(0, "!SetFileAttributes() at file %s failed!", to.c_str());
        if (!CopyFileA(from.c_str(), to.c_str(), FALSE)) {
            BBSupportTracePrintF(0, "!CopyFile() %s->%s failed!", from.c_str(), to.c_str());
            return false;
        }
    }
    return true;
}

namespace {

// 0x004CF910: RTComp compiles Logo\Current\HerFig_0..7.png into
// Logo\Current\1.*, which are moved to Gfx\1.*. 0 when done, -6 when the
// folder is missing, -7 when the compile failed (its files are deleted).
int CompileLogos()
{
    IRTComp *compiler = RTCompGetLibInstance();
    char current[MAX_PATH];
    char text[0x100];
    int result;

    if (compiler->SetWorkingPath("Logo\\Current") != 0) {
        BBSupportTracePrintF(3, "RTComp: Could not set Working Path!");
        return -6;
    }
    GetCurrentDirectoryA(sizeof(current), current);
    // The 8 player colours to RTComp +4 (the compile does not use them).
    unsigned char colours[8][3];
    for (int i = 0; i < 8; ++i) {
        SGfxColor colour;
        g_pGfxEngine->GetPlayerColor(i, colour);
        colours[i][0] = (unsigned char)colour.red;
        colours[i][1] = (unsigned char)colour.green;
        colours[i][2] = (unsigned char)colour.blue;
    }
    compiler->SetPlayerColours(&colours[0][0]);
    std::string compiled = std::string(current) + "\\" + "Logo\\Current" + "\\1";
    std::string gfx = std::string(current) + "\\GFX\\1";

    result = compiler->Compile(8);
    if (result == 0) {
        for (unsigned int i = 0; i < sizeof(kGfxExtensions) / sizeof(kGfxExtensions[0]); ++i) {
            std::string from = compiled + kGfxExtensions[i];
            std::string to = gfx + kGfxExtensions[i];

            if (!SetFileAttributesA(to.c_str(), FILE_ATTRIBUTE_NORMAL))
                BBSupportTracePrintF(0, "!SetFileAttributes() at file %s failed!", to.c_str());
            if (!CopyFileA(from.c_str(), to.c_str(), FALSE))
                BBSupportTracePrintF(0, "!CopyFile() %s->%s failed!", from.c_str(), to.c_str());
            if (!SetFileAttributesA(from.c_str(), FILE_ATTRIBUTE_NORMAL))
                BBSupportTracePrintF(0, "!SetFileAttributes() at file %s failed!", from.c_str());
            if (!DeleteFileA(from.c_str()))
                BBSupportTracePrintF(0, "!DeleteFile() at file %s failed!", from.c_str());
        }
        return 0;
    }
    sprintf(text, "RTComp Reported Error %d!", result);
    BBSupportTracePrintF(3, text);
    // MSVC prints a NULL string as "(null)".
    sprintf(text, "RTComp Error loading file %s!", compiler->GetErrorFile() ? compiler->GetErrorFile() : "(null)");
    BBSupportTracePrintF(3, text);
    for (unsigned int i = 0; i < sizeof(kGfxExtensions) / sizeof(kGfxExtensions[0]); ++i) {
        std::string file = compiled + kGfxExtensions[i];

        if (!SetFileAttributesA(file.c_str(), FILE_ATTRIBUTE_NORMAL))
            BBSupportTracePrintF(0, "!SetFileAttributes() at file %s failed!", file.c_str());
        if (!DeleteFileA(file.c_str()))
            BBSupportTracePrintF(0, "!DeleteFile() at file %s failed!", file.c_str());
    }
    return -7;
}

class CStateLobbyGameSettings : public CGameState {
public:
    explicit CStateLobbyGameSettings(bool host);  // 0x004CD0A0
    ~CStateLobbyGameSettings();                   // 0x004CD690
    bool Update();                                // 0x004CE330
    bool OnEvent(CEvn_Event &event);              // 0x004CE550
    virtual void Refresh(bool draw);              // 0x004CDB60

private:
    void InitView(const std::string &mapName);    // 0x004D0EF0
    void OpenDialog();                            // 0x004CF330
    void CopyLogos(int first, int second);        // 0x004CEF90
    void ShowPreview();                           // 0x004CF540
    void RandomTribes();                          // 0x004CE490
    bool ScanUserflags();                         // 0x004CD740

    enum { kMaxUserflags = 1000 };

    SRow m_rows[kRows];                // +0x0004
    bool m_bHost;                      // +0x41C4
    int m_nUserflags;                  // +0x41C8
    int m_nLocalSlot;                  // +0x41CC
    std::string m_userflags[kMaxUserflags];  // +0x41D0: Logo\<name>.png
    int m_nDialog;                     // +0x8050
    bool m_bLogoChanged[kRows];        // +0x8054
};

CStateLobbyGameSettings::CStateLobbyGameSettings(bool host) : m_bHost(host), m_nUserflags(0), m_nDialog(0)
{
    CGameSettings *settings = g_pGameSettings;

    for (int i = 0; i < kRows; ++i) {
        SRow &row = m_rows[i];

        row.free = true;
        row.team = row.colour = row.tribe = row.logo = row.value = row.ping = row.ready = row.kind = 0;
        row.b34 = row.enabled = false;
        m_bLogoChanged[i] = false;
        // In a network game the host's human slots are open.
        if (settings != NULL && settings->m_nGameKind == 2 && settings->m_bHostOfGame && i != 0 &&
            ((settings->m_nSlotKind[i] != 2 && settings->m_nSlotKind[i] != 3) || settings->m_nReady[i] != 3))
            settings->m_bHuman[i] = true;
    }
    // 0x004EFF30: the map's file name without folder and extension.
    char name[0x100], ext[0x100];

    _splitpath(settings->m_mapPath.c_str(), NULL, NULL, name, ext);
    InitView(name);
    m_nLocalSlot = settings->m_nLocalSlot;
    if (settings->m_nMode == 3 && !settings->m_bLobby)
        S4Log("unported: CStateLobbyGameSettings free teams' random 0x004D0E10");
    // The logos: the defaults, compiled from Logo\Current, then the
    // userflags (Logo\*.png, at least 8) and Gfx file 1. When it cannot be
    // loaded, the first 8 userflags become the current logos and are
    // compiled again. Each error ends in the message 0x95E instead of the
    // screen.
    g_pGfxManager->DisableGfxFile(1);
    CopyDefaultLogos();
    CompileLogos();
    if (!ScanUserflags()) {
        g_pGfxEngine->SetCursorShape(true, 0);
        BBSupportTracePrintF(0, "Display Error-Dialog (No Userflags found)");
        RequestGameState(CreateStateMessageBox, 0x95E);
        return;
    }
    if (!g_pGfxManager->EnableGfxFile(1, 8, true)) {
        for (int i = 0; i < kRows; ++i) {
            char name[0x64];

            sprintf(name, "\\HerFig_%d.png", i);
            std::string to = std::string("Logo\\Current") + name;

            if (!CopyFileA(m_userflags[i].c_str(), to.c_str(), FALSE)) {
                g_pGfxEngine->SetCursorShape(true, 0);
                BBSupportTracePrintF(0, "!CopyFile() %s->%s failed!", m_userflags[i].c_str(), to.c_str());
                RequestGameState(CreateStateMessageBox, 0x95E);
                return;
            }
        }
        if (CompileLogos() != 0) {
            g_pGfxEngine->SetCursorShape(true, 0);
            BBSupportTracePrintF(0, "Display Error-Dialog (No RTCompiler-Error)");
            RequestGameState(CreateStateMessageBox, 0x95E);
            return;
        }
        if (!g_pGfxManager->EnableGfxFile(1, 8, true)) {
            g_pGfxEngine->SetCursorShape(true, 0);
            BBSupportTracePrintF(0, "Display Error-Dialog (Userflags compile error)");
            RequestGameState(CreateStateMessageBox, 0x95E);
            return;
        }
    }
    Refresh(false);
    OpenDialog();
    CopyLogos(0, 0);
    ShowPreview();
    if (!gGameCenter)
        g_pGfxEngine->SetCursorShape(true, 0);
}

CStateLobbyGameSettings::~CStateLobbyGameSettings()
{
    if (gNetwork && gLocalReady)
        CopyLogos(0, 0);
    g_pGuiEngine->CloseDialog(m_nDialog);
    gRows = NULL;
}

// 0x004D0EF0
void CStateLobbyGameSettings::InitView(const std::string &mapName)
{
    CGameSettings *settings = g_pGameSettings;

    gGameCenter = settings->m_bGameCenter;
    gMapName = mapName;
    gHost = m_bHost;
    gRows = m_rows;
    gGameName = settings->m_gameName;
    gReadyEnabled = true;
    gLocalReady = false;
    gLobby = settings->m_bLobby;
    gNetwork = !settings->m_bSingle;
    gTeamFixed = !settings->m_bFlag1;
    gRowCount = settings->m_nPlayerSlots;
    Refresh(false);
}

// 0x004CDB60: the rows and the view from g_pGameSettings; draw also
// redraws the dialog.
void CStateLobbyGameSettings::Refresh(bool draw)
{
    CGameSettings *settings = g_pGameSettings;
    int local = -1;

    if (settings == NULL)
        return;
    if (!settings->m_bGameCenter) {
        local = LocalSlot();
    } else {
        for (int i = 0; i < kRows; ++i)
            if (IsLocal(settings->m_nAddress[i])) {
                local = i;
                break;
            }
    }
    settings->m_nHumans = 0;
    bool waiting = false;

    for (int i = 0; i < settings->m_nPlayers; ++i)
        if (settings->m_nReady[i] != 6)
            waiting = true;
    for (int i = 0; i < settings->m_nPlayers; ++i) {
        SRow &row = m_rows[i];
        int kind = settings->m_nSlotKind[i];

        row.free = settings->m_bFree[i];
        if (!row.free)
            ++settings->m_nHumans;
        row.name = settings->GetSlotName(i);
        row.colour = settings->m_nColour[i];
        // A human's ping class against two limits of a configuration
        // table (0x00A31B00 good, 0x00A31BF0 bad; not reconstructed, the
        // ping is 0 alone): 0, 1 or 2.
        row.ping = 0;
        if (kind == 1 && settings->m_nPing[i] != 0)
            S4Log("unported: ping class 0x00A31B00 (Phase 10)");
        row.kind = kind;
        if (waiting)
            row.tribe = settings->m_nTribe[i];
        row.value = settings->m_n1D0[i];
        row.ready = settings->m_nReady[i];
        row.team = settings->m_nTeam[i];
        row.b34 = false;
        if (!settings->m_bLobby)
            row.enabled = settings->m_bHuman[i] || kind == 2 || kind == 3;
        else
            row.enabled = settings->m_bHostOfGame ? settings->m_bHuman[i] : false;
        if (row.logo != settings->m_nLogo[i]) {
            row.logo = settings->m_nLogo[i];
            m_bLogoChanged[i] = true;
        }
        if (i == local)
            gLocalReady = row.ready == 6;
    }
    if (local != -1) {
        gLocalColour = settings->m_nColour[local];
        gLocalLogo2 = settings->m_nLogo[local];
        gLocalTribe = settings->m_nTribe[local];
        gLocalTeam = settings->m_nTeam[local];
        if (m_bHost)
            m_rows[local].b34 = true;
        gTribeFixed = !settings->m_bRandomTribe[local];
    }
    gHumans = settings->m_nHumans;
    gMapSize = settings->m_nSize;
    // 0x004CA690/0x005746C0: the host's address from the transport,
    // "Unknown" without one (alone).
    gHostAddress = "Unknown";
    gSlots = settings->m_nPlayerSlots;
    gB76AD = settings->m_b4AD;
    gTeamFixed = !settings->m_bFlag1;
    gRows = m_rows;
    gGameName = settings->m_gameName;
    gGameFlags = settings->m_nGameFlags;
    for (int i = 0; i < kRows; ++i)
        if (i == local)
            gLocalLogo = settings->m_nLogo[i];
    if (m_bHost)
        gStartAllowed = StartAllowed();
    gLocalReady2 = settings->m_nReady[local] == 6;
    UpdateBackEnabled();
    if (draw) {
        ShowRows();
        if (g_pGfxEngine->GetCursorShape() == 4 && gGameCenter && settings->m_nReady[LocalSlot()] == 0)
            g_pGfxEngine->SetCursorShape(true, 0);
    }
}

void CStateLobbyGameSettings::OpenDialog()
{
    m_nDialog = gNetwork ? 4 : 0x13;
    gDialog = m_nDialog;
    g_pGuiEngine->OpenDialog(m_nDialog, GameSettingsCallback);
}

// 0x004CEF90: the players' userflags to Logo\Current\HerFig_<slot>.png
// (all 8, or with first or second negative the local slot's), compiled
// and loaded as Gfx file 1.
void CStateLobbyGameSettings::CopyLogos(int first, int second)
{
    CGameSettings *settings = g_pGameSettings;
    char name[0x64];

    g_pGfxManager->DisableGfxFile(1);
    if (settings == NULL || g_pNetworkEngine == NULL)
        return;
    if (first < 0 || second < 0) {
        int slot = (signed char)LocalSlot();

        sprintf(name, "\\HerFig_%d.png", slot);
        std::string to = std::string("Logo\\Current") + name;
        const std::string &from = m_userflags[settings->m_nLogo[slot]];

        if (!CopyFileA(from.c_str(), to.c_str(), FALSE))
            BBSupportTracePrintF(0, "!CopyFile() %s->%s failed!", from.c_str(), to.c_str());
    } else {
        for (int i = 0; i < 8; ++i) {
            sprintf(name, "\\HerFig_%d.png", i);
            std::string to = std::string("Logo\\Current") + name;
            const std::string &from = m_userflags[settings->m_nLogo[i]];

            if (!CopyFileA(from.c_str(), to.c_str(), FALSE))
                BBSupportTracePrintF(0, "!CopyFile() %s->%s failed!", from.c_str(), to.c_str());
        }
    }
    if (CompileLogos() != 0)
        BBSupportTracePrintF(0, "Display Error-Dialog (No RTCompiler-Error)");
    if (!g_pGfxManager->EnableGfxFile(1, 8, true))
        BBSupportTracePrintF(0, "Display Error-Dialog (Userflags compile error)");
}

// 0x004CD740: the userflags, Logo\*.PNG of 20x20 pixels and 24 bits (at
// most 1000, in the order the folder lists them); true with at least 8.
bool CStateLobbyGameSettings::ScanUserflags()
{
    const std::string folder = "Logo\\";
    std::string pattern = folder + "*" + ".PNG";
    struct _finddata_t found;
    long handle;

    m_nUserflags = 0;
    handle = _findfirst(pattern.c_str(), &found);
    if (handle != -1) {
        do {
            std::string path = folder + found.name;
            unsigned int width, height, bits;

            if (RTCompGetLibInstance()->GetPngInfo(path.c_str(), &width, &height, &bits) &&
                width == 0x14 && height == 0x14 && bits == 0x18)
                m_userflags[m_nUserflags++] = path;
        } while (_findnext(handle, &found) != -1 && m_nUserflags < kMaxUserflags);
        _findclose(handle);
    }
    return m_nUserflags > 7;
}

// 0x004CF540: the map's preview (160x160 from the map loader alone, none
// in the lobby) with the start positions. The port draws the preview the
// map selection loaded.
void CStateLobbyGameSettings::ShowPreview()
{
    CGameSettings *settings = g_pGameSettings;
    RECT rect;
    unsigned short *pixels = NULL;
    unsigned int pitch = 0;

    if (settings == NULL)
        return;
    // A random map's preview is the holder's (not in a network game).
    const unsigned short *preview = settings->m_pPreview;
    int width = settings->m_nPreviewWidth, height = settings->m_nPreviewHeight;

    if (CRandomMap::IsRandom(settings->m_mapPath, NULL)) {
        preview = !settings->m_bLobby ? g_randomMap.Preview() : NULL;
        width = height = 0xA0;
    }
    if (preview == NULL)
        return;
    g_pGuiEngine->LockOwnerImage(m_nDialog, kCtrlPreview, rect, pixels, pitch);
    if (pixels == NULL)
        return;
    DrawMapPreview(preview, pixels, pitch, width, height);
    g_pGuiEngine->UnlockOwnerImage(m_nDialog, kCtrlPreview);
}

// 0x004CE490: the host gives every "chosen by the player" tribe (5) a
// random one: Romans, Vikings, Mayas, with the Trojans of the add-on (map
// flag 1 and a product) also them (rand() & 3, 3 becoming 4).
void CStateLobbyGameSettings::RandomTribes()
{
    CGameSettings *settings = g_pGameSettings;

    if (!m_bHost)
        return;
    for (int i = 0; i < settings->m_nPlayers; ++i) {
        if (settings->m_nTribe[i] != 5)
            continue;
        if ((settings->m_nGameFlags & 1) == 0 || !TrojansAvailable()) {
            settings->m_nTribe[i] = S4Rand() % 3;
        } else {
            settings->m_nTribe[i] = S4Rand() & 3;
            if (settings->m_nTribe[i] == 3)
                settings->m_nTribe[i] = 4;
        }
    }
}

// 0x004CE330: the GUI drawn and shown at most every 30 ms; a changed logo
// redraws at once.
bool CStateLobbyGameSettings::Update()
{
    static bool started;
    bool changed = false;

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
    for (int i = 0; i < kRows; ++i) {
        if (!m_bLogoChanged[i])
            continue;
        if (!gNetwork)
            CopyLogos(-1, -1);
        changed = true;
        m_bLogoChanged[i] = false;
    }
    if (changed) {
        SettingsChanged();
        g_pGuiEngine->RenderGui();
        g_pGfxEngine->RenderFrame(false, false);
        g_pGfxEngine->ShowFrame();
    }
    // Not yet: the network engine's poll 0x0057C860 (Phase 10).
    if (g_pGameSettings != NULL) {
        bool enabled = ReadyEnabled();

        if (enabled != gReadyEnabled) {
            gReadyEnabled = enabled;
            Refresh(true);
        }
        UpdateBackEnabled();
    }
    return true;
}

bool CStateLobbyGameSettings::OnEvent(CEvn_Event &event)
{
    unsigned int wParam = event.m_event.flags, lParam = event.m_event.position;
    CGameSettings *settings = g_pGameSettings;

    switch (event.m_event.type) {
    case kEvnChar:
        if (wParam == 0x1B && !gGameCenter)
            SendEvent(kBack, 0, 0);
        return true;
    // 0x18 (the game host): the briefing first for a single player map
    // with a description (folder Singleplayer or User, not free teams),
    // else the game.
    case kStartGame: {
        int folder = MapSettingsFolder();

        if (!settings->m_description.empty() && settings->m_nGameKind == 1 && (folder == 0 || folder == 2) &&
            settings->m_nMode != 3) {
            RequestGameState(CreateStateBriefing, 0);
            return true;
        }
        g_pGfxEngine->SetCursorShape(true, 4);
        g_pGuiEngine->EnableEventInput(false);
        g_goal = settings->m_goal;
        RequestGameState(CreateStateGame, 0);
        return true;
    }
    case kChat:
        S4Log("unported: CStateLobbyGameSettings chat 0x41A (Phase 10)");
        return true;
    case kBack:
        gLocalReady = false;
        if (settings != NULL && settings->m_bLobby && settings->m_nGameKind == 2) {
            RequestGameState(CreateStateLoadGame, 3);
        } else {
            if (!m_bHost) {
                SendToHost(kHostLeave, 0);
                RequestGameState(CreateStateLobbyConnect, 1);
            }
            if (settings != NULL)
                RequestGameState(CreateStateLobbyMapSettings, !settings->m_bSingle);
        }
        delete g_pNetworkEngine;
        g_pNetworkEngine = NULL;
        delete g_pGameSettings;
        g_pGameSettings = NULL;
        return true;
    case kStart:
        if (m_bHost) {
            g_pGfxEngine->SetCursorShape(true, 4);
            RandomTribes();
            SendToHost(kHostStart, 0);
        }
        return true;
    case kWait:
        g_pGfxEngine->SetCursorShape(true, wParam != 0 ? 4 : 0);
        g_pGuiEngine->EnableEventInput(wParam == 0);
        return true;
    case kSwap: {
        SHostChange change = {(int)wParam, -1, (int)lParam};

        SendSlotSwap(&change);
        return true;
    }
    case kTeam: case kTribe: case kColour: case kLogo: {
        static const int kWhat[4] = {2, 1, 0, 4};
        SHostChange change = {(int)lParam, kWhat[event.m_event.type - kTeam], (wParam != 0) + 6};

        SendSlotChange(&change);
        return true;
    }
    case kReady: {
        SHostChange change = {LocalSlot(), 5, (int)wParam};

        SendSlotChange(&change);
        return true;
    }
    // A slot's kind: a map's AI slot between easy and hard; a slot open to
    // humans through open, easy AI, hard AI (and closed in a network game).
    case kKind: {
        int slot = (int)wParam;
        int kind = settings->m_nSlotKind[slot];

        if (!settings->m_bHuman[slot]) {
            if (kind == 2)
                settings->m_nSlotKind[slot] = 3;
            else if (kind == 3)
                settings->m_nSlotKind[slot] = 2;
        } else if (settings->m_bFree[slot] || kind == 2 || kind == 3 ||
                   (settings->m_nGameKind == 2 && settings->m_bRandomTribe[slot])) {
            if (++settings->m_nSlotKind[slot] == 4)
                settings->m_nSlotKind[slot] = settings->m_nGameKind != 2 ? 2 : 0;
            if (settings->m_nSlotKind[slot] == 2) {
                SJoinRequest request = {GetAIName(slot), 0};

                JoinPlayer(request, slot);
            } else if (settings->m_nSlotKind[slot] == 0) {
                LeavePlayer(0, slot);
            }
            gStartAllowed = StartAllowed();
        }
        SettingsChanged();
        return true;
    }
    case kKick:
        SendToHost(kHostKick, (long)wParam);
        return true;
    case kPreview:
        ShowPreview();
        return true;
    // The connection is lost: message 0x9BF, then the main menu.
    case kLost:
        RequestGameState(CreateStateMessageBox, 0x9BF);
        RequestGameState(CreateStateMainMenu, 0);
        return true;
    case kSwapWish: {
        SHostChange change = {(int)wParam, 9, (int)lParam};

        SendSlotChange(&change);
        return true;
    }
    }
    return false;
}

}  // namespace

// 0x004CD040
CGameState *CreateStateLobbyGameSettings(int host)
{
    return new CStateLobbyGameSettings(host != 0);
}

// 0x0057D300's redraw: the current state's Refresh(true) when it is the
// settings screen.
void RefreshGameSettingsScreen()
{
    CStateLobbyGameSettings *state = dynamic_cast<CStateLobbyGameSettings *>(g_pGameState);

    if (state != NULL)
        state->Refresh(true);
}
