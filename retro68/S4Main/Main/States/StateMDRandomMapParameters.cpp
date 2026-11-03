// S4_Main.exe: CStateMDRandomMapParameters (vtable 0x005DA114; class and
// file names inferred), the random map screen of the add-on: dialog 7 of
// the Mission CD start screens' GUI set (6 in the lobby). Size, mirror
// axes, land share, resources and seed give an 8 character code; the
// preview shows the generator's plan with the players' starts. Start
// loads the map "<CODE>" (LoadMap generates it) and goes on to the game
// settings screen as the map selection does. Reconstructed for the single
// player game; the lobby's paths are logged.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "ExtraCD.h"
#include "CGameType.h"
#include "StringEngineEx.h"
#include "GuiEngine2/GuiEngine.h"
#include "GfxEngine/GfxEngine.h"
#include "Main/GameState.h"
#include "Main/RandomMap.h"
#include "Main/States/StateLobbyMapSettings.h"
#include "Net/GameHost.h"
#include "Net/NetworkEngine.h"

using namespace MapSettings;

namespace {

// The screen's events (the dialog callback sends them to the state).
enum {
    kTeams = 0x43, kPlayers = 0x44, kMode = 0x45, kResources = 0x46, kFlag4B = 0x4B, kFlag4C = 0x4C,
    kToLobby = 0x72, kCancel = 0x1B6A, kStart = 0x1B6B, kMapSelection = 0x1B6C, kSize = 0x1B6D,
    kMirror = 0x1B6E, kLand = 0x1B6F, kResourceShare = 0x1B70, kNewSeed = 0x1B71, kShowPreview = 0x1B74,
};

// Controls of dialog 7 (6).
enum {
    kCtrlTitle = 0x7AA, kCtrlSeedTitle = 0x7AB, kCtrlSize = 0x7AC, kCtrlSizeDown = 0x7AD,
    kCtrlSizeUp = 0x7AE, kCtrlSizeTitle = 0x7AF, kCtrlMirror = 0x7B0, kCtrlMirrorDown = 0x7B1,
    kCtrlMirrorUp = 0x7B2, kCtrlMirrorTitle = 0x7B3, kCtrlSeed = 0x7B4, kCtrlNewSeed = 0x7B5,
    kCtrlLandTitle = 0x7B6, kCtrlLand = 0x7B7, kCtrlLandUp = 0x7B8, kCtrlLandDown = 0x7B9,
    kCtrlResourceTitle = 0x7BA, kCtrlResource = 0x7BB, kCtrlResourceDown = 0x7BC,
    kCtrlResourceUp = 0x7BD, kCtrlCodeTitle = 0x7BE, kCtrlCode = 0x7BF, kCtrlNameTitle = 0x7C0,
    kCtrlName = 0x7C1, kCtrlModeTitle = 0x7C2, kCtrlMode = 0x7C3, kCtrlModeDown = 0x7C4,
    kCtrlModeUp = 0x7C5, kCtrlPlayersTitle = 0x7C6, kCtrlPlayers = 0x7C7, kCtrlPlayersLess = 0x7C8,
    kCtrlPlayersMore = 0x7C9, kCtrlTeamsTitle = 0x7CA, kCtrlGoodsTitle = 0x7CB,
    kCtrlPasswordTitle = 0x7CC, kCtrlTeams = 0x7CD, kCtrlTeamsLess = 0x7CE, kCtrlTeamsMore = 0x7CF,
    kCtrlGoods = 0x7D0, kCtrlGoodsDown = 0x7D1, kCtrlGoodsUp = 0x7D2, kCtrlPassword = 0x7D3,
    kCtrlBack = 0x7D4, kCtrlStart = 0x7D5, kCtrlPreview = 0x7D6, kCtrlSingle = 0x7E1,
    kCtrlMultiplayer = 0x7E2, kCtrlUser = 0x7E3, kCtrlCopy = 0x7E4, kCtrlPaste = 0x7E5,
    kCtrlPreviewImage = 0x7E6, kCtrlProducts = 0x7E7, kCtrlProductsTitle = 0x7E8,
    kCtrlMissionCD2 = 0x7E9, kCtrlMissionCD2Title = 0x7EA,
};

SRandomMapParams gParams;              // 0x007B8860 (0xB8 bytes)
bool gCodeValid;                       // 0x00A171D0: the parameters make a code
bool gPreviewShown;                    // 0x00A17290: the preview button is down
bool gNoNetwork;                       // 0x007B8858: the lobby's network did not start
std::string gClipboard;                // 0x00653FA8 (port: within the program)
DWORD gLastFrame;

void SendEvent(unsigned int type, unsigned int wParam)
{
    CEvn_Event event(type, wParam, 0, 0);

    g_pEventEngine->SendAMessage(event);
}

bool Available(CExtraCD *product)
{
    return product != NULL && product->IsAvailable();
}

// The original's seed: (rand() * 0x7FFF + rand()) % 1000000, the sum as
// a 64-bit value.
unsigned int NewSeed()
{
    long long high = (long long)rand() * 0x7FFF;
    long long sum = high + rand();

    return (unsigned int)((unsigned long long)sum % 1000000);
}

// The screen's parameters: 512, no mirror, 70 % land, 10 resources, a new
// seed, players from the screen.
void ResetParams(int players)
{
    memset(&gParams, 0, sizeof(gParams));
    gParams.land = 0x46;
    gParams.players = (uint8_t)players;
    gParams.seed = NewSeed();
    gParams.resources = 10;
    gParams.size = 0x200;
    for (int i = 0; i < 9; ++i)
        gParams.player[i].value = -1;
}

const char *Text(int id)
{
    return g_pStringEngine->GetString(id);
}

// 0x005477D0: the player and team counts.
void ShowCounts()
{
    char text[256];

    if (gPlayers < gTeams)
        gTeams = gPlayers;
    wsprintfA(text, "%d", gPlayers);
    g_pGuiEngine->SetText(gDialog, kCtrlPlayers, text);
    wsprintfA(text, "%d", gTeams);
    g_pGuiEngine->SetText(gDialog, kCtrlTeams, text);
    g_pGuiEngine->EnableControl(gDialog, kCtrlPlayersLess, gPlayersAdjustable);
    g_pGuiEngine->EnableControl(gDialog, kCtrlPlayersMore, gPlayersAdjustable);
    g_pGuiEngine->EnableControl(gDialog, kCtrlTeamsLess, gTeamsAdjustable);
    g_pGuiEngine->EnableControl(gDialog, kCtrlTeamsMore, gTeamsAdjustable);
    g_pGuiEngine->EnableControl(gDialog, kCtrlSingle, gDialog == 7);
}

// 0x005478F0: the dialog from the parameters; sizes, land shares and
// resources the screen does not offer fall back to 512, 70 % (shown as
// 50 %, as in the original) and 10.
void Refresh()
{
    static const int kSizeText[13] = {0xCCF, 0xCD0, 0xCD1, 0xCD2, 0xCD3, 0xCD4, 0xCD5,
                                      0xCD6, 0xCD7, 0xCD8, 0xCD9, 0xCDA, 0xCCE};
    static const int kMirrorText[4] = {0xCCC, 0xCCD, 0xCCB, 0xCCA};
    static const int kModeText[5] = {0x7F8, 0x7F9, 0x7FA, 0x905, 0x7FB};
    char text[256];

    g_pGuiEngine->SetImages(gDialog, kCtrlPreview, 0x1F, 0x1F);
    gPreviewShown = false;
    ShowCounts();
    g_pGuiEngine->EnableControl(gDialog, kCtrlStart, gCodeValid);
    bool addOn = Available(g_pAddOn), missionCD2 = Available(g_pMissionCD2);

    SendEvent(kFlag4B, addOn || missionCD2 ? gProducts : 0);
    SendEvent(kFlag4C, missionCD2 ? gProducts2 : 0);
    if (gResources == 1)
        g_pGuiEngine->SetText(gDialog, kCtrlGoods, Text(0x808));
    else if (gResources == 2)
        g_pGuiEngine->SetText(gDialog, kCtrlGoods, Text(0x801));
    else if (gResources == 3)
        g_pGuiEngine->SetText(gDialog, kCtrlGoods, Text(0x7FE));
    if (gMode >= 1 && gMode <= 5)
        g_pGuiEngine->SetText(gDialog, kCtrlMode, Text(kModeText[gMode - 1]));
    g_pGuiEngine->SelectControl(gDialog, kCtrlPreview, gPreviewShown);
    g_pGuiEngine->SetText(gDialog, kCtrlPassword, gPassword.c_str());
    g_pGuiEngine->SetText(gDialog, kCtrlName, gGameName.c_str());
    if (gParams.size < 0x100 || gParams.size > 0x400 || (gParams.size & 0x3F) != 0)
        gParams.size = 0x200;
    g_pGuiEngine->SetText(gDialog, kCtrlSize, Text(kSizeText[gParams.size / 0x40 - 4]));
    g_pGuiEngine->SetText(gDialog, kCtrlMirror, Text(kMirrorText[gParams.mirror & 3]));
    if (gParams.land % 10 != 0 || gParams.land < 10 || gParams.land > 90) {
        gParams.land = 0x46;
        g_pGuiEngine->SetText(gDialog, kCtrlLand, Text(0xCC5));
    } else {
        g_pGuiEngine->SetText(gDialog, kCtrlLand, Text(0xCC1 + gParams.land / 10 - 1));
    }
    gParams.players = (uint8_t)gPlayers;
    wsprintfA(text, "%i", (int)gParams.seed);
    g_pGuiEngine->SetText(gDialog, kCtrlSeed, text);
    if (gParams.resources == 5) {
        g_pGuiEngine->SetText(gDialog, kCtrlResource, Text(0x808));
    } else if (gParams.resources == 15) {
        g_pGuiEngine->SetText(gDialog, kCtrlResource, Text(0x7FE));
    } else {
        gParams.resources = 10;
        g_pGuiEngine->SetText(gDialog, kCtrlResource, Text(0x801));
    }
    if (gCodeValid)
        g_pGuiEngine->SetText(gDialog, kCtrlCode, CRandomMap::Encode(gParams).c_str());
}

// 0x005472F0: the dialog's titles, the products' flags and fresh
// parameters.
void InitDialog()
{
    bool addOn = Available(g_pAddOn), missionCD2 = Available(g_pMissionCD2);

    if (g_pAddOn != NULL && g_pMissionCD2 != NULL) {
        if (addOn || missionCD2)
            gProducts |= 1;
        else
            gProducts &= ~1;
    }
    if ((gProducts & 1) == 0 && Available(g_pMissionCD3))
        gProducts |= 1;
    gGameFlags = gProducts;
    gProducts2 = 0;
    gGameFlags2 = 0;
    g_pGuiEngine->SetImages(gDialog, kCtrlPreview, 0x1F, 0x1F);
    gPreviewShown = false;
    if (g_pStringEngine == NULL)
        return;
    ResetParams(gPlayers);
    gCodeValid = true;
    gPreviewShown = false;
    g_pGuiEngine->SetText(gDialog, kCtrlTitle, Text(0xBAF));
    g_pGuiEngine->SetText(gDialog, kCtrlNameTitle, Text(0x7E1));
    g_pGuiEngine->SetText(gDialog, kCtrlPlayersTitle, Text(0x80E));
    g_pGuiEngine->SetText(gDialog, kCtrlTeamsTitle, Text(0x819));
    g_pGuiEngine->SetText(gDialog, kCtrlGoodsTitle, Text(0x805));
    g_pGuiEngine->SetText(gDialog, kCtrlModeTitle, Text(0x802));
    if (gLobby) {
        g_pGuiEngine->SetText(gDialog, kCtrlPasswordTitle, Text(0x80C));
        g_pGuiEngine->SetEditProperties(gDialog, kCtrlPassword, 8, 0x7F);
    }
    g_pGuiEngine->SetEditProperties(gDialog, kCtrlName, 0x20, 4);
    g_pGuiEngine->SetEditProperties(gDialog, kCtrlSeed, 6, 1);
    g_pGuiEngine->SetEditProperties(gDialog, kCtrlCode, 8, 3);
    g_pGuiEngine->SetText(gDialog, kCtrlCodeTitle, Text(0xBB2));
    g_pGuiEngine->SetText(gDialog, kCtrlMirrorTitle, Text(0xBB4));
    g_pGuiEngine->SetText(gDialog, kCtrlLandTitle, Text(0xBAE));
    g_pGuiEngine->SetText(gDialog, kCtrlSizeTitle, Text(0xBB5));
    g_pGuiEngine->SetText(gDialog, kCtrlResourceTitle, Text(0xBB0));
    g_pGuiEngine->SetText(gDialog, kCtrlSeedTitle, Text(0xBB1));
    g_pGuiEngine->SetText(gDialog, kCtrlProductsTitle, Text(0x129));
    g_pGuiEngine->SetControlVisibility(gDialog, kCtrlProductsTitle, addOn || missionCD2);
    g_pGuiEngine->SetControlVisibility(gDialog, kCtrlProducts, addOn || missionCD2);
    g_pGuiEngine->EnableControl(gDialog, kCtrlProducts, true);
    g_pGuiEngine->SetControlVisibility(gDialog, kCtrlMissionCD2, missionCD2);
    if (missionCD2)
        g_pGuiEngine->SetText(gDialog, kCtrlMissionCD2Title, Text(0xA1A));
    Refresh();
}

// The code in the edit field or the clipboard: its parameters (all of
// them zero when it is no code, and Start off).
void UseCode(const char *code)
{
    if (strlen(code) < 8 || !CRandomMap::Decode(code, gParams)) {
        gCodeValid = false;
        g_pGuiEngine->EnableControl(gDialog, kCtrlStart, false);
        return;
    }
    gPlayers = gParams.players;
    gCodeValid = true;
    Refresh();
}

// 0x00548070: dialog 7's (and 6's) callback.
bool RandomMapCallback(int event, int control, int value)
{
    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    case 0:
        InitDialog();
        break;
    case 1:
        PlayGuiSound((value >> 16) & 1);
        break;
    // An edit field's text was entered.
    case 2: {
        int id = control & 0xFFFF;
        const char *text;

        if (id == kCtrlSeed) {
            PlayGuiSound(2);
            text = g_pGuiEngine->GetText(gDialog, kCtrlSeed);
            gParams.seed = text != NULL ? (uint32_t)atoi(text) : 0;
            gCodeValid = true;
            Refresh();
        } else if (id == kCtrlCode) {
            PlayGuiSound(2);
            if ((text = g_pGuiEngine->GetText(gDialog, kCtrlCode)) != NULL)
                UseCode(text);
        } else if (id == kCtrlName) {
            PlayGuiSound(2);
            if ((text = g_pGuiEngine->GetText(gDialog, kCtrlName)) != NULL)
                gGameName = text;
            PlayGuiSound(2);
        }
        break;
    }
    case 3: {
        int id = control & 0xFFFF;
        bool down = (control & 0x10000) != 0;

        switch (id) {
        // The parameters (the code is shown again).
        case kCtrlSizeDown:
        case kCtrlSizeUp:
            gCodeValid = true;
            PlayGuiSound(2);
            SendEvent(kSize, id == kCtrlSizeUp);
            break;
        case kCtrlMirrorDown:
        case kCtrlMirrorUp:
            gCodeValid = true;
            PlayGuiSound(2);
            SendEvent(kMirror, id == kCtrlMirrorUp);
            break;
        case kCtrlNewSeed:
            gCodeValid = true;
            PlayGuiSound(2);
            SendEvent(kNewSeed, 0);
            break;
        case kCtrlLandUp:
        case kCtrlLandDown:
            gCodeValid = true;
            PlayGuiSound(2);
            SendEvent(kLand, id == kCtrlLandUp);
            break;
        case kCtrlResourceDown:
        case kCtrlResourceUp:
            gCodeValid = true;
            PlayGuiSound(2);
            SendEvent(kResourceShare, id == kCtrlResourceUp);
            break;
        case kCtrlModeDown:
        case kCtrlModeUp:
            gCodeValid = true;
            PlayGuiSound(2);
            SendEvent(kMode, id == kCtrlModeUp);
            break;
        case kCtrlPlayersLess:
        case kCtrlPlayersMore:
            gCodeValid = true;
            PlayGuiSound(2);
            SendEvent(kPlayers, id == kCtrlPlayersMore);
            break;
        case kCtrlTeamsLess:
        case kCtrlTeamsMore:
            PlayGuiSound(2);
            SendEvent(kTeams, id == kCtrlTeamsMore);
            break;
        case kCtrlGoodsDown:
        case kCtrlGoodsUp:
            PlayGuiSound(2);
            SendEvent(kResources, id == kCtrlGoodsUp);
            break;
        case kCtrlBack:
            PlayGuiSound(2);
            SendEvent(kCancel, 0);
            break;
        // The game name is cut to 32 characters. Not yet: the lobby's
        // product suffix.
        case kCtrlStart:
            if (gGameFlags != 0 && gLobby)
                S4Log("unported: random map start, lobby game name suffix (0x00548070)");
            if (gGameName.length() > 0x20)
                gGameName.erase(0x20);
            PlayGuiSound(2);
            SendEvent(kStart, 0);
            break;
        // The preview: the parameters' plan with the starts, or hidden
        // again.
        case kCtrlPreview:
            PlayGuiSound(2);
            gPreviewShown = true;
            if (gCodeValid) {
                g_randomMap.Init(gParams);
                g_pGuiEngine->SetControlVisibility(gDialog, kCtrlPreviewImage, true);
                SendEvent(kShowPreview, 0);
            } else {
                g_pGuiEngine->SetControlVisibility(gDialog, kCtrlPreviewImage, false);
                gPreviewShown = false;
                g_pGuiEngine->SetImages(gDialog, kCtrlPreview, 0x1F, 0x1E);
            }
            break;
        case kCtrlSingle:
        case kCtrlMultiplayer:
        case kCtrlUser:
            PlayGuiSound(2);
            SendEvent(kMapSelection, (unsigned int)(id - kCtrlSingle));
            break;
        case kCtrlCopy: {
            const char *text = g_pGuiEngine->GetText(gDialog, kCtrlCode);

            PlayGuiSound(2);
            gClipboard = text != NULL ? text : "";
            break;
        }
        case kCtrlPaste:
            PlayGuiSound(2);
            if (gClipboard.length() > 7)
                UseCode(gClipboard.c_str());
            break;
        case kCtrlProducts:
            if (Available(g_pAddOn) || Available(g_pMissionCD2)) {
                if (down)
                    gProducts |= 1;
                else
                    gProducts &= ~1;
                SendEvent(kFlag4B, gProducts);
            }
            break;
        case kCtrlMissionCD2:
            if (Available(g_pMissionCD2)) {
                gProducts2 = down;
                SendEvent(kFlag4C, gProducts2);
            }
            break;
        }
        break;
    }
    case 8:
        g_pGuiEngine->SetTooltip(value == -1 ? "" : Text(value));
        break;
    case 9:
        g_pGuiEngine->SetTooltipExt(value == -1 ? "" : Text(value));
        break;
    }
    return true;
}

