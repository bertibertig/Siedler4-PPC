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
    // 0x00401C40
    g_pFixedLayer[y * g_nMapSize + x] = (unsigned short)id;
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
