// S4_Main.exe: CPile and CPileMgr (Pile.h; Pile.cpp inferred,
// MapObjects\Pile\PileMgr.cpp from an assert string).

#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "GfxManager.h"
#include "MapObjects/Pile/Pile.h"

extern CGfxManager *g_pGfxManager;

namespace {

int gPiles;                            // CPileMgr +0x18: at most 20000

}  // namespace

// 0x00419AD0
CPile::CPile(int x, int y, int good, int count, int kind, int id)
    : IEntity(id), m_nGood((unsigned char)good), m_nCount((unsigned char)count), m_nFrame(0),
      m_nPileKind((unsigned char)kind)
{
    m_nKind = 0x10;
    m_nFlags = (m_nFlags & 0xDFFFFFFF) | 0x1100;
    m_nPosition = (unsigned int)(y << 16 | x);
    SetFixedTile(y * g_nMapSize + x, (unsigned short)id);
    // the role's +0x24: 0x004194D0 for kind 3 (the map's piles, they wait
    // for the economy), the other kinds wait for a carrier
    if (m_nPileKind == 3)
        m_nUpdateSlot = RegisterForLogicUpdate(0x1F, m_nId);
}

void CPile::LogicUpdate()
{
    if (m_nPileKind == 3)
        m_nUpdateSlot = RegisterForLogicUpdate(0x1F, m_nId);
}

// 0x0041A230
SGfxObjectInfo *CPile::GetGfxInfo()
{
    memset(&g_gfxInfo, 0, sizeof(g_gfxInfo));
    if (m_nGood != 0 && m_nGood < 0x2B && m_nCount != 0) {
        SGfxGuiImage image;

        g_pGfxManager->GetPileImage(&image, m_nGood, m_nCount, m_nFrame);
        g_gfxInfo.image = image.image;
        g_gfxInfo.palette = image.palette;
        g_gfxInfo.kind = m_nKind;
        g_gfxInfo.visible = Shown();
    }
    return &g_gfxInfo;
}

// 0x0041B1D0
int AddPile(int x, int y, int good, int count, int kind)
{
    if (gPiles >= 20000)
        return 0;
    ++gPiles;
    int id = GetFreeSlot();
    if (id <= 0)
        return 0;
    new CPile(x, y, good, count, kind, id);
    return id;
}

// 0x0041B6F0: count of good on the tiles nearest (x, y): entry k of the
// spiral tops up a pile of the same good (kind 3) there to 8, entry
// k - 50 takes a new pile with the rest (blocking & 0x39 clear, no
// object or settler there); k up to 9999. Not yet: the territory's tribe
// changing the good (0x0041B9D0) and the new pile's territory check
// (0x009040FC), the goods reserved on a pile (+0x47).
void AddPilesAround(int x, int y, int good, int count)
{
    for (int k = 0; count != 0 && k <= 9999; ++k) {
        int dx, dy;

        if (SpiralOffset(k, dx, dy)) {
            unsigned int tx = (unsigned int)(x + dx), ty = (unsigned int)(y + dy);

            if (tx < (unsigned int)g_nMapSize && ty < (unsigned int)g_nMapSize) {
                IEntity *entity = GetEntity(g_pFixedLayer[ty * g_nMapSize + tx]);

                if (entity != NULL && entity->m_nKind == 0x10) {
                    CPile *pile = static_cast<CPile *>(entity);

                    if (pile->m_nGood == good && pile->m_nPileKind == 3 && pile->m_nCount < 8) {
                        // 0x0041A500
                        int added = 8 - pile->m_nCount < count ? 8 - pile->m_nCount : count;

                        pile->m_nCount = (unsigned char)(pile->m_nCount + added);
                        count -= added;
                    }
                }
            }
        }
        if (count != 0 && k >= 50 && SpiralOffset(k - 50, dx, dy)) {
            unsigned int tx = (unsigned int)(x + dx), ty = (unsigned int)(y + dy);

            if (tx < (unsigned int)g_nMapSize && ty < (unsigned int)g_nMapSize) {
                int tile = (int)ty * g_nMapSize + (int)tx;

                if ((g_pBlocking[tile] & 0x39) == 0 && g_pFixedLayer[tile] == 0 && g_pMovingLayer[tile] == 0) {
                    AddPile((int)tx, (int)ty, good, count, 3);
                    count = 0;
                }
            }
        }
    }
}

// 0x0041B940
void LoadPiles(const unsigned char *chunk, unsigned int size)
{
    gPiles = 0;
    for (unsigned int at = 0; chunk != NULL && at + 8 <= size; at += 8) {
        int x = S4ReadLE16(chunk + at), y = S4ReadLE16(chunk + at + 2);

        if (x < g_nMapSize && y < g_nMapSize)
            AddPile(x, y, chunk[at + 4], chunk[at + 5], (chunk[at + 6] == 0xFE) + 2);
    }
}
