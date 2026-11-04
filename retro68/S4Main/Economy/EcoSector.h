// S4_Main.exe: CEcoSector (class name from RTTI, vtable 0x005D6BBC,
// constructor 0x004975A0, 0x3C8 bytes; file name inferred) and its manager
// (the object behind 0x007798A4, created by 0x004A0C80): the economy of a
// player's connected land. Its settlers without a house and its piles
// are listed by type and good; every 16 ticks it hands out work.
//
// Port so far: the workers' tools (a free carrier fetches one and changes
// its job). One sector per player: the regions of the tiling that divide
// a player's land into sectors are not reconstructed (Tiling.h).
//
// Not yet: the transports (0x0049CD00, 0x0049B360, 0x0049B780, the request
// lists +0x18C), the specialists' requests (0x0049BF80, +0x2A4), the
// settlers' strike (0x004A1190), saving and loading (0x00498070).
#ifndef S4MAIN_ECONOMY_ECOSECTOR_H
#define S4MAIN_ECONOMY_ECOSECTOR_H

class CEcoSector {
public:
    explicit CEcoSector(int player);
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
    // 0x0049C310: type's (digger, builder) request changes by delta.
    void ChangeWorkerRequest(int type, int delta);
    // 0x0049DAE0: at the game's start up to 5 of each as far as tools lie.
    void RequestStartWorkers();
    // 0x0049C3F0: one worker per type from the requests.
    void UpdateWorkers();

    unsigned char m_nPlayer;                  // +0x12

private:
    unsigned short m_nKeepCarriers;           // +0x20
    unsigned short m_nWorkersOnWay;           // +0x22
    unsigned short m_settlerCount[0x43];      // +0x24
    unsigned short m_settlerHead[0x43];       // +0xAA
    unsigned short m_pileHead[0x2B];          // +0x130
    signed char m_workerRequest[2];           // +0x2A9
    unsigned short m_stock[0x2B];             // +0x2AC
};

// The sector of the land at position (y << 16 | x), NULL none.
CEcoSector *EcoSectorAt(unsigned int position);
// The sector at position when it is player's (the check all the settlers'
// functions do), NULL otherwise.
CEcoSector *EcoSectorOfPlayer(unsigned int position, int player);
// Port: the sectors of a new map (the original creates them with the land).
void EcoSectorsInit();
// 0x004A1F30
void EcoSectorsStart();
// 0x004B2860: every 16 ticks in the logic update.
void EcoSectorsUpdate();

#endif
