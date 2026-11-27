// S4_Main.exe: CBuilding (class name from RTTI and its trace
// "CBuilding::CBuilding() : entity id"; vtable 0x005C464C), its roles
// (CMilitaryBuildingRole, vtable 0x005C4B9C) and CBuildingMgr (the object
// whose 0x00426AD0 loads the map's buildings; class and file names
// inferred). Reconstructed so far: the finished buildings of the map's
// chunk 8 with their pictures, the military buildings and the castle
// with their soldiers, and the decorations (eye catchers).
//
// Building sites so far: the placement (0x00427610), the levelling
// (0x00426D90), the players' lists and counts (0x00426100, 0x00426250) and
// the site role with its construction.
//
// Not yet: the other roles (0x00424AF0's cases other than 10), the
// construction (the site's update), the buildings' removal from the lists, the soldier stock checks (0x00433180), the soldiers' heads
// over the tower (0x00586770, role +0x190), the door opening (role +0x150),
// the animated patches (0x00429E00), a damaged building's repair (0x00432C00),
// the soldiers called in (0x004332C0, 0x004338D0), loading saved games.
#ifndef S4MAIN_MAPOBJECTS_BUILDING_BUILDING_H
#define S4MAIN_MAPOBJECTS_BUILDING_BUILDING_H

#include <string.h>
#include <vector>

#include "MapObjects/MapObjectMgr.h"

// A building type of a tribe (the table 0x0068CFB0, 0x350 bytes per
// tribe * 0x53 + type, from GameData\buildingInfo.xml; the port keeps
// what it uses).
struct SBuildingInfo {
    bool known;
    unsigned char kind;                // +0x1DD: the role (10 military)
    signed char flagX, flagY;          // +0x26, +0x27: the flag's tile from the building's
    signed char doorX, doorY;          // +0x28, +0x29: the door's tile
    signed char workingX, workingY;    // +0x2A, +0x2B: <workingpos> (the workshop's vehicle)
    int miniflagX, miniflagY;          // +0x2C, +0x30: the flag on the picture
    int placeCount;                    // +0xDC
    struct SPlace {                    // +0xE0 + i * 0xC
        int x, y;                      // pixels from the building's place
        unsigned char direction;       // +0x08
        bool top;                      // +0x09: on the tower (bowmen), else at its foot
    } places[8];
    unsigned char groundPlaces;        // +0xDD: the places not on top
    unsigned char topPlaces;           // +0xDE
    signed char firstTop;              // +0xDF: the first top place, -1 none
    int patchCount;
    struct SPatch {
        int slot;                      // 0-9
        int job;                       // a direction entry of the tribe's building file
    } patches[10];                     // the PERMANENT ones
    int hotX, hotY;                    // +0x00, +0x01
    unsigned char stone, boards, gold; // +0x02, +0x03, +0x04: its building material
    unsigned char builders;            // +0x07: <builderNumber>
    struct SBuilderPlace {             // +0x08 + i * 3: <builderInfo> xOffset, yOffset, dir
        signed char x, y, direction;
    } builderPlaces[8];
    // Port: a <waterPosLines> value is not 0 (the original's +0x06 flag and
    // its lines +0x334/+0x344 are not identified yet).
    bool water;
    int pileCount;                     // +0x39
    signed char inhabitant;            // +0x1DE: the settler type working here
    unsigned char productionDelay;     // +0x1E0
    int workRadius;                    // +0x1EC: <workingAreaRadius>
    std::vector<unsigned char> jobs;   // +0x2C4: the <animList>s, JOB_... (bytes, as the original keeps them)
    int settlerNumber;                 // +0x1F0: <dummyValue>, a residence's settlers
    struct SPile {                     // +0x3C + i * 0x10
        signed char x, y;              // +0x00, +0x01: tile from the building's place
        signed char good, type;        // +0x02, +0x03
        signed char appearance;        // +0x05
    } piles[10];
    // the ground as lines of bits (bit 31 the leftmost tile); 0x0041F570
    std::vector<unsigned int> buildingLines;   // +0x2D4
    std::vector<unsigned int> digLines;        // +0x2E4: the ground levelled for it
    std::vector<unsigned int> blockLines;      // +0x2F4
    std::vector<unsigned int> repealingLines;  // +0x304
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
    // vtable +0x0C: the building's logic update.
    virtual void LogicUpdate(CBuilding *) {}
    // vtable +0x4C: settler id enters the building.
    virtual bool Enter(CBuilding *building, int id) = 0;
    // vtable +0x78 (0x00429520): asks the sector for the role's worker; true
    // with one on its way.
    virtual bool RequestInhabitant(CBuilding *) { return false; }
    // vtable +0x38: the pile the building takes good on, 0.
    virtual int InputPile(int) { return 0; }
    // vtable +0x40: the pile a transport of good goes to (most roles' +0x40
    // is their +0x38, 0x0041CEF0).
    virtual int DeliveryPile(int good) { return InputPile(good); }
    // vtable +0x44 (through 0x00420300): a good came to an input pile.
    virtual void GoodsArrived(CBuilding *, int) {}
    // +0x1D of the military roles (CFogging reads it for types 0x2E-0x30).
    virtual bool FlagShown() const { return false; }
    // +0x1D of every role, as Buildings.CheckBuildingInhabitants reads it:
    // the military's flag, a work building's worker in (port: false for the
    // other roles).
    virtual bool Inhabited() const { return FlagShown(); }
    // vtable +0x70: the role's kind (the building info's +0x1DD; port: the
    // work buildings' only, -1 the others).
    virtual int Kind() const { return -1; }
    // vtable +0x28 (0x0041F960's question): may the building be
    // demolished now (most roles: yes).
    virtual bool MayDemolish(CBuilding *) { return true; }
    // vtable +0x58: the building's window for the GUI (event 0x25A, 0x25C
    // with refresh) when it is the selection (0x004B0320).
    virtual void ShowWindow(CBuilding *building, bool refresh);
    // vtable +0x64, the demolish's first step: the settlers in the
    // building go out (0x00429670 for most roles: its worker; port: not
    // yet, logged).
    virtual void Release(CBuilding *building);
    // vtable +0x60 (0x00429800 for most roles): half of the building's
    // material is left on piles around it.
    virtual void DropMaterial(CBuilding *building);
    // vtable +0x2C, after the building is killed (0x00425950 for most:
    // nothing; port: logged for the roles without their own).
    virtual bool Demolished(CBuilding *building);
};

