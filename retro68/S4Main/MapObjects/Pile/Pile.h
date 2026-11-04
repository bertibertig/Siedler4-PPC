// S4_Main.exe: CPile (class name from RTTI, vtable 0x005C3A80) and
// CPileMgr (MapObjects\Pile\PileMgr.cpp, from an assert string): goods
// lying on the map. Reconstructed so far: the piles of the map's chunk 9
// and their picture.
//
// Not yet: the pile's role (+0x58: who may take it), the economy
// (0x0041AAE0, 0x0041AA00, 0x0049D980).
#ifndef S4MAIN_MAPOBJECTS_PILE_PILE_H
#define S4MAIN_MAPOBJECTS_PILE_PILE_H

#include "MapObjects/MapObjectMgr.h"

class CPile : public IEntity {
public:
    // 0x00419AD0
    CPile(int x, int y, int good, int count, int kind, int id);
    SGfxObjectInfo *GetGfxInfo();      // 0x0041A230
    void LogicUpdate();                // 0x00419D10 -> 0x00419530

    unsigned char m_nGood;             // +0x44: 1-0x2A
    unsigned char m_nCount;            // +0x45: 1-8
    unsigned char m_nFrame;            // +0x4A
    unsigned char m_nPileKind;         // +0x54: 2, or 3 for the map's (0xFE)
};

// 0x0041B1D0: a new pile; its id or 0.
int AddPile(int x, int y, int good, int count, int kind);
// 0x0041B6F0: count (1-8) of good on piles on the tiles nearest (x, y).
void AddPilesAround(int x, int y, int good, int count);
// 0x0041B940: the piles of the map's chunk 9 (8 bytes each: x, y, good,
// count, 0xFE for kind 3).
void LoadPiles(const unsigned char *chunk, unsigned int size);

#endif