// 0x004D3170: the address the game is set up with; 127.0.0.1 alone.
unsigned int LocalAddress()
{
    if (g_pNetworkEngine->m_bNetwork) {
        S4Log("unported: LocalAddress 0x0057B320 (Phase 10)");
        return 0;
    }
    return 0x0100007F;
}

class CStateMDRandomMapParameters : public CGameState {
public:
    explicit CStateMDRandomMapParameters(bool lobby);  // 0x004DAB80
    ~CStateMDRandomMapParameters();                    // 0x004DAF10
    bool Update();
    bool OnEvent(CEvn_Event &event);                   // 0x004DAF60

private:
    void BackToStartScreens();
    bool m_bLobby;                     // +0x04
};

// The Mission CD's start screens' GUI set with dialog 7 (6), fresh game
// settings and the screen's defaults: 2 players, 2 teams, conflict,
// medium goods.
CStateMDRandomMapParameters::CStateMDRandomMapParameters(bool lobby) : m_bLobby(lobby)
{
    gDialog = lobby ? 6 : 7;
    if (g_pGfxEngine == NULL || !g_pGfxEngine->IsGuiMode())
        S4Log("unported: switch GfxEngine to GUI mode (0x004ECC90)");
    delete g_pGameSettings;
    g_pGameSettings = NULL;
    g_pMissionCD->OpenStartScreens(6, RandomMapCallback);
    g_pGameSettings = new CGameSettings;
    gSetup = 0;
    gMode = 1;
    gTeams = gPlayers = 2;
    gPlayersAdjustable = gTeamsAdjustable = true;
    gResources = 2;
    ResetParams(2);
    g_pGuiEngine->OpenDialog(gDialog, RandomMapCallback);
    // The game's name: text 0x315 ("%s's Game" when it is "dummy") with
    // the player's name, at most 31 characters.
    std::string format = Text(0x315);
    char name[0x200];

    if (format == "dummy")
        format = "%s's Game";
    _snprintf(name, sizeof(name), format.c_str(), GetPlayerName());
    name[0x1F] = 0;
    gGameName = name;
}

