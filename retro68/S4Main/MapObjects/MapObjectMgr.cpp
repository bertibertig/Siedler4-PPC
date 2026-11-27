// S4_Main.exe: the entity table and the object layers (MapObjectMgr.h).

#include <stdio.h>
#include <string.h>
#include <deque>
#include <vector>

#include "win32.h"
#include "s4_platform.h"
#include "ExeData.h"
#include "S4Main.h"
#include "MapObjects/MapObjectMgr.h"
#include "Main/InputProcessor.h"
#include "MapObjects/Animal/AnimalMgr.h"
#include "MapObjects/Settler/JobInfo.h"
#include "Pathing/Walking.h"
#include "Pathing/TilesAndLinks.h"
#include "BB_Support/BBSupport.h"
#include "s4_trace.h"
#include "zlib.h"

SGfxObjectInfo g_gfxInfo;
SGameLogic g_gameLogic;
unsigned short *g_pMovingLayer;
unsigned short *g_pFixedLayer;
unsigned char *g_pObjectFlags;
unsigned char *g_pBlocking;
unsigned char *g_pWalkFlags;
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
// The second list per slot (+0x18): the ids to delete.
std::vector<unsigned short> gKilled[kUpdateSlots];
int gUpdateSlot;
unsigned int gUpdateCrc = 1;           // 0x0062C980 (zlib's adler32, little-endian data)
// The trace ring's last entry, while it is the LogicUpdate line of this id.
unsigned int gTraceUpdateId, gTraceUpdateLine;

}  // namespace

int DirectionIndexStep(int direction)
{
    static const int kX[6] = {1, 1, 0, -1, -1, 0}, kY[6] = {0, 1, 1, 0, -1, -1};

    return kY[direction] * g_nMapSize + kX[direction];
}

// 0x0051BBE0
int DirectionTo(int dx, int dy)
{
    static const unsigned char kDirections[8] = {0, 1, 2, 2, 5, 3, 4, 3};  // 0x005F8000

    return kDirections[((dx < -dy) ? 4 : 0) | ((dx * 2 <= dy) ? 2 : 0) | ((dx <= dy * 2) ? 1 : 0)];
}

bool NearSpiralOffset(int entry, int &dx, int &dy)
{
    unsigned int size;
    const unsigned char *table = GetExeTable("nearspiral", &size);

    if (table == NULL || entry < 0 || (unsigned int)entry * 4 + 2 > size)
        return false;
    dx = (signed char)table[entry * 4];
    dy = (signed char)table[entry * 4 + 1];
    return true;
}

namespace {

void ChangeGround(int tile, unsigned char type)
{
    int x = tile % g_nMapSize, y = tile / g_nMapSize;

    if (g_pGfxEngine != NULL && g_pGfxEngine->CanChangeGround(x, y, type)) {
        gLandscape[tile].type = type;
        g_pGfxEngine->UpdateWorldPosition(x, y);
    }
}

}  // namespace

void WearPath(int tile)
{
    if ((gLandscape[tile].type & 0xF0) != 0x10 || (g_pWalkFlags[tile] >> 3) >= 0xF8)
        return;
    g_pWalkFlags[tile] = (unsigned char)((((g_pWalkFlags[tile] >> 3) + 1) << 3) | (g_pWalkFlags[tile] & 7));
    if ((g_pWalkFlags[tile] & 0xF8) == 0x50) {
        g_pWalkFlags[tile] = (unsigned char)((g_pWalkFlags[tile] & 0xF9) | 1);
        ChangeGround(tile, 0x1C);
    }
    if ((g_pWalkFlags[tile] & 0xF8) == 0x78) {
        g_pWalkFlags[tile] = 0x78;
        ChangeGround(tile, 0x1D);
    }
}

