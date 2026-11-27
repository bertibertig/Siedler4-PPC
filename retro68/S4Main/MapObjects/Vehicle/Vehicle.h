// S4_Main.exe: the vehicles (class names from RTTI): CVehicle (vtable
// 0x005CA9AC) : IMovingEntity, CWheeler (0x005CB800) : CVehicle for the
// vehicles on land, CCart (0x005C9B78, "Cart.cpp" inferred) : CWheeler,
// and the vehicle manager (MapObjects\Vehicle\VehicleMgr.cpp from its
// assert; the object 0x00731EF8) with the static vehicle info
// (CVehicleInfoMgr, vtable 0x005CB158, its table 0x007320C8).
//
// Vehicle types (entity +0x0C, Lua Vehicles.*): 1 war ship, 2 ferry, 3
// transport ship, 4 war machine (catapult), 5 cart; 0x406 is a cart made
// as a foundation cart at once. Entity kind 2 ships, 4 wheelers. A wheeler
// stands on seven tiles of the moving layer: its id on its own tile, the
// spare entities 1-6 (MapObjectMgr.cpp) on the six around it.
//
// Reconstructed so far: the manager's AddVehicle with its counters and
// player lists, the static info (the exe's records and VehicleInfo.xml),
// a cart made in the vehicle hall waiting for its goods, a finished cart
// standing on the map with its picture.
//
// Not yet: the ships and catapults (0x0046BDC0's other cases), the walking
// (CWalkingCatapult 0x00524F00, the tasks +0x8C, the player's order), the
// cart's donkey (BuildComplete 0x004629D0 waits for one), the foundation
// cart (0x00461350) and its loading, VILLAGE (0x00461180), trade, damage,
// the save game.
#ifndef S4MAIN_MAPOBJECTS_VEHICLE_VEHICLE_H
#define S4MAIN_MAPOBJECTS_VEHICLE_VEHICLE_H

#include <vector>

#include "MapObjects/MapObjectMgr.h"

enum {
    kVehicleWarShip = 1, kVehicleFerry = 2, kVehicleTransportShip = 3, kVehicleWarMachine = 4, kVehicleCart = 5,
    kVehicleFoundationCart = 0x406,
};

// A vehicle type's static info (0x5C bytes per type + tribe * 6 at
// 0x007320C8; the exe's records, then VehicleInfo.xml's values).
struct SVehicleInfo {
    int boards;                        // +0x00
    int ironbars;                      // +0x04
    int kind;                          // +0x08: the entity kind (2 ship, 4 wheeler)
    int type;                          // +0x0C
    unsigned int flags;                // +0x10: into the entity's flags
    int walking;                       // +0x14: the walking's kind (3 wheelers, 4 ships)
    int moveJob;                       // +0x18
    int idleJob;                       // +0x1C
    int turnJob;                       // +0x20: the first turning job
    int stateAfterTask;                // +0x24
    unsigned int readyFlags;           // +0x28: 0x4000 cart, 0x2000 war ship, 0x42000 catapult
    int ticksPerStep;                  // +0x2C
    int health;                        // +0x30: into the entity's +0x21
    int armor;                         // +0x34
    int hitpoints;                     // VehicleInfo.xml <Hitpoints> (the record's place not identified yet)
    bool loaded;                       // +0x58
};

// 0x007320C8[type + tribe * 6]; NULL for a type outside 1-5.
const SVehicleInfo *GetVehicleInfo(int tribe, int type);
// 0x0046C790 (CVehicleInfoMgr's Init) and 0x0046C810 (VehicleInfo.xml).
void LoadVehicleInfo();

