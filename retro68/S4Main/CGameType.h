// S4_Main.exe CGameType.cpp (the name from its trace strings; the class
// name CGameSettings is inferred): 0x4C4 bytes, constructor 0x004ED920, the settings of the game about to start: the map, its
// players, teams, the host. The front end keeps one at 0x007B65C0. So
// far the part the map selection reads: LoadMap's map information. The
// members are named after what they hold; the original offsets are in
// the comments.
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
    // the local player). Not yet: save games, random maps, the player
    // names.
    bool LoadMap(const std::string &path, bool single, unsigned int hostAddress, bool preview,
                 int setup);
    void LoadDescription();            // part of 0x004EE590

    int m_nSize;                       // +0x020: edge length in tiles
    int m_nEditable;                   // +0x024: MA_GetMapData's last value
    int m_nResources;                  // +0x028: 1 few .. 3 many
    unsigned int m_nHostAddress;       // +0x02C
    int m_nTeams;                      // +0x030: highest team + 1
    int m_nTeamPlayers[kSettingsTeams];  // +0x034
    int m_nPlayerSlots;                // +0x058: slots in the game (the map's players)
    int m_nSlotKind[kSettingsPlayers];   // +0x05C: 1, or 2 (closed; open in a single player game)
    int m_nTeam[kSettingsPlayers];       // +0x080
    int m_nStartX[kSettingsPlayers];     // +0x0EC
    int m_nStartY[kSettingsPlayers];     // +0x110
    unsigned int m_nLocalAddress;      // +0x0A4: the local player's address (127.0.0.1 alone)
    int m_nTribe[kSettingsPlayers];      // +0x17C: 5 = chosen by the player
    bool m_bSlotTaken[kSettingsPlayers]; // +0x1A0
    bool m_bClosed[kSettingsPlayers];    // +0x240: slot kind 2
    std::string m_mapPath;             // the map file LoadMap read (offset not identified)
    std::string m_setupName;           // +0x2C4
    std::string m_description;         // +0x320: the briefing's text
    std::string m_tips;                // +0x330
    std::string m_title;               // +0x340
    std::string m_goal;                // +0x350
    int m_nGameKind;                   // +0x290: 1 single player, 2 network, 4 tutorial
    bool m_bSingle;                    // +0x2AC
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
    bool m_bProduct1;                  // +0x4AE: MA_GetMapProperty(1)
    bool m_bProduct2;                  // +0x4AF: MA_GetMapProperty(2), flag bit 6
    bool m_bProduct3;                  // +0x4B0: flag bit 8
    bool m_bProduct4;                  // +0x4B1: flag bit 9
    int m_nChecksum1, m_nChecksum2;    // +0x4B8, +0x4B4: with preview only
};

extern CGameSettings *g_pGameSettings;  // 0x007B65C0: the front end's settings

#endif
