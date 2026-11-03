// The map selection's settings (StateLobbyMapSettings.cpp) that the
// random map screen (StateMDRandomMapParameters.cpp) shares: both fill
// the same globals before the game settings screen.
#ifndef S4MAIN_MAIN_STATES_STATELOBBYMAPSETTINGS_H
#define S4MAIN_MAIN_STATES_STATELOBBYMAPSETTINGS_H

#include <string>

namespace MapSettings {
extern bool gLobby;                    // 0x007B76EC: the multiplayer host's screens
extern int gPlayers;                   // 0x007B76FC
extern int gTeams;                     // 0x007B7700
extern int gResources;                 // 0x007B7708: 1 few - 3 many
extern int gMode;                      // 0x007B770C: 1 conflict, 2 cooperation, 3 free teams, 5 alone
extern int gSetup;                     // 0x007B7710
extern bool gPlayersAdjustable;        // 0x007B7726
extern bool gTeamsAdjustable;          // 0x007B7727
extern std::string gGameName;          // 0x007B772C
extern std::string gPassword;          // 0x007B773C
extern int gDialog;                    // 0x007B774C: the open dialog of the screen
extern unsigned char gGameFlags;       // 0x007B7750
extern unsigned char gProducts;        // 0x00A15880
extern unsigned char gGameFlags2;      // 0x007B7751
extern unsigned char gProducts2;       // 0x00A15881
}  // namespace MapSettings

#endif
