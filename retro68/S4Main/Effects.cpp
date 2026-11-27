// CEffects, reconstructed in part (see Effects.h).

#include "Effects.h"

#include <string.h>

#include "s4_platform.h"
#include "S4Main.h"
#include "GfxManager.h"
#include "MapObjects/MapObjectMgr.h"

CEffects *g_pEffects;

namespace {
// 0x00789968: the one picture the effects hand to the engine.
SGfxObjectInfo gInfo;
}  // namespace

CEffects::CEffects()
{
    Clear();
}

void CEffects::Clear()
{
    memset(m_slots, 0, sizeof(m_slots));
    memset(m_blocks, 0, sizeof(m_blocks));
    memset(m_typeCount, 0, sizeof(m_typeCount));
    m_left = m_top = m_right = m_bottom = m_extra = 0;
    m_tick = 0;
    m_row = m_blockRow = -1;
    m_index = 0;
    memset(m_rowCount, 0, sizeof(m_rowCount));
    // The free list behind slot 1, in ascending order (the constructor is
    // not reconstructed; the order only decides the drawing order).
    for (unsigned int id = kSlots - 1; id >= 2; --id)
        Free(id);
}

// 0x004A3600
void CEffects::Unlink(unsigned int id)
{
    SEffect &e = m_slots[id];

    if (e.prev == 0)
        Block(e) = e.next;
    else
        m_slots[e.prev].next = e.next;
    if (e.next != 0)
        m_slots[e.next].prev = e.prev;
    e.prev = e.next = 0;
}

// 0x004A3590: at the head of its block's list. Port: the kind's handler
// pointer (+0x34) is the switch in Draw.
void CEffects::Link(unsigned int id)
{
    SEffect &e = m_slots[id];
    unsigned short &head = Block(e);

    if (e.kind == 0)
        e.kind = 1;
    e.prev = 0;
    e.next = head;
    if (head != 0)
        m_slots[head].prev = (unsigned short)id;
    head = (unsigned short)id;
}

// 0x004A3540: to the free list (prev 1: behind slot 1).
void CEffects::Free(unsigned int id)
{
    SEffect &e = m_slots[id];
    unsigned short first = m_slots[1].next;

    e.kind = 0;
    m_slots[1].next = (unsigned short)id;
    e.next = first;
    e.prev = 1;
    if (first != 0)
        m_slots[first].prev = (unsigned short)id;
}

// 0x004A3A50 with 0x004A26D0 (the object effect's set-up).
unsigned int CEffects::AddObjectEffect(unsigned int type, int x, int y)
{
    unsigned int id = m_slots[1].next;
    int sx = 0, sy = 0;

    if (id == 0)
        return 0;
    Unlink(id);
    SEffect &e = m_slots[id];
    e.tileX = e.fromTileX = x;
    e.tileY = e.fromTileY = y;
    e.type = (unsigned char)type;
    e.sound = 0;
    e.size = 0x10;
    unsigned int frames = g_pGfxManager != NULL ? g_pGfxManager->GetEffectFrameCount(type) : 1;
    e.frames = (unsigned char)(frames + (frames == 0 ? 1 : 0));
    e.direction = 0;
    e.firstFrame = 0;
    e.moveTicks = 0;
    e.created = g_gameLogic.tick;
    e.life = 0x7FFFFFFF;
    // ConvertMapPositionToWorldScreenOffsets: the port's engine draws the
    // effect at its tile and keeps no world position (Objects.cpp).
    e.worldX = e.toX = sx;
    e.worldY = e.toY = sy;
    e.value = 100;
    e.kind = 8;
    Link(id);
    if (type < (unsigned int)kTypes)
        ++m_typeCount[type];
    return id;
}

// 0x004A39E0
void CEffects::Remove(unsigned int id)
{
    if (id == 0 || id >= (unsigned int)kSlots)
        return;
    SEffect &e = m_slots[id];
    if (e.kind == 0)
        return;
    if (e.kind == 8 && e.type < kTypes && m_typeCount[e.type] > 0)
        --m_typeCount[e.type];
    Unlink(id);
    Free(id);
}

