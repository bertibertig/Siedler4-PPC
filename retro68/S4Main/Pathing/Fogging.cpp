// S4_Main.exe: CFogging, the fog of war (Fogging.h). Not yet: the saved
// game's chunk 0x87 (0x0051B750/0x0051B8D0), the explored-map check
// (0x0051A430/0x0051A450/0x0051A470/0x0051A4C0) and the allies' shared
// sight (0x00807700).

#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "Main/InputProcessor.h"
#include "MapObjects/MapObjectMgr.h"
#include "MapObjects/Building/Building.h"
#include "MapObjects/Settler/Settler.h"
#include "Pathing/Fogging.h"
#include "Pathing/Tiling.h"

extern IGfxEngine *g_pGfxEngine;

CFogging *g_pFogging;

namespace {

// An entity's player (+0x20 >> 4).
int EntityPlayer(IEntity *entity)
{
    switch (entity->m_nKind) {
    case 1:
        return static_cast<CSettler *>(entity)->m_nOwner >> 4;
    case 8:
        return static_cast<CBuilding *>(entity)->m_nOwner >> 4;
    }
    return 0;
}

// The players whose sight the local player shares (0x00807700, the allies
// of each player). Port: no alliances yet, the player alone.
unsigned int Allies(int player)
{
    return (1u << player) >> 1;
}

}  // namespace

// 0x0051A2A0
CFogging::CFogging()
    : m_bLoaded(false), m_pLandscape(NULL), m_pLevels(NULL), m_nState(0), m_nStep(0), m_nEntity(0),
      m_nFade(0), m_nFirstRow(0), m_nLastRow(0), m_bNoFog(false), m_bNoFogRound(false), m_nNoFogRounds(0),
      m_bOwnOnly(false), m_bOwnOnlyNext(false), m_bOwnOnlyChanged(false), m_nSize(0)
{
}

CFogging::~CFogging()
{
    Clear();
}

// 0x0051AD30
void CFogging::Init(T_GFX_MAP_ELEMENT *landscape, int size)
{
    Clear();
    m_pLandscape = landscape;
    m_nSize = size;
    m_pLevels = new unsigned char[size * size];
    memset(m_pLevels, 0, (size_t)(size * size));
    m_bNoFog = m_bNoFogRound = false;
}

// 0x0051AD90
void CFogging::Clear()
{
    m_bLoaded = false;
    m_pLandscape = NULL;
    delete[] m_pLevels;
    m_pLevels = NULL;
    m_nState = m_nStep = 0;
    m_nSize = 0;
    m_bOwnOnly = m_bOwnOnlyNext = m_bOwnOnlyChanged = false;
    m_sights.clear();
}

unsigned int CFogging::PlayerMask() const
{
    return m_bOwnOnly ? (1u << g_nLocalPlayer) >> 1 : Allies(g_nLocalPlayer);
}

