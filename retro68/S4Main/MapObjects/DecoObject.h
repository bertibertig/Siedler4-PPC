// S4_Main.exe: the landscape objects (trees, stones and the other
// decoration of the map's chunk 6). IDecoObject (constructor 0x0040D640)
// is their base; CDecoObject, CTree and CStone (class names from RTTI,
// file names inferred) the kinds Tutorial 1 has. CLandscapeObjectMgr
// (the object 0x00682A38; class name inferred) places them: most map
// objects share one entity per animation frame (a pool per type), so the
// map's thousands of objects cost a few hundred entities.
//
// Not yet: CPlant's pooled ones and its end, CMushroom (0x004113B0), the types 0xD8
// and 0xD9 (0x00412100, 0x00410B70), growing trees (the timer
// 0x00470C70), loading saved games (the constructors from a save).
#ifndef S4MAIN_MAPOBJECTS_DECOOBJECT_H
#define S4MAIN_MAPOBJECTS_DECOOBJECT_H

#include "MapObjects/MapObjectMgr.h"

class IDecoObject : public IEntity {
public:
    // 0x0040D640: pooled objects have no position of their own.
    IDecoObject(int x, int y, int type, int id, bool pooled);
    ~IDecoObject();

    unsigned char m_nFrame;            // +0x24
    unsigned short m_nJob;             // +0x26
    unsigned int m_nLastTick;          // +0x2C
    bool m_bPooled;                    // +0x34, +0x44
    unsigned char m_nState;            // +0x48
    unsigned char m_nStage;            // +0x49
    unsigned char m_nFrames;           // +0x4A
    unsigned short m_nShortTick;       // +0x4C (CDecoObject)

protected:
    // the picture of m_nJob/frame, direction 1-based
    SGfxObjectInfo *Picture(unsigned int frame, int direction, unsigned char kind);
};

// vtable 0x005C25A4
class CDecoObject : public IDecoObject {
public:
    // 0x0040DA30: the pool's index-th entity starts at frame index;
    // pingPong (ObjectInfo.xml) runs the animation back and forth.
    CDecoObject(int x, int y, int type, int id, int index, bool pingPong);
    SGfxObjectInfo *GetGfxInfo();      // 0x0040DD80
};

// vtable 0x005C2E44 (Tree.cpp)
class CTree : public IDecoObject {
public:
    CTree(int x, int y, int type, int id, int stage);   // 0x00412B40
    // 0x00412C70 (0x0040D770): a grown tree of its own at (x, y) in place of
    // the pooled one from, at the same picture (a woodcutter's target).
    CTree(const CTree &from, int id, int x, int y);
    SGfxObjectInfo *GetGfxInfo();      // 0x00412F20
    void LogicUpdate();                // 0x00412FB0
    // 0x004131A0: the woodcutter's strokes: stage 3 falls (4, then 5 on
    // its update), 5-8 the trunk cut up, 9 the stump.
    void WorkDone(int);
    void TakeResource(int);            // 0x00413220
    unsigned char ResourceGood() { return 0x16; }  // 0x00413280: wood

    int m_nGrowth;                     // +0x4C: updates in the stage
};

// vtable 0x005C2A5C (Plant.cpp, inferred): a field or plant a settler
// sowed (types 0xA2, 0xD1-0xD3, 0xFF); stages 0-2 grow, 3 is ripe, 4 and
// 5 wither.
class CPlant : public IDecoObject {
public:
    CPlant(int x, int y, int type, int id, int good, int stage);  // 0x004119F0
    // 0x00411B20 (0x0040D770): a ripe plant of its own at (x, y) in place
    // of the pooled one from, at the same picture (a farmer's harvest).
    CPlant(const CPlant &from, int id, int x, int y);
    SGfxObjectInfo *GetGfxInfo();      // 0x00411E20
    void LogicUpdate();                // 0x00411EA0
    // 0x00411FF0: harvested, it withers (stage + n) and grows old every 31 ticks.
    void TakeResource(int stages);
    unsigned char ResourceGood() { return m_nGood; }  // 0x00411AE0

    unsigned char m_nGood;             // +0x4B: what it gives (vtable +0x3C)
    int m_nGrowth;                     // +0x4C: updates in the stage
};

