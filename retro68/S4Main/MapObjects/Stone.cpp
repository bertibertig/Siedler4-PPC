// S4_Main.exe: CStone (DecoObject.h; file name inferred).

#include "win32.h"
#include "s4_platform.h"
#include "GfxManager.h"
#include "MapObjects/DecoObject.h"

extern CGfxManager *g_pGfxManager;

// 0x00412690: always one entity per type and size.
CStone::CStone(int x, int y, int type, int stage, int id)
    : IDecoObject(x, y, type, id, true), m_nSize((unsigned char)stage)
{
    m_nJob = (unsigned short)g_pGfxManager->GetObjectJob(type);
}

// 0x004129A0: the size is the image's direction.
SGfxObjectInfo *CStone::GetGfxInfo()
{
    if (m_nSize == 0)
        return NULL;
    return Picture(0, m_nSize, 0x10);
}
