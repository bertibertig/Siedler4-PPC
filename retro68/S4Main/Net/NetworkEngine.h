// S4_Main.exe: INetworkEngine (name from its RTTI; the file name is
// inferred), 0x18 bytes, constructor 0x0057C6B0: owns the game host and
// says whether this machine is the host. The front end keeps one at
// 0x00A32A38 from the map settings' start until the game settings screen
// is left. Next to it the functions the screens call to reach the host and
// the slots of g_pGameSettings.
#ifndef NETWORKENGINE_H
#define NETWORKENGINE_H

#include <string>

class CGameHost;
struct SHostChange;

class INetworkEngine {
public:
    explicit INetworkEngine(bool network);   // 0x0057C6B0
    virtual ~INetworkEngine();
    // 0x0057C730: creates the host; load != 0 a saved game (not yet),
    // syncPlayers != 0 a client's sync object (network only).
    bool Init(bool host, int startValue, int syncPlayers, int load);

    bool m_bHost;                      // +0x04
    CGameHost *m_pHost;                // +0x08
    bool m_bNetwork;                   // +0x0C
};

extern INetworkEngine *g_pNetworkEngine;   // 0x00A32A38

// A player taking a slot (0x0057CD20's record: the name, 31 wide
// characters, and the address at +0x41; 0 an AI).
struct SJoinRequest {
    std::string name;
    unsigned int address;
};

// 0x0057CD20: the player takes the first fitting free slot (slot -1) or
// the given one; false (and a trace) when none fits.
bool JoinPlayer(const SJoinRequest &request, int slot);
// 0x0057D020: the player at address leaves; its slot is free again.
void LeavePlayer(unsigned int address, int slot);
// 0x0057BC20: no taken slot but this one has its colour.
bool ColourUnique(int slot);
// 0x0057D300: the settings changed: the settings screen redraws, the host
// sends them on (event 0x403).
void SettingsChanged();
// 0x0057D390: an event for the host, if there is one.
void SendToHost(int event, long value);
// 0x0057D3B0, 0x0057D3F0: a slot change and a slot swap, to the host's
// state machine on the host, to the host over the network on a client.
void SendSlotChange(const SHostChange *change);
void SendSlotSwap(const SHostChange *change);
// 0x004F1530: the local player's slot (address 127.0.0.1 alone); 0xFF
// without network engine or settings.
int LocalSlot();

#endif
