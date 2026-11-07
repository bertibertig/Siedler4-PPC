// S4_Main.exe: CEcoSector (class name from RTTI, vtable 0x005D6BBC,
// constructor 0x004975A0, 0x3C8 bytes; file name inferred) and its manager
// (the object behind 0x007798A4, created by 0x004A0C80): the economy of a
// player's connected land. Its settlers without a house and its piles
// are listed by type and good; every 16 ticks it hands out work.
//
// Port so far: the workers' tools (a free carrier fetches one and changes
// its job), the transports from the piles of the sector to the buildings'
// input piles (0x0049CD00). The sectors are the tiling's (TilesAndLinks.h).
//
// Not yet: the goods offered by the buildings' output piles and the storages
// (0x0049D980, 0x0049B360, the storage list +0x1CC), the specialists'
// way back to carriers (0x0049BF80's negative requests), the settlers' strike (0x004A1190), the
// player's changes to the priorities and the distribution, saving and
// loading (0x00498070).
#ifndef S4MAIN_ECONOMY_ECOSECTOR_H
#define S4MAIN_ECONOMY_ECOSECTOR_H

#include <deque>
#include <vector>

class CEcoSector {
public:
    explicit CEcoSector(int player);
    int Player() const { return m_nPlayer; }
    int Stock(int good) const { return m_stock[good]; }
    // 0x0049A730: id at the head of type's list.
    void ListSettler(int type, int id);
    // 0x0049A7E0
    void UnlistSettler(int id);
    // 0x0049A7C0
    unsigned short SettlerHead(int type) const { return m_settlerHead[type]; }
    // 0x0049A910
    void AddSettlerCount(int type, int delta);
    // 0x0049A8A0: the carrier id leaves its list and will become type.
    void StartWorker(int id, int type);
    // 0x0049A8D0
    void EndWorker(int id);
    // 0x0049A9C0, 0x0049AA20: the pile id at the head of its good's list,
    // and out of it.
    void ListPile(int good, int id);
    void UnlistPile(int good, int id);
    // 0x0049DA10
    void AddStock(int good, int delta);
    // 0x0041B630: the nearest pile of good with something not reserved.
    int NearestPile(int good, int x, int y) const;
    // 0x0049B870: the nearest of type's list on the map (flag 0x1000).
    int NearestSettler(int type, int x, int y) const;
    // 0x0049A900: type's settlers without work in the sector.
    int SettlerCount(int type) const { return m_settlerCount[type]; }
    // +0x18 (0 from the constructor; who changes it is not known yet): the
    // diggers a building site leaves free.
    int KeepDiggers() const { return m_nKeepDiggers; }
    // +0x1A (0 from the constructor, the same): the builders it leaves free.
    int KeepBuilders() const { return m_nKeepBuilders; }
    // 0x0049B8F0: the nearest free settler of type goes to building (event
    // 1); its id or 0.
    int CallWorker(class CBuilding *building, int type);
    // 0x0049B9B0: the worker of type for building: a free one, else a
    // carrier that changes, with its tool from the nearest pile; its id or 0.
    int RequestWorker(class CBuilding *building, int type);
    // 0x0049C310: type's (digger, builder) request changes by delta.
    void ChangeWorkerRequest(int type, int delta);
    // 0x0049DAE0: at the game's start up to 5 of each as far as tools lie.
    void RequestStartWorkers();
    // 0x0049C3F0: one worker per type from the requests.
    void UpdateWorkers();
    // 0x0049BF00: the player's order of specialists (the settler menu,
    // network message 5039): type's request changes by delta.
    void ChangeSpecialistRequest(int type, int delta);
    // 0x0049BF80: the specialists from the requests, as many as carriers
    // and tools allow.
    void UpdateSpecialists();
    // 0x004A0F30: other's lists and counts join this sector.
    void TakeOver(CEcoSector &other);
    // 0x0049C6E0: building id asks for one more good (an input pile with
    // room, every 31 ticks).
    void RequestGood(unsigned short building, int good);
    // 0x0049CD00: every 16 ticks per good in the order of the priorities at
    // most one transport (coal two) to the buildings that asked.
    void UpdateTransports();
    // 0x0049B780: the carrier nearest pile source takes one good of it to
    // pile target; false without a carrier.
    bool Transport(int source, int target);

