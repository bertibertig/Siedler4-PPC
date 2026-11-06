// S4_Main.exe: IDecoObject, CDecoObject and CLandscapeObjectMgr
// (DecoObject.h; file name inferred).

#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "ExeData.h"
#include "GfxManager.h"
#include "MapObjects/DecoObject.h"
#include "Pathing/Tiling.h"
#include "BaseLib/FileEx.h"
#include "BB_Support/BBSupport.h"

extern CGfxManager *g_pGfxManager;

CLandscapeObjectMgr g_landscapeObjects;

// 0x0040D640
IDecoObject::IDecoObject(int x, int y, int type, int id, bool pooled)
    : IEntity(id), m_nFrame(0), m_nJob(0), m_nLastTick(0), m_bPooled(pooled), m_nState(0),
      m_nStage(0), m_nFrames(0), m_nShortTick(0)
{
    m_nType = (unsigned short)type;
    m_nFlags |= 0x100;
    m_nKind = 0x20;
    m_nPosition = pooled ? 0 : (unsigned int)(y << 16 | x);
    g_pFixedLayer[y * g_nMapSize + x] = (unsigned short)id;
}

// 0x0040D800: an object of its own leaves its tile.
IDecoObject::~IDecoObject()
{
    if (!m_bPooled)
        g_pFixedLayer[(int)(m_nPosition >> 16) * g_nMapSize + (int)(m_nPosition & 0xFFFF)] = 0;
}

SGfxObjectInfo *IDecoObject::Picture(unsigned int frame, int direction, unsigned char kind)
{
    SGfxGuiImage image;

    g_pGfxManager->GetObjectImage(&image, m_nJob, frame, direction);
    g_gfxInfo.image = image.image;
    g_gfxInfo.palette = image.palette;
    g_gfxInfo.kind = kind;
    g_gfxInfo.icon[2] = 0;
    g_gfxInfo.visible = Shown();
    return &g_gfxInfo;
}

// 0x004119F0: a pooled one (from the map) starts ripe at a random frame,
// a sowed one grows every 31 ticks.
CPlant::CPlant(int x, int y, int type, int id, int good, int stage)
    : IDecoObject(x, y, type, id, stage != 0), m_nGood((unsigned char)good), m_nGrowth(0)
{
    m_nState = 1;
    m_nStage = (unsigned char)stage;
    m_nJob = (unsigned short)(g_pGfxManager->GetObjectJob(type) + m_nStage);
    m_nFrames = (unsigned char)g_pGfxManager->GetJobFrameCount(5, m_nJob, 0);
    if (!m_bPooled) {
        m_nUpdateSlot = RegisterForLogicUpdate(0x1F, (unsigned int)id);
    } else {
        m_nFlags |= 0x2000000;
        m_nFrame = (unsigned char)(g_gameLogic.Random() % (m_nFrames ? m_nFrames : 1));
    }
}

CPlant::CPlant(const CPlant &from, int id, int x, int y)
    : IDecoObject(x, y, from.m_nType, id, false), m_nGood(from.m_nGood), m_nGrowth(0)
{
    m_nFlags |= 0x2000000;
    m_nStage = 3;
    m_nJob = (unsigned short)(g_pGfxManager->GetObjectJob(m_nType) + m_nStage);
    m_nFrames = from.m_nFrames;
    m_nFrame = from.m_nFrame;
    m_nState = 1;
}

void CPlant::TakeResource(int stages)
{
    m_nStage = (unsigned char)(m_nStage + stages);
    m_nFlags &= ~0x2000000u;
    m_nFrame = 0;
    m_nJob = (unsigned short)(g_pGfxManager->GetObjectJob(m_nType) + m_nStage);
    m_nFrames = (unsigned char)g_pGfxManager->GetJobFrameCount(5, m_nJob, 0);
    m_nGrowth = 0;
    m_nUpdateSlot = RegisterForLogicUpdate(0x1F, m_nId);
}

SGfxObjectInfo *CPlant::GetGfxInfo()
{
    unsigned int passed = g_gameLogic.tick - m_nLastTick;

    m_nLastTick = g_gameLogic.tick;
    if (passed != 0 && m_nStage < 4 && m_nFrames != 0)
        m_nFrame = (unsigned char)((m_nFrame + passed) % m_nFrames);
    return Picture(m_nFrame, 1, 0x10);
}