// 0x0051ADE0: all tiles never seen (7), then in the 16x16 blocks with
// land of the local player (or allies) its tiles 0; around the land the
// six neighbours 1 and the spiral entries 7 to 0x0066E5D6 (word 9, ring
// 6) at most their ring.
void CFogging::ResetLevels()
{
    unsigned int mask = PlayerMask();
    int blocks = m_nSize >> 4;

    memset(m_pLevels, 7, (size_t)(m_nSize * m_nSize));
    if (g_pTiling == NULL)
        return;
    for (int by = 0; by < blocks; ++by) {
        for (int bx = 0; bx < blocks; ++bx) {
            if ((g_pTiling->BlockOwners(bx, by) & mask) == 0)
                continue;
            for (int y = by * 16; y < by * 16 + 16; ++y) {
                for (int x = bx * 16; x < bx * 16 + 16; ++x) {
                    if ((mask & (1u << g_pTiling->Owner(x, y)) >> 1) != 0)
                        m_pLevels[y * m_nSize + x] = 0;
                }
            }
        }
    }
    int last = SpiralLimit(9);
    for (int by = 0; by < blocks; ++by) {
        for (int bx = 0; bx < blocks; ++bx) {
            if (g_pTiling->BlockOwners(bx, by) == 0)
                continue;
            for (int y = by * 16; y < by * 16 + 16; ++y) {
                for (int x = bx * 16; x < bx * 16 + 16; ++x) {
                    int tile = y * m_nSize + x;
                    bool changed = false;

                    if (m_pLevels[tile] != 0)
                        continue;
                    for (int direction = 0; direction < 6; ++direction) {
                        unsigned int next = (unsigned int)(tile + DirectionIndexStep(direction));

                        if (next < (unsigned int)(m_nSize * m_nSize) && m_pLevels[next] > 1) {
                            m_pLevels[next] = 1;
                            changed = true;
                        }
                    }
                    if (!changed || last <= 6)
                        continue;
                    for (int entry = 7; entry <= last; ++entry) {
                        int dx, dy;

                        if (!SpiralOffset(entry, dx, dy))
                            break;
                        unsigned int tx = (unsigned int)(x + dx), ty = (unsigned int)(y + dy);
                        if (tx >= (unsigned int)m_nSize || ty >= (unsigned int)m_nSize)
                            continue;
                        unsigned char &level = m_pLevels[ty * (unsigned int)m_nSize + tx];
                        unsigned char ring = (unsigned char)SpiralRing(entry);
                        if (ring < level)
                            level = ring;
                    }
                }
            }
        }
    }
}

// 0x0051A6E0: the kept levels of the spiral entries 1 to 0x0066E5D6 around
// (x, y) at most their ring.
void CFogging::Surround(int x, int y)
{
    int last = SpiralLimit(9);

    for (int entry = 1; entry <= last; ++entry) {
        int dx, dy;

        if (!SpiralOffset(entry, dx, dy))
            break;
        unsigned int tx = (unsigned int)(x + dx), ty = (unsigned int)(y + dy);
        if (tx >= (unsigned int)m_nSize || ty >= (unsigned int)m_nSize)
            continue;
        unsigned char &level = m_pLevels[ty * (unsigned int)m_nSize + tx];
        unsigned char ring = (unsigned char)SpiralRing(entry);
        if (ring < (level & 7))
            level = (unsigned char)((level & 0x38) | ring);
    }
}

// 0x0051B4C0
void CFogging::OwnerChanged(int x, int y, int player)
{
    if (m_pLevels == NULL || (unsigned int)x >= (unsigned int)m_nSize || (unsigned int)y >= (unsigned int)m_nSize)
        return;
    unsigned char &level = m_pLevels[y * m_nSize + x];

    if ((PlayerMask() & (1u << player) >> 1) != 0) {
        if ((level & 7) != 0) {
            level &= 0x38;
            Surround(x, y);
        }
        return;
    }
    if ((level & 7) >= 3)
        return;
    level = (unsigned char)((level & 0x38) | 3);
    // Entry 0 and its 18 neighbours: 1 or 2 next to a seen tile (the
    // first entry 1-18 with level 0 gives its ring), else 3.
    int last = SpiralLimit(1);
    for (int entry = 0; entry <= last; ++entry) {
        int dx, dy;

        if (!SpiralOffset(entry, dx, dy))
            break;
        unsigned int tx = (unsigned int)(x + dx), ty = (unsigned int)(y + dy);
        if (tx >= (unsigned int)m_nSize || ty >= (unsigned int)m_nSize)
            continue;
        unsigned char &near = m_pLevels[ty * (unsigned int)m_nSize + tx];
        if ((near & 7) == 0)
            continue;
        unsigned char ring = 3;
        for (int k = 1; k <= last; ++k) {
            int kx, ky;

            if (!SpiralOffset(k, kx, ky))
                break;
            unsigned int sx = tx + (unsigned int)kx, sy = ty + (unsigned int)ky;
            if (sx < (unsigned int)m_nSize && sy < (unsigned int)m_nSize &&
                (m_pLevels[sy * (unsigned int)m_nSize + sx] & 7) == 0) {
                ring = (unsigned char)SpiralRing(k);
                break;
            }
        }
        near = (unsigned char)((near & 0x38) | ring);
    }
}