    // 0x00436860: what a tool smith (type 0x15) or weapon smith (0x16)
    // with the goods it can make (its output piles) makes next: the next
    // good the player ordered after the last one (100: always), else for the
    // weapons by the percentages; false nothing.
    bool ChooseProduct(int type, const std::vector<unsigned char> &goods, unsigned char &last,
                       unsigned char &good);

    unsigned char m_nPlayer;                  // +0x12

private:
    // +0x22C (0x00488090): {building type, good, percent} of the tribe's
    // distribution, by building type (the original's map of maps).
    struct SSupply {
        unsigned char building;
        unsigned char good;
        int percent;
    };
    // 0x004887F0: good's {building type, percent} in building order.
    int Distribution(int good, SSupply *out) const;

    unsigned short m_nKeepDiggers;            // +0x18
    unsigned short m_nKeepBuilders;           // +0x1A
    unsigned short m_nKeepCarriers;           // +0x20
    unsigned short m_nWorkersOnWay;           // +0x22
    unsigned short m_settlerCount[0x43];      // +0x24
    unsigned short m_settlerHead[0x43];       // +0xAA
    unsigned short m_pileHead[0x2B];          // +0x130
    signed char m_specialistRequest[5];       // +0x2A4: by kSpecialists
    signed char m_workerRequest[2];           // +0x2A9
    unsigned short m_stock[0x2B];             // +0x2AC
    std::deque<unsigned short> m_requests[0x2B];  // +0x18C: per good the buildings that asked
    unsigned short m_transports[0x2A];        // +0x1D8: per building type the transports of the distribution
    std::vector<SSupply> m_supply;            // +0x22C
    unsigned short m_priority[0x2B];          // +0x244 (+0x240's +4, 0x004A5A60): per good its rank
    // The production settings (0x004975A0), by the smiths' goods: the
    // ordered tools and weapons (100: without end), the weapons' mode (100
    // by percentages), their percentages (50, 50, 0, 0) and how many of
    // each were made so far. Not yet: filled by the player's orders.
    std::vector<unsigned char> m_toolOrders;      // +0x368
    std::vector<unsigned char> m_weaponOrders;    // +0x38C
    unsigned char m_nWeaponMode;                  // +0x384
    std::vector<unsigned char> m_weaponPercent;   // +0x3AC
    unsigned int m_weaponsMade[4];                // +0x3B8
};

// The goods of player in all sectors.
int EcoStockOfPlayer(int player, int good);
// The sector of the land at position (y << 16 | x), NULL none.
CEcoSector *EcoSectorAt(unsigned int position);
// The sector at position when it is player's (the check all the settlers'
// functions do), NULL otherwise.
CEcoSector *EcoSectorOfPlayer(unsigned int position, int player);
// 0x004B7B40: sector number when it is player's, NULL otherwise.
CEcoSector *EcoSectorNumber(int sector, int player);
// 0x004A09C0 (0x004A0C80, 0x004A0040): a new sector of player, its number.
int EcoSectorCreate(int player);
// 0x004A0C70 (0x004A0D10)
void EcoSectorDestroy(int sector);
// 0x004A09E0: tile goes from sector from to sector to (0 none): the settler
// on it and the pile.
void EcoSectorTileChanged(int tile, int from, int to);
// 0x004A09D0: the tiles of a sector follow; its settlers stay in the lists
// for 0x004A0F30.
void EcoSectorMergeStart();
// 0x004A0F30
void EcoSectorMerge(int keep, int gone);
// 0x004A0D70: part of the sector's land became sector other; it has its
// settlers by the tiles. The buildings' numbers are not in the port yet.
void EcoSectorSplit(int sector, int other);
// Port: no sectors before a new map.
void EcoSectorsInit();
// 0x004A1F30
void EcoSectorsStart();
// 0x004B2860: every 16 ticks in the logic update.
void EcoSectorsUpdate();

#endif