class CMilitaryBuildingRole : public IBuildingRole {
public:
    CMilitaryBuildingRole();
    void Init(CBuilding *building);                              // vtable +0x18, 0x00432270
    void GetGfxInfo(CBuilding *building, SGfxObjectInfo *info);  // 0x00432CA0
    void LogicUpdate(CBuilding *building);                       // 0x00432C00
    bool Enter(CBuilding *building, int id);                     // 0x00432790
    bool FlagShown() const { return m_bFlag; }
    // 0x00433180: room for one more soldier of class (2 ground, 3 top);
    // unless test, it is wanted and counted as called.
    bool AddSoldierPlace(int settlerClass, bool test);
    // 0x004338D0: calls a soldier when fewer are in or on the way than
    // wanted, or the building has none at all (then one is wanted).
    void CallSoldiers(CBuilding *building);
    // 0x004332C0: sends a soldier out when more are in than wanted.
    void ReleaseSoldiers(CBuilding *building);
    // 0x00433CF0 / 0x00433DA0: the door settler (a hidden settler at the
    // door) made / killed.
    void AddDoorSettler(CBuilding *building);
    void RemoveDoorSettler();
    void Release(CBuilding *building);     // vtable +0x64, 0x00433000
    bool Demolished(CBuilding *building);  // vtable +0x2C, 0x00432FD0
    // 0x004335C0: the soldier of place goes out of the building at its
    // door, a free soldier again.
    void SendOut(CBuilding *building, int place);
    void ShowWindow(CBuilding *building, bool refresh);  // vtable +0x58, 0x00434300
    bool MayDemolish(CBuilding *building);                // vtable +0x28, 0x00432F80

