// S4_Main.exe: the map's entities (CMapObjectMgr, name from its trace
// "CMapObjectMgr::GetFreeSlot()"; file name inferred). Every entity has
// an id (1-0xFFFE), the index of its slot in the table 0x00738A4C; the map
// keeps the ids per tile in two layers GfxEngine draws (the moving
// entities 0x00681E08: settlers, animals, buildings; the fixed ones
// 0x006829A4: trees, stones, other objects, piles) and asks each entity
// for its picture through the callback 0x00476D00.
#ifndef S4MAIN_MAPOBJECTS_MAPOBJECTMGR_H
#define S4MAIN_MAPOBJECTS_MAPOBJECTMGR_H

#include <stddef.h>

#include "GfxEngine/GfxEngine.h"

// An event for an entity (24 bytes, vtable 0x005C2524; the settlers queue
// them at +0x38 and the role turns them into goals): +4 event, +8 data
// type, +0xC.. data. Event 0x11 with data type 0xD is the player's order:
// +0xC flags, +0x10 the settler's own place (y << 16 | x), +0x14 the
// clicked tile.
struct SEntityEvent {
    unsigned int event;
    unsigned int type;
    unsigned int data[3];
};

// IEntity (class name from RTTI; constructor 0x004724C0): the part of
// the entities the pictures need.
class IEntity {
public:
    explicit IEntity(int id);
    virtual ~IEntity();
    // vtable +0x14: the entity's picture, in the static buffer
    // 0x00732C98 (g_gfxInfo), or NULL.
    virtual SGfxObjectInfo *GetGfxInfo() = 0;
    // vtable +0x64: the entity's turn in the logic tick it registered for
    // (RegisterForLogicUpdate).
    virtual void LogicUpdate() {}
    // vtable +0x50 (0x00471130 for the settlers): queues an event.
    virtual void SetEvent(const SEntityEvent &) {}
    // vtable +0x10: out of the map at its Kill (KillEntity).
    virtual void OnKilled() {}
    // vtable +0x20 (names inferred): a worker's WORK_ON_ENTITY on it is
    // done (a tree falls a stage).
    virtual void WorkDone(int) {}
    // vtable +0x24: a worker took its good (RESOURCE_GATHERING).
    virtual void TakeResource(int) {}
    // vtable +0x3C: the good a worker gathers from it, 0 none.
    virtual unsigned char ResourceGood() { return 0; }

    unsigned short m_nId;              // +0x08
    unsigned char m_nKind;             // +0x0A: 1 settler, 8 building, 0x10 pile, 0x20 object, 0x80 animal
    unsigned short m_nType;            // +0x0C
    // +0x14: 0x40 in a sector's list, 0x100 shown (with 0x80000 clear), 0x200 selected, 0x2000
    // selectable (a settler with an ISelectableSettlerRole), 0x8000 dead,
    // 0x2000000 a settler on the map, 0x4000000 removed, 0x20000000
    // registered for a logic update, 0x80000000 its events are done
    unsigned int m_nFlags;
    unsigned int m_nPosition;          // +0x18: y << 16 | x
    unsigned short m_nBlockPrev;       // +0x1C: the block's list (BlockListAdd), 0xFFFF in none
    unsigned short m_nBlockNext;       // +0x1E
    unsigned int m_nBlockAt;           // 0x009B8CAC[id]: the place it was listed for
    unsigned short m_nSectorPrev;      // +0x28: the sector's list (EcoSector.h)
    unsigned short m_nSectorNext;      // +0x2A
    int m_nUpdateSlot;                 // +0x30: the slot of the logic update, -1 none
    bool m_bKilled;                    // +0x04: bit 0x20000000

    bool Shown() const { return (m_nFlags & 0x80100) == 0x100; }
};

extern SGfxObjectInfo g_gfxInfo;       // 0x00732C98


// The game logic's state the entities read (the object 0x00A32A04; its
// class is not identified yet): the logic tick (+0x20) and the random
// generator (+0x4C, calls +0x50).
struct SGameLogic {
    unsigned int tick;
    unsigned int seed;
    unsigned int calls;
    // 0x004533C0 (and inlined in the constructors): MSVC's LCG, the high
    // 16 bits.
    unsigned int Random()
    {
        ++calls;
        seed = seed * 0x6C078965u + 1;
        return seed >> 16;
    }
};
extern SGameLogic g_gameLogic;

// The layers (one u16 id per tile) and the objects' tile flags
// (0x00681E0C); made for a map of edge size.
extern unsigned short *g_pMovingLayer;  // 0x00681E08
extern unsigned short *g_pFixedLayer;   // 0x006829A4
extern unsigned char *g_pObjectFlags;   // 0x00681E0C
// The tiles' blocking (0x00681CF0; from byte 2 of the map's object chunk,
// 0x00402790): bit 0 not walkable, bit 1 an object, bit 2 dark land, bit 3
// a building's ground, bit 7 defended land.
extern unsigned char *g_pBlocking;
// The tiles' ground for the walkers (0x00681E04): the low 3 bits how good
// (0 best, 2 plain land, 7 an object on it), the high 5 the path's wear.
extern unsigned char *g_pWalkFlags;
extern int g_nMapSize;                  // 0x006829A8
extern T_GFX_MAP_ELEMENT *gLandscape;   // 0x006829A0: the map's ground

