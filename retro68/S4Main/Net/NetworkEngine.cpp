// S4_Main.exe: INetworkEngine and the slot functions next to it (see
// NetworkEngine.h). Alone only; the network paths are Phase 10.

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "CGameType.h"
#include "Net/GameHost.h"
#include "Net/NetworkEngine.h"
#include "BB_Support/BBSupport.h"

INetworkEngine *g_pNetworkEngine;

// 0x0057C6B0
INetworkEngine::INetworkEngine(bool network) : m_bHost(false), m_pHost(NULL), m_bNetwork(network)
{
}

INetworkEngine::~INetworkEngine()
{
    delete m_pHost;
}

// 0x0057C730
bool INetworkEngine::Init(bool host, int startValue, int syncPlayers, int load)
{
    m_bHost = host;
    if (m_pHost == NULL)
        m_pHost = new CGameHost(m_bNetwork);
    if (m_pHost->m_bInitError)
        return false;
    if (load != 0) {
        S4Log("unported: INetworkEngine::Init saved game 0x005754C0");
        m_bHost = g_pGameSettings->m_bHostOfGame;
    } else if (!m_bNetwork && syncPlayers != 0) {
        S4Log("unported: INetworkEngine::Init sync object 0x0057DCF0/0x00579620");
    } else if (!m_bHost) {
        m_pHost->StartClient(startValue);
    } else {
        m_pHost->StartHost(startValue);
    }
    return true;
}

// 0x0057BC20
bool ColourUnique(int slot)
{
    CGameSettings *settings = g_pGameSettings;

    for (int i = 0; i < settings->m_nPlayers; ++i)
        if (i != slot && settings->m_nColour[i] == settings->m_nColour[slot] && !settings->m_bFree[i])
            return false;
    return true;
}

// 0x0057CD20. The record's flag at +0xBC (clear: a human keeps his slot
// kind) only differs for network joins; both callers here set it.
bool JoinPlayer(const SJoinRequest &request, int slot)
{
    CGameSettings *settings = g_pGameSettings;
    int first = 0, end = settings->m_nPlayers;

    if (slot != -1) {
        first = slot;
        end = slot + 1;
    }
    for (int i = first; i < end; ++i) {
        int kind = settings->m_nSlotKind[i];
        bool human = request.address != 0;

        if (!((settings->m_bFree[i] && kind != 0) || (settings->m_bLobby && (kind == 2 || kind == 3))))
            continue;
        if (human ? !(kind == 1 || settings->m_bLobby) : kind == 1)
            continue;
        settings->m_nAddress[i] = request.address;
        if (human) {
            settings->m_nReady[i] = 0;
            settings->m_nSlotKind[i] = 1;
        } else {
            settings->m_nReady[i] = 6;
        }
        settings->m_name[i] = request.name;
        settings->m_bFree[i] = false;
        ++settings->m_nHumans;
        while (!ColourUnique(i))
            settings->m_nColour[i] = (settings->m_nColour[i] + 1) & 7;
        SettingsChanged();
        return true;
    }
    BBSupportTracePrintF(0, "LanLobby: Player %s could not be connected", request.name.c_str());
    return false;
}

// 0x0057D020
void LeavePlayer(unsigned int address, int slot)
{
    CGameSettings *settings = g_pGameSettings;
    int first = 0, end = settings->m_nPlayers;

    if (slot != -1) {
        first = slot;
        end = slot + 1;
    }
    for (int i = first; i < end; ++i) {
        if (settings->m_nAddress[i] == address) {
            settings->m_bFree[i] = true;
            --settings->m_nHumans;
            settings->m_nReady[i] = 6;
            settings->m_nSlotKind[i] = 1;
            settings->m_bHuman[i] = true;
            return;
        }
    }
}

// 0x0057D300
void SettingsChanged()
{
    RefreshGameSettingsScreen();
    if (g_pGameHost->m_bHost)
        g_pGameHost->Post(kHostBroadcast, 0);
}

// 0x0057D390
void SendToHost(int event, long value)
{
    if (g_pGameHost != NULL)
        g_pGameHost->Send(event, value);
}

// 0x0057D3B0
void SendSlotChange(const SHostChange *change)
{
    if (change == NULL || change->slot < 0)
        return;
    if (g_pGameHost->m_bHost)
        g_pGameHost->Send(kHostChange, (long)change);
    else
        S4Log("unported: SendSlotChange to the host 0x0057B250");
}

// 0x0057D3F0
void SendSlotSwap(const SHostChange *change)
{
    if (change == NULL || change->slot < 0)
        return;
    if (g_pGameHost->m_bHost)
        g_pGameHost->Send(kHostSwap, (long)change);
    else
        S4Log("unported: SendSlotSwap to the host 0x0057B250");
}

// 0x004F1530
int LocalSlot()
{
    CGameSettings *settings = g_pGameSettings;

    if (g_pNetworkEngine == NULL || settings == NULL || settings->m_nPlayers > 8)
        return 0xFF;
    for (int i = 0; i < settings->m_nPlayers; ++i) {
        bool local;

        if (g_pNetworkEngine->m_bNetwork) {
            S4Log("unported: LocalSlot address test 0x0057B360");
            local = false;
        } else {
            local = settings->m_nAddress[i] == 0x0100007F;
        }
        if (local)
            return i;
    }
    return 0;
}