// 0x00411EA0: a ripe plant goes back to the type's pool; a withered one
// (stages 4, 5) ends after 30 updates (fields) or fades a frame per 30.
// Not yet: flag 0x100000's faster growth (the speed 0x005D78A8 + 8).
void CPlant::LogicUpdate()
{
    switch (m_nStage) {
    case 0:
    case 1:
    case 2:
        if (++m_nGrowth > 0x1D) {
            m_nGrowth = 0;
            ++m_nStage;
            m_nJob = (unsigned short)(g_pGfxManager->GetObjectJob(m_nType) + m_nStage);
            if (m_nStage == 3) {
                m_nFlags |= 0x2000000;
                // deletes this plant
                g_landscapeObjects.List((int)(m_nPosition & 0xFFFF), (int)(m_nPosition >> 16), m_nType);
                return;
            }
        }
        break;
    case 4:
    case 5:
        if (++m_nGrowth > 0x1D) {
            if (m_nType == 0xD1 || m_nType == 0xD2) {
                g_landscapeObjects.Remove(m_nId);
                return;
            }
            m_nGrowth = 0;
            ++m_nFrame;
            if ((unsigned int)m_nFrame >= g_pGfxManager->GetJobFrameCount(5, m_nJob, 0)) {
                g_landscapeObjects.Remove(m_nId);
                return;
            }
        }
        break;
    default:
        return;
    }
    m_nUpdateSlot = RegisterForLogicUpdate(0x1F, m_nId);
}

// 0x0040DA30
CDecoObject::CDecoObject(int x, int y, int type, int id, int index, bool pingPong)
    : IDecoObject(x, y, type, id, true)
{
    m_nJob = (unsigned short)g_pGfxManager->GetObjectJob(type);
    m_nState = 1;
    m_nStage = pingPong ? 0 : 1;
    m_nFrames = (unsigned char)g_pGfxManager->GetJobFrameCount(5, m_nJob, 0);
    m_nFrame = (unsigned char)(index % (m_nFrames ? m_nFrames : 1));
    m_nShortTick = (unsigned short)g_gameLogic.tick;
}

// 0x0040DD80: one frame per tick, back and forth for the pingPong
// objects (m_nStage 1).
SGfxObjectInfo *CDecoObject::GetGfxInfo()
{
    unsigned int tick = g_gameLogic.tick;
    unsigned int passed = (tick & 0xFFFF) - m_nShortTick;

    m_nShortTick = (unsigned short)tick;
    if (passed != 0 && m_nFrames > 1) {
        if (m_nStage == 1) {
            if (m_nState == 0) {
                m_nFrame = m_nFrame < passed ? 0 : (unsigned char)(m_nFrame - passed);
                if (m_nFrame == 0)
                    m_nState = 1;
            } else {
                m_nFrame = (unsigned char)((m_nFrame + passed) % m_nFrames);
                if (m_nFrame == m_nFrames - 1)
                    m_nState = 0;
            }
        } else {
            m_nFrame = (unsigned char)((m_nFrame + passed) % m_nFrames);
        }
    }
    return Picture(m_nFrame, 1, m_nType == 0x7B ? 0x10 : m_nKind);
}

CLandscapeObjectMgr::CLandscapeObjectMgr()
{
    memset(m_pool, 0, sizeof(m_pool));
    memset(m_pingPong, 0, sizeof(m_pingPong));
    memset(m_footprints, 0, sizeof(m_footprints));
}

