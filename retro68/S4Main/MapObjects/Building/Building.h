// S4_Main.exe: CBuilding (class name from RTTI and its trace
// "CBuilding::CBuilding() : entity id"; vtable 0x005C464C), its roles
// (CMilitaryBuildingRole, vtable 0x005C4B9C) and CBuildingMgr (the object
// whose 0x00426AD0 loads the map's buildings; class and file names
// inferred). Reconstructed so far: the finished buildings of the map's
// chunk 8 with their pictures, the military buildings and the castle
// with their soldiers, and the decorations (eye catchers).
//
// Not yet: the other roles (0x00424AF0's cases other than 10), building
// sites and construction, the ground the buildings take (0x0041F570),
// the players' building counts (0x00426100, 0x00426250), the soldier
// stock checks (0x00433180), the soldiers' heads over the tower
// (0x00586770, role +0x190), the door opening (role +0x150), the
// animated patches (0x00429E00), loading saved games.
#ifndef S4MAIN_MAPOBJECTS_BUILDING_BUILDING_H
#define S4MAIN_MAPOBJECTS_BUILDING_BUILDING_H

#include "MapObjects/MapObjectMgr.h"

// A building type of a tribe (the table 0x0068CFB0, 0x350 bytes per
// tribe * 0x53 + type, from GameData\buildingInfo.xml; the port keeps
// what it uses).
struct SBuildingInfo {
    bool known;
    unsigned char kind;                // +0x1DD: the role (10 military)
    signed char flagX, flagY;          // +0x26, +0x27: the flag's tile from the building's
    signed char doorX, doorY;          // +0x28, +0x29: the door's tile
    int miniflagX, miniflagY;          // +0x2C, +0x30: the flag on the picture
    int placeCount;                    // +0xDC
    struct SPlace {                    // +0xE0 + i * 0xC
        int x, y;                      // pixels from the building's place
        unsigned char direction;       // +0x08
        bool top;                      // +0x09: on the tower (bowmen), else at its foot
    } places[8];
    int patchCount;
    struct SPatch {
        int slot;                      // 0-9
        int job;                       // a direction entry of the tribe's building file
    } patches[10];                     // the PERMANENT ones
};

class CBuilding;

// The roles' base (class not identified; vtable +0x14 the picture).
class IBuildingRole {
public:
    virtual ~IBuildingRole() {}
    // vtable +0x18: the role of a new building.
    virtual void Init(CBuilding *building) = 0;
    // vtable +0x14: the building's picture into info.
    virtual void GetGfxInfo(CBuilding *building, SGfxObjectInfo *info) = 0;
    // vtable +0x4C: settler id enters the building.
    virtual bool Enter(CBuilding *building, int id) = 0;
    // +0x1D of the military roles (CFogging reads it for types 0x2E-0x30).
    virtual bool FlagShown() const { return false; }
};

class CMilitaryBuildingRole : public IBuildingRole {
public:
    CMilitaryBuildingRole();
    void Init(CBuilding *building);                              // vtable +0x18
    void GetGfxInfo(CBuilding *building, SGfxObjectInfo *info);  // 0x00432CA0
    bool Enter(CBuilding *building, int id);                     // 0x00432790
    bool FlagShown() const { return m_bFlag; }

    bool m_bFlag;                      // +0x1D: the flag is shown
    unsigned int m_patches[10][2];     // +0x4C: {direction entry, frame}
    unsigned short m_nInhabitant;      // +0x184: the building's own settler (not drawn)
    const SBuildingInfo *m_pInfo;      // +0x178
    unsigned short m_soldiers[8];      // +0x1AC: per place the soldier's id
};

// CCastleRole (RTTI, vtable 0x005C4A94): a military building whose
// picture is a patch of its own (kind 15, HOUSE_KIND_CASTLE).
class CCastleRole : public CMilitaryBuildingRole {
public:
    void Init(CBuilding *building);                              // 0x0042DA00
    void GetGfxInfo(CBuilding *building, SGfxObjectInfo *info);  // 0x0042DA30
};

// CEyeCatcherRole (RTTI, vtable 0x005C498C): the decorations (kind 0x13,
// HOUSE_KIND_EYECATCHER), a picture without settlers.
class CEyeCatcherRole : public IBuildingRole {
public:
    CEyeCatcherRole();
    void Init(CBuilding *building);                              // 0x0042FA60
    void GetGfxInfo(CBuilding *building, SGfxObjectInfo *info);  // 0x0042FAA0
    bool Enter(CBuilding *, int) { return false; }

    unsigned int m_patches[10][2];     // +0x4C: {direction entry, frame}
};

class CBuilding : public IEntity {
public:
    // 0x0041EBB0
    CBuilding(int x, int y, int type, int player, int id, IBuildingRole *role);
    ~CBuilding();
    SGfxObjectInfo *GetGfxInfo();      // 0x0041F8E0

    unsigned char m_nOwner;            // +0x20: player << 4 | tribe
    unsigned char m_nBuildingType;     // +0x44
    unsigned int m_nFlagPosition;      // +0x4C: y << 16 | x
    unsigned int m_nDoorPosition;      // +0x48
    IBuildingRole *m_pRole;            // +0x58
};

// The building information of tribe and type, or NULL.
const SBuildingInfo *GetBuildingInfo(int tribe, int type);
// Port of the XML part of the building information's loader: the tribes'
// buildings from GameData\buildingInfo.xml.
void LoadBuildingInfo();
// 0x00424750: a finished building of type for player at (x, y); its id
// or 0.
int AddBuilding(int x, int y, int player, int type);
// 0x00424940: a finished building of type for player on the first tile
// near (x, y) where it may stand (radius -1: ring 0x18); its id or 0.
int AddBuildingAround(int x, int y, int player, int type, int radius);
// 0x00426AD0: the buildings of the map's chunk 8 (0x14 bytes each: x, y,
// type, player, soldiers?, the soldier counts per kind).
void LoadBuildings(const unsigned char *chunk, unsigned int size);

#endif
