// S4_Main.exe: CTree (DecoObject.h; file name inferred).

#include "win32.h"
#include "s4_platform.h"
#include "GfxManager.h"
#include "MapObjects/DecoObject.h"

extern CGfxManager *g_pGfxManager;

// 0x00412B40: stage 3 is a grown tree (the map's trees, pooled); a pooled
// tree starts at a random frame, a planted one grows every 31 ticks.
CTree::CTree(int x, int y, int type, int id, int stage)
    : IDecoObject(x, y, type, id, stage != 0), m_nGrowth(0)
{
    m_nState = 1;
    m_nStage = (unsigned char)stage;
    m_nJob = (unsigned short)(g_pGfxManager->GetObjectJob(type) + m_nStage);
    m_nFrames = (unsigned char)g_pGfxManager->GetJobFrameCount(5, m_nJob, 0);
    m_nLastTick = 0;
    if (!m_bPooled)
        m_nUpdateSlot = RegisterForLogicUpdate(0x1F, (unsigned int)id);
    else
        m_nFrame = (unsigned char)(g_gameLogic.Random() % (m_nFrames ? m_nFrames : 1));
}

CTree::CTree(const CTree &from, int id, int x, int y)
    : IDecoObject(x, y, from.m_nType, id, false), m_nGrowth(0)
{
    m_nState = 1;
    m_nStage = 3;
    m_nJob = (unsigned short)(g_pGfxManager->GetObjectJob(m_nType) + m_nStage);
    m_nFrames = from.m_nFrames;
    m_nFrame = from.m_nFrame;
}

// A planted tree grows a stage every 40 updates of 31 ticks; at stage 3
// it is grown and goes back to the type's pool. A felled one: stage 4 is
// the fall (one update after its picture), 9 the stump, which turns into
// stage 10 after two updates and fades a frame every two more. Not yet:
// the fall's sound 0x60 (0x004F35F0, when the tile is visible).
void CTree::LogicUpdate()
{
    int tile = (int)(m_nPosition >> 16) * g_nMapSize + (int)(m_nPosition & 0xFFFF);

    switch (m_nStage) {
    case 0:
    case 1:
    case 2:
        if (++m_nGrowth > 0x27) {
            m_nGrowth = 0;
            ++m_nStage;
            m_nJob = (unsigned short)(g_pGfxManager->GetObjectJob(m_nType) + m_nStage);
            if (m_nStage == 3) {
                g_pObjectFlags[tile] = 0x71;
                // deletes this tree
                g_landscapeObjects.List((int)(m_nPosition & 0xFFFF), (int)(m_nPosition >> 16), m_nType);
                return;
            }
        }
        break;
    case 4:
        ++m_nStage;
        m_nGrowth = 0;
        m_nFrame = 0;
        m_nJob = (unsigned short)(g_pGfxManager->GetObjectJob(m_nType) + m_nStage);
        m_nFrames = (unsigned char)g_pGfxManager->GetJobFrameCount(5, m_nJob, 0);
        return;
    case 9:
        if (++m_nGrowth > 1) {
            ++m_nStage;
            m_nGrowth = 0;
            m_nFrame = 0;
            m_nFrames = 1;
            m_nJob = (unsigned short)(g_pGfxManager->GetObjectJob(m_nType) + m_nStage);
        }
        break;
    case 10:
        if (++m_nGrowth > 1) {
            m_nGrowth = 0;
            ++m_nFrame;
            if ((int)g_pGfxManager->GetJobFrameCount(5, m_nJob, 0) - 1 < (int)m_nFrame) {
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

void CTree::WorkDone(int)
{
    if (m_nStage == 3)
        g_pObjectFlags[(int)(m_nPosition >> 16) * g_nMapSize + (int)(m_nPosition & 0xFFFF)] = 0;
    ++m_nStage;
    m_nFrame = 0;
    m_nJob = (unsigned short)(g_pGfxManager->GetObjectJob(m_nType) + m_nStage);
    m_nFrames = (unsigned char)g_pGfxManager->GetJobFrameCount(5, m_nJob, 0);
    if (m_nStage == 4)
        m_nUpdateSlot = RegisterForLogicUpdate(m_nFrames - 1, m_nId);
    if (m_nStage == 9)
        m_nUpdateSlot = RegisterForLogicUpdate(0x1F, m_nId);
}

void CTree::TakeResource(int)
{
    WorkDone(1);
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