// 0x004A30D0: the area in tiles, each clamped to 0-0x3FF.
void CEffects::Begin(int left, int top, int right, int bottom, int extra)
{
    int *values[5] = {&m_left, &m_top, &m_right, &m_bottom, &m_extra};
    int given[5] = {left, top, right, bottom, extra};

    for (int i = 0; i < 5; ++i)
        *values[i] = given[i] < 0 ? 0 : given[i] > 0x3FF ? 0x3FF : given[i];
    m_tick = g_gameLogic.tick;
    m_row = -1;
    m_blockRow = -1;
    m_index = 0;
}

// 0x004A3180: on a new block row, the effects of the area's blocks (one
// more on each side) sorted into the 16 rows; effects past their life go
// back to the free list.
SGfxObjectInfo *CEffects::FirstInRow(int row)
{
    int blockRow = row >> 4;

    if (blockRow != m_blockRow) {
        int first = m_left >> 4, last = m_right >> 4;

        m_blockRow = blockRow;
        if (first > 0)
            --first;
        if (last < kBlocks - 1)
            ++last;
        memset(m_rowCount, 0, sizeof(m_rowCount));
        if (blockRow >= 0 && blockRow < kBlocks) {
            for (int column = first; column <= last; ++column) {
                unsigned int id = m_blocks[blockRow * kBlocks + column];

                while (id != 0) {
                    SEffect &e = m_slots[id];
                    unsigned int next = e.next;
                    int age = (int)(m_tick - e.created);

                    if (age >= 0) {
                        if (age < e.life) {
                            if (e.sound != 0) {
                                // 0x004F35F0 on the first tick: not yet
                                e.sound = 0;
                            }
                            if (e.type != 0) {
                                unsigned int r = (unsigned int)e.tileY & 0xF;
                                if (m_rowCount[r] < 0x40)
                                    m_rowList[r][m_rowCount[r]++] = (unsigned short)id;
                            }
                        } else {
                            Unlink(id);
                            Free(id);
                        }
                    }
                    id = next;
                }
            }
        }
    }
    m_row = row;
    m_index = 0;
    return Next();
}

// 0x004A32D0. Kind 0xB (an effect following another one) not yet.
SGfxObjectInfo *CEffects::Next()
{
    unsigned int r = (unsigned int)m_row & 0xF;

    while (m_index < (int)m_rowCount[r]) {
        SEffect &e = m_slots[m_rowList[r][m_index++]];

        if (e.tileY != m_row)
            continue;  // port: the list holds the block's 16 rows by row & 15
        gInfo.visible = 1;
        gInfo.effectMode = 0;
        Draw(e, &gInfo, (int)(m_tick - e.created));
        gInfo.effectTileX = e.tileX;
        gInfo.effectTileY = e.tileY;
        return &gInfo;
    }
    return NULL;
}

// The kinds' handlers (0x00650070). Kind 8, 0x004A2A90: the type's
// sequence frame by frame from the tick it was made, moving from its
// start to its end place in moveTicks ticks; drawn after the objects.
void CEffects::Draw(SEffect &e, SGfxObjectInfo *info, int age)
{
    SGfxGuiImage image = {NULL, NULL};

    if (e.kind == 8 && g_pGfxManager != NULL)
        g_pGfxManager->GetEffectImage(&image, e.type, e.direction,
                                      ((unsigned int)e.firstFrame + (unsigned int)age) % e.frames);
    info->image = image.image;
    info->palette = image.palette;
    info->kind = 0x80;
    int moved = age < (int)e.moveTicks ? age : (int)e.moveTicks;
    if (e.moveTicks == 0 || moved < 1) {
        info->effectX = (float)e.worldX;
        info->effectY = (float)e.worldY;
    } else {
        info->effectX = (float)((e.toX - e.worldX) * moved / (int)e.moveTicks + e.worldX);
        info->effectY = (float)((e.toY - e.worldY) * moved / (int)e.moveTicks + e.worldY);
    }
    info->effectMode = 0xC0;
}

