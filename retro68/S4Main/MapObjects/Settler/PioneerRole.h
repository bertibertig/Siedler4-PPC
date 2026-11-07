// S4_Main.exe: CPioneerRole (class name from RTTI; vtable 0x005C7CB0,
// constructor 0x00450DA0, base ISelectableSettlerRole 0x00452C70; file
// name inferred), role kind 11: the pioneer. Sent to a place (event 0x11)
// it claims the land around it for its player tile by tile: it marks a
// free tile of the same ground sector near the place (blocking bit 5),
// walks there, digs (goal 0x10) and the tile becomes its player's.
//
// Not yet: the events 7 (out of a building), 0x18 (into a ship or a
// vehicle) and 0x19, a tower or a ship at the order's target (0x00452E80),
// its goal list +0x40 (only from a save game), the save game (0x004510F0,
// 0x00450F80, 0x00451250), the selectable flags word +0x2C.
#ifndef S4MAIN_MAPOBJECTS_SETTLER_PIONEERROLE_H
#define S4MAIN_MAPOBJECTS_SETTLER_PIONEERROLE_H

#include "MapObjects/Settler/SettlerRole.h"

class CPioneerRole : public ISettlerRole {
public:
    CPioneerRole();                                                          // 0x00450DA0
    ~CPioneerRole();                                                         // 0x00450E60
    void MakeWalking(CSettler &settler);                                     // +0x14, 0x004512E0
    void Update(CSettler &settler);                                          // +0x1C, 0x00451310
    void NextGoal(CSettler &settler);                                        // +0x24, 0x00451600
    void StartGoal(CSettler &settler);                                       // +0x28, 0x004513E0
    void Init(CSettler &settler);                                            // +0x2C, 0x004512B0
    void ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event); // +0x38, 0x00451650

private:
    // 0x00452F40 (ISelectableSettlerRole): a walk goal (7) to the
    // destination; false for the other goals.
    bool StartWalkGoal(CSettler &settler);
    // 0x00451990: the best free tile of the 0x20 spiral entries from
    // m_nSpiral around the settler (near the centre, nearer the settler)
    // is marked and becomes m_nDestination; false none.
    bool FindTile(CSettler &settler);
    // 0x00451CC0: the marked tile becomes the player's.
    void ClaimTile(CSettler &settler);
    // m_nDestination's mark (blocking bit 5) goes.
    void ClearMark();

    int m_nCentreX, m_nCentreY;        // +0x30, +0x34: the order's place, -1 none
    int m_nTries;                      // +0x38
    int m_nSpiral;                     // +0x3C: the spiral entry the search starts at
};

// 0x00451BA0: the pioneer may claim tile (x, y): the same ground sector as
// the settler, not blocked (& 0x99, & 0xB9 when strict), no entity on it
// when strict; free land, or another team's land where bit 7 of the
// ground's light byte is set.
bool PioneerCanClaim(int x, int y, const CSettler &settler, bool strict);

#endif