// 0x0051A760: the kept levels as this round's.
void CFogging::CopyLevels(int firstRow, int endRow)
{
    for (int i = m_nSize * firstRow; i < m_nSize * endRow; ++i)
        m_pLevels[i] = (unsigned char)((m_pLevels[i] & 7) | (m_pLevels[i] << 3));
}

// 0x0051A7A0: this round's levels 0 (no fog).
void CFogging::ClearSight(int firstRow, int endRow)
{
    for (int i = m_nSize * firstRow; i < m_nSize * endRow; ++i)
        m_pLevels[i] &= 0xC7;
}

// 0x0051A7D0: the tiles within radius rings of (x, y) seen (level 0),
// then six rings with levels 1-6.
void CFogging::See(int x, int y, int radius)
{
    unsigned int size = (unsigned int)m_nSize;
    int count = SpiralLimit(2 * radius - 3) + 1, dx, dy;

    for (int entry = 0; entry < count && SpiralOffset(entry, dx, dy); ++entry) {
        unsigned int tx = (unsigned int)(x + dx), ty = (unsigned int)(y + dy);

        if (ty < size && tx < size) {
            unsigned char &level = m_pLevels[size * ty + tx];

            if ((level & 0x38) != 0)
                level &= 0xC7;
        }
    }
    unsigned char fade = 0;
    for (int ring = radius + 1; ring <= radius + 6; ++ring) {
        int first = SpiralLimit(2 * ring - 5), last = SpiralLimit(2 * ring - 3);

        fade += 8;
        for (int entry = first; entry <= last && SpiralOffset(entry, dx, dy); ++entry) {
            unsigned int tx = (unsigned int)(x + dx), ty = (unsigned int)(y + dy);

            if (ty < size && tx < size) {
                unsigned char &level = m_pLevels[size * ty + tx];

                if (fade < (level & 0x38))
                    level = (unsigned char)((level & 0xC7) | fade);
            }
        }
    }
}

// 0x0051A920: the sight of 1/32 of the entities (phase 0-31): the local
// player's (and allies') settlers, vehicles and military buildings, and
// every player's buildings of types 0x32/0x33 with flag 0x200000.
void CFogging::SeeEntities(int phase)
{
    if (phase < 1)
        m_nEntity = 0;
    unsigned int mask = PlayerMask();
    int highest = HighestEntityId();
    int end = ((highest + 0x1F) >> 5) * (phase + 1);

    if (end > highest)
        end = highest;
    if (end < m_nEntity) {
        m_nEntity = end + 1;
        return;
    }
    for (int slot = m_nEntity; slot <= end; ++slot) {
        IEntity *entity = GetEntity((unsigned int)slot);
        int radius = 0;
        bool anywhere = false;

        if (entity == NULL)
            continue;
        unsigned int flags = entity->m_nFlags;
        if (entity->m_nKind == 8 && (entity->m_nType == 0x32 || entity->m_nType == 0x33)) {
            if ((flags & 0x200000) == 0)
                continue;
            radius = 0x19;
            anywhere = true;
        } else {
            if ((mask & ((1u << EntityPlayer(entity)) >> 1)) == 0 || (flags & 0x2000000) == 0)
                continue;
            switch (entity->m_nKind) {
            case 1:
                if ((flags & 0xF) != 0 && (flags & 0x8000) == 0)
                    radius = entity->m_nType == 0x30 ? 0x19 : 0xF;
                break;
            case 2:
                radius = 0x19;
                break;
            case 4:
                radius = 0x14;
                break;
            case 8: {
                IBuildingRole *role = static_cast<CBuilding *>(entity)->m_pRole;
                bool flag = role != NULL && role->FlagShown();

                switch (entity->m_nType) {
                case 0x1F: case 0x20: radius = 0x14; break;
                case 0x2D: radius = 0x2D; break;
                case 0x2E: radius = flag ? 0x23 : 0; break;
                case 0x2F: radius = flag ? 0x28 : 0; break;
                case 0x30: radius = flag ? 0x2D : 0; break;
                }
                break;
            }
            }
        }
        if (radius == 0)
            continue;
        int x = (int)(entity->m_nPosition & 0xFFFF), y = (int)entity->m_nPosition >> 16;
        if (anywhere || (x > 1 && y > 1))
            See(x, y, radius);
    }
    m_nEntity = end + 1;
}