namespace {

// GameData\ObjectInfo.xml's objects: each "<object id="NAME">" with its
// define value and text up to "</object>" (NULL without the file).
typedef void (*ObjectVisitor)(int id, const char *from, const char *to, void *context);

bool VisitObjectInfo(ObjectVisitor visit, void *context)
{
    unsigned int size;
    unsigned char *data = FileExLoad("GameData\\ObjectInfo.xml", &size);

    if (data == NULL) {
        BBSupportTracePrintF(3, "ObjectInfo.xml not found");
        return false;
    }
    const char *text = (const char *)data, *end = text + size;
    const char *object = text;
    while ((object = (const char *)memchr(object, '<', (size_t)(end - object))) != NULL) {
        static const char kObject[] = "<object id=\"";
        if ((size_t)(end - object) < sizeof(kObject) || memcmp(object, kObject, sizeof(kObject) - 1) != 0) {
            ++object;
            continue;
        }
        const char *name = object + sizeof(kObject) - 1;
        const char *quote = (const char *)memchr(name, '"', (size_t)(end - name));
        if (quote == NULL)
            break;
        const char *close = quote;
        static const char kClose[] = "</object>";
        while (close < end && ((size_t)(end - close) < sizeof(kClose) - 1 ||
                               memcmp(close, kClose, sizeof(kClose) - 1) != 0))
            ++close;
        visit(GetDefine(name, (size_t)(quote - name)), quote, close, context);
        object = close;
    }
    delete[] data;
    return true;
}

// The value of the object's <tag> (atoi of its text), 0 without it.
int TagValue(const char *from, const char *to, const char *tag)
{
    size_t length = strlen(tag);

    for (const char *at = from; at + length < to; ++at)
        if (memcmp(at, tag, length) == 0)
            return atoi(at + length);
    return 0;
}

void VisitPingPong(int id, const char *from, const char *to, void *context)
{
    bool *pingPong = (bool *)context;

    if (id >= 0 && id < 0x122)
        pingPong[id & 0xFF] = TagValue(from, to, "<pingPong>") != 0;
}

// 0x004103A0..0x004104B2: flag for the flat objects (no blocking, ids
// 0xD1-0xD3, 0xA2, 0xFF): only the tile itself plus building rings;
// otherwise blocking rings blocked and building rings more kept free.
// Type 0xD8 keeps one ring free whatever the file says.
void VisitFootprint(int id, const char *from, const char *to, void *context)
{
    SObjectFootprint *table = (SObjectFootprint *)context;

    if (id < 0 || id >= kObjectDefines)
        return;
    int blocking = TagValue(from, to, "<blocking>");
    unsigned char building = (unsigned char)TagValue(from, to, "<building>");
    bool flat = id == 0xD1 || id == 0xD2 || id == 0xA2 || id == 0xFF || id == 0xD3;

    if (id == 0xD8)
        building = 1;
    table[id].flag = blocking < 1 && flat;
    table[id].inner = table[id].flag ? 1 : (unsigned char)blocking;
    table[id].outer = (unsigned char)((table[id].flag ? 1 : blocking) + building);
}

}  // namespace

// 0x004100E0. The original reads the whole file with BaseLib's XML
// reader (blocking, building, repellent, animType, layer, pingPong per
// object); the port scans for what it uses: an object's pingPong,
// stored by its define value - 1 (the map's object types).
void CLandscapeObjectMgr::LoadObjectInfo()
{
    memset(m_pingPong, 0, sizeof(m_pingPong));
    VisitObjectInfo(VisitPingPong, m_pingPong);
    LoadObjectFootprints(m_footprints);
}

void CLandscapeObjectMgr::Reserve(int x, int y, int type)
{
    SObjectFootprint footprint = {false, 0, 0};

    if (type >= 0 && type < kObjectDefines)
        footprint = m_footprints[type];
    int inner = RingStart(footprint.inner), outer = RingStart(footprint.outer);
    int dx, dy;

    if (!footprint.flag) {
        for (int entry = 0; entry < inner; ++entry) {
            SpiralOffset(entry, dx, dy);
            if (g_pTiling != NULL)
                g_pTiling->Block(x + dx, y + dy);
            g_pBlocking[(y + dy) * g_nMapSize + x + dx] |= 0x40;
        }
    } else {
        g_pBlocking[y * g_nMapSize + x] |= 2 | 0x40;
    }
    for (int entry = inner; entry < outer; ++entry) {
        SpiralOffset(entry, dx, dy);
        g_pBlocking[(y + dy) * g_nMapSize + x + dx] |= 0x40;
    }
}

