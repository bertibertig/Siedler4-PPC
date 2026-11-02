// S4_Main.exe Net\GameHost.cpp: CGameHost (see GameHost.h). Reconstructed:
// the state machine and the actions a game alone runs; the network
// actions log their address.

#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "CGameType.h"
#include "ExtraCD.h"
#include "Main/GameState.h"
#include "Net/GameHost.h"
#include "Net/NetworkEngine.h"
#include "BB_Support/BBSupport.h"

CGameHost *g_pGameHost;

namespace {

// 0x00573B00: the transitions, in the order the constructor adds them
// (from, to, event, action).
const short kTransitions[][4] = {
    {0x22, 1, 0x3EF, 1},      {0x36, 1, 0x3EF, 1},      {1, 1, 0x41B, 0x3C},
    {1, 1, 1000, 0x24},       {1, 3, 0x3F1, 3},         {3, 3, 1000, 0x23},
    {3, 3, 0x3E9, 0x24},      {3, 3, 0x3FF, 0x27},      {3, 3, 0x403, 6},
    {3, 3, 0x40B, 0x2C},      {3, 3, 0x40C, 0x2D},      {3, 3, 0x41A, 0x3D},
    {3, 3, 0x417, 0x38},      {3, 3, 0x41C, 0x3E},      {3, 3, 0x41D, 0x3F},
    {3, 3, 0x420, 0x43},      {3, 3, 0x412, 0x34},      {3, 3, 0x405, 8},
    {3, 0xF, 0x406, 9},       {0xF, 0xF, 0x3F4, 0x24},  {0x22, 2, 0x3F0, 2},
    {0x36, 2, 0x3F0, 2},      {2, 0x37, 0x3F2, 0x24},   {0x37, 4, 0x416, 4},
    {0x37, 0x28, 0x400, 0x28}, {4, 4, 0x3FE, 0x26},     {4, 4, 0x416, 4},
    {4, 0x28, 0x400, 0x28},   {0x28, 5, 0x401, 0x29},   {0x28, 0x28, 0x3FE, 0x24},
    {0x28, 4, 0x40E, 0x2E},   {0x28, 4, 0x418, 0x39},   {5, 5, 0x402, 0x2A},
    {5, 5, 0x40A, 0x2B},      {5, 5, 0x40C, 0x2D},      {5, 5, 0x419, 0x3B},
    {5, 5, 0x41A, 0x3D},      {5, 5, 0x41D, 0x40},      {5, 5, 0x413, 0x35},
    {5, 0x14, 0x408, 7},      {0x14, 0x14, 0x408, 7},   {0x22, 0xE, 0x3F4, 0x32},
    {0xE, 0xF, 0x3F1, 0x10},  {0xF, 0xF, 0x3F5, 0x10},  {0xF, 0x12, 0x3F6, 0x12},
    {0x12, 0x1E, 0x3FC, 0x1F}, {0x12, 0x12, 0x3FA, 0x1F}, {0x1E, 0x1E, 0x3FA, 0x1F},
    {0x1E, 0x1E, 0x40F, 0x2F}, {0x1E, 0x11, 0x3F7, 0x13}, {0x22, 0x14, 0x3F8, 0x33},
    {0x14, 10, 0x407, 0x17},  {0x14, 10, 0x3F2, 0x17},  {10, 10, 0x418, 0x3A},
    {10, 10, 0x415, 0x17},    {10, 0xB, 0x409, 0x18},   {0xB, 0x19, 0x3F9, 0x1A},
    {0x19, 0x1B, 0x3FC, 0x1C}, {0x1B, 0x11, 0x3FB, 0x1D}, {0x1B, 0x11, 0x410, 0x1D},
    {0x1B, 0x1B, 0x40F, 0x2F}, {0x11, 0x11, 0x3FD, 0x21}, {0x11, 0x11, 0x3ED, 0x20},
    {0x11, 0x11, 0x41F, 0x42}, {0x11, 0x11, 0x40F, 0x2F}, {0x11, 0x11, 0x410, 0x30},
    {0x11, 0x11, 0x411, 0x31}, {0x11, 0x11, 0x41E, 0x41},
};

// 0x00574290: the action table, by index (0: none).
const unsigned int kActionAddress[0x44] = {
    0x0057B080, 0x00575440, 0x00577060, 0x00575430, 0x005770A0, 0, 0x00577E50, 0x005793B0,
    0x00579260, 0x00579350, 0, 0, 0, 0, 0, 0,
    0x0057A310, 0, 0x0057A5C0, 0x0057A710, 0, 0, 0, 0x0057A7A0,
    0x0057A960, 0, 0x0057A970, 0, 0x0057AA90, 0x0057AAB0, 0, 0x0057AB40,
    0x0057ACD0, 0x0057ADC0, 0x00579610, 0x00577120, 0x00574500, 0, 0x00577260, 0x00577AD0,
    0x00577540, 0x00577DB0, 0x00578220, 0x00578D10, 0x00577E60, 0x00578F10, 0x005778A0, 0x0057AF90,
    0x00579D60, 0x00579DA0, 0x00577040, 0x00577080, 0x005783F0, 0x00578840, 0, 0,
    0x00577D50, 0x00577970, 0x00577A20, 0x00577950, 0x005747F0, 0x00578D70, 0x0057B870, 0x0057B380,
    0x0057B400, 0x0057AE70, 0x0057AD40, 0x0057B4B0,
};

// 0x00A15880 bit 0, set by the map settings' dialog setup (0x0053D8F0)
// when one of the first three extra CDs is there: the Trojans (tribe 4)
// can be chosen.
bool TrojansAvailable()
{
    return (g_pMissionCD != NULL && g_pMissionCD->IsAvailable()) ||
           (g_pAddOn != NULL && g_pAddOn->IsAvailable()) ||
           (g_pMissionCD2 != NULL && g_pMissionCD2->IsAvailable());
}

std::string FirstChars(const std::string &text)
{
    return text.substr(0, 31);
}

}  // namespace