class CVehicle : public IEntity {
public:
    // 0x00468F60: direction -1 a random one (the logic's generator).
    CVehicle(int x, int y, int player, int id, int type, int direction, bool underConstruction);
    ~CVehicle();
    // +0x64, 0x0046A1C0
    void LogicUpdate();
    // +0x10, 0x00469C70: out of the block list, the tiles, the update and
    // the manager's list. Not yet: event 9 to the linked settlers, the
    // AI's event 0x17.
    void OnKilled();
    // +0x90, 0x0046A950: no event was taken. Not yet: walking.
    virtual void Update();
    // +0xA0, 0x00469AF0: under construction no more: the manager's counts
    // and list, its flags, the message for the local player. Not yet: the
    // statistics (0x004B9780), the texts (0x004F5D40).
    virtual void BuildComplete();
    // +0xBC: the next task. Not yet (CVehicle's is pure).
    virtual void NextTask() {}
    // +0xC4 / +0xC8: the vehicle onto / off its tiles (CWheeler).
    virtual void OccupyTiles(unsigned int) {}
    virtual void FreeTiles(unsigned int) {}
    // 0x00470C70 (IMovingEntity)
    void Schedule(int ticks);
    // 0x0046A250: the job from its first frame.
    void SetJob(unsigned int job);
    // 0x0046A3B0(0): no task, idle.
    void Idle();
    // 0x00469A90: good (7 board, 0x14 ironbar) is still missing.
    bool NeedsGood(int good) const;
    // 0x00469AC0: the vehicle maker built in one good.
    void AddGood(int good);
    bool UnderConstruction() const { return (m_nFlags & 0x1000000) != 0; }

    unsigned char m_nOwner;            // +0x20: player << 4 | tribe
    unsigned char m_nHealth;           // +0x21: info +0x30
    unsigned char m_nFrame;            // +0x24
    unsigned short m_nJob;             // +0x26
    unsigned int m_nAnimTick;          // +0x2C
    unsigned char m_nDirection;        // +0x44
    unsigned char m_nProgress;         // +0x45
    unsigned char m_nAction;           // +0x46
    const SVehicleInfo *m_pInfo;       // +0x60
    unsigned char m_nWalkResult;       // +0x64
    unsigned char m_nTurning;          // +0x65: turning steps left
    unsigned char m_nTurn;             // +0x66: the turning step 0-15, bit 7 clockwise
    unsigned char m_nState;            // +0x67: 0x11 idle, 6 walking, 0x10 animating, 0x1B cart loading
    unsigned char m_nSubFrame;         // +0x68
    unsigned char m_nFrames;           // +0x69: the job's frames
    unsigned char m_nTicksPerStep;     // +0x6A: info +0x2C
    unsigned char m_nBoards;           // +0x74: needed
    unsigned char m_nBoardsMissing;    // +0x75
    unsigned char m_nIronbars;         // +0x76: needed
    unsigned char m_nIronbarsMissing;  // +0x77
    unsigned short m_nBuilt;           // +0x78: goods built in
    unsigned short m_nTotal;           // +0x7A: boards + ironbars
    unsigned short m_nBuildStep;       // +0x7C: 0xFFFE / total

protected:
    // 0x004699F0: the goods it needs from the info.
    void StartConstruction();
    // 0x0046A020: the picture's animation by the ticks since the last
    // call. Not yet: walking's progress (0x00479FF0).
    void Animate();
    // 0x0046A160: turn steps of the ticks; the ticks left.
    unsigned int TurnStep(unsigned int ticks);
};

class CWheeler : public CVehicle {
public:
    // 0x0046DEA0. Not yet: x == -1 (made inside a ferry).
    CWheeler(int x, int y, int player, int id, int type, int direction, bool underConstruction);
    // 0x0046E530 / 0x0046E590
    void OccupyTiles(unsigned int position);
    void FreeTiles(unsigned int position);

protected:
    unsigned int m_nBoardAt;           // +0xA4: the tile to board a ferry from
    unsigned short m_nFerry;           // +0xA8: the ferry it is on
};

class CCart : public CWheeler {
public:
    // 0x0045F860. Not yet: type 0x406 (0x00462D50, made loaded).
    CCart(int x, int y, int player, int id, int type, int direction, bool underConstruction);
    // +0x14, 0x00460C30
    SGfxObjectInfo *GetGfxInfo();
    // +0x90, 0x00460DF0. Not yet: the loading (state 0x1B), walking, trade.
    void Update();
    // +0xBC, 0x00460A30
    void NextTask();
    // +0xA0, 0x004629D0: the nearest free donkey of the player is called.
    // Port: no donkey role yet, so the cart is finished at once.
    void BuildComplete();
    // +0xAC, 0x00462B60: selectable (0x4000), orderable (0x2000) when a
    // loaded foundation cart.
    void UpdateFlags();
    // 0x00461870: anything aboard (trade cargo, goods, passengers).
    bool HasCargo() const;
    bool Foundation() const { return m_bFoundation; }
    // +0x94, 0x00460EE0: the cart's window for the GUI (event 0x25A, 0x25C
    // refresh; the GUI manager's kind 0x15, dialog 0x29).
    void ShowWindow(bool refresh);
    // 0x004615C0: no foundation cart, or one with all its pioneers and goods.
    bool Loaded() const;
    // 0x004612D0: the sector of the cart's land has the goods a foundation
    // cart needs.
    bool CanMorph() const;
    // 0x00461350 (network message 5012): the cart becomes a foundation
    // cart and starts loading; false when not possible (texts 0x9A0,
    // 0x9A2, 0x9A3 for the local player).
    bool Morph();

private:
    // +0xB0, 0x00462C00
    void ClearSelectFlags();
    // +0xB8, 0x00460D70: the picture while turning.
    void TurnGfxInfo();