void FadePath(int tile)
{
    if ((gLandscape[tile].type & 0xF0) != 0x10 || (g_pWalkFlags[tile] >> 3) == 0)
        return;
    g_pWalkFlags[tile] = (unsigned char)((((g_pWalkFlags[tile] >> 3) + 0x1F) << 3) | (g_pWalkFlags[tile] & 7));
    if ((g_pWalkFlags[tile] & 0xF8) == 0x50) {
        g_pWalkFlags[tile] = (unsigned char)((g_pWalkFlags[tile] & 0xF9) | 1);
        ChangeGround(tile, 0x1C);
    }
    if ((g_pWalkFlags[tile] & 0xF8) == 0x30) {
        g_pWalkFlags[tile] = (unsigned char)((g_pWalkFlags[tile] & 0xFA) | 2);
        ChangeGround(tile, 0x10);
    }
}

// 0x00401C40
void SetFixedTile(int tile, unsigned short id)
{
    g_pFixedLayer[tile] = id;
    if (id != 0) {
        g_pWalkFlags[tile] |= 7;
        g_pBlocking[tile] |= 2;
    } else {
        g_pWalkFlags[tile] = (unsigned char)((g_pWalkFlags[tile] & 0xFA) | 2);
        g_pBlocking[tile] &= 0xFD;
    }
}

// 0x004767E0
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
    if (g_nS4Trace) {
        if (gTraceUpdateId == id && gTraceUpdateLine == S4TraceLines()) {
            S4TraceDropLast();
            S4TracePrint("LogicUpdate() + RegisterForLogicUpdate(): id %u, type %u / %u, delta ticks %u", id,
                         entity->m_nKind, entity->m_nType, ticks);
        } else
            S4TracePrint("RegisterForLogicUpdate(): id %u, type %u / %u, delta ticks %u", id, entity->m_nKind,
                         entity->m_nType, ticks);
    }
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

namespace {

// 0x00476470's checksum: the ids of the slot in blocks of 0x400, then the
// sizes of all 32 slots, as the little-endian memory of the original.
void UpdateChecksum(const std::deque<unsigned short> &list)
{
    enum { kBlock = 0x400 };
    unsigned char bytes[kBlock * 2];
    unsigned int before = gUpdateCrc, blocks, size = (unsigned int)list.size(), used = 0;

    blocks = before;
    for (std::deque<unsigned short>::const_iterator at = list.begin(); at != list.end(); ++at) {
        bytes[used * 2] = (unsigned char)*at;
        bytes[used * 2 + 1] = (unsigned char)(*at >> 8);
        if (++used == kBlock) {
            gUpdateCrc = (unsigned int)adler32(gUpdateCrc, bytes, sizeof(bytes));
            blocks = gUpdateCrc;
            used = 0;
        }
    }
    if (used != 0)
        gUpdateCrc = (unsigned int)adler32(gUpdateCrc, bytes, used * 2);
    unsigned int ids = gUpdateCrc;
    unsigned char sizes[kUpdateSlots * 4];
    for (int slot = 0; slot < kUpdateSlots; ++slot) {
        unsigned int count = (unsigned int)gUpdates[slot].size();
        sizes[slot * 4] = (unsigned char)count;
        sizes[slot * 4 + 1] = (unsigned char)(count >> 8);
        sizes[slot * 4 + 2] = (unsigned char)(count >> 16);
        sizes[slot * 4 + 3] = (unsigned char)(count >> 24);
    }
    gUpdateCrc = (unsigned int)adler32(gUpdateCrc, sizes, sizeof(sizes));
    S4TRACE("CMapObjectMgr::LogicUpdate(): size %u, CRCs 0x%08x, 0x%08x, 0x%08x, 0x%08x", size, before, blocks, ids,
            gUpdateCrc);
}

}  // namespace