// The step to the neighbour in direction 0-5 (0x005F7FC8, y << 16 | x:
// east, south-east, south-west, west, north-west, north-east) and as a
// tile index (0x00681E20, made for the map's edge).
extern const int kDirectionStep[6];
int DirectionIndexStep(int direction);

// 0x0051BBE0: the direction of the tile (dx, dy) away.
int DirectionTo(int dx, int dy);
// Entry i of the near spiral (0x005F8130, S4ExeData "nearspiral"); false
// past the table.
bool NearSpiralOffset(int entry, int &dx, int &dy);
// 0x004019E0: a carrier stepped onto tile: the grass wears (walk flags'
// high 5 bits); at wear 10 it is a path (ground 1, terrain 0x1C), at 15 a
// trodden one (terrain 0x1D) where GfxEngine allows the change.
void WearPath(int tile);
// 0x00401AD0: the wear fades by one; at 10 the path again, at 6 grass
// (ground 2, terrain 0x10).
void FadePath(int tile);
// 0x00401C40: pile id into the fixed layer at tile (0: the tile is free
// again), with the tile's ground.
void SetFixedTile(int tile, unsigned short id);

IEntity *GetEntity(unsigned int id);
// 0x00475F50 CMapObjectMgr::GetFreeSlot: the next free id from the last
// one given, or -1.
int GetFreeSlot();
void SetEntity(unsigned int id, IEntity *entity);
// 0x00778A50: the highest id in use (the loops over all entities end
// there, inclusive).
int HighestEntityId();
// 0x00476D00: GfxEngine's object callback.
SGfxObjectInfo *GetEntityGfxInfo(unsigned int id, int);

// CMapObjectMgr's logic updates (the object 0x00733B00): 32 slots of
// entity ids, one slot per logic tick.
// 0x004767E0 RegisterForLogicUpdate: the entity's next update in ticks
// (1-31) from now; returns the slot.
int RegisterForLogicUpdate(int ticks, unsigned int id);
// 0x00476940: out of the slot it registered for.
void UnregisterLogicUpdate(int slot, unsigned int id);
// 0x00476470 LogicUpdate: the current slot's entities, then the next slot.
void MapObjectsLogicUpdate();
// 0x00476070 CMapObjectMgr::Kill: the entity is removed; its id stays taken
// for the next 31 ticks.
void KillEntity(unsigned int id);
// 0x004763F0: the entity is deleted at once and its id is free.
void DeleteEntity(unsigned int id);

// The entities per 16x16 block of the map (0x009A4690), by kind: settlers,
// vehicles, buildings, animals, piles.
enum { kBlockListSettlers = 0, kBlockListBuildings = 2, kBlockListAnimals = 3 };
// 0x00526010, 0x00526040: the entity into and out of its block's list.
void BlockListAdd(IEntity *entity);
void BlockListRemove(IEntity *entity);
// 0x00526060: after a step.
void BlockListMove(IEntity *entity);
// The first id of the list (the next ones: m_nBlockNext), 0 none or outside
// the map.
unsigned int BlockListHead(int blockX, int blockY, int list);
unsigned int BlockListCount(int blockX, int blockY, int list);

// 0x00474C70 (vtable 0x005CC298 +0x28; CNetInputProcessor's message
// 0x1396): sends count settlers to the tile (x, y) as event 0x11/0xD,
// each to its own place around it (0x00474440).
void SendSettlers(int count, const unsigned short *ids, int x, int y, unsigned int flags);
// 0x00474440: count places (at most 100) for settlers sent to (x, y) from
// the first one's tile from; with flags bit 0 a target in another sector
// moves to the nearest tile of from's. The number of places (places[0] is
// always set).
int FormationPlaces(int x, int y, int count, unsigned int flags, unsigned int from, unsigned int *places);

// The spiral around a tile (S4ExeData "spiral", 0x0066E6EC): entry i's
// offsets, false past the table. SpiralLimit(word): the u16 table of last
// entries at 0x0066E5C4 + word * 2 (word 1: 18, 7: 90, 27: 810).
bool SpiralOffset(int entry, int &dx, int &dy);
int SpiralLimit(int word);
// The spiral's first entry of ring r (u16 0x0066E5BC + r * 4).
int RingStart(int ring);
// Entry i's ring (its byte +2), -1 past the table.
int SpiralRing(int entry);
// Entry i's direction 0-5 from the center (its byte +3), -1 past the table.
int SpiralDirection(int entry);
// The first entry with the offset (dx, dy), -1 none.
int SpiralEntry(int dx, int dy);
enum { kSpiralSmall = 1, kSpiralNear = 7, kSpiralWide = 27 };

// The value of the define name (OBJECT_..., BUILDING_..., the names the
// XML files use; the lookup behind 0x005994E0), 0 when unknown.
int GetDefine(const char *name, size_t length);
// The settler type of the name (SETTLER_..., the table 0x005C8394), 0
// when unknown.
int GetSettlerType(const char *name, size_t length);

// Port: the layers for a new map, and everything released at its end.
void MapObjectsInit(int size);
void MapObjectsShutdown();

#endif
