// S4_Main.exe: CSettler (Settler.h; file name inferred).

#include "win32.h"
#include "s4_platform.h"
#include "CGameType.h"
#include "GfxManager.h"
#include "MapObjects/Settler/Settler.h"

extern CGfxManager *g_pGfxManager;

int PlayerTribe(int player)
{
    if (g_pGameSettings == NULL || player < 1 || player > kSettingsPlayers)
        return 0;
    int tribe = g_pGameSettings->m_nTribe[player - 1];
    return tribe >= 0 && tribe < 5 ? tribe : 0;
}

int PlayerColour(int player)
{
    return player >= 1 && player <= 9 ? player - 1 : 0;
}

// 0x00453180, the settler's state without its role: the direction is
// random; the picture is the type's first job (0x00585FC0; the role sets
// the job in the original).
CSettler::CSettler(int x, int y, int type, int player, int id)
    : IEntity(id), m_nOwner(0), m_nFrame(0), m_nJob(0), m_nDirection(0), m_nProgress(0)
{
    m_nPosition = (unsigned int)(y << 16 | x);
    m_nKind = 1;
    m_nType = (unsigned short)type;
    m_nDirection = (unsigned char)(g_gameLogic.Random() % 6);
    m_nOwner = (unsigned char)(player << 4 | PlayerTribe(player));
    m_nFlags = (m_nFlags & 0xFFFFD7FF) | 0x2001100;
    g_pMovingLayer[y * g_nMapSize + x] = (unsigned short)id;
    m_nJob = (unsigned short)g_pGfxManager->GetSettlerFirstJob(m_nOwner & 0xF, type);
    m_fInsideX = m_fInsideY = 0.0f;
}

// 0x004544B0. Not yet: the role's update before (0x00458CE0).
void CSettler::GetInsideGfxInfo(SGfxObjectPart *part)
{
    if ((m_nFlags & 0x100) == 0)
        return;
    SGfxGuiImage image;
    g_pGfxManager->GetSettlerFrame(&image, m_nOwner & 0xF, m_nJob, m_nFrame, (signed char)m_nDirection);
    part->image = image.image;
    part->palette = image.palette;
    // ftol: toward zero
    part->x = (int)m_fInsideX;
    part->y = (int)m_fInsideY;
}

// 0x004540A0, the common branch.
SGfxObjectInfo *CSettler::GetGfxInfo()
{
    if ((m_nFlags & 0x4000000) != 0 || !Shown())
        return NULL;
    SGfxGuiImage image;
    g_pGfxManager->GetSettlerImage(&image, m_nOwner & 0xF, m_nJob, m_nFrame, (signed char)m_nDirection);
    g_gfxInfo.image = image.image;
    g_gfxInfo.palette = image.palette;
    g_gfxInfo.direction = (m_nFlags & 0x800) ? 0xFF : m_nDirection;
    g_gfxInfo.icon[2] = 0;
    g_gfxInfo.progress = m_nProgress;
    g_gfxInfo.colour = (unsigned char)PlayerColour(m_nOwner >> 4);
    g_gfxInfo.visible = Shown();
    g_gfxInfo.kind = m_nKind;
    return &g_gfxInfo;
}