// 0x00476470. The checksum feeds the trace only; the sync checks do not
// read it, so it runs with the trace alone.
void MapObjectsLogicUpdate()
{
    std::deque<unsigned short> &list = gUpdates[gUpdateSlot];

    if (g_nS4Trace)
        UpdateChecksum(list);
    while (!list.empty()) {
        unsigned short id = list.front();
        list.pop_front();
        IEntity *entity = gEntities[id];
        if (entity == NULL)
            continue;
        entity->m_nFlags &= ~0x20000000u;
        if (g_nS4Trace) {
            S4TracePrint("LogicUpdate(): id %u, type %u / %u", id, entity->m_nKind, entity->m_nType);
            gTraceUpdateId = id;
            gTraceUpdateLine = S4TraceLines();
        }
        entity->LogicUpdate();
    }
    std::vector<unsigned short> &killed = gKilled[gUpdateSlot];
    for (size_t i = 0; i < killed.size(); ++i)
        DeleteEntity(killed[i]);
    killed.clear();
    gUpdateSlot = (gUpdateSlot + 1) & 0x1F;
}

void DeleteEntity(unsigned int id)
{
    if (id >= kSlots)
        return;
    delete gEntities[id];
    gEntities[id] = NULL;
    if ((int)id < gNextSlot)
        gNextSlot = (int)id;
    SetEntity(id, NULL);
}

// 0x00476070: at once off the map, deleted when the slot before the current
// one comes round again.
void KillEntity(unsigned int id)
{
    IEntity *entity = GetEntity(id);

    if (entity == NULL)
        return;
    // the trace comes before the check: a second kill shows too
    S4TRACE("CMapObjectMgr::Kill(): id %u, type %u / %u, attacker 0", id, entity->m_nKind, entity->m_nType);
    if (entity->m_bKilled)
        return;
    entity->m_bKilled = true;
    unsigned int flags = entity->m_nFlags;

    flags = (flags & 0x1000000) == 0 ? flags & ~0x100000u : flags | 0x100000;
    entity->m_nFlags = (flags & 0xFCFFFFFF) | 0x4000000;
    BlockListRemove(entity);
    if ((entity->m_nFlags & 0x600) != 0)
        InputDeselectEntity(id);
    entity->OnKilled();
    gKilled[(gUpdateSlot - 1) & 0x1F].push_back((unsigned short)id);
}

// 0x00525DA0, 0x00525ED0, 0x00526040, 0x00526060 (0x009A4690: per block five
// lists {u16 head, u16 count}; an entity's +0x1C, +0x1E link it). Not yet:
// the entities' part of the players' block counts (0x0051BE00).
namespace {

int BlockListOfKind(unsigned char kind)
{
    return ((kind & 0x50) != 0 ? 4 : 0) | ((kind & 0x88) != 0 ? 2 : 0) | ((kind & 0x86) != 0 ? 1 : 0);
}

struct SBlockList {
    unsigned short head, count;
};
SBlockList gBlockLists[0x40 * 0x40 * 5];

SBlockList &BlockList(unsigned int position, unsigned char kind)
{
    return gBlockLists[((position >> 4 & 0xFFF) + ((int)position >> 20) * 0x40) * 5 + BlockListOfKind(kind)];
}

}  // namespace

void BlockListAdd(IEntity *entity)
{
    if ((entity->m_nKind & 0xDF) == 0 || entity->m_nBlockPrev != 0xFFFF)
        return;
    SBlockList &list = BlockList(entity->m_nPosition, entity->m_nKind);

    entity->m_nBlockPrev = 0;
    entity->m_nBlockNext = list.head;
    entity->m_nBlockAt = entity->m_nPosition;
    list.head = entity->m_nId;
    if (entity->m_nBlockNext != 0)
        gEntities[entity->m_nBlockNext]->m_nBlockPrev = entity->m_nId;
    ++list.count;
}

void BlockListRemove(IEntity *entity)
{
    if (entity->m_nBlockPrev == 0xFFFF)
        return;
    SBlockList &list = BlockList(entity->m_nBlockAt, entity->m_nKind);

    --list.count;
    if (entity->m_nBlockPrev == 0)
        list.head = entity->m_nBlockNext;
    else
        gEntities[entity->m_nBlockPrev]->m_nBlockNext = entity->m_nBlockNext;
    if (entity->m_nBlockNext != 0)
        gEntities[entity->m_nBlockNext]->m_nBlockPrev = entity->m_nBlockPrev;
    entity->m_nBlockPrev = 0xFFFF;
    entity->m_nBlockNext = 0;
}