    bool m_bFlag;                      // +0x1D: the flag is shown
    // +0x17C-+0x181: the soldiers in (top, ground), called (top, ground)
    // and wanted (top, ground); bytes, as the original counts them
    unsigned char m_nTopIn, m_nGroundIn, m_nTopCalled, m_nGroundCalled, m_nTopWanted, m_nGroundWanted;
    unsigned int m_patches[10][2];     // +0x4C: {direction entry, frame}
    unsigned short m_nDoor;            // +0x182: the door, a hidden settler
    unsigned short m_nInhabitant;      // +0x184: the settler living here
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

// CLookoutTowerRole (RTTI, vtable 0x005C4C20; kind 9, the lookout
// tower 0x2D): asks its sector for the inhabitant, then looks for enemies
// every 31 ticks. Not yet: the flag (0x00429930) and the enemy search with
// its warning (0x0051CDB0 within 0x20 tiles, the patch 0x10 by 0x0042A3C0,
// the local player's message 0x992); the port finds none.
class CLookoutTowerRole : public CEyeCatcherRole {
public:
    CLookoutTowerRole() : m_nState(0), m_bInhabited(false), m_nWorker(0), m_bWarned(false) {}
    void Init(CBuilding *building);                              // 0x00430DD0
    void LogicUpdate(CBuilding *building);                       // 0x00430E30
    bool Enter(CBuilding *building, int id);                     // 0x00430E10
    bool Inhabited() const { return m_bInhabited; }
    bool RequestInhabitant(CBuilding *building);                 // 0x00429520

private:
    unsigned char m_nState;            // +0x04: 1 waits for the inhabitant, 3 looks out
    bool m_bInhabited;                 // +0x1D
    unsigned short m_nWorker;          // +0x08: the inhabitant asked for
    bool m_bWarned;                    // +0x17C: the enemies are reported
};

// CBuildingSiteRole (vtable 0x005C50E0; name inferred, the role 0x00424AF0
// gives every building site): the site's levelling, material piles and
// construction. Port: types 0x31/0x50 (states 6-8) and the water lines are
// not in yet.
class CBuildingSiteRole : public IBuildingRole {
public:
    CBuildingSiteRole();
    void Init(CBuilding *building);                              // 0x0042B170
    void GetGfxInfo(CBuilding *building, SGfxObjectInfo *info);  // 0x0042B2F0
    void LogicUpdate(CBuilding *building);                       // 0x0042B3C0
    bool Enter(CBuilding *, int) { return true; }  // 0x0042C3A0
    // 0x0042C8A0: the material piles (boards 7, stone 0x20, gold 0xE).
    int InputPile(int good) { return good == 7 ? m_piles[0] : good == 0x20 ? m_piles[1] : good == 0xE ? m_piles[2] : 0; }
    // 0x0042B2A0: the levelling record slot and its cost.
    void SetLevelling(int slot, int cost);

    // 0x0042CA90: the ground is level.
    void Levelled(CBuilding *building);
    // 0x0042C3B0: a worker of settler type gives up the site.
    void WorkerLeft(int type);
    // 0x0042BF30: the next builder's place (the info's builder places) and
    // the direction he works in.
    void BuilderPlace(int &x, int &y, int &direction);
    // 0x0042C740: a material pile has a good no carrier has promised.
    bool HasMaterial() const;
    // 0x0042BB50: a builder's work of ticks; every 200 use one good.
    void Work(int ticks);

private:
    void CallDigger(CBuilding *building);                        // 0x0042BD90
    void CallBuilder(CBuilding *building);                       // 0x0042BE60
    void RequestMaterial(CBuilding *building);                   // 0x0042BFD0
    // 0x0042B3C0's state 4: the building's ground is taken once nobody
    // stands on it; false while someone does.
    bool TakeSite(CBuilding *building);
    void ClearObjects(CBuilding *building);                      // 0x0042BC70
    void Ready(CBuilding *building);                             // 0x0042C200
    // 0x0042CDA0: the sector's count of sites with holds (+0x14) once none is left.
    void HoldsGone(int sector);
    void ReleaseHolds(int sector);  // 0x0042CDE0, 0x0042CE10, 0x0042CEA0, 0x0042CE40

public:

    unsigned short m_nBuilding;        // +0x06
    unsigned short m_nWorkers;         // +0x08
    const SBuildingInfo *m_pInfo;      // +0x178
    int m_nLevelled;                   // +0x17C: the height to dig, summed over the tiles
    int m_nSlot;                       // +0x180: the levelling record (CBuildingMgr +0x2ECD)
    int m_nDiggers;                    // +0x184: 1-8 for the cost
    int m_nCost;                       // +0x188
    unsigned char m_nState;            // +0x18C: 2 levelling, 3 levelling with material, 4 the ground taken, 5 building; 6-8 types 0x31/0x50
    unsigned char m_nCalled;           // +0x18D: the diggers called
    unsigned char m_nBuilders;         // +0x190: the info's builders
    unsigned char m_nBuildersCalled;   // +0x191: also the picture's step per update
    unsigned char m_nPlace;            // +0x192: the next builder place
    unsigned char m_material[6];       // +0x193: boards, used, stone, used, gold, used
    int m_nWork;                       // +0x19C: the builders' work so far
    int m_nTotal;                      // +0x1A0: the material * 200
    int m_nScale;                      // +0x1A4: 0x1FFFE / total
    int m_nFrames;                     // +0x1A8: frames of the tribe's site job (0x35)
    int m_nProgress;                   // +0x1AC: the picture's work
    unsigned short m_piles[3];         // +0x1B0: boards, stone, gold
    bool m_bHolds;                     // +0x1B8: one of the four holds below
    bool m_bUrgent;                    // +0x1B9: calls diggers the sector would keep (who sets them: not known yet)
    bool m_bUrgentBuilders;            // +0x1BA: the same for builders
    bool m_bBoardsHold;                // +0x1BB: takes boards the sector holds back (+0x1C)
    bool m_bStoneHold;                 // +0x1BC: the same for stone (+0x1D)
    int m_nUsed;                       // +0x1C0: goods used, from 1 (a good per 200 of work after the first)
    int m_n1C4;                        // +0x1C4
};

// The roles of the working buildings as far as the port has them: their piles
// and their update. Port: drawn as the eye catcher; the work is not in yet.
class CWorkBuildingRole : public CEyeCatcherRole {
public:
    explicit CWorkBuildingRole(int kind)
        : m_nHouseKind(kind), m_nDelta(0), m_nState(0), m_nWait(0), m_nSettlers(0), m_bInhabited(false), m_nWorker(0),
          m_nTarget(0), m_nTargetPosition(0), m_bNothingFound(false), m_nJobTurn(0), m_nProduct(0), m_nLastOrder(0), m_nAnimals(0), m_nResource(0),
          m_nCharges(10),
          m_nEmpty(0)
    {
        memset(m_cursors, 0, sizeof(m_cursors));
        memset(m_history, 0, sizeof(m_history));
    }
    void Init(CBuilding *building);    // 0x00444070, 0x00442DB0, 0x00436370, ...
    void LogicUpdate(CBuilding *building);
    bool Enter(CBuilding *building, int id);
    bool Inhabited() const { return m_bInhabited; }
    bool RequestInhabitant(CBuilding *building);
    // workup 0x004446A0, production 0x00436D10, mine 0x00435560: the input
    // piles, then the output piles; workshop 0x00443770: the input piles;
    // gather 0x00425420: the output pile.
    // Not yet: the other kinds' (port: none).
    int InputPile(int good);
    // workshop 0x00443820: an input pile with room
    int DeliveryPile(int good);
    // mine 0x00435540: it wakes up; the others' are empty
    void GoodsArrived(CBuilding *building, int good);
    // +0x17C of a production building: the good being made
    unsigned char Product() const { return m_nProduct; }
    int Kind() const { return m_nHouseKind; }
    // +0x1A4 (production): the goods it can make.
    const std::vector<unsigned char> &Produce() const { return m_produce; }
    // vtable +0x58: production 0x00437120 (kind 4, SResourceWindow). Not
    // yet: the other kinds' windows (0x00444790 workup, 0x00435CA0 mine,
    // 0x00430AA0 and the others).
    void ShowWindow(CBuilding *building, bool refresh);
    // 0x00436E20 / 0x00436FF0 (production): the smiths' bars of the
    // building's sector (event 0x25F, refresh 0x25E).
    void ShowToolBar(CBuilding *building, bool refresh);
    void ShowWeaponBar(CBuilding *building, bool refresh);

protected:
    void UpdateResidence(CBuilding *building);
    void UpdateBigTemple(CBuilding *building);
    void UpdateGather(CBuilding *building);
    void UpdateWorkup(CBuilding *building);
    void InitRanch(CBuilding *building);
    void UpdateRanch(CBuilding *building);
    // workup 0x00444970 (role +0x48): the input piles' flag 0x10 while the
    // worker uses them.
    void MarkInputs(bool on);
    bool Search(CBuilding *building, int index);
    // 0x0051CC30: the hunter's animal into m_nTarget, m_nTargetPosition.
    void FindGame(CBuilding *building);
    void UpdateFarm(CBuilding *building);
    void UpdateProduction(CBuilding *building);
    void UpdateForester(CBuilding *building);
    void UpdateSmallTemple(CBuilding *building);
    void InitMine(CBuilding *building);
    void UpdateMine(CBuilding *building);
    void MineWork(CBuilding *building);
    void MineEat(CBuilding *building);
    bool MineTry(CBuilding *building);
    void MineHistory(bool found);
    int m_nHouseKind;
    int m_nDelta;
    unsigned char m_nState;            // +0x04: 1 no worker, 2 he settles, 3 at work
    unsigned char m_nWait;             // +0x05
    unsigned char m_nSettlers;         // +0x17C: a residence's so far
    bool m_bInhabited;                 // +0x1D
    unsigned short m_nWorker;          // +0x08
    unsigned short m_nTarget;          // +0x0C: what the search found (the callback's value), 0 a place only
    unsigned int m_nTargetPosition;    // +0x10: where, 0 nothing
    unsigned short m_cursors[2][2];    // +0x14: per search, the spiral entry of the near and the far pass
    bool m_bNothingFound;              // +0x1C: the last search found nothing at the area's end
    unsigned char m_nJobTurn;          // +0x17C (workup): settler type 0x15's every sixth job
    unsigned char m_nProduct;          // +0x17C (production): the good being made
    unsigned char m_nLastOrder;        // +0x17D (production): the index of the last ordered one
    std::vector<unsigned char> m_produce;   // +0x1A4 (production): the goods of its output piles
    unsigned char m_nAnimals;          // +0x190 (animal ranch): the animals in the pen
    unsigned char m_nResource;         // +0x17C (mine): the resource layer's type, 0x10-0x50
    unsigned char m_nCharges;          // +0x17D (mine): tries left from the food eaten
    signed char m_history[15];         // +0x1A8 (mine): 100 a find, 0 none, the latest last
    int m_nEmpty;                      // +0x1B8 (mine): updates in a row with an empty history
    std::vector<unsigned short> m_food;     // +0x19C (mine): the food piles in the order it eats
    std::vector<unsigned short> m_inputs;   // the piles of type 1 (workup +0x184, production +0x194, ...)
    std::vector<unsigned short> m_outputs;  // type 0 (workup and mine +0x17E, production +0x184)
    std::vector<unsigned short> m_tradePiles;  // type 4 (storage and trade +0x1B0)
};

// S4_Main.exe: CWorkshopBuildingRole (RTTI, vtable 0x005C64F4, constructor
// 0x004428D0; HOUSE_KIND_WORKSHOP, the vehicle hall 0x17 and the
// shipyards): the player's orders per vehicle type (network message
// 5040), one vehicle at a time built at the building's <workingpos>, the
// worker building in the goods of its input piles.
//
// Not yet: the vehicle under construction destroyed (5030, 0x004439C0), the
// AI's event when nothing is ordered (0x004435D0), the save game.
class CWorkshopRole : public CWorkBuildingRole {
public:
    CWorkshopRole() : CWorkBuildingRole(5), m_nVehicleType(0), m_nSlot(0), m_nVehicle(0)
    {
        memset(m_orders, 0, sizeof(m_orders));
    }
    // 0x00443110
    void LogicUpdate(CBuilding *building);
    // 0x00442F40: the worker is back; a finished vehicle is not his any
    // more, the input piles are free again.
    bool Enter(CBuilding *building, int id);
    // 0x00443370 (network message 5040): the order of vehicle type 1-5
    // changes by amount (0 none, 100 endless; else kept within 0-99).
    void SetOrder(int type, int amount);
    int Order(int type) const { return type >= 1 && type <= 5 ? m_orders[type - 1] : 0; }
    unsigned short Vehicle() const { return m_nVehicle; }
    // +0x58, 0x00443BA0: the window (kind 9).
    void ShowWindow(CBuilding *building, bool refresh);
    // 0x00443A40: the vehicle bar (event 0x25F, refresh 0x25E).
    void ShowBar(CBuilding *building, bool refresh);

private:
    // 0x00443400: the next ordered type after the last one (round robin
    // over the five types) into m_nVehicleType; false none.
    bool NextOrder();
    // 0x004434B0: the vehicle's place (the building's <workingpos>).
    void VehiclePlace(CBuilding *building, int &x, int &y) const;
    // 0x004434F0: the new vehicle's direction by building type.
    static int VehicleDirection(int type);