// vtable 0x005C2CF4 (Stone.cpp)
class CStone : public IDecoObject {
public:
    CStone(int x, int y, int type, int stage, int id);  // 0x00412690
    // 0x00412760 (0x0040D770): a stone of its own at (x, y) in place of the
    // pooled one from, of the same size (a stonecutter's target).
    CStone(const CStone &from, int id, int x, int y);
    ~CStone();                         // 0x004127E0
    SGfxObjectInfo *GetGfxInfo();      // 0x004129A0
    // 0x00412A10: a stroke takes a size; the tile shares the pool of the
    // smaller size again, the last one removes the stone.
    void TakeResource(int);
    unsigned char ResourceGood() { return 0x20; }  // 0x00412AB0: stone

    unsigned char m_nSize;             // +0x21: what is left, 0 gone
};

// 0x004100E0's footprints (records +0x962C + define * 8, read by
// 0x0040EAE0 for the random map host): flag set, the object blocks its
// tile only; inner and outer are spiral rings (blocked, kept free).
enum { kObjectDefines = 0x123 };
struct SObjectFootprint {
    bool flag;                         // +0
    unsigned char inner;               // +3
    unsigned char outer;               // +4
};

// The object 0x00682A38.
class CLandscapeObjectMgr {
public:
    CLandscapeObjectMgr();
    // 0x004100E0: the pingPong flags of GameData\ObjectInfo.xml.
    void LoadObjectInfo();
    // 0x0040EFD0 / 0x0040E9A0: an object of type at (x, y); pooled
    // shares the type's entities. Returns its id.
    int PlaceObject(int x, int y, int type, int stage, bool pooled);
    // 0x00402790, the object part: map chunk 6 (4 bytes per tile: the
    // object type, ..., the tile's object flags).
    void LoadMapTiles(const unsigned char *chunk, unsigned int size, int edge, const T_GFX_MAP_ELEMENT *landscape);
    void LoadMapObjects(const unsigned char *chunk, unsigned int size, int edge);
    // 0x0040EB20 (the last argument 0): the footprint of an object of type
    // about to grow at (x, y) in the blocking: the inner rings blocked for
    // the tiling and bit 0x40, the outer rings bit 0x40; a flat object only
    // its tile (bits 2 and 0x40).
    void Reserve(int x, int y, int type);
    // 0x0040E730: an object of type fits at (x, y): the tile free (blocking
    // & 0x7B clear, without a fixed object unless anyFixed), its inner rings
    // without a moving entity and free, the outer rings and extra more free.
    bool CanPlace(int x, int y, int type, bool anyFixed, int extra) const;
    // 0x0040ECA0 (the last argument 0): Reserve's footprint free again.
    void Release(int x, int y, int type);
    // 0x0040EA10: an object of its own off the map, its footprint free
    // and its entity deleted at once.
    void Remove(unsigned int id);
    // 0x0040FC10: the object at (x, y) (a grown tree, a ripe plant, a
    // stone of stage, its size) gives its entity back and the tile shares
    // the type's pool.
    void List(int x, int y, int type, int stage = 0);
    // 0x0040FC80: the tile's object is one of types 0xC1-0xD0.
    bool IsFading(int tile) const;
    // 0x0040FCC0 (the second argument 0): a pooled ripe plant on the tile
    // ages, the tile gets a copy of its own that withers (TakeResource).
    void Age(int tile);
    // 0x004105E0 (the last argument 0): the tile's object goes; a pooled
    // one only from the tile, its footprint free; 1 done, 0 nothing there.
    int Clear(int x, int y);

private:
    struct SPool {                     // +0x20 + type * 0x84
        signed char max, cycle, count;
        int ids[0x20];                 // +0x24 + (type * 0x21 + i) * 4
    };
    // +0x1358 + type * 4, the stones of the map's types 0x7C-0x88, is
    // m_pool[0x29].ids: the stones of a size share one pool.
    SPool m_pool[0x100];
    bool m_pingPong[0x100];            // +0x9633 + type * 8
    SObjectFootprint m_footprints[kObjectDefines];  // +0x962C + type * 8
};

extern CLandscapeObjectMgr g_landscapeObjects;

// By define value; false without GameData\ObjectInfo.xml.
bool LoadObjectFootprints(SObjectFootprint *table);

// 0x0040EE20: the object a settler sows (SettlerPlant's kind) for tribe on
// terrain: vine 0xA2, agave 0xD3, a tree by tribe and ground, grain
// 0xD1/0xD2, mushroom 0xD4-0xD6, sunflower 0xD8, hive 0xD9; 0 none.
int PlantObjectType(int kind, int tribe, unsigned char terrain);

#endif
