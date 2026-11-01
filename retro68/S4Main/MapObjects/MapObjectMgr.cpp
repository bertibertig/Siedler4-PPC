// S4_Main.exe: the entity table and the object layers (MapObjectMgr.h).

#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "ExeData.h"
#include "MapObjects/MapObjectMgr.h"
#include "BB_Support/BBSupport.h"

SGfxObjectInfo g_gfxInfo;
SGameLogic g_gameLogic;
unsigned short *g_pMovingLayer;
unsigned short *g_pFixedLayer;
unsigned char *g_pObjectFlags;
int g_nMapSize;

namespace {

enum { kSlots = 0x10000 };

IEntity *gEntities[kSlots];            // 0x00738A4C
int gNextSlot = 1;                     // 0x0062C978

}  // namespace

// 0x004724C0, the fields the port has.
IEntity::IEntity(int id)
    : m_nId((unsigned short)id), m_nKind(0), m_nType(0), m_nFlags(0), m_nPosition(0)
{
    SetEntity((unsigned int)id, this);
}

IEntity::~IEntity()
{
    if (GetEntity(m_nId) == this)
        gEntities[m_nId] = NULL;
}

IEntity *GetEntity(unsigned int id)
{
    return id < kSlots ? gEntities[id] : NULL;
}

void SetEntity(unsigned int id, IEntity *entity)
{
    if (id > 0 && id < kSlots)
        gEntities[id] = entity;
}

// 0x00475F50
int GetFreeSlot()
{
    if (gNextSlot < 0xFFFF) {
        for (int slot = gNextSlot; slot < kSlots - 1; ++slot) {
            if (gEntities[slot] == NULL) {
                gNextSlot = slot;
                return slot;
            }
        }
    }
    gNextSlot = 0xFFFF;
    BBSupportTracePrintF(2, "CMapObjectMgr::GetFreeSlot() : No free slot");
    return -1;
}

// 0x00476D00
SGfxObjectInfo *GetEntityGfxInfo(unsigned int id, int)
{
    IEntity *entity = GetEntity(id);

    return entity != NULL ? entity->GetGfxInfo() : NULL;
}

void MapObjectsInit(int size)
{
    MapObjectsShutdown();
    g_nMapSize = size;
    g_pMovingLayer = new unsigned short[size * size];
    g_pFixedLayer = new unsigned short[size * size];
    g_pObjectFlags = new unsigned char[size * size];
    memset(g_pMovingLayer, 0, size * size * sizeof(unsigned short));
    memset(g_pFixedLayer, 0, size * size * sizeof(unsigned short));
    memset(g_pObjectFlags, 0, size * size);
    memset(&g_gfxInfo, 0, sizeof(g_gfxInfo));
    // Port: the seed the logic starts with is not identified yet (s4ref
    // has 0x9730DC7A at tick 0x5E9 of Tutorial 1).
    g_gameLogic.tick = 0;
    g_gameLogic.seed = 0;
    g_gameLogic.calls = 0;
    gNextSlot = 1;
}

void MapObjectsShutdown()
{
    for (int slot = 0; slot < kSlots; ++slot) {
        IEntity *entity = gEntities[slot];

        if (entity != NULL && entity->m_nId == slot)
            delete entity;
        gEntities[slot] = NULL;
    }
    delete[] g_pMovingLayer;
    delete[] g_pFixedLayer;
    delete[] g_pObjectFlags;
    g_pMovingLayer = g_pFixedLayer = NULL;
    g_pObjectFlags = NULL;
    g_nMapSize = 0;
    gNextSlot = 1;
}

// The lookup behind 0x005994E0 (S4ExeData.dat "defines": u32 value, name).
int GetDefine(const char *name, size_t length)
{
    unsigned int size, at = 0;
    const unsigned char *table = GetExeTable("defines", &size);

    if (table == NULL)
        return 0;
    while (at + 5 <= size) {
        const char *entry = (const char *)table + at + 4;
        size_t entryLength = strlen(entry);

        if (entryLength == length && memcmp(entry, name, length) == 0)
            return (int)S4ReadLE32(table + at);
        at += 4 + (unsigned int)entryLength + 1;
    }
    return 0;
}