void CLandscapeObjectMgr::Release(int x, int y, int type)
{
    SObjectFootprint footprint = {false, 0, 0};

    if (type >= 0 && type < kObjectDefines)
        footprint = m_footprints[type];
    int inner = RingStart(footprint.inner), outer = RingStart(footprint.outer);
    int dx, dy;

    if (!footprint.flag) {
        for (int entry = 0; entry < inner; ++entry) {
            SpiralOffset(entry, dx, dy);
            if (g_pTiling != NULL)
                g_pTiling->Unblock(x + dx, y + dy);
            g_pBlocking[(y + dy) * g_nMapSize + x + dx] &= ~0x40;
        }
    } else {
        g_pBlocking[y * g_nMapSize + x] &= ~(2 | 0x40);
    }
    for (int entry = inner; entry < outer; ++entry) {
        SpiralOffset(entry, dx, dy);
        g_pBlocking[(y + dy) * g_nMapSize + x + dx] &= ~0x40;
    }
}

void CLandscapeObjectMgr::Remove(unsigned int id)
{
    IEntity *entity = GetEntity(id);

    if (id == 0 || entity == NULL)
        return;
    Release((int)(entity->m_nPosition & 0xFFFF), (int)entity->m_nPosition >> 16, entity->m_nType);
    DeleteEntity(id);
}

bool CLandscapeObjectMgr::IsFading(int tile) const
{
    IEntity *entity = g_pFixedLayer[tile] != 0 ? GetEntity(g_pFixedLayer[tile]) : NULL;

    return entity != NULL && entity->m_nKind == 0x20 && entity->m_nType > 0xC0 && entity->m_nType < 0xD1;
}

int CLandscapeObjectMgr::Clear(int x, int y)
{
    int tile = y * g_nMapSize + x;
    unsigned int id = g_pFixedLayer[tile];
    IEntity *entity = id != 0 ? GetEntity(id) : NULL;

    if (id == 0)
        return 0;
    if (entity == NULL || entity->m_nKind != 0x20)
        return -1;
    if (static_cast<IDecoObject *>(entity)->m_bPooled) {
        g_pFixedLayer[tile] = 0;
        Release(x, y, entity->m_nType);
    } else {
        Remove(id);
    }
    g_pObjectFlags[tile] = 0;
    return 1;
}

// The pooled plants share stage 3's job (the object's first + 3); one whose
// job is the last withered one (+ the stages it skips) leaves the tile.
void CLandscapeObjectMgr::Age(int tile)
{
    IEntity *entity = g_pFixedLayer[tile] != 0 ? GetEntity(g_pFixedLayer[tile]) : NULL;

    if (entity == NULL || entity->m_nKind != 0x20 || !static_cast<IDecoObject *>(entity)->m_bPooled)
        return;
    int stages;

    switch (entity->m_nType) {
    case 0xA2:
    case 0xD3:
        stages = 1;
        break;
    case 0xD1:
    case 0xD2:
    case 0xFF:
        stages = 2;
        break;
    default:
        return;
    }
    CPlant *plant = static_cast<CPlant *>(entity);
    int x = tile % g_nMapSize, y = tile / g_nMapSize;

    if (plant->m_nJob == g_pGfxManager->GetObjectJob(plant->m_nType) + 3 + stages) {
        Clear(x, y);
        return;
    }
    int id = GetFreeSlot();

    if (id == -1)
        return;
    CPlant *copy = new CPlant(*plant, id, x, y);

    copy->TakeResource(stages);
}

void CLandscapeObjectMgr::List(int x, int y, int type, int stage)
{
    unsigned int id = g_pFixedLayer[y * g_nMapSize + x];
    IEntity *entity = id != 0 ? GetEntity(id) : NULL;

    // 0x0040EA50
    if (entity != NULL && entity->m_nKind == 0x20)
        DeleteEntity(id);
    PlaceObject(x, y, type, stage, true);
}

bool CLandscapeObjectMgr::CanPlace(int x, int y, int type, bool anyFixed, int extra) const
{
    const unsigned int size = (unsigned int)g_nMapSize;

    if ((unsigned int)x >= size || (unsigned int)y >= size)
        return false;
    int tile = y * g_nMapSize + x;

    if ((g_pBlocking[tile] & 0x7B) != 0 || (!anyFixed && g_pFixedLayer[tile] != 0))
        return false;
    SObjectFootprint footprint = {false, 0, 0};

    if (type >= 0 && type < kObjectDefines)
        footprint = m_footprints[type];
    int inner = RingStart(footprint.inner), outer = RingStart(footprint.outer + extra);
    int dx, dy;

    if (!footprint.flag) {
        for (int entry = 0; entry < inner; ++entry) {
            SpiralOffset(entry, dx, dy);
            unsigned int px = (unsigned int)(x + dx), py = (unsigned int)(y + dy);

            if (px >= size || py >= size)
                return false;
            int at = (int)(py * size + px);
            if (g_pMovingLayer[at] != 0 || (g_pBlocking[at] & 0x7B) != 0)
                return false;
        }
    }
    for (int entry = inner; entry < outer; ++entry) {
        SpiralOffset(entry, dx, dy);
        unsigned int px = (unsigned int)(x + dx), py = (unsigned int)(y + dy);

        if (px >= size || py >= size || (g_pBlocking[py * size + px] & 0x7B) != 0)
            return false;
    }
    return true;
}

