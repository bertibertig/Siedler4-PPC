// S4_Main.exe: the entity table and the object layers (MapObjectMgr.h).

#include <string.h>
#include <deque>

#include "win32.h"
#include "s4_platform.h"
#include "ExeData.h"
#include "MapObjects/MapObjectMgr.h"
#include "Pathing/Walking.h"
#include "BB_Support/BBSupport.h"

SGfxObjectInfo g_gfxInfo;
SGameLogic g_gameLogic;
unsigned short *g_pMovingLayer;
unsigned short *g_pFixedLayer;
unsigned char *g_pObjectFlags;
unsigned char *g_pBlocking;
int g_nMapSize;

const int kDirectionStep[6] = {0x1, 0x10001, 0x10000, -1, -0x10001, -0x10000};

namespace {

enum { kSlots = 0x10000 };

IEntity *gEntities[kSlots];            // 0x00738A4C
int gHighestEntity;                    // 0x00778A50: the highest slot in use
int gNextSlot = 1;                     // 0x0062C978

// The logic update slots (the object 0x00733B00 +4: 32 x 0x30 bytes, each
// an MSVC deque of u16 ids; new ids go to the front and the update takes
// them from the front) and the current slot (+0x10).
enum { kUpdateSlots = 32 };
std::deque<unsigned short> gUpdates[kUpdateSlots];
int gUpdateSlot;

}  // namespace

int DirectionIndexStep(int direction)
{
    static const int kX[6] = {1, 1, 0, -1, -1, 0}, kY[6] = {0, 1, 1, 0, -1, -1};

    return kY[direction] * g_nMapSize + kX[direction];
}

// 0x004767E0. Not yet: the trace ring's entries.
int RegisterForLogicUpdate(int ticks, unsigned int id)
{
    IEntity *entity = GetEntity(id);

    if (ticks < 1)
        ticks = 1;
    else if (ticks > 0x1F)
        ticks = 0x1F;
    int slot = (gUpdateSlot + ticks) & 0x1F;
    if (entity == NULL)
        return slot;
    if (entity->m_nUpdateSlot != -1 && entity->m_nUpdateSlot != gUpdateSlot)
        UnregisterLogicUpdate(entity->m_nUpdateSlot, id);
    gUpdates[slot].push_front((unsigned short)id);
    entity->m_nFlags |= 0x20000000;
    return slot;
}

// 0x00476940
void UnregisterLogicUpdate(int slot, unsigned int id)
{
    std::deque<unsigned short> &list = gUpdates[slot & 0x1F];

    for (std::deque<unsigned short>::iterator at = list.begin(); at != list.end(); ++at) {
        if (*at == id) {
            list.erase(at);
            return;
        }
    }
}

// 0x00476470. Not yet: the checksum over the slot's ids (0x0058A740 into
// 0x0062C980) and the second list (+0x18: the ids to delete, 0x004763F0).
void MapObjectsLogicUpdate()
{
    std::deque<unsigned short> &list = gUpdates[gUpdateSlot];

    while (!list.empty()) {
        unsigned short id = list.front();
        list.pop_front();
        IEntity *entity = gEntities[id];
        if (entity == NULL)
            continue;
        entity->m_nFlags &= ~0x20000000u;
        entity->LogicUpdate();
    }
    gUpdateSlot = (gUpdateSlot + 1) & 0x1F;
}

bool SpiralOffset(int entry, int &dx, int &dy)
{
    unsigned int size;
    const unsigned char *table = GetExeTable("spiral", &size);

    if (table == NULL || entry < 0 || (unsigned int)entry * 4 + 4 > size)
        return false;
    dx = (signed char)table[entry * 4];
    dy = (signed char)table[entry * 4 + 1];
    return true;
}

int SpiralRing(int entry)
{
    unsigned int size;
    const unsigned char *table = GetExeTable("spiral", &size);

    if (table == NULL || entry < 0 || (unsigned int)entry * 4 + 4 > size)
        return -1;
    return table[entry * 4 + 2];
}

int SpiralLimit(int word)
{
    unsigned int size;
    const unsigned char *table = GetExeTable("spiralrings", &size);

    if (table == NULL || word < 0 || (unsigned int)word * 2 + 2 > size)
        return 0;
    return (int)S4ReadLE16(table + word * 2);
}

namespace {

// 0x004743D0: the tile's sector for walking. Port: the sectors of
// Pathing/TilesAndLinks.cpp are not reconstructed; every walkable tile
// counts as sector 1.
int WalkSector(int x, int y)
{
    return (g_pBlocking[y * g_nMapSize + x] & 1) == 0 ? 1 : 0;
}

}  // namespace

