// S4_Main.exe: CPile (class name from RTTI, vtable 0x005C3A80) and
// CPileMgr (MapObjects\Pile\PileMgr.cpp, from an assert string): goods
// lying on the map. Reconstructed so far: the piles of the map's chunk 9
// and their picture.
//
// So far also: an input pile (kind 1) asking its sector for goods every 31
// ticks once the building's worker is in (0x004199B0), the goods on their
// way to it (+0x47) and their delivery.
//
// Not yet: the roles of the other kinds (+0x58: who may take it), offering
// the goods of the output piles to the transports (0x0041AA00, 0x0049D980),
// events to the carriers when a pile goes (0x0041BB60, 0x0041A790), the
// script's GOODARRIVE of the pile role kind 2 (0x0041C780 -> 0x0041C7F8).
#ifndef S4MAIN_MAPOBJECTS_PILE_PILE_H
#define S4MAIN_MAPOBJECTS_PILE_PILE_H

#include <vector>

#include "MapObjects/MapObjectMgr.h"

class CPile : public IEntity {
public:
    // 0x00419AD0
    CPile(int x, int y, int good, int count, int kind, int id);
    SGfxObjectInfo *GetGfxInfo();      // 0x0041A230
    void LogicUpdate();                // 0x00419D10 -> 0x00419530
    void OnKilled();                   // 0x0041A130
    void SetEvent(const SEntityEvent &event);  // 0x00471130
    // 0x0041A910: one good for the settler carrier, the settler's role
    // gets the pile in slot.
    void Reserve(unsigned short carrier, int slot);
    // 0x0041A950: the carrier brings one good, the settler's role gets the
    // pile in slot 1.
    void ReserveDelivery(unsigned short carrier);
    // 0x0041A8C0 with a reservation: the carrier takes its good, or puts
    // down the one it brings.
    void TakeReserved(unsigned short carrier);
    // 0x0041A890 with a reservation: the carrier gives up.
    void CancelReserved(unsigned short carrier);
    // 0x0041A500: count goods a worker makes (up to the room left by the
    // pile and those on their way); how many.
    int AddGoods(int count);
    // 0x0041A560: a worker takes count of the goods not promised.
    void TakeGoods(int count);
    // +0x44 (0x0041A980) with slot 0 cleared: the pile no longer belongs to
    // its building. A site's pile (CBuildingSitePileRole +0x3C, 0x0041BFE0)
    // becomes one of the map's (kind 3, 0x004194D0); an empty one goes.
    // Not yet: the events to its carriers (0x0041A790), the other kinds.
    void LeaveBuilding();

    unsigned char m_nGood;             // +0x44: 1-0x2A
    unsigned char m_nCount;            // +0x45: 1-8
    unsigned char m_nReserved;         // +0x46: promised to carriers
    unsigned char m_nIncoming;         // +0x47: on their way here
    unsigned short m_nBuilding;        // +0x52: the building it belongs to (0x0041A400)
    unsigned char m_nFrame;            // +0x4A
    unsigned char m_nPileKind;         // +0x54: 2, or 3 for the map's (0xFE)

    void UpdateListed();               // the role's +0x08, +0x0C, +0x14, +0x18
    // 0x0041AB70, 0x0041ABD0, 0x0041AC00 (0x0041AAE0): the tile changes its eco
    // sector: the stock and the list follow.
    void SectorChanged(class CEcoSector *from, class CEcoSector *to);

private:
    struct SReservation {
        unsigned short carrier;
        signed char delta;
        unsigned char slot;
    };
    int RemoveReservation(unsigned short carrier);  // 0x0041BB10
    void AddReservation(unsigned short carrier, int delta, int slot);  // 0x0041BAC0
    void PutGoods(int count);          // 0x0041A420

    std::vector<SEntityEvent> m_events; // +0x38
    SReservation m_reservations[8];    // +0x4C
    unsigned char m_nReservations;     // (+0x20 of the same object)
    bool m_bListable;                  // the role's +0x50: 1 for kind 3
};

// 0x0041B1D0: a new pile; its id or 0.
int AddPile(int x, int y, int good, int count, int kind);
// 0x0041B5E0: the pile id goes (CPileMgr's count, then the kill).
void RemovePile(int id);
// 0x0041B6F0: count (1-8) of good on piles on the tiles nearest (x, y).
void AddPilesAround(int x, int y, int good, int count);
// 0x0041B940: the piles of the map's chunk 9 (8 bytes each: x, y, good,
// count, 0xFE for kind 3).
void LoadPiles(const unsigned char *chunk, unsigned int size);

#endif
