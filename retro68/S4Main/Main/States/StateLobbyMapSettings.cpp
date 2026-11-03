// S4_Main.exe: CStateLobbyMapSettings (Main\States\StateLobbyMapSettings.cpp,
// inferred; vtable 0x005D9640), the map selection of the free game (dialog
// 0x12 of the start screens' GUI set) and of a multiplayer host (dialog
// 3): the maps of a folder with size, players and modes, sortable by
// column, the selected map's preview with the start positions, and its
// settings (players, teams, resources, mode, team setup). Reconstructed
// for the single player game; the game it starts, the random map and the
// lobby are stand-ins (S4Main/Unported.cpp).

#include <stdio.h>
#include <string.h>
#include <string>

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "ExtraCD.h"
#include "CGameType.h"
#include "X87.h"
#include "GfxManager.h"
#include "StringEngineEx.h"
#include "GuiEngine2/GuiEngine.h"
#include "GfxEngine/GfxEngine.h"
#include "Main/GameState.h"
#include "Main/States/StateLobbyMapSettings.h"
#include "Net/GameHost.h"
#include "Net/NetworkEngine.h"

CGameSettings *g_pGameSettings;        // 0x007B65C0

// Shared with the random map screen (StateLobbyMapSettings.h).
namespace MapSettings {
bool gLobby;                           // 0x007B76EC: the multiplayer host's map selection
int gPlayers;                          // 0x007B76FC
int gTeams;                            // 0x007B7700
int gResources;                        // 0x007B7708
int gMode;                             // 0x007B770C: 1 conflict, 2 cooperation, 3 free teams, 5 alone
int gSetup;                            // 0x007B7710
bool gPlayersAdjustable;               // 0x007B7726
bool gTeamsAdjustable;                 // 0x007B7727
std::string gGameName;                 // 0x007B772C (a wide string in the original)
std::string gPassword;                 // 0x007B773C
int gDialog;                           // 0x007B774C: 0x12, 3 in the lobby
unsigned char gGameFlags;              // 0x007B7750
unsigned char gProducts;               // 0x00A15880: bit 0, an add-on or Mission CD 2/3
unsigned char gGameFlags2;             // 0x007B7751: the random map's Mission CD 2 flag
unsigned char gProducts2;              // 0x00A15881
}  // namespace MapSettings

using namespace MapSettings;