void BlockListMove(IEntity *entity)
{
    if (entity->m_nBlockPrev == 0xFFFF)
        return;
    if (((entity->m_nPosition ^ entity->m_nBlockAt) & 0xFFF0FFF0) != 0) {
        BlockListRemove(entity);
        BlockListAdd(entity);
    }
}

unsigned int BlockListHead(int blockX, int blockY, int list)
{
    return blockX < 0 || blockY < 0 || blockX >= 0x40 || blockY >= 0x40 ? 0 : gBlockLists[(blockX + blockY * 0x40) * 5 + list].head;
}

unsigned int BlockListCount(int blockX, int blockY, int list)
{
    return gBlockLists[(blockX + blockY * 0x40) * 5 + list].count;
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

int SpiralDirection(int entry)
{
    unsigned int size;
    const unsigned char *table = GetExeTable("spiral", &size);

    if (table == NULL || entry < 0 || (unsigned int)entry * 4 + 4 > size)
        return -1;
    return table[entry * 4 + 3];
}

int SpiralEntry(int dx, int dy)
{
    unsigned int size;
    const unsigned char *table = GetExeTable("spiral", &size);

    for (unsigned int entry = 0; table != NULL && entry * 4 + 4 <= size; ++entry) {
        if ((signed char)table[entry * 4] == dx && (signed char)table[entry * 4 + 1] == dy)
            return (int)entry;
    }
    return -1;
}

int RingStart(int ring)
{
    if (ring <= 1)
        return ring;
    return SpiralLimit(ring * 2 - 4);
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

// 0x004743D0: the ground sector of the tile's region; 0x00474400 (layer
// true, the wheelers) that of its tile-layer-1 region (0 above 0x7FFF).
int WalkSector(int x, int y, bool layer1)
{
    unsigned int id = g_pTileLayer[layer1 ? 1 : 0][y * g_nMapSize + x];

    if (layer1 && id > 0x7FFF)
        id = 0;
    return (int)RegionGround(g_pTileRegions[id]);
}

}  // namespace

// 0x00474440: the settlers' places around (x, y): first the tile itself
// (or, with flags bit 0, the nearest tile of the first settler's sector
// within 811 entries when the tile is in another one), then every second
// tile of the spiral's first 100 entries in the same sector.
int FormationPlaces(int x, int y, int count, unsigned int flags, unsigned int from, unsigned int *places)
{
    const bool layer1 = (flags & 2) != 0;
    int sector = WalkSector(x, y, layer1);
    int own = WalkSector((int)(from & 0xFFFF), (int)(from >> 16), layer1);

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
                WalkSector(nx, ny, layer1) == own)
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
            WalkSector(px, py, layer1) == sector)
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
        // flags 3 for the wheelers: layer 1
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
    : m_nId((unsigned short)id), m_nKind(0), m_nType(0), m_nFlags(0), m_nPosition(0), m_nBlockPrev(0xFFFF),
      m_nBlockNext(0), m_nSectorPrev(0), m_nSectorNext(0), m_nUpdateSlot(-1), m_bKilled(false)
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
                S4TRACE("CMapObjectMgr::GetFreeSlot(): New free slot %u", slot);
                return slot;
            }
        }
    }
    gNextSlot = 0xFFFF;
    BBSupportTracePrintF(2, "CMapObjectMgr::GetFreeSlot() : No free slot");
    return -1;
}

// Not in the original: the table as tools/s4ref-peek/s4entities.c reads it.
void S4DumpEntities(const char *path)
{
    FILE *out = fopen(path, "w");

    if (out == NULL)
        return;
    fprintf(out, "tick %u seed 0x%08x counter %u\n", g_gameLogic.tick, g_gameLogic.seed, g_gameLogic.calls);
    for (int id = 0; id < kSlots; ++id) {
        const IEntity *e = gEntities[id];
        if (e != NULL)
            fprintf(out, "%d kind %u type %u at %u %u flags %08x slot %d\n", id, e->m_nKind, e->m_nType,
                    e->m_nPosition & 0xFFFF, e->m_nPosition >> 16, e->m_nFlags, e->m_nUpdateSlot);
    }
    fclose(out);
}