// 0x0051AB30 (MMX, 8 tiles at once): this round's levels into the
// landscape. Per tile: the kept level becomes this round's start again,
// bits 6-7 count the rounds without change (up to 3); a tile seen once
// stays at most at level 3. The landscape's new level becomes its old
// one. Rows whose shown levels changed widen m_nFirstRow/m_nLastRow.
void CFogging::UpdateRows(int firstRow, int endRow)
{
    int groups = m_nSize >> 3;

    for (int row = firstRow; row < endRow; ++row) {
        bool same = true;
        unsigned char *levels = m_pLevels + row * m_nSize;
        unsigned char *light = &m_pLandscape[row * m_nSize].light;

        for (int group = 0; group < groups; ++group, levels += 8, light += 8 * sizeof(T_GFX_MAP_ELEMENT)) {
            unsigned char seen[8];
            bool stable = true;

            for (int i = 0; i < 8; ++i) {
                unsigned char level = levels[i], kept = level & 7, rounds = 0;

                seen[i] = level & 0x38;
                if ((kept << 3) == seen[i]) {
                    unsigned int sum = level + 0x40u;
                    rounds = (unsigned char)((sum > 0xFF ? 0xFF : sum) & 0xC0);
                }
                if (rounds != 0xC0)
                    stable = false;
                levels[i] = (unsigned char)(rounds | kept | kept << 3);
            }
            if (stable)
                continue;
            for (int i = 0; i < 8; ++i) {
                unsigned char &shown = light[i * sizeof(T_GFX_MAP_ELEMENT)];
                unsigned char now = shown & 0x38;
                unsigned char limit = now == 0x38 ? 0x38 : (now > 0x18 ? now : 0x18);
                unsigned char level = seen[i] < limit ? seen[i] : limit;

                if (level != now)
                    same = false;
                shown = (unsigned char)(level | (shown & 0xC0) | now >> 3);
            }
        }
        if (!same) {
            if (row < m_nFirstRow)
                m_nFirstRow = row;
            m_nLastRow = row;
        }
    }
}

// 0x0051ACD0: this round's levels shown at once (old = new).
void CFogging::ShowLevels()
{
    for (int i = 0; i < m_nSize * m_nSize; ++i) {
        unsigned char level = m_pLevels[i];

        m_pLevels[i] = (unsigned char)((level & 7) | (level << 3));
        m_pLandscape[i].light = (unsigned char)((m_pLandscape[i].light & 0xC0) | (level & 0x38) >> 3 | (level & 0x38));
    }
}

// 0x0051A6A0: the rows of step of steps.
void CFogging::Rows(int step, int steps, int &first, int &end) const
{
    unsigned int rows = (unsigned int)m_nSize / (unsigned int)steps;

    first = (int)(rows * (unsigned int)step);
    end = first + (int)rows;
    if (end > m_nSize)
        end = m_nSize;
}

// 0x0051B080
void CFogging::Reset()
{
    if (m_pLevels == NULL)
        return;
    ResetLevels();
    CopyLevels(0, m_nSize);
    for (int phase = 0; phase < 0x20; ++phase)
        SeeEntities(phase);
    if (!m_bLoaded)
        ShowLevels();
    m_bLoaded = false;
    if (g_pGfxEngine != NULL)
        g_pGfxEngine->SetFoggingFadingStep(0);
    m_nState = 1;
    m_nStep = 0;
    m_nFade = 0;
    m_bNoFog = false;
    m_bNoFogRound = m_bNoFog;
    m_nNoFogRounds = 0;
}