    unsigned char m_nVehicleType;      // +0x17C
    unsigned char m_nSlot;             // +0x17D: the order slot to look at next
    unsigned short m_nVehicle;         // +0x17E: the vehicle under construction
    unsigned char m_orders[5];         // +0x194: per type - 1, 100 endless
};

// S4_Main.exe: CStorageBuildingRole (RTTI, vtable 0x005C6244, constructor
// 0x00439D00; HOUSE_KIND_STORAGE, the storage area 0x22): eight piles of
// kind 4 (CTradePileRole) and per good whether it is stored here (+0x180,
// the player's choice in the window's side bar, network message 5044).
// Its sector sends it the goods nobody asked for (CEcoSector's storage
// lists). Port: drawn and initialised as the work buildings.
//
// Not yet: the sector's lists after a change of the land (+0x38 of the
// piles, 0x0043A8D0), a pile leaving the building (0x0043B040), the work
// switch (+0x20, 0x0043A310), the save game, the events to the carriers of
// a good the player takes back (0x0041A790).
class CStorageRole : public CWorkBuildingRole {
public:
    CStorageRole() : CWorkBuildingRole(0xC) { memset(m_store, 0, sizeof(m_store)); }
    // 0x0043A150: the piles, then 0x0043AED0 (the piles and goods into its
    // sector's lists)
    void Init(CBuilding *building);
    // +0x38, 0x0043A6F0: a pile of good with room for one more (count and
    // those on their way below 8), 0.
    int InputPile(int good);
    // 0x0043ADA0: the first pile without a good (state 0), 0.
    int EmptyPile() const;
    // 0x0043AD30: pile takes good (state 2).
    void AssignPile(int good, unsigned short pile);
    // 0x0043A7A0 (network message 5044): good is stored here or not.
    void SetStore(CBuilding *building, int good, bool on);
    bool Stores(int good) const { return good > 0 && good < 0x2B && m_store[good] != 0; }
    // +0x44 (0x0043A790): nothing.
    void GoodsArrived(CBuilding *, int) {}
    // +0x58, 0x0043A480: the window (kind 6, 0x0079459C): the type, its
    // tribe, the work switch, the counts of sites and finished ones, per pile
    // its good and count.
    void ShowWindow(CBuilding *building, bool refresh);
    // 0x00426970 -> 0x0043A630: the side bar (event 0x25F, refresh 0x25E).
    void ShowBar(bool refresh);
    const std::vector<unsigned short> &Piles() const { return m_tradePiles; }

private:
    unsigned char m_store[0x2B];       // +0x180
};

// The search table's offsets (0x00629228 +8, +0xC) from the tile a search
// type looks at to the place its worker goes.
void SearchOffset(int search, int &dx, int &dy);

class CBuilding : public IEntity {
public:
    // 0x0041EBB0
    CBuilding(int x, int y, int type, int player, int id, IBuildingRole *role);
    ~CBuilding();
    SGfxObjectInfo *GetGfxInfo();      // 0x0041F8E0
    void LogicUpdate();                // 0x004203B0
    // 0x00470C70: the next logic update in ticks.
    void Schedule(int ticks);
    // vtable +0x74 (0x0047A0E0): the entity id belongs to the building (a
    // settler takes it as its home).
    void Link(unsigned short id);
    // vtable +0x40 (0x00420360): the entity id no longer belongs to it.
    void Unlink(unsigned short id);
    // 0x0047A160: none belongs to it any more (each one's slot 0 cleared).
    void UnlinkAll();
    // 0x0041F3D0: the site is a finished building with the role of its type.
    void Finish();
    // 0x0041FA60 (message 5002): the building is demolished.
    void Demolish();
    // 0x0041F960 (the window's bomb, event 0x194): when the role allows
    // it, the question (SDemolishQuestion) to the GUI.
    void AskDemolish();
    // vtable +0x10 (0x0041F2B0), from KillEntity: event 9 to the entities
    // that belong to it, its logic update and its player's lists.
    void OnKilled();
    // vtable +0x7C (0x0047A240): event to the entities that belong to it.
    void Broadcast(const SEntityEvent &event);

