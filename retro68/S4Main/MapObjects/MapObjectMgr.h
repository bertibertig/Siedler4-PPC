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

// IEntity (class name from RTTI; constructor 0x004724C0): the part of
// the entities the pictures need.
class IEntity {
public:
    explicit IEntity(int id);
    virtual ~IEntity();
    // vtable +0x14: the entity's picture, in the static buffer
    // 0x00732C98 (g_gfxInfo), or NULL.
    virtual SGfxObjectInfo *GetGfxInfo() = 0;

    unsigned short m_nId;              // +0x08
    unsigned char m_nKind;             // +0x0A: 1 settler, 8 building, 0x10 pile, 0x20 object, 0x80 animal
    unsigned short m_nType;            // +0x0C
    unsigned int m_nFlags;             // +0x14: 0x100 shown (with 0x80000 clear)
    unsigned int m_nPosition;          // +0x18: y << 16 | x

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
extern int g_nMapSize;                  // 0x006829A8

IEntity *GetEntity(unsigned int id);
// 0x00475F50 CMapObjectMgr::GetFreeSlot: the next free id from the last
// one given, or -1.
int GetFreeSlot();
void SetEntity(unsigned int id, IEntity *entity);
// 0x00476D00: GfxEngine's object callback.
SGfxObjectInfo *GetEntityGfxInfo(unsigned int id, int);

// The value of the define name (OBJECT_..., BUILDING_..., the names the
// XML files use; the lookup behind 0x005994E0), 0 when unknown.
int GetDefine(const char *name, size_t length);

// Port: the layers for a new map, and everything released at its end.
void MapObjectsInit(int size);
void MapObjectsShutdown();

#endif