namespace {

// The screen's events (the dialog callback sends them to the state).
enum {
    kBack = 0x3F, kStart = 0x40, kFolder = 0x41, kSetup = 0x42, kTeams = 0x43, kPlayers = 0x44,
    kMode = 0x45, kResources = 0x46, kSelect = 0x47, kSort = 0x48, kFlag49 = 0x49, kFlag4B = 0x4B,
    kRandomMap = 0x1B69,
};

// Controls of dialog 0x12.
enum {
    kCtrlBack = 0x96F, kCtrlTitle = 0x970, kCtrlRow = 0x971, kCtrlScrollUp = 0x97F,
    kCtrlScrollDown = 0x980, kCtrlStart = 0x981, kCtrlPlayersMore = 0x989, kCtrlPlayersLess = 0x98A,
    kCtrlPlayers = 0x98B, kCtrlPlayersTitle = 0x98C, kCtrlTeamsMore = 0x98D, kCtrlTeamsLess = 0x98E,
    kCtrlTeams = 0x98F, kCtrlTeamsTitle = 0x990, kCtrlSingleplayer = 0x991, kCtrlMultiplayer = 0x992,
    kCtrlUser = 0x993, kCtrlGameName = 0x994, kCtrlNameTitle = 0x9AA, kCtrlSortName = 0x9AB,
    kCtrlSortLast = 0x9B0, kCtrlModeTitle = 0x9B1, kCtrlResourcesTitle = 0x9B2,
    kCtrlSetupTitle = 0x9B3, kCtrlMode = 0x9B4, kCtrlResources = 0x9B5, kCtrlSetup = 0x9B6,
    kCtrlModeDown = 0x9B7, kCtrlModeUp = 0x9B8, kCtrlResourcesDown = 0x9B9, kCtrlResourcesUp = 0x9BA,
    kCtrlSetupDown = 0x9BB, kCtrlSetupUp = 0x9BC, kCtrlPasswordTitle = 0x9BD, kCtrlPassword = 0x9BE,
    kCtrlPreview = 0x9BF, kCtrl9C9 = 0x9C9, kCtrl9CA = 0x9CA, kCtrlRandomMap = 0x9CB,
    kCtrl9CC = 0x9CC, kCtrl9CD = 0x9CD,
};

enum { kRows = 7, kMaxMaps = 1000 };

// The list's rows (0x005FE328): name, size, players and the three mode
// ticks.
const int kRowControls[kRows][6] = {
    {0x971, 0x982, 0x978, 0x995, 0x99C, 0x9A3}, {0x972, 0x983, 0x979, 0x996, 0x99D, 0x9A4},
    {0x973, 0x984, 0x97A, 0x997, 0x99E, 0x9A5}, {0x974, 0x985, 0x97B, 0x998, 0x99F, 0x9A6},
    {0x975, 0x986, 0x97C, 0x999, 0x9A0, 0x9A7}, {0x976, 0x987, 0x97D, 0x99A, 0x9A1, 0x9A8},
    {0x977, 0x988, 0x97E, 0x99B, 0x9A2, 0x9A9},
};

// A map of the list (0x58 bytes, new per file).
struct SMapEntry {
    std::string name;                  // +0x00: the file name without ".map"
    std::string path;                  // +0x10
    int players;                       // +0x20
    int size;                          // +0x24
    int players2;                      // +0x28
    int mode;                          // +0x2C
    bool conflict;                     // +0x30
    bool alone;                        // +0x31: mode 5 (single player only)
    bool freeTeams;                    // +0x32
    bool b33;                          // +0x33
    bool cooperation;                  // +0x34
    bool b35;                          // +0x35
    bool multiplayer;                  // +0x36
    bool fixedPlayers;                 // +0x37: player count not adjustable
    bool fixedTeams;                   // +0x38
    bool fixedResources;               // +0x39
    int x3C;                           // +0x3C
    int setups;                        // +0x40
    int resources;                     // +0x44
    std::string setupName;             // +0x48
};

bool gEscapeToLobby;                   // 0x007B7788
int gMapCount;                         // 0x007B76F0
int gFolder;                           // 0x007B76F4: 0 Singleplayer, 1 Multiplayer, 2 User
SMapEntry **gMaps;                     // 0x007B76F8
int gSelection = -1;                   // 0x007B7704
std::string gSetupName;                // 0x007B7714
bool gModeAdjustable;                  // 0x007B7724
bool gResourcesAdjustable;             // 0x007B7725
bool gSetupAdjustable;                 // 0x007B7728
const char *const kFolders[3] = {      // 0x007B7758, 0x007B7768, 0x007B7778
    "Singleplayer", "Multiplayer", "User",
};
SMapEntry *gMapArray[kMaxMaps];        // 0x007B778C
DWORD gLastFrame;                      // 0x007B7748 (inferred)

// The dialog callback's state.
bool gFilling;                         // 0x00A1587A: the callback is filling the dialog
int gClickedMap;                       // 0x00A1587C
int gScroll;                           // 0x00A15884

void SendEvent(unsigned int type, unsigned int wParam)
{
    CEvn_Event event(type, wParam, 0, 0);

    g_pEventEngine->SendAMessage(event);
}

bool Available(CExtraCD *product)
{
    return product != NULL && product->IsAvailable();
}

// 0x0053CF10: the player and team counts.
void ShowCounts()
{
    char text[256];

    wsprintfA(text, "%d", gPlayers);
    g_pGuiEngine->SetText(gDialog, kCtrlPlayers, text);
    wsprintfA(text, "%d", gTeams);
    g_pGuiEngine->SetText(gDialog, kCtrlTeams, text);
}

// 0x0053CF90: the seven visible rows from the scroll position, the
// selected map in red (font 2), and which settings can be changed.
void FillList()
{
    char text[256];

    gFilling = true;
    for (int row = 0; row < kRows; ++row) {
        const int *control = kRowControls[row];
        int index = gScroll + row;

        // The original compares the row (not the index) with the count.
        if (row >= gMapCount) {
            for (int i = 0; i < 6; ++i)
                g_pGuiEngine->SetControlVisibility(gDialog, control[i], false);
            continue;
        }
        SMapEntry *map = gMaps[index];
        int font = index == gSelection ? 2 : 1;

        g_pGuiEngine->SetText(gDialog, control[0], map->name.c_str());
        g_pGuiEngine->SetControlVisibility(gDialog, control[0], true);
        g_pGuiEngine->SetFontTemplate(gDialog, control[0], font);
        wsprintfA(text, " %d ", map->size);
        g_pGuiEngine->SetText(gDialog, control[1], text);
        g_pGuiEngine->SetControlVisibility(gDialog, control[1], true);
        g_pGuiEngine->SetFontTemplate(gDialog, control[1], font);
        if (!map->fixedPlayers)
            wsprintfA(text, "%d-%d", 1, map->players);
        else
            wsprintfA(text, "%d", map->players);
        g_pGuiEngine->SetText(gDialog, control[2], text);
        g_pGuiEngine->SetControlVisibility(gDialog, control[2], true);
        g_pGuiEngine->SetFontTemplate(gDialog, control[2], font);
        g_pGuiEngine->SetControlVisibility(gDialog, control[3], map->conflict);
        g_pGuiEngine->SetControlVisibility(gDialog, control[4], gLobby ? map->cooperation : map->alone);
        g_pGuiEngine->SetControlVisibility(gDialog, control[5], map->freeTeams);
    }
    g_pGuiEngine->EnableControl(gDialog, kCtrlPlayersLess, gPlayersAdjustable);
    g_pGuiEngine->EnableControl(gDialog, kCtrlPlayersMore, gPlayersAdjustable);
    g_pGuiEngine->EnableControl(gDialog, kCtrlTeamsLess, gTeamsAdjustable);
    g_pGuiEngine->EnableControl(gDialog, kCtrlTeamsMore, gTeamsAdjustable);
    g_pGuiEngine->EnableControl(gDialog, kCtrlResourcesDown, gResourcesAdjustable);
    g_pGuiEngine->EnableControl(gDialog, kCtrlResourcesUp, gResourcesAdjustable);
    g_pGuiEngine->EnableControl(gDialog, kCtrlSetupDown, gSetupAdjustable);
    g_pGuiEngine->EnableControl(gDialog, kCtrlSetupUp, gSetupAdjustable);
    gFilling = false;
    g_pGuiEngine->EnableControl(gDialog, kCtrlModeDown, gModeAdjustable);
    g_pGuiEngine->EnableControl(gDialog, kCtrlModeUp, gModeAdjustable);
    g_pGuiEngine->EnableControl(gDialog, kCtrlStart, gMapCount > 0);
    g_pGuiEngine->SetText(gDialog, kCtrl9CA, "");
    g_pGuiEngine->SetControlVisibility(gDialog, kCtrl9C9, false);
}

// 0x0053D690: the settings panel, then the list.
void ShowPanel()
{
    static const int kFolderRadio[3] = {kCtrlSingleplayer, kCtrlMultiplayer, kCtrlUser};
    // 0x0053D8D0: the modes' names.
    static const int kModeText[5] = {0x7F8, 0x7F9, 0x7FA, 0x905, 0x7FB};

    g_pGuiEngine->SetText(gDialog, kCtrlGameName, gGameName.c_str());
    g_pGuiEngine->SelectControl(gDialog, gFolder == 1 || gFolder == 2 ? kFolderRadio[gFolder]
                                                                       : kCtrlSingleplayer, true);
    ShowCounts();
    FillList();
    switch (gResources) {
    case 1:
        g_pGuiEngine->SetText(gDialog, kCtrlResources, g_pStringEngine->GetString(0x808));
        break;
    case 2:
        g_pGuiEngine->SetText(gDialog, kCtrlResources, g_pStringEngine->GetString(0x801));
        break;
    case 3:
        g_pGuiEngine->SetText(gDialog, kCtrlResources, g_pStringEngine->GetString(0x7FE));
        break;
    }
    if (gMode >= 1 && gMode <= 5)
        g_pGuiEngine->SetText(gDialog, kCtrlMode, g_pStringEngine->GetString(kModeText[gMode - 1]));
    g_pGuiEngine->SetText(gDialog, kCtrlSetup, gSetupName.c_str());
    g_pGuiEngine->SetText(gDialog, kCtrlPassword, gPassword.c_str());
    if (g_pGameSettings->m_bProduct1) {
        g_pGuiEngine->SelectControl(gDialog, kCtrl9CC, true);
        g_pGuiEngine->EnableControl(gDialog, kCtrl9CC, false);
    } else if (g_pGameSettings->m_nEditable == 1) {
        g_pGuiEngine->EnableControl(gDialog, kCtrl9CC, true);
    } else {
        g_pGuiEngine->EnableControl(gDialog, kCtrl9CC, true);
        g_pGuiEngine->SelectControl(gDialog, kCtrl9CC, false);
        g_pGuiEngine->EnableControl(gDialog, kCtrl9CC, false);
    }
}

// 0x0053D8F0: the dialog's titles and the controls the products allow.
void InitDialog()
{
    if (g_pStringEngine == NULL)
        return;
    if (Available(g_pAddOn) || Available(g_pMissionCD2) || Available(g_pMissionCD3))
        gProducts |= 1;
    else
        gProducts &= ~1;
    g_pGuiEngine->SetText(gDialog, kCtrlTitle, g_pStringEngine->GetString(0x7E1));
    g_pGuiEngine->SetText(gDialog, kCtrlPlayersTitle, g_pStringEngine->GetString(0x80E));
    g_pGuiEngine->SetText(gDialog, kCtrlTeamsTitle, g_pStringEngine->GetString(0x819));
    g_pGuiEngine->SetText(gDialog, kCtrlNameTitle, g_pStringEngine->GetString(0x7F1));
    g_pGuiEngine->SetText(gDialog, kCtrlResourcesTitle, g_pStringEngine->GetString(0x805));
    g_pGuiEngine->SetText(gDialog, kCtrlModeTitle, g_pStringEngine->GetString(0x802));
    g_pGuiEngine->SetText(gDialog, kCtrlSetupTitle, g_pStringEngine->GetString(0x807));
    g_pGuiEngine->SetText(gDialog, kCtrlPasswordTitle, g_pStringEngine->GetString(0x80C));
    g_pGuiEngine->SetEditProperties(gDialog, kCtrlPassword, 8, 0x7F);
    g_pGuiEngine->SetEditProperties(gDialog, kCtrlGameName, 0x20, 4);
    g_pGuiEngine->SetText(gDialog, kCtrl9CA, g_pStringEngine->GetString(0x804));
    g_pGuiEngine->SetText(gDialog, kCtrl9CD, g_pStringEngine->GetString(0x129));
    bool extra = Available(g_pAddOn) || Available(g_pMissionCD2);

    g_pGuiEngine->SetControlVisibility(gDialog, kCtrl9CD, extra);
    g_pGuiEngine->SetControlVisibility(gDialog, kCtrl9CC, extra);
    g_pGuiEngine->SelectControl(gDialog, kCtrl9CC, (gProducts & 1) != 0);
    g_pGuiEngine->EnableControl(gDialog, kCtrlRandomMap,
                                Available(g_pMissionCD) || Available(g_pAddOn) ||
                                    Available(g_pMissionCD2) || Available(g_pMissionCD3));
    g_pGuiEngine->EnableControl(gDialog, kCtrlSingleplayer, gDialog == 0x12);
}

// 0x0053D5F0: a row was clicked.
void RowClicked(int row)
{
    gClickedMap = row + gScroll;
    SendEvent(kSelect, (unsigned int)gClickedMap);
    PlayGuiSound(2);
}

// 0x0053DC40: dialog 0x12's (and 3's) callback.
bool MapSettingsCallback(int event, int control, int value)
{
    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    case 0:
        gClickedMap = 0;
        gScroll = 0;
        gFilling = true;
        InitDialog();
        ShowPanel();
        gFilling = false;
        break;
    case 1:
        if (!gFilling)
            PlayGuiSound((control & 0x10000) ? 1 : 0);
        break;
    // An edit field's text was entered: the game name.
    case 2:
        if ((control & 0xFFFF) == kCtrlGameName) {
            const char *text;

            PlayGuiSound(2);
            if ((text = g_pGuiEngine->GetText(gDialog, kCtrlGameName)) != NULL)
                gGameName = text;
            PlayGuiSound(2);
        }
        break;
    case 3: {
        int id = control & 0xFFFF;

        if (id >= kCtrlRow && id < kCtrlRow + kRows) {
            RowClicked(id - kCtrlRow);
            break;
        }
        if (id >= kCtrlSortName && id <= kCtrlSortLast) {
            PlayGuiSound(2);
            SendEvent(kSort, (unsigned int)(id - kCtrlSortName));
            break;
        }
        switch (id) {
        case kCtrlScrollUp:
            if (gScroll > 0) {
                --gScroll;
                PlayGuiSound(2);
                FillList();
            }
            break;
        case kCtrlScrollDown:
            if (gScroll + kRows < gMapCount) {
                ++gScroll;
                PlayGuiSound(2);
                FillList();
            }
            break;
        case kCtrlBack:
            SendEvent(kBack, 0);
            break;
        // The game name is cut to 32 characters (the original appends the
        // rest of the edit text only up to there).
        case kCtrlStart:
            gGameFlags = gProducts;
            if (gGameName.length() > 0x20)
                gGameName.erase(0x20);
            PlayGuiSound(2);
            SendEvent(kStart, 0);
            break;
        case kCtrlPlayersMore:
            PlayGuiSound(2);
            SendEvent(kPlayers, 1);
            break;
        case kCtrlPlayersLess:
            PlayGuiSound(2);
            SendEvent(kPlayers, 0);
            break;
        case kCtrlTeamsMore:
            PlayGuiSound(2);
            SendEvent(kTeams, 1);
            break;
        case kCtrlTeamsLess:
            PlayGuiSound(2);
            SendEvent(kTeams, 0);
            break;
        case kCtrlSingleplayer:
        case kCtrlMultiplayer:
        case kCtrlUser:
            if (gFolder != id - kCtrlSingleplayer) {
                gScroll = 0;
                SendEvent(kFolder, (unsigned int)(id - kCtrlSingleplayer));
            }
            break;
        case kCtrlModeDown:
            PlayGuiSound(2);
            SendEvent(kMode, 0);
            break;
        case kCtrlModeUp:
            PlayGuiSound(2);
            SendEvent(kMode, 1);
            break;
        case kCtrlResourcesDown:
            PlayGuiSound(2);
            SendEvent(kResources, 0);
            break;
        case kCtrlResourcesUp:
            PlayGuiSound(2);
            SendEvent(kResources, 1);
            break;
        case kCtrlSetupDown:
            PlayGuiSound(2);
            SendEvent(kSetup, 0);
            break;
        case kCtrlSetupUp:
            PlayGuiSound(2);
            SendEvent(kSetup, 1);
            break;
        case kCtrl9C9:
            SendEvent(kFlag49, (control & 0x10000) ? 1 : 0);
            break;
        case kCtrlRandomMap:
            if (Available(g_pAddOn) || Available(g_pMissionCD2)) {
                PlayGuiSound(2);
                SendEvent(kRandomMap, 0);
            }
            break;
        case kCtrl9CC:
            SendEvent(kFlag4B, (control & 0x10000) ? 1 : 0);
            break;
        }
        break;
    }
    case 8:
        g_pGuiEngine->SetTooltip(value == -1 ? "" : g_pStringEngine->GetString(value));
        break;
    case 9:
        g_pGuiEngine->SetTooltipExt(value == -1 ? "" : g_pStringEngine->GetString(value));
        break;
    // The mouse wheel scrolls the list.
    case 0xA:
        if ((short)(control >> 16) > 0) {
            if (gScroll > 0) {
                --gScroll;
                PlayGuiSound(2);
                FillList();
            }
        } else if ((short)(control >> 16) < 0 && gScroll + kRows < gMapCount) {
            ++gScroll;
            PlayGuiSound(2);
            FillList();
        }
        break;
    // A double click selects the clicked map again.
    case 0xB:
        SendEvent(kSelect, (unsigned int)gClickedMap);
        break;
    }
    return true;
}

}  // namespace

