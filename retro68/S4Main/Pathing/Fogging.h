// S4_Main.exe: CFogging (class name from RTTI, vtable 0x005F7DEC, base
// IFogging; the object 0x0081FE48 behind the pointer 0x0066063C; file
// name inferred from its place before Pathing/TilesAndLinks.cpp), the fog
// of war of the local player.
//
// Per tile a byte (+0x0C): bits 0-2 the level the tile keeps (7 never
// seen, 0 own territory), bits 3-5 the level this round computes (the
// player's entities' sight lowers it), bits 6-7 how many rounds the tile
// stayed unchanged. The landscape's light byte (T_GFX_MAP_ELEMENT.light)
// carries what GfxEngine draws: bits 0-2 the old level, 3-5 the new one
// (7 black; GfxEngine fades between them). A round is 40 logic ticks:
// 32 ticks for the entities' sight (1/32 of the entities each) while the
// previous change fades in, then 8 ticks for 1/8 of the rows each.
#ifndef S4MAIN_PATHING_FOGGING_H
#define S4MAIN_PATHING_FOGGING_H

#include <list>

#include "GfxEngine/GfxEngine.h"

class CFogging {
public:
    CFogging();                                      // 0x0051A2A0
    ~CFogging();
    // vtable +0x08 (0x0051AD30, from the tiling's 0x00522500): the
    // landscape and the map's edge; the port keeps the tile bytes itself.
    void Init(T_GFX_MAP_ELEMENT *landscape, int size);
    // vtable +0x0C (0x0051AD90): everything released.
    void Clear();
    // vtable +0x10 (0x0051B080, from 0x004C64B0): the levels again from
    // the territories and all entities' sight, shown at once.
    void Reset();
    // vtable +0x14 (0x0051B130, from the tiling's tick 0x005226A0).
    void Tick(unsigned int tick);
    // vtable +0x18 (0x0051A650): all tiles black or all visible.
    void SetAll(bool visible);
    // vtable +0x20 (0x0051B630): the tile (x, y) can be seen (level < 3).
    bool IsVisible(int x, int y) const;
    // vtable +0x24/+0x28 (0x0051A380/0x0051A3A0): no fog (a defeated
    // player, the end of the game, Tutorial.RWM). The original keeps the
    // flag encoded (with the map size and 0x008076C8); the port plainly.
    bool NoFog() const { return m_bNoFog; }
    void SetNoFog(bool noFog) { m_bNoFog = noFog; }
    // vtable +0x2C (0x0051A3F0): only the local player's own sight, not
    // the allies' (applied with the next round's reset).
    void SetOwnSightOnly(bool own);
    // vtable +0x3C (0x0051B6C0): the tile (x, y) seen with radius 0x23
    // until tick for player's allies (the magic "eye" spell).
    void AddSight(int x, int y, unsigned int until, int player);
    // vtable +0x1C (0x0051B4C0, from CTiling::SetOwner): tile (x, y) now
    // belongs to player; the local player's land is seen (0), lost land
    // fades to level 3 with its neighbours ringed around the rest.
    void OwnerChanged(int x, int y, int player);

private:
    struct SSight {
        int x, y;
        unsigned int until;
        int player;
    };

    unsigned int PlayerMask() const;
    void ResetLevels();                              // 0x0051ADE0
    void Surround(int x, int y);                     // 0x0051A6E0
    void CopyLevels(int firstRow, int endRow);       // 0x0051A760
    void ClearSight(int firstRow, int endRow);       // 0x0051A7A0
    void See(int x, int y, int radius);              // 0x0051A7D0
    void SeeEntities(int phase);                     // 0x0051A920
    void UpdateRows(int firstRow, int endRow);       // 0x0051AB30
    void ShowLevels();                               // 0x0051ACD0
    void Rows(int step, int steps, int &first, int &end) const;  // 0x0051A6A0

    bool m_bLoaded;                    // +0x04: levels from a saved game
    T_GFX_MAP_ELEMENT *m_pLandscape;   // +0x08
    unsigned char *m_pLevels;          // +0x0C
    int m_nState;                      // +0x10: 1 sight and fading, 2 rows
    int m_nStep;                       // +0x14
    int m_nEntity;                     // +0x18: the next entity slot
    int m_nFade;                       // +0x1C: the fading step
    int m_nFirstRow, m_nLastRow;       // +0x20/+0x24: the rows that changed
    bool m_bNoFog;                     // +0x28 (encoded)
    bool m_bNoFogRound;                // +0x2C: +0x28 for this round
    int m_nNoFogRounds;                // +0x30
    bool m_bOwnOnly;                   // +0x4C
    bool m_bOwnOnlyNext;               // +0x4D
    bool m_bOwnOnlyChanged;            // +0x4E
    std::list<SSight> m_sights;        // +0x44/+0x48
    int m_nSize;
};

extern CFogging *g_pFogging;           // 0x0066063C -> 0x0081FE48

#endif