// 0x00573B00
CGameHost::CGameHost(bool network)
    : m_bHost(false), m_bNetwork(network), m_nClients(0), m_bInitError(false)
{
    m_pFsm = new CFsm(this, 0x44, 0x22);
    for (size_t i = 0; i < sizeof(kTransitions) / sizeof(kTransitions[0]); ++i)
        m_pFsm->Add(kTransitions[i][0], kTransitions[i][1], kTransitions[i][2], kTransitions[i][3]);
    g_pGameHost = this;
    if (m_bNetwork) {
        S4Log("unported: CGameHost transport 0x0057E9C0 (Phase 10)");
        m_bInitError = true;
    }
}

// Port: the global is cleared with the host.
CGameHost::~CGameHost()
{
    delete m_pFsm;
    if (g_pGameHost == this)
        g_pGameHost = NULL;
}

// 0x00574680
void CGameHost::StartHost(int load)
{
    m_pFsm->Send(load == 0 ? kHostStartHost : kHostStartLoad, 0);
}

// 0x005795E0
void CGameHost::StartClient(int load)
{
    m_pFsm->Send(load == 0 ? kHostStartClient : 0x3F8, 0);
}

bool CGameHost::DoAction(int action, long value)
{
    switch (action) {
    case 0:     // 0x0057B080: an event without transition
    case 3:     // 0x00575430
    case 0x24:  // 0x00574500
        return true;
    case 1:     // 0x00575440
        m_bHost = true;
        return true;
    case 6:     // 0x00577E50
        BroadcastSettings(false);
        return true;
    case 8:
        return StartGame();
    case 9:
        return AllReady();
    case 0x10:
        return CheckClient(value);
    case 0x12:
        return LaunchGame();
    case 0x3C:
        return JoinPlayers();
    case 0x3E:
        return Change((const SHostChange *)value);
    case 0x43:
        return Swap((const SHostChange *)value);
    }
    S4Log("unported: CGameHost action 0x%X (0x%08X)", action,
          action >= 0 && action < 0x44 ? kActionAddress[action] : 0);
    return true;
}