// 0x004CF690: the preview (pixels into the 160x160 owner image as a
// parallelogram, each row shifted right by half its distance from the
// bottom) and the players' start numbers (job images 0x34 + player).
void DrawMapPreview(const unsigned short *preview, unsigned short *pixels, unsigned int pitch,
                    int width, int height)
{
    bool rgb555 = g_pGfxEngine->GetGfxMode() == 1;
    // x87 (S4Main/X87.h): the int times float products are exact before
    // the truncation; only the scale's quotient is cut toward zero (160 /
    // 960 gives 0.16666666f, so a start at y 768 lands on row 127).
    float stepX = (float)width * 0.00625f, stepY = (float)height * 0.00625f;
    int row, shift;

    for (row = 3, shift = 0x9D; shift > 3; ++row, --shift) {
        const unsigned short *source = preview + (int)((float)row * stepY) * width;
        unsigned short *target = (unsigned short *)((unsigned char *)pixels + (pitch * row) / 2 * 2) +
                                 shift / 2;

        for (int column = 3; column < 0x9D; ++column) {
            unsigned short color = source[(int)((float)column * stepX)];

            // The original's 555 to 565 conversion (it loses bit 4 of
            // green and red's lowest bit).
            if (!rgb555)
                color = (unsigned short)(((color & 0x3DE0) << 1) | (color & 0xF));
            target[column] = color;
        }
    }
    float scale = X87Chop(160.0 / (double)g_pGameSettings->m_nSize);
    int players = g_pGameSettings->m_nPlayers;

    for (int player = 0; player < players && player < kSettingsPlayers; ++player) {
        int y = (int)((float)g_pGameSettings->m_nStartY[player] * scale);
        int x = (int)((float)g_pGameSettings->m_nStartX[player] * scale) + (0xA0 - y) / 2;
        SGfxGuiImage image;

        g_pGfxManager->GetJobImage(&image, (unsigned int)(0x34 + player));
        if (image.image == NULL || image.palette == NULL)
            continue;
        int imageWidth = S4ReadLE16(image.image), imageHeight = S4ReadLE16(image.image + 2);
        int originX = (short)S4ReadLE16(image.image + 4), originY = (short)S4ReadLE16(image.image + 6);
        const unsigned char *data = image.image + 0xC;

        // Run-length data: a colour, or 0 n / 1 n skipping n pixels (n = 0
        // ends the row).
        for (int line = 0; line < imageHeight; ++line) {
            for (int column = 0; column < imageWidth; ++column) {
                unsigned char code = *data++;

                if (code > 1) {
                    unsigned int at = (unsigned int)((line - originY + y) * (int)pitch) / 2 -
                                      originX + column + x;

                    pixels[at] = S4ReadLE16(image.palette + code * 2);
                    continue;
                }
                int skip = *data++;

                if (skip == 0)
                    break;
                skip -= 1;
                line += skip / imageWidth;
                column += skip % imageWidth;
                if (column >= imageWidth) {
                    ++line;
                    column -= imageWidth;
                }
            }
        }
    }
}

