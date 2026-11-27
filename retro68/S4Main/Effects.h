// CEffects (S4_MAIN, Effects.cpp by its class name; RTTI IEffects,
// IGfxEffects, IS4ChunkObject): the game's short-lived pictures on the map
// (the tutorial's red arrow, the gods' gifts, a hunter's arrow, dust),
// 0x1000 slots of 0x3C bytes in lists per 16x16 tiles. GfxEngine draws
// them through IGfxEffects in its object pass. The object is the panel
// 0x00A32A28's +0x24 in the original.
//
// Reconstructed so far: the slots and lists, the object effect (kind 8,
// vtable +0x28: one picture sequence of Gfx file 6 at a tile) and its
// removal (+0x24), the engine's iteration. Not yet: the other kinds
// (0x00650070's handlers 2-0xB, Effects.AddEffect +0x10 0x004A3750), their
// sounds (0x004F35F0), the save game chunk (0x004A33B0/0x004A34A0).
#ifndef S4MAIN_EFFECTS_H
#define S4MAIN_EFFECTS_H

#include "GfxEngine/GfxEngine.h"

class CEffects : public IGfxEffects {
public:
    enum { kSlots = 0x1000, kBlocks = 64, kTypes = 0x74 };

    CEffects();
    ~CEffects() {}

    // vtable +0x28 (0x004A3A50): an object effect of type (a picture
    // sequence) at tile (x, y), animated by the logic tick from now on and
    // never ending; its id, 0 when all slots are used.
    unsigned int AddObjectEffect(unsigned int type, int x, int y);
    // vtable +0x24 (0x004A39E0): the effect id away.
    void Remove(unsigned int id);
    // All effects away (a new game).
    void Clear();

    // IGfxEffects
    virtual void Begin(int left, int top, int right, int bottom, int extra);  // 0x004A30D0
    virtual SGfxObjectInfo *FirstInRow(int row);                              // 0x004A3180
    virtual SGfxObjectInfo *Next();                                           // 0x004A32D0

private:
    struct SEffect {                   // +0x41B0 + id * 0x3C
        unsigned char kind;            // +0x00: 0 free, 8 object effect
        unsigned char type;            // +0x01: the picture sequence (Gfx file 6)
        unsigned char sound;           // +0x02: played on the first tick (not yet)
        unsigned char moveTicks;       // +0x03: ticks from (fromX, fromY) to (toX, toY)
        unsigned char size;            // +0x04: 0x10
        unsigned char direction;       // +0x05
        unsigned char frames;          // +0x06
        unsigned char firstFrame;      // +0x07
        unsigned int created;          // +0x08: the logic tick
        int life;                      // +0x0C: ticks, 0x7FFFFFFF for ever
        int tileX, tileY;              // +0x10, +0x14
        int fromTileX, fromTileY;      // +0x18, +0x1C
        int worldX, worldY;            // +0x20, +0x24: world pixels
        int toX, toY;                  // +0x28, +0x2C
        int value;                     // +0x30: 100
        unsigned short prev, next;     // +0x38, +0x3A: the block's list (prev 0: the head)
    };

    void Unlink(unsigned int id);      // 0x004A3600
    void Link(unsigned int id);        // 0x004A3590
    void Free(unsigned int id);        // 0x004A3540
    unsigned short &Block(const SEffect &e) { return m_blocks[(e.tileY >> 4) * kBlocks + (e.tileX >> 4)]; }
    void Draw(SEffect &e, SGfxObjectInfo *info, int age);  // the kind's handler, 0x00650070

    // Slot 1 heads the free list (its next); slot 0 is "none".
    SEffect m_slots[kSlots];
    unsigned short m_blocks[kBlocks * kBlocks];  // +0x20B0
    int m_typeCount[kTypes];                     // +0x441B8

    // the engine's iteration
    int m_left, m_top, m_right, m_bottom, m_extra;  // +0x0C-+0x1C
    unsigned int m_tick;               // +0x20
    int m_row;                         // +0x24
    int m_blockRow;                    // +0x28
    int m_index;                       // +0x2C
    unsigned short m_rowCount[16];     // +0x30
    unsigned short m_rowList[16][64];  // +0xB0
};

// The panel's effect object (0x00A32A28 +0x24); made with the game.
extern CEffects *g_pEffects;
// The tutorial's world cursor (Tutorial.SetWorldCursor, ScriptTutorial.cpp).
extern unsigned int g_nWorldCursor;

#endif
