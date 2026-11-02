// S4_Main.exe: the game's states (CGameState and its 40 subclasses, RTTI)
// and the state queue of CGameStateHandler (Main\GameStateHandler.cpp).
// A state is created by its factory function, which the state loop calls
// when a change was requested; the previous state is deleted first.
#ifndef GAMESTATE_H
#define GAMESTATE_H

#include <string>

#include "EventEngine/EventEngine.h"

// vtable 0x005D816C: deleting destructor, Update (once per pass of the
// state loop; false ends the game), OnEvent (events the global handle
// passes on; true when taken).
class CGameState {
public:
    virtual ~CGameState() {}                              // 0x004BCA30
    virtual bool Update() { return false; }               // 0x004BCA10
    virtual bool OnEvent(CEvn_Event &event) { return false; }  // 0x004BCA20
};

// A state's factory: new CStateX(argument), NULL when it failed.
typedef CGameState *(*GameStateFactory)(int argument);

// The state loop's request queue (std::list at 0x007B93C8) and its
// "change pending" flag (0x007B93DC). The original inlines
// list::push_back and the flag at every call site.
void RequestGameState(GameStateFactory factory, int argument);
// Port only (stand-in factories): drops the requests queued after the one
// being served.
void ClearGameStateRequests();
// 0x007B93DC set without a request: the next pass deletes the state and,
// with nothing queued, ends the game (the slideshow after its last slide).
void RequestGameStateChange();

extern IEventEngine *g_pEventEngine;   // 0x00A32A10
extern CGameState *g_pGameState;       // 0x007B93D4: the current state
extern bool g_bQuitGame;               // 0x007B93DD: event 0x6C
extern int g_nCampaignScreen;          // 0x007B44F0: 8 the three tribes, 7 the Dark Tribe

// The factories (each next to its state; stand-ins in Unported.cpp).
CGameState *CreateStateMainMenu(int mode);       // 0x004D4A40
CGameState *CreateStateLocalType(int argument);  // 0x004D4560
CGameState *CreateStateSlideshow(int argument);  // 0x004DC8E0: 1 after "Beenden"
CGameState *CreateStateLoadType(int argument);   // 0x004CB930
CGameState *CreateStateLoadGame(int kind);       // 0x004CAB50: which saved games, 0-3
CGameState *CreateStateTutorial(int argument);   // 0x004DD060
CGameState *CreateStateCredits(int argument);    // 0x004C3270 (stand-in)
CGameState *CreateStateCampaignDark(int argument);     // 0x004C2DF0
CGameState *CreateStateCampaign3X3(int argument);      // 0x004C2A10
CGameState *CreateStateBriefing(int argument);   // 0x004C0EB0: mission << 16 | campaign
CGameState *CreateStateGame(int argument);       // 0x004C4850
CGameState *CreateStateVideo(int argument);      // 0x004DDE70 (stand-in)
CGameState *CreateStateLobbyMapSettings(int lobby);    // 0x004D18F0
CGameState *CreateStateLobbyConnect(int argument);     // 0x004CBEF0 (stand-in, name inferred)
CGameState *CreateStateLobbyGameSettings(int host);    // 0x004CD040 (name inferred)
int MapSettingsFolder();                         // 0x007B76F4: the map selection's folder
CGameState *CreateStateMDRandomMapParameters(int argument);  // 0x004DAB20 (stand-in, name inferred)
// 0x004DC020: the message dialog alone; a text id below 0xEFC or a
// pointer to the text. "OK" goes on to the next queued state.
CGameState *CreateStateMessageBox(int text);
// 0x004D0670: Gfx\35.* (the default logos) over Gfx\1.*; false on failure.
bool CopyDefaultLogos();

// The message dialog 0x14 (Main/States/StateMessageBox.cpp): its text and
// callback; "OK" sends kEvnMessageOk.
enum { kEvnMessageOk = 0x72 };
extern std::string g_messageText;      // 0x00A15890
bool MessageDialogCallback(int event, int control, int value);  // 0x0053EF70

#endif