// 0x00474440: the settlers' places around (x, y): first the tile itself
// (or, with flags bit 0, the nearest tile of the first settler's sector
// within 811 entries when the tile is in another one), then every second
// tile of the spiral's first 100 entries in the same sector.
int FormationPlaces(int x, int y, int count, unsigned int flags, unsigned int from, unsigned int *places)
{
    int sector = WalkSector(x, y);
    int own = WalkSector((int)(from & 0xFFFF), (int)(from >> 16));

    places[0] = (unsigned int)(y << 16 | x);
    if (sector < 1 || sector != own) {
        if (own < 1 || (flags & 1) == 0)
            return 0;
        int last = SpiralLimit(kSpiralWide), entry = 0, nx = 0, ny = 0;
        for (;;) {
            int dx, dy;
            if (entry > last || !SpiralOffset(entry++, dx, dy))
                return 0;
            nx = x + dx;
            ny = y + dy;
            if ((unsigned int)nx < (unsigned int)g_nMapSize && (unsigned int)ny < (unsigned int)g_nMapSize &&
                WalkSector(nx, ny) == own)
                break;
        }
        x = nx;
        y = ny;
        places[0] = (unsigned int)(y << 16 | x);
        sector = own;
    }
    int found = 1;
    if (count < 2)
        return found;
    if (count > 100)
        count = 100;
    for (int entry = 1; entry < 100 && found < count; ++entry) {
        int dx, dy;
        if (!SpiralOffset(entry, dx, dy))
            break;
        int px = x + dx * 2, py = y + dy * 2;
        if ((unsigned int)px < (unsigned int)g_nMapSize && (unsigned int)py < (unsigned int)g_nMapSize &&
            WalkSector(px, py) == sector)
            places[found++] = (unsigned int)(py << 16 | px);
    }
    return found;
}

// 0x00474C70. The settlers alive (flags 0x2000000 without 0x8000) get the
// order; with flags bit 3 without places.
void SendSettlers(int count, const unsigned short *ids, int x, int y, unsigned int flags)
{
    if (count <= 0 || ids == NULL)
        return;
    int first = 0;
    while (first < count) {
        IEntity *entity = gEntities[ids[first]];
        if (entity != NULL && (entity->m_nFlags & 0x2008000) == 0x2000000)
            break;
        ++first;
    }
    if (first >= count)
        return;
    unsigned int places[100];
    int found = 0;
    if ((flags & 8) == 0) {
        IEntity *leader = gEntities[ids[first]];
        // flags 3 for kind 4 (not used by settlers)
        found = FormationPlaces(x, y, count, leader->m_nKind != 4 ? 1 : 3, leader->m_nPosition, places);
    }
    int place = 0;
    for (int i = first; i < count; ++i) {
        IEntity *entity = gEntities[ids[i]];
        if (entity == NULL || (entity->m_nFlags & 0x2008000) != 0x2000000)
            continue;
        SEntityEvent event = {0x11, 0xD, {flags, 0, 0}};
        if ((flags & 8) == 0) {
            event.data[1] = found > 0 ? places[place] : 0;
            if (place < found - 1)
                ++place;
            else
                place = 0;
            event.data[2] = (unsigned int)(y << 16 | x);
        }
        entity->SetEvent(event);
    }
}

// 0x004724C0, the fields the port has.
IEntity::IEntity(int id)
    : m_nId((unsigned short)id), m_nKind(0), m_nType(0), m_nFlags(0), m_nPosition(0), m_nUpdateSlot(-1)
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

// 0x00475FE0 (a new entity raises the highest slot) and 0x004763F0 (the
// last one's removal lowers it to the next one in use).
void SetEntity(unsigned int id, IEntity *entity)
{
    if (id == 0 || id >= kSlots)
        return;
    gEntities[id] = entity;
    if (entity != NULL && (int)id > gHighestEntity)
        gHighestEntity = (int)id;
    while (entity == NULL && gHighestEntity > 0 && gEntities[gHighestEntity] == NULL)
        --gHighestEntity;
}

int HighestEntityId()
{
    return gHighestEntity;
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
    g_pBlocking = new unsigned char[size * size];
    memset(g_pBlocking, 0, size * size);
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
    for (int slot = 0; slot < kUpdateSlots; ++slot)
        gUpdates[slot].clear();
    gUpdateSlot = 0;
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
    delete[] g_pBlocking;
    g_pMovingLayer = g_pFixedLayer = NULL;
    g_pObjectFlags = g_pBlocking = NULL;
    for (int slot = 0; slot < kUpdateSlots; ++slot)
        gUpdates[slot].clear();
    gUpdateSlot = 0;
    WalkingShutdown();
    g_nMapSize = 0;
    gNextSlot = 1;
    gHighestEntity = 0;
}

namespace {

// A name table of S4ExeData.dat (u32 value, NUL-terminated name).
int LookupName(const char *tableName, const char *name, size_t length)
{
    unsigned int size, at = 0;
    const unsigned char *table = GetExeTable(tableName, &size);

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

}  // namespace

// The lookup behind 0x005994E0 (S4ExeData.dat "defines").
int GetDefine(const char *name, size_t length)
{
    return LookupName("defines", name, length);
}

// S4ExeData.dat "settlernames" (0x005C8394).
int GetSettlerType(const char *name, size_t length)
{
    return LookupName("settlernames", name, length);
}