int PlantObjectType(int kind, int tribe, unsigned char terrain)
{
    switch (kind) {
    case 0:
        return 0xA2;
    case 1:
        return 0xD3;
    case 2: {
        // trees: Maya and Trojans their own unless on the ground 0x40
        if (tribe == 2 && (terrain & 0xF0) != 0x40)
            return (int)(g_gameLogic.Random() & 1) + 0xD;
        if (tribe != 2 && tribe != 4)
            return (int)(g_gameLogic.Random() & 1) + 9;
        if (tribe == 4 && (terrain & 0xF0) != 0x40) {
            unsigned int r = g_gameLogic.Random();
            return ((r & 6) != 0 ? -2 : 0) + 0x11 + (int)(r & 1);
        }
        return (int)(g_gameLogic.Random() & 1) + 0xB;
    }
    case 3:
        return g_gameLogic.Random() < 0x8000 ? 0xD1 : 0xD2;
    case 4: {
        unsigned int r = g_gameLogic.Random();
        if (r > 0x4CCB)
            return r < 0xB333 ? 0xD5 : 0xD6;
        return 0xD4;
    }
    case 5:
        return 0xD8;
    case 6:
        return 0xD9;
    case 7:
        return 0xFF;
    default:
        return 0;
    }
}

bool LoadObjectFootprints(SObjectFootprint *table)
{
    memset(table, 0, sizeof(SObjectFootprint) * kObjectDefines);
    return VisitObjectInfo(VisitFootprint, table);
}