// 0x00577ED0: one packet per player (0x402, with start 0x408) to every
// client; the packets go out through the client list only.
void CGameHost::BroadcastSettings(bool start)
{
    if (m_nClients == 0)
        return;
    S4Log("unported: CGameHost::BroadcastSettings(%d) 0x00577ED0 (Phase 10)", start);
}

// 0x005747F0: the local player takes the first slot, the AI and (alone)
// the other human slots of the map theirs; then state 3.
bool CGameHost::JoinPlayers()
{
    CGameSettings *settings = g_pGameSettings;
    SJoinRequest request;

    if (!settings->m_bLobby || settings->m_nGameKind != 2) {
        request.name = FirstChars(GetPlayerName());
        request.address = settings->m_nHostAddress;
        settings->m_nSlotKind[0] = 1;
        JoinPlayer(request, -1);
    }
    for (int slot = 1; slot < settings->m_nPlayerSlots; ++slot) {
        int kind = settings->m_nSlotKind[slot];

        if (kind == 2 || kind == 3 || (settings->m_bHuman[slot] && !m_bNetwork)) {
            request.address = 0;
            request.name = FirstChars(settings->GetSlotName(slot));
            JoinPlayer(request, slot);
        }
    }
    m_pFsm->Post(kHostReady, 0);
    return true;
}

// 0x0057B870
bool CGameHost::Change(const SHostChange *change)
{
    CGameSettings *settings = g_pGameSettings;
    int slot = change->slot;

    switch (change->type) {
    case 0:
        do {
            if (change->value == 6) {
                if (--settings->m_nColour[slot] == -1)
                    settings->m_nColour[slot] = 7;
            } else {
                if (++settings->m_nColour[slot] == 8)
                    settings->m_nColour[slot] = 0;
            }
        } while (!ColourUnique(slot));
        break;
    case 1:
        if (!settings->m_bRandomTribe[slot])
            break;
        if (change->value == 6) {
            if (settings->m_nTribe[slot] == 0)
                settings->m_nTribe[slot] = 5;
            else
                --settings->m_nTribe[slot];
            while (settings->m_nTribe[slot] == 3 || (settings->m_nTribe[slot] == 4 && !TrojansAvailable()))
                --settings->m_nTribe[slot];
        } else {
            if (settings->m_nTribe[slot] == 5)
                settings->m_nTribe[slot] = 0;
            else
                ++settings->m_nTribe[slot];
            while (settings->m_nTribe[slot] == 3 || (settings->m_nTribe[slot] == 4 && !TrojansAvailable()))
                if (++settings->m_nTribe[slot] == 6)
                    settings->m_nTribe[slot] = 0;
        }
        break;
    case 2:
        if (change->value == 6) {
            if (--settings->m_nTeam[slot] == -1)
                settings->m_nTeam[slot] = settings->m_nTeams - 1;
        } else if (change->value == 7) {
            if (++settings->m_nTeam[slot] == settings->m_nTeams)
                settings->m_nTeam[slot] = 0;
        }
        break;
    case 4:
        if (change->value == 6) {
            if (--settings->m_nLogo[slot] == -1)
                settings->m_nLogo[slot] = 7;
        } else {
            if (++settings->m_nLogo[slot] == 8)
                settings->m_nLogo[slot] = 0;
        }
        break;
    case 5:
        settings->m_nReady[slot] = change->value != 0 ? 6 : 0;
        break;
    case 9: {
        int wishing = 0;

        for (int i = 0; i < 8; ++i)
            if (settings->m_nSwap[i] == slot)
                wishing = i;
        if (slot != change->value) {
            settings->m_nSwap[slot] = change->value;
        } else {
            settings->m_nSwap[wishing] = -1;
            settings->m_nSwap[slot] = -1;
        }
        break;
    }
    default:
        BBSupportTracePrintF(0, "GameHost: Invalid Change Type %d from Slot %d!", change->type, slot);
        break;
    }
    SettingsChanged();
    return true;
}

