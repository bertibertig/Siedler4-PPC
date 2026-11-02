// S4_Main.exe Net\GameHost.cpp (the name from its trace strings): CGameHost,
// 0x4F0 bytes, constructor 0x00573B00. The game's setup before the start
// (the game settings screen) and the start itself run as a state machine
// (Net/Fsm.h), also in a game alone: the screen sends its changes as
// events, the actions change g_pGameSettings. In a network game the host
// sends the settings to the clients and a client sends its wishes to the
// host; that part is Phase 10 and logged as unported here. Without a
// network the client list is empty and every send to it does nothing.
#ifndef GAMEHOST_H
#define GAMEHOST_H

#include "Net/Fsm.h"

// The host's events (the screen, the network and the actions post them).
enum {
    kHostStartHost = 0x3EF,     // 0x00574680: a host, alone or in the lobby
    kHostStartClient = 0x3F0,   // 0x005795E0
    kHostReady = 0x3F1,         // the players have joined: state 3
    kHostStartLoad = 0x3F4,
    kHostAllReady = 0x3F5,
    kHostSynced = 0x3F6,
    kHostBroadcast = 0x403,     // the settings changed: send them to the clients
    kHostStart = 0x405,         // "Start" on the settings screen
    kHostStarting = 0x406,
    kHostLeave = 0x419,         // "Back" on the settings screen
    kHostChat = 0x41A,
    kHostJoinPlayers = 0x41B,   // the map settings' start: the players join
    kHostChange = 0x41C,        // a slot's colour, tribe, team, logo or ready
    kHostKick = 0x41D,
    kHostSwap = 0x420,
};

// The value of kHostChange and kHostSwap (12 bytes on the wire): the
// slot, what changes (0 colour, 1 tribe, 2 team, 4 logo, 5 ready, 9 swap)
// and the direction or new value (6 down, 7 up).
struct SHostChange {
    int slot;
    int type;
    int value;
};

class CGameHost : public IFsmOwner {
public:
    explicit CGameHost(bool network);   // 0x00573B00
    ~CGameHost();

    bool DoAction(int action, long value);
    bool Send(int event, long value) { return m_pFsm->Send(event, value); }
    void Post(int event, long value) { m_pFsm->Post(event, value); }

    void StartHost(int load);           // 0x00574680
    void StartClient(int load);         // 0x005795E0

    bool m_bHost;                       // +0x08: action 1
    bool m_bNetwork;                    // +0x0A
    CFsm *m_pFsm;                       // +0x0C
    int m_nClients;                     // +0x10: the client list (0x00572E20), its size
    bool m_bInitError;                  // +0x108: the transport did not start

private:
    bool JoinPlayers();                 // 0x005747F0, action 0x3C
    bool Change(const SHostChange *change);  // 0x0057B870, action 0x3E
    bool Swap(const SHostChange *change);    // 0x0057B4B0, action 0x43
    bool StartGame();                   // 0x00579260, action 8
    bool AllReady();                    // 0x00579350, action 9
    bool CheckClient(long data);        // 0x0057A310, action 0x10
    bool LaunchGame();                  // 0x0057A5C0, action 0x12
    void BroadcastSettings(bool start); // 0x00577ED0
};

extern CGameHost *g_pGameHost;          // 0x00A31BF8

#endif