    std::vector<unsigned short> m_links;
    unsigned char m_nOwner;            // +0x20: player << 4 | tribe
    unsigned char m_nBuildingType;     // +0x44
    unsigned int m_nFlagPosition;      // +0x4C: y << 16 | x
    unsigned int m_nDoorPosition;      // +0x48
    unsigned int m_nWorkCenter;        // +0x50: the work area's center, first the flag
    IBuildingRole *m_pRole;            // +0x58
};

// 0x004261D0: player's buildings of type: 0 the sites, 1 the finished
// ones, 2 both; 0 for another which.
int BuildingAmount(int player, int type, int which);
// 0x00483560's test: every building of player's type has its role's +0x1D
// set (false without one).
bool AllBuildingsInhabited(int player, int type);
// 0x00426020: the head of player's list of type (entity +0x2A the next),
// 0 none.
unsigned int FirstBuilding(int player, int type);
// 0x00426090: the building after the one it gave last time in player's
// list of type, from the head again at its end; 0 none.
unsigned int NextBuilding(int player, int type);
// The building information of tribe and type, or NULL.
const SBuildingInfo *GetBuildingInfo(int tribe, int type);
// Port of the XML part of the building information's loader: the tribes'
// buildings from GameData\buildingInfo.xml.
void LoadBuildingInfo();
// 0x00424AF0: the role of a building of type (info NULL: none), a site's
// when site.
IBuildingRole *MakeBuildingRole(const SBuildingInfo *info, int type, bool site);
// 0x00424750: a finished building of type for player at (x, y); its id
// or 0.
int AddBuilding(int x, int y, int player, int type);
// The levelling record slot of player (CBuildingMgr +0x2ECD, 0x401 bytes:
// byte 0 in use, then the target heights xi * 0x20 + yi of the 31x31 tiles
// around the site), NULL outside.
unsigned char *LevelRecord(int player, int slot);
// 0x00401C90: the tile's ground becomes type; land not for buildings is
// blocked for the tiling, other land free with the walkers' plain ground.
void SetGroundType(int x, int y, unsigned char type);
// 0x004261D0: player's buildings of type: kind 0 sites, 1 finished, 2 both.
int BuildingCount(int player, int type, int kind);

// 0x00793FA8: a page of the build menu (the GUI's event 0x1AC with its
// address), filled with the local player's numbers by FillBuildPage.
enum { kBuildButtons = 10, kBuildPageKind = 0x1C };
struct SBuildButton {                  // +0x0C + 0x10 * i
    int type;                          // building type, 0: none
    unsigned int count;                // +0x04: finished
    unsigned int sites;                // +0x08: building sites ("+n")
    unsigned char costs[4];            // +0x0C: boards, stone, gold
};
struct SBuildPage {
    int kind;                          // +0x04: 0x1C, a build page
    signed char page;                  // +0x08: 0-4 (page buttons 0x218, 0x21A, 0x219, 0x21B, 0x21C)
    bool sector;                       // +0x09: the numbers of one sector
    SBuildButton button[kBuildButtons];
};
// 0x007943E0: the eye catcher bar (dialog 0x34; the town page's button
// 0x224, event 0x1CA), the same entries as a build page without its page
// byte: types 0x40-0x4B.
enum { kEyeCatcherButtons = 12, kEyeCatcherBarKind = 0x1B };
struct SEyeCatcherBar {
    int kind;                          // +0x04: 0x1B
    SBuildButton button[kEyeCatcherButtons];  // +0x08 + 0x10 * i
};
// 0x00794250 for a military building (the role's +0x58, 0x00434300; the
// GUI manager's event 0x25A kind 4). The soldier lists hold per entry the
// settler type and the health in percent; 0xFE a place wanted, 0xFF a
// soldier on his way, 0 the end.
enum { kMilitaryWindowKind = 4, kMilitaryWindowSoldiers = 10 };
struct SMilitaryWindow {
    int kind;                          // +0x04: 4
    unsigned char type;                // +0x08: the building type
    unsigned char tribe;               // +0x09
    bool flag;                         // +0x0A: the role's +0x1D (occupied)
    unsigned char unknown0B;           // +0x0B: 0
    bool working;                      // +0x0C: flag 0x1000
    unsigned char unknown0D;           // +0x0D: 0
    unsigned char sites;               // +0x0F: the player's sites of the type
    unsigned char finished;            // +0x10: and finished ones
    unsigned char top[kMilitaryWindowSoldiers][2];     // +0x14
    unsigned char ground[kMilitaryWindowSoldiers][2];  // +0x28
};

// 0x007940E0: the demolish question (the GUI manager's event 0x25A kind
// 10, dialog 0x2B).
enum { kDemolishQuestionKind = 10 };
struct SDemolishQuestion {
    int kind;                          // +0x04: 10
    int lastMilitary;                  // +0x08: 1 the player's last occupied military building
};

// 0x00794AB8 for a production building (the role's +0x58, 0x00437120 for
// role kind 4; the GUI manager's event 0x25A kind 3, dialog 0x13). The
// piles hold per entry the good and its count.
enum { kResourceWindowKind = 3, kResourceWindowPiles = 5 };
struct SResourceWindow {
    int kind;                          // +0x04: 3
    unsigned char type;                // +0x08: the building type
    unsigned char tribe;               // +0x09
    bool flag;                         // +0x0A: the role's +0x1D (inhabited)
    unsigned char stop;                // +0x0B: 1, the work switch shown
    bool working;                      // +0x0C: flag 0x1000
    unsigned char unknown0D;           // +0x0D: 0
    unsigned char slider;              // +0x0E: 0 (0xFF hides control 0x471)
    unsigned char sites;               // +0x0F: the player's sites of the type
    unsigned char finished;            // +0x10: and finished ones
    unsigned char inputs[kResourceWindowPiles][2];   // +0x14: good, count
    unsigned char outputs[kResourceWindowPiles][2];  // +0x1E
};

// 0x00794598 for a storage (the role's +0x58, 0x0043A480; the GUI
// manager's event 0x25A kind 6, dialog 0x17): per pile its good and count
// (0 for an empty one).
enum { kStorageWindowKind = 6, kStorageWindowPiles = 10 };
struct SStorageWindow {
    int kind;                          // +0x04: 6
    unsigned char type;                // +0x08
    unsigned char tribe;               // +0x09
    unsigned char unknown0A;           // +0x0A: 0
    unsigned char stop;                // +0x0B: 1
    bool working;                      // +0x0C: flag 0x1000
    unsigned char unknown0D;           // +0x0D: 0
    unsigned char unknown0E;           // +0x0E: not set
    unsigned char sites;               // +0x0F
    unsigned char finished;            // +0x10
    unsigned char unknown11;           // +0x11: 0
    unsigned char piles[kStorageWindowPiles][2];  // +0x14: good, count (8 used)
};

// 0x00794074: the storage's side bar (0x0043A630; the input state machine's
// 0x1C9, 0x004ACEB0; the GUI manager's 0x25F kind 0xF, dialog 0x32): per
// good its number and whether the storage takes it.
enum { kStorageBarKind = 0xF };
struct SStorageBar {
    int kind;                          // +0x04: 0xF
    unsigned char goods[0x2B][2];      // +0x08: good, stored
};

// 0x00794698: a workshop's window (0x00443BA0; the GUI manager's event
// 0x25A kind 9, dialog 0x18): its input piles, the vehicle under
// construction and its progress.
enum { kWorkshopWindowKind = 9, kWorkshopWindowPiles = 5 };
struct SWorkshopWindow {
    int kind;                          // +0x04: 9
    unsigned char type;                // +0x08
    unsigned char tribe;               // +0x09
    bool inhabited;                    // +0x0A
    unsigned char stop;                // +0x0B: 1
    bool working;                      // +0x0C: flag 0x1000
    unsigned char unknown0D;           // +0x0D: 0
    unsigned char sites;               // +0x0F
    unsigned char finished;            // +0x10
    signed char inhabitant;            // +0x11: the worker's settler type when inhabited
    unsigned char piles[kWorkshopWindowPiles][2];  // +0x14: good, count
    int progress;                      // +0x20: 0-100 (0x0046A990), 0 none
    int vehicle;                       // +0x24: the vehicle type being built, 0 none
};

// 0x007945C0: a workshop's vehicle bar (0x00443A40; the input state
// machine's 0x1CB, 0x004AD000; the GUI manager's 0x25F kind 0x11, dialog
// 0x33): per type it builds the order and the costs for the local player.
enum { kVehicleBarKind = 0x11 };
struct SVehicleBar {
    int kind;                          // +0x04: 0x11
    struct {
        unsigned char type, order, boards, ironbars;
    } entries[3];                      // +0x08
};

// 0x00794A10: the toolsmith's bar (the input state machine's 0x1C4,
// 0x004ACD70 -> 0x00436E20; the GUI manager's 0x25F kind 0xC, dialog
// 0x2F): the sector's orders per tool (100 without end).
enum { kToolBarKind = 0xC };
struct SToolBar {
    int kind;                          // +0x04: 0xC
    signed char axe, hammer, pickaxe, rod, scythe, shovel, saw;  // +0x08-+0x0E
};

// 0x00794828: the weaponsmith's bar (0x1C5, 0x004ACDC0 -> 0x00436FF0;
// 0x25F kind 0xB, dialog 0x2E): by percentages, and per weapon its good,
// order and its percentage.
enum { kWeaponBarKind = 0xB, kWeaponBarWeapons = 4 };
struct SWeaponBar {
    int kind;                          // +0x04: 0xB
    bool percentages;                  // +0x08: the sector's mode is 100
    struct SWeapon {                   // +0x0C + 0xC * i
        unsigned char good;
        int order;                     // +0x04
        unsigned char percent;         // +0x08: the sector's +0x3AC (0x0049DD60)
    } weapons[kWeaponBarWeapons];
};

// 0x004262C0: a mine (tribe 0's table).
bool IsMine(int type);
// 0x00426710
void FillBuildPage(SBuildPage &page, bool refresh, bool sector);
// 0x00426990: the eye catcher bar's numbers, then event 0x25F (0x25E a
// refresh) to the GUI manager.
void FillEyeCatcherBar(SEyeCatcherBar &bar, bool refresh);
// 0x00427610: can a building of type stand at (x, y) for player; mode 1
// places its site (network message 5025), mode 0 only checks (the GUI's
// markers), modes 2/3 the same for land without an owner. -1 not possible,
// 0 not now, else the levelling's size class 1-8.
int PlaceBuilding(int x, int y, int player, int type, int mode);
// 0x00424940: a finished building of type for player on the first tile
// near (x, y) where it may stand (radius -1: ring 0x18); its id or 0.
int AddBuildingAround(int x, int y, int player, int type, int radius);
// 0x00426AD0: the buildings of the map's chunk 8 (0x14 bytes each: x, y,
// type, player, soldiers?, the soldier counts per kind).
void LoadBuildings(const unsigned char *chunk, unsigned int size);

#endif