// 0x0051B130
void CFogging::Tick(unsigned int tick)
{
    if (m_pLevels == NULL)
        return;
    // With no fog only the first two rounds show everything.
    bool update = !m_bNoFogRound || m_nNoFogRounds == 1 || m_nNoFogRounds == 2;
    int first, end;

    if (m_nState == 2) {
        if (update) {
            Rows(m_nStep, 8, first, end);
            UpdateRows(first, end);
            if (g_pGfxEngine != NULL)
                g_pGfxEngine->SetFoggingUpdateMode(end);
        }
        if (++m_nStep < 8)
            return;
        if (m_bOwnOnlyChanged) {
            m_bOwnOnlyChanged = false;
            m_bOwnOnly = m_bOwnOnlyNext;
            ResetLevels();
            CopyLevels(0, m_nSize);
        }
        if (g_pGfxEngine != NULL) {
            if (m_nLastRow < 0)
                g_pGfxEngine->SetFoggingRange(0, -1);
            else
                g_pGfxEngine->SetFoggingRange(m_nFirstRow, m_nLastRow);
        }
        m_nState = 1;
        m_nStep = 0;
        m_nFade = 0;
        m_bNoFogRound = m_bNoFog;
        m_nNoFogRounds = m_bNoFogRound ? m_nNoFogRounds + 1 : 0;
        return;
    }
    if (m_nState != 1)
        return;
    if (update && m_nFade < 15) {
        ++m_nFade;
        if (g_pGfxEngine != NULL)
            g_pGfxEngine->SetFoggingFadingStep(m_nFade);
    }
    if (!m_bNoFogRound) {
        SeeEntities(m_nStep);
    } else if (m_nNoFogRounds == 1 || m_nNoFogRounds == 2) {
        Rows(m_nStep, 0x20, first, end);
        ClearSight(first, end);
    }
    if (++m_nStep > 0x1F) {
        m_nState = 2;
        m_nStep = 0;
        m_nFirstRow = 0x4000;
        m_nLastRow = -1;
    }
    if (!m_sights.empty()) {
        for (std::list<SSight>::const_iterator at = m_sights.begin(); at != m_sights.end(); ++at)
            See(at->x, at->y, 0x23);
        if (m_sights.front().until <= tick)
            m_sights.pop_front();
    }
}

// 0x0051A650
void CFogging::SetAll(bool visible)
{
    unsigned char level = visible ? 0 : 7;

    for (int i = 0; i < m_nSize * m_nSize; ++i)
        m_pLandscape[i].light = (unsigned char)((m_pLandscape[i].light & 0xC0) | level << 3 | level);
}

// 0x0051B630: the level shown (the old one while it fades, or above the
// rows being computed).
bool CFogging::IsVisible(int x, int y) const
{
    if (m_pLandscape == NULL || (unsigned int)x >= (unsigned int)m_nSize || (unsigned int)y >= (unsigned int)m_nSize)
        return false;
    unsigned char light = m_pLandscape[m_nSize * y + x].light;
    int old = light & 7, now = light >> 3 & 7;

    if (m_nState == 1) {
        if (m_nFade < 15)
            return old < 3;
        return now < 3;
    }
    if (m_nState == 2) {
        if (y <= m_nLastRow)
            return old < 3;
        return now < 3;
    }
    return true;
}

// 0x0051A3F0
void CFogging::SetOwnSightOnly(bool own)
{
    if (m_bOwnOnlyNext != own) {
        m_bOwnOnlyNext = own;
        m_bOwnOnlyChanged = true;
    }
}

// 0x0051B6C0
void CFogging::AddSight(int x, int y, unsigned int until, int player)
{
    if (((1u << player) >> 1 & Allies(g_nLocalPlayer)) != 0) {
        SSight sight = {x, y, until, player};

        m_sights.push_back(sight);
    }
}
