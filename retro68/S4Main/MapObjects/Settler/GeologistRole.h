// S4_Main.exe: CGeologistRole (class name from RTTI; vtable 0x005C7424,
// constructor 0x0044C980, base ISelectableSettlerRole; file name inferred),
// role kind 0xC: the geologist. Sent to a place (event 0x11) he looks for a
// free mountain tile near it (two tiles, marked with blocking bit 5),
// walks there, checks it, works and puts up the sign of the resource under
// the tile above (job list 0xB1, JOB_GEOLOGIST_WORK); after 0x38 searches
// without a find he stands.
//
// Not yet: the "found" messages and their sounds (0x0044D940's two jump
// tables, the panel's +0x24 message at a rich find), the events 7 (out of a
// building: AI event 0x15), 0x18 (into a ship or a vehicle) and 0x19, a
// ship at the order's target (0x00452E80), the save game.
#ifndef S4MAIN_MAPOBJECTS_SETTLER_GEOLOGISTROLE_H
#define S4MAIN_MAPOBJECTS_SETTLER_GEOLOGISTROLE_H

#include "MapObjects/Settler/SettlerRole.h"

class CGeologistRole : public ISettlerRole {
public:
    CGeologistRole();                                                        // 0x0044C980
    ~CGeologistRole();
    void MakeWalking(CSettler &settler);                                     // +0x14, 0x0044CE10
    void Update(CSettler &settler);                                          // +0x1C, 0x0044CE40
    void NextGoal(CSettler &settler);                                        // +0x24, 0x0044D1B0
    void StartGoal(CSettler &settler);                                       // +0x28, 0x0044CF40
    void Init(CSettler &settler);                                            // +0x2C, 0x0044CDC0
    void ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event); // +0x38, 0x0044D200

private:
    // 0x0044D550: the best tile of the 0x40 spiral entries from m_nSpiral
    // around the settler (near the centre, nearer the settler) is marked
    // and becomes m_nDestination; false none.
    bool FindTile(CSettler &settler);
    // 0x0044D940: the sign of the resource at the tile above the settler.
    void PlaceSign(CSettler &settler);
    // The marks of m_nDestination and the tile above it go.
    void ClearMarks();

    int m_nCentreX, m_nCentreY;        // +0x3C, +0x40: the order's place
    int m_nTries;                      // +0x44
    int m_nSpiral;                     // +0x48: the spiral entry the search starts at
    int m_nChecks;                     // +0x4C: 0-5, counted by the SEARCH goal
    int m_nLastSign;                   // +0x50: the last sign's object (its message), 0xC1 none
};

// 0x0044D7C0: a sign may stand on tile (x, y): mountain, no object on it and
// its six neighbours, not blocked (& 0x79; strict & 0x59 and marked by the
// geologist), no settler on it unless strict.
bool GeologistCanSign(unsigned int x, unsigned int y, bool strict);

#endif