CStateMDRandomMapParameters::~CStateMDRandomMapParameters()
{
    if (g_pGuiEngine != NULL)
        g_pGuiEngine->CloseDialog(gDialog);
}

void CStateMDRandomMapParameters::BackToStartScreens()
{
    g_pGuiEngine->CloseDialog(gDialog);
    g_pMissionCD->CloseStartScreens(0, MainMenuCallback);
}

// The GUI is drawn and shown at most every 30 ms.
bool CStateMDRandomMapParameters::Update()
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

bool CStateMDRandomMapParameters::OnEvent(CEvn_Event &event)
{
    unsigned int wParam = event.m_event.flags;

    switch (event.m_event.type) {
    // 0x004DB4A0: a new network engine as host, the generated map with
    // the screen's choices, then the game settings state.
    case kStart: {
        g_pGfxEngine->SetCursorShape(true, 1);
        delete g_pNetworkEngine;
        g_pNetworkEngine = new INetworkEngine(m_bLobby);
        if (!g_pNetworkEngine->Init(true, 0, 0, 0) && m_bLobby) {
            gNoNetwork = true;
            S4Log("unported: network engine error message 0x004F69B0 (dialog 0x14)");
            return true;
        }
        CGameSettings *settings = g_pGameSettings;

        settings->LoadMap(CRandomMap::Path(gParams), !m_bLobby, LocalAddress(), false, 0, g_nDifficulty);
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
        settings->m_bProduct4 = gGameFlags2 != 0;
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
        BackToStartScreens();
        RequestGameState(CreateStateLobbyGameSettings, 1);
        SendToHost(kHostJoinPlayers, 0);
        return true;
    }
    case kMapSelection:
        BackToStartScreens();
        RequestGameState(CreateStateLobbyMapSettings, m_bLobby);
        return true;
    case kSize:
        if (wParam != 0) {
            if (gParams.size < 0x400)
                gParams.size += 0x40;
        } else if (gParams.size > 0x100) {
            gParams.size -= 0x40;
        }
        Refresh();
        return true;
    case kMirror:
        if (wParam != 0) {
            if ((gParams.mirror & 3) < 3)
                ++gParams.mirror;
        } else if ((gParams.mirror & 3) != 0) {
            --gParams.mirror;
        }
        Refresh();
        return true;
    case kLand:
        if (wParam != 0) {
            if (gParams.land < 0x5A)
                gParams.land += 10;
        } else if (gParams.land > 10) {
            gParams.land -= 10;
        }
        Refresh();
        return true;
    case kResourceShare:
        if (wParam != 0) {
            if (gParams.resources < 0xF)
                gParams.resources += 5;
        } else if (gParams.resources > 5) {
            gParams.resources -= 5;
        }
        Refresh();
        return true;
    case kNewSeed:
        gParams.seed = NewSeed();
        Refresh();
        return true;
    // 0x004DBAB0: the starts into a passing game settings object for the
    // preview drawer (0x004DBD20, the map selection's 0x004CF690 on the
    // holder's 160x160 plan).
    case kShowPreview: {
        const unsigned short *preview = g_randomMap.Preview();
        const unsigned char *record = g_randomMap.Starts();

        if (preview == NULL || record == NULL)
            return true;
        CGameSettings *kept = g_pGameSettings;
        CGameSettings *starts = new CGameSettings;
        int players = (int)S4ReadLE32(record + 0x10);

        for (int i = 0; i < players && i < kSettingsPlayers; ++i) {
            starts->m_nStartX[i] = (int)S4ReadLE32(record + 0x18 + i * 4);
            starts->m_nStartY[i] = (int)S4ReadLE32(record + 0x3C + i * 4);
        }
        starts->m_nSize = (int)S4ReadLE32(record + 0x0C);
        starts->m_nPlayerSlots = starts->m_nPlayers = players;
        g_pGameSettings = starts;
        RECT rect;
        unsigned short *pixels = NULL;
        unsigned int pitch = 0;

        g_pGuiEngine->LockOwnerImage(gDialog, kCtrlPreviewImage, rect, pixels, pitch);
        if (pixels != NULL) {
            DrawMapPreview(preview, pixels, pitch, 0xA0, 0xA0);
            g_pGuiEngine->UnlockOwnerImage(gDialog, kCtrlPreviewImage);
        }
        delete starts;
        g_pGameSettings = kept;
        g_pGuiEngine->SetImages(gDialog, kCtrlPreview, 0x1E, 0x1E);
        return true;
    }
    case kCancel:
        g_randomMap.Reset();
        BackToStartScreens();
        if (m_bLobby)
            RequestGameState(CreateStateLobbyConnect, 1);
        else
            RequestGameState(CreateStateLocalType, 1);
        delete g_pGameSettings;
        g_pGameSettings = NULL;
        return true;
    // Escape (key down).
    case kEvnKeyDown:
        if ((wParam & 0xFFFF) == 0x1B)
            SendEvent(gNoNetwork ? kToLobby : kCancel, 0);
        return true;
    case kTeams:
        if (wParam != 0) {
            if (gTeams == gPlayers)
                return true;
            if ((gMode == 1 && gTeams < 8) || (gMode == 3 && gTeams < 2)) {
                ++gTeams;
                Refresh();
                return true;
            }
        } else {
            if (gTeams == 2)
                return true;
            --gTeams;
        }
        Refresh();
        return true;
    case kPlayers:
        if (wParam != 0) {
            if (gPlayers < 8) {
                ++gPlayers;
                Refresh();
                return true;
            }
        } else if (gPlayers > 2) {
            --gPlayers;
            if (gPlayers < gTeams)
                --gTeams;
        }
        Refresh();
        return true;
    // Conflict, free teams, and alone outside the lobby.
    case kMode:
        for (;;) {
            if (wParam != 0) {
                if (++gMode > 6)
                    gMode = 1;
            } else if (--gMode == 0) {
                gMode = 5;
            }
            if (gMode == 1 || gMode == 3) {
                gTeamsAdjustable = gMode == 1;
                gPlayersAdjustable = true;
                gTeams = gPlayers = 2;
                break;
            }
            if (gMode == 5 && !m_bLobby) {
                gPlayersAdjustable = gTeamsAdjustable = false;
                gTeams = gPlayers = 1;
                break;
            }
        }
        Refresh();
        return true;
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
    case kFlag4B:
        if (wParam != 0)
            gGameFlags |= 1;
        else
            gGameFlags &= ~1;
        return true;
    case kFlag4C:
        gGameFlags2 = wParam != 0;
        return true;
    case kToLobby:
        gNoNetwork = false;
        g_pGuiEngine->CloseDialog(gDialog);
        g_pMissionCD->OpenStartScreens(6, RandomMapCallback);
        g_pGuiEngine->OpenDialog(gDialog, RandomMapCallback);
        SendEvent(kCancel, 0);
        return true;
    }
    return false;
}

}  // namespace

// 0x004DAB20
CGameState *CreateStateMDRandomMapParameters(int lobby)
{
    return new CStateMDRandomMapParameters(lobby != 0);
}
