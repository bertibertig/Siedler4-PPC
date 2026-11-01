// S4_Main.exe: CTree (DecoObject.h; file name inferred).

#include "win32.h"
#include "s4_platform.h"
#include "GfxManager.h"
#include "MapObjects/DecoObject.h"

extern CGfxManager *g_pGfxManager;

// 0x00412B40: stage 3 is a grown tree (the map's trees, pooled); a pooled
// tree starts at a random frame. Not yet: the growth timer of the others
// (0x00470C70, event 0x1F).
CTree::CTree(int x, int y, int type, int id, int stage)
    : IDecoObject(x, y, type, id, stage != 0)
{
    m_nState = 1;
    m_nStage = (unsigned char)stage;
    m_nJob = (unsigned short)(g_pGfxManager->GetObjectJob(type) + m_nStage);
    m_nFrames = (unsigned char)g_pGfxManager->GetJobFrameCount(5, m_nJob, 0);
    m_nLastTick = 0;
    if (m_bPooled)
        m_nFrame = (unsigned char)(g_gameLogic.Random() % (m_nFrames ? m_nFrames : 1));
}

// 0x00412F20: one frame per tick but at stage 10.
SGfxObjectInfo *CTree::GetGfxInfo()
{
    unsigned int passed = g_gameLogic.tick - m_nLastTick;

    m_nLastTick = g_gameLogic.tick;
    if (passed != 0 && m_nStage != 10 && m_nFrames != 0)
        m_nFrame = (unsigned char)((m_nFrame + passed) % m_nFrames);
    return Picture(m_nFrame, 1, m_nStage == 3 ? m_nKind : 0x10);
}