// 0x0040EFD0 for a new object (the original's last two arguments: an id
// given and a save to load from, both 0 here).
int CLandscapeObjectMgr::PlaceObject(int x, int y, int type, int stage, bool pooled)
{
    int id = GetFreeSlot();
    int tile = y * g_nMapSize + x;

    if (id < 0)
        return id;
    if (type >= 1 && type <= 0x16) {
        // trees
        if (!pooled) {
            new CTree(x, y, type, id, 0);
            return id;
        }
        SPool &pool = m_pool[type];
        if (pool.count == 0)
            pool.max = (signed char)g_pGfxManager->GetJobFrameCount(5, g_pGfxManager->GetObjectJob(type) + 3, 0);
        if (pool.count < pool.max) {
            new CTree(x, y, type, id, 3);
            pool.ids[(int)pool.count] = id;
            ++pool.count;
        } else {
            if (++pool.cycle >= pool.max)
                pool.cycle = 0;
            g_pFixedLayer[tile] = (unsigned short)pool.ids[(int)pool.cycle];
        }
        g_pObjectFlags[tile] = 0x71;
        return id;
    }
    switch (type) {
    case 0x29:
    case 0xFD: {
        SPool &pool = m_pool[type];
        if (pool.count == 0)
            pool.max = 0xF;
        int &shared = pool.ids[(stage - 1) & 0x1F];
        if (shared == 0) {
            new CStone(x, y, type, stage, id);
            shared = id;
            ++pool.count;
        } else {
            g_pFixedLayer[tile] = (unsigned short)shared;
        }
        if (type != 0xFD)
            g_pObjectFlags[tile] = (unsigned char)(stage | 0x60);
        return id;
    }
    case 0x7C: case 0x7D: case 0x7E: case 0x7F: case 0x80: case 0x81: case 0x82:
    case 0x83: case 0x84: case 0x85: case 0x86: case 0x87: case 0x88: {
        // stones of a given size, in type 0x29's pool
        SPool &pool = m_pool[0x29];
        if (pool.count == 0)
            pool.max = 0xC;
        int &shared = pool.ids[type - 0x7C];
        if (shared == 0) {
            new CStone(x, y, 0x29, type - 0x7B, id);
            shared = id;
            ++pool.count;
        } else {
            g_pFixedLayer[tile] = (unsigned short)shared;
        }
        g_pObjectFlags[tile] = (unsigned char)((type - 0x7B) | 0x60);
        return id;
    }
    case 0xA2: case 0xD1: case 0xD2: case 0xD3: case 0xFF: {
        int good = type == 0xA2 ? 0x25 : type == 0xD3 ? 1 : type == 0xFF ? 0x2A : 0x10;

        if (!pooled) {
            new CPlant(x, y, type, id, good, 0);
            return id;
        }
        // ripe ones share a pool, one entity per frame of the ripe stage
        SPool &pool = m_pool[type];
        if (pool.count == 0)
            pool.max = (signed char)g_pGfxManager->GetJobFrameCount(5, g_pGfxManager->GetObjectJob(type) + 3, 0);
        if (pool.count < pool.max) {
            new CPlant(x, y, type, id, good, 3);
            pool.ids[(int)pool.count] = id;
            ++pool.count;
            return id;
        }
        if (++pool.cycle >= pool.max)
            pool.cycle = 0;
        g_pFixedLayer[tile] = (unsigned short)pool.ids[(int)pool.cycle];
        return id;
    }
    case 0xD4: case 0xD5: case 0xD6:
    case 0xD8: case 0xD9:
        S4Log("unported: map object type 0x%X at (%d, %d) (0x0040EFD0)", type, x, y);
        return id;
    default: {
        SPool &pool = m_pool[type & 0xFF];
        if (pool.count == 0)
            pool.max = (signed char)g_pGfxManager->GetJobFrameCount(5, g_pGfxManager->GetObjectJob(type), 0);
        if (pool.count < pool.max) {
            new CDecoObject(x, y, type, id, pool.count, m_pingPong[type & 0xFF]);
            pool.ids[(int)pool.count] = id;
            ++pool.count;
            return id;
        }
        if (pool.max - 1 <= pool.cycle)
            pool.cycle = 0;
        if (pool.max > 1)
            ++pool.cycle;
        g_pFixedLayer[tile] = (unsigned short)pool.ids[(int)pool.cycle];
        return id;
    }
    }
}

// 0x00402790, the objects: row by row; types 0, 0xD1-0xD3 and 0xA2 are
// not placed here (0x0040292C), byte 2 is the tile's blocking (the
// landscape's dark land adds bit 2) and the ground for the walkers (a
// road's terrain types 0x1C, 0x1D), byte 3 its flags.
void CLandscapeObjectMgr::LoadMapTiles(const unsigned char *chunk, unsigned int size, int edge,
                                       const T_GFX_MAP_ELEMENT *landscape)
{
    if (chunk == NULL || size < (unsigned int)(edge * edge * 4))
        return;
    for (int tile = 0; tile < edge * edge; ++tile) {
        const T_GFX_MAP_ELEMENT &land = landscape[tile];
        unsigned char blocking = (unsigned char)(chunk[tile * 4 + 2] | ((land.flags & 0x40) != 0 ? 4 : 0));

        g_pBlocking[tile] = blocking;
        if ((blocking & 2) != 0)
            g_pWalkFlags[tile] = 7;
        else
            g_pWalkFlags[tile] = land.type == 0x1C ? 1 : land.type == 0x1D ? 0 : 2;
    }
}

// 0x00402790's second part, after the tiling's start.
void CLandscapeObjectMgr::LoadMapObjects(const unsigned char *chunk, unsigned int size, int edge)
{
    if (chunk == NULL || size < (unsigned int)(edge * edge * 4))
        return;
    for (int y = 0; y < edge; ++y) {
        for (int x = 0; x < edge; ++x) {
            const unsigned char *tile = chunk + (y * edge + x) * 4;
            int type = tile[0];

            if (type != 0 && type != 0xD1 && type != 0xD2 && type != 0xA2 && type != 0xD3)
                PlaceObject(x, y, type, 0, true);
            if (tile[3] != 0)
                g_pObjectFlags[y * edge + x] = tile[3];
        }
    }
}
