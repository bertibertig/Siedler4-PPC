// S4_Main.exe: CGameChunkGeneral (GameChunkGeneral.cpp, inferred from
// RTTI; vtable 0x005D91B0), a save game's chunk 0x82: what kind of game,
// which campaign, the saving player, the map and the date. The list of
// saved games reads it (re/formats/map.md, "Save games").
#ifndef S4MAIN_GAMECHUNKGENERAL_H
#define S4MAIN_GAMECHUNKGENERAL_H

struct SGameChunkGeneral {
    unsigned int m_nVersion;           // +0x04: 8; bits 16-23 the products the save needs
    int m_nCampaign;                   // +0x08: one byte in the file, 0..0x18
    int m_nKind;                       // +0x10: 1 single player, 2 network, 3 campaign
    char m_mapPath[0x100];             // +0x64
    char m_date[0x1A];                 // +0x164: "31. Okt, 2026, 20:21"
};

// 0x004077C0 (the part up to the first closing mark): the chunk's
// unpacked bytes; false when they are cut short or the marks are wrong.
bool ReadGameChunkGeneral(const unsigned char *data, unsigned int size, SGameChunkGeneral &chunk);

// 0x004E65F0: chunk 0x82 of the save; true when it has version 8 and the
// installed products cover what the save needs.
bool LoadGameChunkGeneral(const char *path, SGameChunkGeneral &chunk);

#endif
