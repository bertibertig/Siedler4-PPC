// S4_Main.exe CGameType.cpp (the name from its trace strings; the class
// name CGameSettings is inferred): 0x4C4 bytes, constructor 0x004ED920,
// the settings of the game about to start: the map, its players (nine
// slots, the map's players first), teams, the host. The front end keeps
// one at 0x007B65C0. So far what the map selection and the game settings
// screen read: LoadMap's map information and the slots. The members are
// named after what they hold; the original offsets are in the comments.
// Names are Latin-1 std::strings (wide strings in the original).
#ifndef CGAMETYPE_H
#define CGAMETYPE_H

#include <string>

enum { kSettingsPlayers = 9, kSettingsTeams = 9 };

class CGameSettings {
public:
    CGameSettings();                   // 0x004ED920
    ~CGameSettings();

    // 0x004EDAB0: everything back to "no map".
    void Reset();
    // 0x004EE590, the map file part: the map's information, players and
    // teams of the setup, the briefing texts, and with preview its
    // preview image. single: the single player game (the first slot is
    // the local player). Not yet: save games, the player names.
    // difficulty: the single player difficulty (0x007B8DF8) the map's
    // human slots get as AI kind (2 easy, 3 hard), -1 for kind 2.
    bool LoadMap(const std::string &path, bool single, unsigned int hostAddress, bool preview,
                 int setup, int difficulty = -1);
    void LoadDescription();            // part of 0x004EE590
    // 0x004EE590's random map part (a path "<CODE>").
    bool LoadRandomMap(const std::string &code, bool single, int aiKind);
    // 0x004F00C0: the slot's name, with prefixes "prefix name".
    std::string GetSlotName(int slot) const;
    // 0x00578140, 0x004EFF60: the slot's name prefix (with prefixes only).
    std::string GetSlotPrefix(int slot) const;
    void SetSlotPrefix(int slot, const std::string &prefix);
    int CountHumanSlots() const;       // 0x004EFDD0: slots of kind 1

    std::string m_gameName;            // +0x000: the lobby game's name

    int m_nSize;                       // +0x020: edge length in tiles
    int m_nEditable;                   // +0x024: MA_GetMapData's last value
    int m_nResources;                  // +0x028: 1 few .. 3 many
    unsigned int m_nHostAddress;       // +0x02C
    int m_nTeams;                      // +0x030: highest team + 1
    int m_nTeamPlayers[kSettingsTeams];  // +0x034
    int m_nPlayerSlots;                // +0x058: slots in the game (the map's players)
    int m_nSlotKind[kSettingsPlayers];   // +0x05C: 1 a human, 2/3 an AI (easy/hard), 0 none
    int m_nTeam[kSettingsPlayers];       // +0x080
    unsigned int m_nAddress[kSettingsPlayers];  // +0x0A4: the slot's player (127.0.0.1 alone, 0 an AI)
    int m_nPlayerId[kSettingsPlayers];   // +0x0C8: travels with the slot (game center id, inferred)
    int m_nStartX[kSettingsPlayers];     // +0x0EC
    int m_nStartY[kSettingsPlayers];     // +0x110
    int m_nColour[kSettingsPlayers];     // +0x134: 0-7, unique among the taken slots
    int m_nLogo[kSettingsPlayers];       // +0x158: 0-7
    int m_nTribe[kSettingsPlayers];      // +0x17C: 5 = chosen by the player
    bool m_bFree[kSettingsPlayers];      // +0x1A0: no player has taken the slot
    int m_nReady[kSettingsPlayers];      // +0x1AC: 6 ready (an AI always), 0 a joined human not yet
    int m_n1D0[kSettingsPlayers];        // +0x1D0: the settings screen's number column ("-" when 0)
    unsigned char m_nGameFlags;        // +0x218: the map settings' 0x007B7750
    int m_nSwap[kSettingsPlayers];       // +0x21C: the slot this one wants to trade with, -1
    bool m_bClosed[kSettingsPlayers];    // +0x240: slot kind 2
    int m_nHumans;                     // +0x254: players joined (AI included)
    int m_nPing[kSettingsPlayers];       // +0x258
    std::string m_mapPath;             // the map file LoadMap read (offset not identified)
    std::string m_setupName;           // +0x2C4
    std::string m_description;         // +0x320: the briefing's text
    std::string m_tips;                // +0x330
    std::string m_title;               // +0x340
    std::string m_goal;                // +0x350
    int m_nGameKind;                   // +0x290: 1 single player, 2 network, 4 tutorial
    bool m_bLobby;                     // +0x294
    bool m_bSingle;                    // +0x2AC
    int m_n2B4;                        // +0x2B4: 0 (the map settings' start)
    bool m_b2BC;                       // +0x2BC: mode 5 (alone) sets it
    int m_n2C0;                        // +0x2C0: -1, mode 5 sets 1
    int m_nPlayers;                    // +0x300
    bool m_bMultiplayer;               // +0x308: two players or more can play it
    bool m_bSinglePlayer;              // +0x309: playable alone
    int m_nMode;                       // +0x30C: 1 conflict, 2 cooperation
    bool m_bFreeTeams;                 // +0x310: flag bit 4
    bool m_bFlag5;                     // +0x311: flag bit 5
    bool m_bAlone;                     // +0x312: mode 5 (playing alone) possible
    bool m_bConflict;                  // +0x313: mode 1 with teams
    bool m_bCooperation;               // +0x314: mode 2
    bool m_bPreview;                   // +0x315: has a preview (flag bit 3 clear)
    bool m_bFlag0;                     // +0x316: flag bit 0 on an editable map
    bool m_bFlag1;                     // +0x317: flag bit 1
    bool m_bNoFlag2;                   // +0x318: flag bit 2 clear on an editable map
    int m_nSetups;                     // +0x31C
    bool m_bEditor;                    // +0x360: an editor map
    bool m_bCampaign;                  // +0x361: a campaign map
    bool m_bHuman[kSettingsPlayers];   // +0x362
    bool m_bRandomTribe[kSettingsPlayers];  // +0x36B: tribe 0xFF in the map
    unsigned short *m_pPreview;        // +0x374: RGB555
    int m_nPreviewWidth;               // +0x378
    int m_nPreviewHeight;              // +0x37C
    std::string m_name[kSettingsPlayers];    // +0x380
    std::string m_prefix[kSettingsPlayers];  // +0x410
    bool m_b4A4;                       // +0x4A4: the start may be enabled outside the lobby
    signed char m_nLocalSlot;          // +0x4A5: -1 until the map settings' start
    bool m_bHostOfGame;                // +0x4A6: set by the map settings' start
    bool m_bGameCenter;                // +0x4A7: a Blue Byte game center game
    bool m_bPrefixes;                  // +0x4AC: names carry a prefix
    bool m_b4AD;                       // +0x4AD: every slot needs a human to start
    bool m_bProduct1;                  // +0x4AE: MA_GetMapProperty(1)
    bool m_bProduct2;                  // +0x4AF: MA_GetMapProperty(2), flag bit 6
    bool m_bProduct3;                  // +0x4B0: flag bit 8
    bool m_bProduct4;                  // +0x4B1: flag bit 9
    int m_nChecksum1, m_nChecksum2;    // +0x4B8, +0x4B4: with preview only
};

extern CGameSettings *g_pGameSettings;  // 0x007B65C0: the front end's settings

#endif
