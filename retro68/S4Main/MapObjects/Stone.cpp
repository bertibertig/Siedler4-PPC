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

CStone::CStone(const CStone &from, int id, int x, int y)
    : IDecoObject(x, y, from.m_nType, id, false), m_nSize(from.m_nSize)
{
    m_nJob = (unsigned short)g_pGfxManager->GetObjectJob(m_nType);
}

CStone::~CStone()
{
    if (!m_bPooled)
        g_pObjectFlags[(int)(m_nPosition >> 16) * g_nMapSize + (int)(m_nPosition & 0xFFFF)] = 0;
}

void CStone::TakeResource(int)
{
    int x = (int)(m_nPosition & 0xFFFF), y = (int)(m_nPosition >> 16);
    int tile = y * g_nMapSize + x;
    unsigned char high = (unsigned char)(g_pObjectFlags[tile] & 0xF0);

    if (--m_nSize != 0) {
        g_pObjectFlags[tile] = (unsigned char)(m_nSize | high);
        // this entity is deleted on the way
        g_landscapeObjects.List(x, y, m_nType, m_nSize);
        return;
    }
    g_landscapeObjects.Remove(m_nId);
}

// 0x004129A0: the size is the image's direction.
SGfxObjectInfo *CStone::GetGfxInfo()
{
    if (m_nSize == 0)
        return NULL;
    return Picture(0, m_nSize, 0x10);
}