namespace {

// 0x004D3170: the address the game is set up with; 127.0.0.1 alone.
unsigned int LocalAddress()
{
    if (g_pNetworkEngine->m_bNetwork) {
        S4Log("unported: LocalAddress 0x0057B320 (Phase 10)");
        return 0;
    }
    return 0x0100007F;
}

class CStateLobbyMapSettings : public CGameState {
public:
    explicit CStateLobbyMapSettings(bool lobby);  // 0x004D1950
    ~CStateLobbyMapSettings();                    // 0x004D1D90
    bool Update();                                // 0x004D2620
    bool OnEvent(CEvn_Event &event);              // 0x004D2690

private:
    int ScanMaps();                    // 0x004D1DF0
    void FreeMaps();                   // 0x004D2530
    void OpenDialog();                 // 0x004D3190
    void Select(int index);            // 0x004D31C0
    void Refresh();                    // 0x004D3710
    void Sort();                       // 0x004D3720
    int Compare(int first, int second);  // 0x004D3780

    bool m_bLobby;                     // +0x04
    int m_nSortColumn;                 // +0x08
    bool m_bAscending;                 // +0x0C
    int m_nDialog;                     // +0x10
};

// Not yet: the network object (0x00A32A38) is deleted first.
CStateLobbyMapSettings::CStateLobbyMapSettings(bool lobby)
    : m_bLobby(lobby), m_nSortColumn(0), m_bAscending(true), m_nDialog(0)
{
    gEscapeToLobby = false;
    gLobby = lobby;
    delete g_pGameSettings;
    g_pGameSettings = new CGameSettings;
    memset(gMapArray, 0, sizeof(gMapArray));
    gSetup = 0;
    gFolder = lobby ? 1 : 0;
    OpenDialog();
    gMaps = gMapArray;
    // The game's name: text 0x315 ("%s's Game" when it is "dummy") with
    // the player's name, at most 31 characters.
    std::string format = g_pStringEngine->GetString(0x315);
    char name[0x200];

    if (format == "dummy")
        format = "%s's Game";
    _snprintf(name, sizeof(name), format.c_str(), GetPlayerName());
    name[0x1F] = 0;
    gGameName = name;
    ScanMaps();
}

CStateLobbyMapSettings::~CStateLobbyMapSettings()
{
    g_pGuiEngine->CloseDialog(m_nDialog);
    FreeMaps();
}

void CStateLobbyMapSettings::OpenDialog()
{
    m_nDialog = m_bLobby ? 3 : 0x12;
    gDialog = m_nDialog;
    g_pGuiEngine->OpenDialog(m_nDialog, MapSettingsCallback);
}

void CStateLobbyMapSettings::FreeMaps()
{
    for (int i = 0; i < kMaxMaps; ++i) {
        delete gMapArray[i];
        gMapArray[i] = NULL;
    }
    gMaps = NULL;
    gMapCount = 0;
}

// Every "Map\<folder>\*.MAP" whose information loads and that is neither a
// campaign nor an editor map, needs no product the user lacks and can be
// played alone (in the lobby: by two players or more).
int CStateLobbyMapSettings::ScanMaps()
{
    std::string folder = std::string("Map\\") + kFolders[gFolder] + "\\";
    struct _finddata_t found;
    long find;
    int count = 0;

    g_pGfxEngine->SetCursorShape(true, 4);
    g_pGuiEngine->EnableEventInput(false);
    FreeMaps();
    if ((find = _findfirst((folder + "*" + ".MAP").c_str(), &found)) != -1) {
        do {
            if (count >= kMaxMaps)
                break;
            SMapEntry *map = new SMapEntry;
            std::string path = folder + found.name;
            CGameSettings *settings = g_pGameSettings;

            gMapArray[count] = map;
            if (!settings->LoadMap(path, !gLobby, 0x0100007F, false, 0) || settings->m_bCampaign ||
                settings->m_bEditor ||
                (settings->m_bProduct1 && settings->m_bProduct2 && !Available(g_pAddOn)) ||
                (settings->m_bProduct1 && !Available(g_pAddOn) && !Available(g_pMissionCD2)) ||
                ((settings->m_bProduct4 || settings->m_bProduct3) && !Available(g_pMissionCD2)) ||
                !(gLobby ? settings->m_bMultiplayer : settings->m_bSinglePlayer)) {
                delete map;
                gMapArray[count] = NULL;
                continue;
            }
            map->size = settings->m_nSize;
            map->players2 = settings->m_nPlayers;
            map->players = settings->m_nPlayers;
            map->path = path;
            map->mode = settings->m_nMode;
            map->multiplayer = settings->m_bMultiplayer;
            map->conflict = settings->m_bConflict;
            map->freeTeams = settings->m_bFreeTeams;
            map->b33 = settings->m_bFlag5;
            map->alone = gLobby ? false : settings->m_bAlone;
            map->cooperation = settings->m_bCooperation;
            map->b35 = false;
            map->x3C = 0;
            map->resources = settings->m_nResources;
            map->fixedPlayers = !(settings->m_bNoFlag2 && settings->m_bFlag1);
            map->fixedTeams = !settings->m_bFlag1;
            map->fixedResources = !settings->m_bFlag0;
            map->setups = settings->m_nSetups;
            map->setupName = settings->m_setupName;
            // The name ends where ".MAP" is found in its upper case copy.
            std::string upper = found.name;
            char *buffer = &upper[0];
            const char *extension;

            _strupr(buffer);
            extension = strstr(buffer, ".MAP");
            map->name.assign(found.name, extension != NULL ? (size_t)(extension - buffer)
                                                           : strlen(found.name));
            ++count;
        } while (_findnext(find, &found) == 0);
        _findclose(find);
    }
    gMaps = gMapArray;
    gMapCount = count;
    Sort();
    gSelection = gMapCount != 0 ? 0 : -1;
    Select(gSelection);
    g_pGfxEngine->SetCursorShape(true, 0);
    g_pGuiEngine->EnableEventInput(true);
    return count;
}

// 0x004D3780: the column's order of two maps; a tie goes to the next
// column (at most six tries). Integers sort small first, the flags set
// first, before the direction is applied.
int CStateLobbyMapSettings::Compare(int first, int second)
{
    SMapEntry *a = gMapArray[first], *b = gMapArray[second];
    int column = m_nSortColumn, result = 0;
    bool decided = false;

    for (int tries = 0; tries < 6 && !decided; ++tries) {
        switch (column) {
        case 0:
            if ((result = _stricmp(a->name.c_str(), b->name.c_str())) != 0)
                decided = true;
            break;
        case 1:
            if (a->size != b->size) {
                result = a->size < b->size ? -1 : 1;
                decided = true;
            }
            break;
        case 2:
            if (a->players != b->players) {
                result = a->players < b->players ? -1 : 1;
                decided = true;
            }
            break;
        case 3:
            if (a->conflict != b->conflict) {
                result = a->conflict < b->conflict ? 1 : -1;
                decided = true;
            }
            break;
        case 4: {
            bool flagA = gLobby ? a->b33 : a->alone, flagB = gLobby ? b->b33 : b->alone;

            if (flagA != flagB) {
                result = flagA < flagB ? 1 : -1;
                decided = true;
            }
            break;
        }
        }
        if (!decided && ++column == 6)
            column = 0;
    }
    if (!decided)
        return 0;
    return result ^ (m_bAscending ? -1 : 0);
}

// 0x004D3720: bubble sort; a pair is swapped when Compare is negative.
void CStateLobbyMapSettings::Sort()
{
    for (int pass = 0; pass < gMapCount - 1; ++pass)
        for (int i = 0; i < gMapCount - 1; ++i)
            if (Compare(i, i + 1) < 0) {
                SMapEntry *swap = gMapArray[i];

                gMapArray[i] = gMapArray[i + 1];
                gMapArray[i + 1] = swap;
            }
}

void CStateLobbyMapSettings::Refresh()
{
    Sort();
    ShowPanel();
}

// 0x004D31C0: the map's full information and preview are loaded.
void CStateLobbyMapSettings::Select(int index)
{
    if (index == -1) {
        gPlayersAdjustable = gResourcesAdjustable = gTeamsAdjustable = gSetupAdjustable = false;
        gPlayers = gTeams = gResources = gSetup = 0;
        gSetupName.erase();
        gMode = 0;
        gGameFlags = 0;
        Refresh();
        return;
    }
    SMapEntry *map = gMapArray[index];

    if (map == NULL) {
        Refresh();
        return;
    }
    gPlayersAdjustable = !map->fixedPlayers;
    gResourcesAdjustable = !map->fixedResources;
    gTeamsAdjustable = !map->fixedTeams;
    g_pGameSettings->LoadMap(map->path, true, 0, true, gSetup);
    if (g_pGameSettings->m_bProduct1) {
        g_pGuiEngine->EnableControl(m_nDialog, kCtrl9CC, true);
        g_pGuiEngine->SelectControl(m_nDialog, kCtrl9CC, true);
        g_pGuiEngine->EnableControl(m_nDialog, kCtrl9CC, false);
    } else if (g_pGameSettings->m_nEditable == 1) {
        g_pGuiEngine->EnableControl(m_nDialog, kCtrl9CC, true);
    } else {
        g_pGuiEngine->EnableControl(m_nDialog, kCtrl9CC, true);
        g_pGuiEngine->SelectControl(m_nDialog, kCtrl9CC, false);
        g_pGuiEngine->EnableControl(m_nDialog, kCtrl9CC, false);
    }
    gPlayers = g_pGameSettings->m_nPlayers;
    gTeams = g_pGameSettings->m_nTeams;
    gSetupAdjustable = map->setups != 1;
    gResources = map->resources;
    gMode = map->mode;
    gSetupName = g_pGameSettings->m_setupName;
    if (gLobby)
        map->alone = false;
    gModeAdjustable = map->b33 + map->freeTeams + map->alone + map->conflict > 1;
    g_pGuiEngine->EraseOwnerImage(m_nDialog, kCtrlPreview);
    if (g_pGameSettings->m_pPreview != NULL) {
        RECT rect;
        unsigned short *pixels = NULL;
        unsigned int pitch = 0;

        g_pGuiEngine->LockOwnerImage(m_nDialog, kCtrlPreview, rect, pixels, pitch);
        if (pixels != NULL) {
            DrawMapPreview(g_pGameSettings->m_pPreview, pixels, pitch, g_pGameSettings->m_nPreviewWidth,
                           g_pGameSettings->m_nPreviewHeight);
            g_pGuiEngine->UnlockOwnerImage(m_nDialog, kCtrlPreview);
        }
    }
    Refresh();
}

// The GUI is drawn and shown at most every 30 ms.
bool CStateLobbyMapSettings::Update()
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

bool CStateLobbyMapSettings::OnEvent(CEvn_Event &event)
{
    unsigned int wParam = event.m_event.flags;

    switch (event.m_event.type) {
    // Escape goes back (to the lobby when it came from there).
    case kEvnChar:
        if (wParam == 0x1B)
            SendEvent(gEscapeToLobby ? 0x72 : kBack, 0);
        return true;
    case kBack:
        if (m_bLobby)
            RequestGameState(CreateStateLobbyConnect, 0);
        else
            RequestGameState(CreateStateLocalType, 1);
        delete g_pGameSettings;
        g_pGameSettings = NULL;
        return true;
    // 0x004D2840: a new network engine as host, the full map with the
    // screen's choices, the game settings state, the players join.
    case kStart: {
        CGameSettings *settings = g_pGameSettings;

        g_pGfxEngine->SetCursorShape(true, 1);
        delete g_pNetworkEngine;
        g_pNetworkEngine = new INetworkEngine(m_bLobby);
        if (!g_pNetworkEngine->Init(true, 0, 0, 0) && m_bLobby) {
            gEscapeToLobby = true;
            S4Log("unported: network engine error message 0x004D28C0 (dialog 0x14)");
            return true;
        }
        settings->LoadMap(gMapArray[gSelection]->path, !m_bLobby, LocalAddress(), true, 0, g_nDifficulty);
        settings->m_nTeams = gTeams;
        settings->m_nPlayerSlots = gPlayers;
        settings->m_nPlayers = gPlayers;
        settings->m_nResources = gResources;
        settings->m_nMode = gMode;
        settings->m_gameName = gGameName;
        settings->m_nGameKind = m_bLobby ? 2 : 1;
        settings->m_n2B4 = 0;
        int local = LocalSlot();
        if (settings->m_nLocalSlot == -1)
            settings->m_nLocalSlot = (signed char)local;
        settings->m_nGameFlags = gGameFlags;
        for (int i = 0; i < settings->m_nPlayerSlots; ++i)
            settings->m_nTeam[i] = (unsigned int)settings->m_nTeam[i] % (unsigned int)settings->m_nTeams;
        if (gMode == 5) {
            settings->m_b2BC = true;
            settings->m_n2C0 = 1;
        }
        if (gMode == 3) {
            unsigned int slots = settings->m_nPlayerSlots;

            for (int i = 0; i < settings->m_nTeams; ++i)
                settings->m_nTeamPlayers[i] = (slots >> 1) + (slots & 1);
        }
        settings->m_bHostOfGame = true;
        RequestGameState(CreateStateLobbyGameSettings, 1);
        SendToHost(kHostJoinPlayers, 0);
        return true;
    }
    case kFolder:
        gSetup = 0;
        gFolder = (int)wParam;
        gMapCount = ScanMaps();
        return true;
    case kSetup:
        if (gSelection < 0)
            return true;
        if (wParam != 0)
            gSetup = gSetup == gMapArray[gSelection]->setups - 1 ? 0 : gSetup + 1;
        else
            gSetup = gSetup == 0 ? gMapArray[gSelection]->setups - 1 : gSetup - 1;
        Select(gSelection);
        return true;
    case kTeams:
        if (wParam != 0) {
            if (gTeams == gPlayers)
                return true;
            if (gMode == 3 && gTeams >= 2) {
                Refresh();
                return true;
            }
            ++gTeams;
        } else {
            if (gTeams == 1 || (gMode != 5 && gTeams <= 2))
                return true;
            --gTeams;
        }
        Refresh();
        return true;
    case kPlayers:
        if (wParam != 0) {
            if (gSelection < 0 || gPlayers == gMapArray[gSelection]->players)
                return true;
            ++gPlayers;
        } else {
            // As in the original, the teams drop by one (not to the player
            // count) when there are more.
            if (gPlayers == 1 || (gPlayers != 5 && gPlayers <= 2))
                return true;
            --gPlayers;
            if (gTeams > gPlayers)
                --gTeams;
        }
        Refresh();
        return true;
    // The next mode the map supports (4 never).
    case kMode: {
        if (gSelection < 0)
            return true;
        SMapEntry *map = gMaps[gSelection];

        for (;;) {
            if (wParam != 0) {
                if (++gMode > 6)
                    gMode = 1;
            } else if (--gMode == 0) {
                gMode = 5;
            }
            if ((gMode == 1 && map->conflict) || (gMode == 2 && map->cooperation)) {
                gPlayersAdjustable = !map->fixedPlayers;
                gTeamsAdjustable = !map->fixedTeams;
                gTeams = g_pGameSettings->m_nPlayers;
                gPlayers = g_pGameSettings->m_nPlayers;
                break;
            }
            if (gMode == 3 && map->freeTeams) {
                gPlayersAdjustable = !map->fixedPlayers;
                gTeams = 2;
                gTeamsAdjustable = !map->fixedTeams;
                gPlayers = g_pGameSettings->m_nPlayers;
                break;
            }
            if (gMode == 5 && map->alone) {
                gPlayersAdjustable = gTeamsAdjustable = false;
                gTeams = gPlayers = 1;
                break;
            }
        }
        Refresh();
        return true;
    }
    case kResources:
        if (wParam != 0) {
            if (gResources == 3)
                return true;
            ++gResources;
        } else {
            if (gResources == 1)
                return true;
            --gResources;
        }
        Refresh();
        return true;
    case kSelect:
        gSetup = 0;
        gSelection = (int)wParam;
        Select(gSelection);
        return true;
    case kSort:
        if ((int)wParam == m_nSortColumn) {
            m_bAscending = !m_bAscending;
        } else {
            m_nSortColumn = (int)wParam;
            m_bAscending = true;
        }
        Refresh();
        return true;
    case kFlag4B:
        if (wParam != 0)
            gGameFlags |= 1;
        else
            gGameFlags &= ~1;
        return true;
    case kRandomMap:
        RequestGameState(CreateStateMDRandomMapParameters, m_bLobby);
        return true;
    }
    return false;
}

}  // namespace

// 0x007B76F4: the map selection's folder (0 Singleplayer, 1 Multiplayer,
// 2 User); the game settings screen asks it.
int MapSettingsFolder()
{
    return gFolder;
}

// 0x004D18F0
CGameState *CreateStateLobbyMapSettings(int lobby)
{
    return new CStateLobbyMapSettings(lobby != 0);
}