    // +0xB4: who is called aboard (16 bytes: 1, loaded, id, settler type)
    struct SPassenger {
        bool loaded;
        unsigned short id;
        int type;
    };
    std::vector<SPassenger> m_passengers;
    // +0xC4: the goods it loads (20 bytes)
    struct SGoods {
        int wanted, good, arrived, requested;
        unsigned int tick;              // the last request
    };
    std::vector<SGoods> m_goods;
    unsigned char m_nPioneers;         // +0xD0: aboard
    unsigned char m_nCarriers;         // +0xD1
    unsigned char m_nPioneersToCall;   // +0xD2
    unsigned char m_nCarriersToCall;   // +0xD3
    bool m_bFoundation;                // +0xD4
    bool m_bOwnLand;                   // +0xD5
    unsigned char m_nGoods;            // +0xD6: aboard
    unsigned char m_nGoodsWanted;      // +0xD7
    bool m_bBusy[3];                   // +0x128-0x12A (trade)
};

// The foundation cart's config (CStaticConfigVarInt, section
// "FoundationCart"; no file of the game sets them, so their defaults).
enum {
    kFoundationPioneers = 8,           // AmountOfPioneers 0x00731E98
    kFoundationCarriers = 2,           // AmountOfCarrier 0x00731E78
    kFoundationBoards = 4,             // AmountOfBoards 0x00731E88
    kFoundationStones = 8,             // AmountOfStones 0x00731EA8
    kFoundationHammers = 2,            // AmountOfHammer 0x00731EB8
    kFoundationRecycledBoards = 5,     // AmountOfRecycledBoard 0x00731E68
};

// 0x00794290: the cart's window (0x00460EE0): per goods entry its good,
// the number aboard and wanted, then the state for the buttons.
enum { kCartWindowKind = 0x15, kCartWindowGoods = 15 };
struct SCartWindow {
    int kind;                          // +0x04: 0x15 (0x16 ferry, 0x18 ...)
    int goods[kCartWindowGoods][3];    // +0x08: good, aboard, wanted
    bool loaded;                       // +0xF8: 0x004615C0 / village possible (0x004626F0)
    bool foundation;                   // +0xF9
    bool canMorph;                     // +0xFA
    bool unload;                       // +0xFB: never set for a cart
    int passengers;                    // +0xFC: aboard
    int wanted;                        // +0x100: pioneers and carriers wanted
};

// The vehicle manager (0x00731EF8).
// 0x0046BD00: a vehicle of type (0x406: a foundation cart) for player at
// (x, y); its id or 0. Not yet: the statistics (0x004B9680).
int AddVehicle(int x, int y, int player, int type, int direction, bool underConstruction);
// 0x0046C1F0: a vehicle of type may stand at (x, y): the land vehicles on
// a ground sector with the tile and its six around free. Not yet: ships
// (0x00526D40).
bool CanPlaceVehicle(int x, int y, int type);
// 0x0046C350: the vehicle (kind 2 or 4) is killed.
void KillVehicle(unsigned int id);
// The counts (u16 at mgr +0x1C + ((type + player * 6) * 3 + which) * 2):
// which 1 under construction, 2 ready.
int VehicleCount(int player, int type, int which);
// The player list's first vehicle of type (mgr +0x160), linked through
// +0x28/+0x2A; 0x0046C430 adds, 0x0046C480 removes.
unsigned int VehicleListHead(int player, int type);
// The rest of 0x00469AF0: one under construction (not below 0) less, one
// ready more.
void VehicleBuilt(int player, int type);
void ListVehicle(int player, int type, unsigned short id);
void UnlistVehicle(int player, int type, unsigned short id);
// Port: the manager's state for a new game.
void VehicleMgrInit();

#endif