// 0x00476D00
SGfxObjectInfo *GetEntityGfxInfo(unsigned int id, int)
{
    IEntity *entity = GetEntity(id);

    return entity != NULL ? entity->GetGfxInfo() : NULL;
}

namespace {

// 0x00453490 (0x68 bytes, vtable 0x005C8238, type 0x44, kind 0): six of these
// take the first ids (0x00475150); what they do is not identified, they have
// no picture and no update.
class CSpareEntity : public IEntity {
public:
    explicit CSpareEntity(int id) : IEntity(id)
    {
        m_nType = 0x44;
        m_nKind = 0;
    }
    SGfxObjectInfo *GetGfxInfo() { return NULL; }
};

}  // namespace

void MapObjectsInit(int size)
{
    MapObjectsShutdown();
    g_nMapSize = size;
    g_pMovingLayer = new unsigned short[size * size];
    g_pFixedLayer = new unsigned short[size * size];
    g_pObjectFlags = new unsigned char[size * size];
    g_pBlocking = new unsigned char[size * size];
    g_pWalkFlags = new unsigned char[size * size];
    memset(g_pBlocking, 0, size * size);
    memset(g_pWalkFlags, 0, size * size);
    memset(g_pMovingLayer, 0, size * size * sizeof(unsigned short));
    memset(g_pFixedLayer, 0, size * size * sizeof(unsigned short));
    memset(g_pObjectFlags, 0, size * size);
    memset(&g_gfxInfo, 0, sizeof(g_gfxInfo));
    // 0x00583830 (CStateGame's logic part; the first multiplayer settings
    // are copied there too).
    g_gameLogic.tick = 0;
    g_gameLogic.seed = 0x46F6F;
    g_gameLogic.calls = 0;
    gUpdateCrc = 1;
    gNextSlot = 1;
    for (int slot = 0; slot < kUpdateSlots; ++slot)
        gUpdates[slot].clear();
    gUpdateSlot = 0;
    memset(gBlockLists, 0, sizeof(gBlockLists));
    for (int spare = 0; spare < 6; ++spare)
        new CSpareEntity(GetFreeSlot());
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
    delete[] g_pWalkFlags;
    g_pWalkFlags = NULL;
    g_pMovingLayer = g_pFixedLayer = NULL;
    g_pObjectFlags = g_pBlocking = NULL;
    for (int slot = 0; slot < kUpdateSlots; ++slot) {
        gUpdates[slot].clear();
        gKilled[slot].clear();
    }
    gUpdateSlot = 0;
    AnimalMgrShutdown();
    AStarTilingShutdown();
    JobInfoShutdown();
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

// The lookup behind 0x005994E0 (S4ExeData.dat "defines", sorted by name; the
// job lists alone look up thousands of names at the game's start).
int GetDefine(const char *name, size_t length)
{
    static const unsigned char *table;
    static std::vector<unsigned int> offsets;
    unsigned int size;
    const unsigned char *data = GetExeTable("defines", &size);

    if (data == NULL)
        return 0;
    if (data != table) {
        table = data;
        offsets.clear();
        for (unsigned int at = 0; at + 5 <= size; at += 4 + (unsigned int)strlen((const char *)data + at + 4) + 1)
            offsets.push_back(at);
    }
    size_t low = 0, high = offsets.size();

    while (low < high) {
        size_t middle = (low + high) / 2;
        const char *entry = (const char *)table + offsets[middle] + 4;
        int order = strncmp(entry, name, length);

        if (order == 0)
            order = entry[length] != 0 ? 1 : 0;
        if (order == 0)
            return (int)S4ReadLE32(table + offsets[middle]);
        if (order < 0)
            low = middle + 1;
        else
            high = middle;
    }
    return 0;
}

// S4ExeData.dat "settlernames" (0x005C8394).
int GetSettlerType(const char *name, size_t length)
{
    return LookupName("settlernames", name, length);
}