// 0x0057B4B0: slots a and b trade their players. The local slot test is
// the original's: when b was the local slot it stays b.
bool CGameHost::Swap(const SHostChange *change)
{
    CGameSettings *settings = g_pGameSettings;
    int a = change->slot, b = change->value;

    if (a >= 0 && b >= 0) {
        if (settings->m_nHostAddress == settings->m_nAddress[a])
            settings->m_nHostAddress = settings->m_nAddress[b];
        else if (settings->m_nHostAddress == settings->m_nAddress[b])
            settings->m_nHostAddress = settings->m_nAddress[a];
        if (b == settings->m_nLocalSlot)
            settings->m_nLocalSlot = (signed char)a;
        if (a == settings->m_nLocalSlot)
            settings->m_nLocalSlot = (signed char)b;

        int kind = settings->m_nSlotKind[a], colour = settings->m_nColour[a];
        int ready = settings->m_nReady[a], ping = settings->m_nPing[a];
        unsigned int address = settings->m_nAddress[a], id = settings->m_nPlayerId[a];
        bool free = settings->m_bFree[a], human = settings->m_bHuman[a];
        std::string name = settings->m_name[a], prefix = settings->GetSlotPrefix(a);

        settings->m_nSlotKind[a] = settings->m_nSlotKind[b];
        settings->m_nAddress[a] = settings->m_nAddress[b];
        settings->m_nPlayerId[a] = settings->m_nPlayerId[b];
        settings->m_nColour[a] = settings->m_nColour[b];
        settings->m_bFree[a] = settings->m_bFree[b];
        settings->m_nReady[a] = settings->m_nReady[b];
        settings->m_nPing[a] = settings->m_nPing[b];
        settings->m_bHuman[a] = settings->m_bHuman[b];
        settings->m_nSwap[a] = -1;
        settings->m_name[a] = settings->m_name[b];
        settings->SetSlotPrefix(a, settings->GetSlotPrefix(b));
        settings->m_nSlotKind[b] = kind;
        settings->m_nAddress[b] = address;
        settings->m_nPlayerId[b] = id;
        settings->m_nColour[b] = colour;
        settings->m_bFree[b] = free;
        settings->m_nReady[b] = ready;
        settings->m_nPing[b] = ping;
        settings->m_bHuman[b] = human;
        settings->m_nSwap[b] = -1;
        settings->m_name[b] = name;
        settings->SetSlotPrefix(b, prefix);
    }
    SettingsChanged();
    return true;
}

// 0x00579260: "Start" on the settings screen. With the Blue Byte game
// center (+0x4A7, not in the lobby) the player is registered there too.
bool CGameHost::StartGame()
{
    m_pFsm->Post(kHostStarting, 0);
    if (g_pGameSettings->m_bGameCenter && !g_pGameSettings->m_bLobby)
        S4Log("unported: CGameHost::StartGame BBGC proc_addtogame 0x00579260");
    return false;
}

// 0x00579350
bool CGameHost::AllReady()
{
    if (m_bNetwork) {
        BroadcastSettings(true);
        S4Log("unported: CGameHost::AllReady client wait 0x005733B0 (Phase 10)");
        m_pFsm->Post(kHostStartLoad, 0);
        return true;
    }
    m_pFsm->Post(kHostAllReady, 0);
    return true;
}

// 0x0057A310: a client's checksums (network only).
bool CGameHost::CheckClient(long data)
{
    if (m_bNetwork) {
        S4Log("unported: CGameHost::CheckClient 0x0057A310 (Phase 10)");
        return true;
    }
    m_pFsm->Post(kHostSynced, 0);
    return true;
}

// 0x0057A5C0: the sync object for the players and the start event (0x18,
// the settings) to the settings screen.
bool CGameHost::LaunchGame()
{
    if (m_bNetwork)
        S4Log("unported: CGameHost::LaunchGame start packets 0x3F9 (Phase 10)");
    S4Log("unported: sync object 0x0057DCF0 (%d players, AI slots 0x0057E410)", g_pGameSettings->m_nPlayerSlots);
    CEvn_Event event(0x18, (unsigned int)(unsigned long)&g_pGameSettings, 0, 0);

    g_pEventEngine->SendAMessage(event);
    return true;
}
