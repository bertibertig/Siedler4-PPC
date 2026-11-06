// S4_Main.exe: CInputProcessor (InputProcessor.h; file name inferred).

#include <vector>

#include "win32.h"
#include "s4_platform.h"
#include "MapObjects/MapObjectMgr.h"
#include "MapObjects/Settler/Settler.h"
#include "Main/InputProcessor.h"
#include "GfxManager.h"
#include "GfxEngine/GfxEngine.h"
#include "MapObjects/Building/Building.h"
#include "s4_trace.h"

extern CGfxManager *g_pGfxManager;

int g_nLocalPlayer = 1;

namespace {

enum { kMaxSelected = 100 };

std::vector<unsigned short> gSelection;  // 0x00794C0C

// A queued message 0x1396 (target, flags, ids).
struct SSendMessage {
    unsigned int target;
    unsigned int flags;
    std::vector<unsigned short> ids;
};
std::vector<SSendMessage> gMessages;

// The entity's player (settlers: the owner +0x20 >> 4), -1 without one.
int Player(const IEntity *entity)
{
    if (entity->m_nKind != 1)
        return -1;
    return static_cast<const CSettler *>(entity)->m_nOwner >> 4;
}

// Own and selectable (flags 0x6000).
bool Selectable(const IEntity *entity)
{
    return entity != NULL && Player(entity) == g_nLocalPlayer && (entity->m_nFlags & 0x6000) != 0;
}

// 0x004AEBE0: of the candidates the one whose picture (the job's frame 1,
// direction 0, 0x00586860; zoom 1) covers the clicked tile's point, the
// lowest on the screen first; 0 for none.
int PickByPicture(const std::vector<unsigned short> &candidates, int x, int y)
{
    int px, py, best = 0, bestY = 0;

    IGfxEngine::GetScreenOffsetsByMapIndices(x, y, px, py);
    for (size_t i = 0; i < candidates.size(); ++i) {
        const CSettler *settler = static_cast<const CSettler *>(GetEntity(candidates[i]));
        if (settler->m_nJob == 0)
            continue;
        SGfxGuiImage image;
        g_pGfxManager->GetSettlerImage(&image, settler->m_nOwner & 0xF, settler->m_nJob, 1, 0);
        if (image.image == NULL)
            continue;
        // settler pictures: byte width, height, x and y offset
        int width = image.image[0], height = image.image[1], dx = image.image[2], dy = image.image[3];
        int sx, sy, ty = (int)(settler->m_nPosition >> 16);
        IGfxEngine::GetScreenOffsetsByMapIndices((int)(settler->m_nPosition & 0xFFFF), ty, sx, sy);
        if (sx - dx <= px && px <= sx - dx + width && sy - dy <= py && py <= sy - dy + height && ty > bestY) {
            best = candidates[i];
            bestY = ty;
        }
    }
    return best;
}

// 0x004AED70: the own selectable settler at or near the tile: the
// candidates of the spiral's first 19 tiles by their pictures, else
// within 91 tiles the first own selectable settler (only on the first two
// tiles). Not yet: the buildings (fixed layer, kind 8).
int PickAt(int x, int y)
{
    std::vector<unsigned short> candidates;
    int dx, dy;
    for (int entry = 0; entry <= SpiralLimit(kSpiralSmall) && SpiralOffset(entry, dx, dy); ++entry) {
        int px = x + dx, py = y + dy;
        if ((unsigned int)px >= (unsigned int)g_nMapSize || (unsigned int)py >= (unsigned int)g_nMapSize)
            continue;
        unsigned short id = g_pMovingLayer[py * g_nMapSize + px];
        if (id != 0 && Selectable(GetEntity(id)))
            candidates.push_back(id);
    }
    int id = PickByPicture(candidates, x, y);
    if (id != 0)
        return id;
    for (int entry = 0; entry <= SpiralLimit(kSpiralNear) && SpiralOffset(entry, dx, dy); ++entry) {
        int px = x + dx, py = y + dy;
        if ((unsigned int)px >= (unsigned int)g_nMapSize || (unsigned int)py >= (unsigned int)g_nMapSize)
            continue;
        unsigned short found = g_pMovingLayer[py * g_nMapSize + px];
        if (found != 0 && Selectable(GetEntity(found)))
            return entry < 2 ? found : 0;
    }
    return 0;
}

}  // namespace

void InputClearSelection()
{
    for (size_t i = 0; i < gSelection.size(); ++i) {
        IEntity *entity = GetEntity(gSelection[i]);
        if (entity != NULL)
            entity->m_nFlags &= ~0x600u;
    }
    gSelection.clear();
}

int InputSelectionCount()
{
    return (int)gSelection.size();
}

// 0x004AC6D0. Not yet: adding to a selection of the same group
// (0x004A9790), flag 0x4000 (selected as 0x400), buildings, the GUI's
// update (0x004B0320, message 0x25B).
void InputSelectAt(unsigned int tile, bool add)
{
    int id = PickAt((int)(tile & 0xFFFF), (int)tile >> 16);
    IEntity *entity = id > 0 ? GetEntity((unsigned int)id) : NULL;

    if (entity == NULL) {
        if (!add)
            InputClearSelection();
        return;
    }
    if (!add || (entity->m_nFlags & 0x200) == 0) {
        if (!add)
            InputClearSelection();
        if (gSelection.size() < kMaxSelected) {
            gSelection.push_back((unsigned short)id);
            entity->m_nFlags |= 0x200;
        }
    }
}

// 0x004AC9C0: the rectangle in screen pixels. Port: the own selectable
// settlers whose tile point is inside it (the original keeps the
// rectangle, +0x3C-+0x48, and where it collects the settlers is not
// identified yet). Not yet: the GUI's update (message 0x259).
void InputSelectBox(int x0, int y0, int x1, int y1, bool add)
{
    if (x0 > x1) {
        int swap = x0;
        x0 = x1;
        x1 = swap;
    }
    if (y0 > y1) {
        int swap = y0;
        y0 = y1;
        y1 = swap;
    }
    if (!add)
        InputClearSelection();
    for (int tile = 0; tile < g_nMapSize * g_nMapSize; ++tile) {
        unsigned short id = g_pMovingLayer[tile];
        if (id == 0)
            continue;
        IEntity *entity = GetEntity(id);
        if (!Selectable(entity) || (entity->m_nFlags & 0x2000) == 0 || (entity->m_nFlags & 0x200) != 0)
            continue;
        int sx, sy;
        if (IGfxEngine::GetScreenOffsetsByMapIndices(tile % g_nMapSize, tile / g_nMapSize, sx, sy) == 0 ||
            sx < x0 || sx > x1 || sy < y0 || sy > y1)
            continue;
        if (gSelection.size() >= kMaxSelected)
            return;
        gSelection.push_back(id);
        entity->m_nFlags |= 0x200;
    }
}

// 0x004AE010. Not yet: a selected building (0x004AF560), flag 0x4000,
// the order's sound (0x004F3640).
void InputSendSelection(unsigned int tile, unsigned int eventFlags)
{
    unsigned int flags = ((((eventFlags >> 1) & 4) | (eventFlags & 0x10)) >> 1 | (eventFlags & 4)) >> 1;

    if ((int)tile < 0) {
        flags = 8;
    } else {
        if (tile == 0)
            return;
        if ((tile >> 16) >= (unsigned int)g_nMapSize || (tile & 0xFFFF) >= (unsigned int)g_nMapSize)
            return;
    }
    if (gSelection.empty())
        return;
    SSendMessage message;
    message.target = tile;
    message.flags = flags;
    message.ids.assign(gSelection.begin(), gSelection.begin() + (gSelection.size() < kMaxSelected
                                                                    ? gSelection.size()
                                                                    : (size_t)kMaxSelected));
    gMessages.push_back(message);
}

// CNetInputProcessor 0x004B7BB0, message 0x1396: CMapObjectMgr's
// SendSettlers (vtable 0x005CC298 +0x28).
void InputRunMessages()
{
    for (size_t i = 0; i < gMessages.size(); ++i) {
        const SSendMessage &message = gMessages[i];
        SendSettlers((int)message.ids.size(), &message.ids[0], (int)(message.target & 0xFFFF),
                     (int)message.target >> 16, message.flags);
    }
    gMessages.clear();
}

namespace {

enum { kNetBuild = 0x13A1 };

// 0x00579DE0: the network engine sends the queued messages on the ticks
// with tick & 0x0066480C (1) clear, before that tick's Logic::Update; each
// player runs them the tick after. A message sent at tick s runs at the
// first even tick after s, plus one (598 -> 601, 629 -> 631).
unsigned int NetRunTick(unsigned int sent)
{
    return ((sent + 2) & ~1u) + 1;
}

struct SNetMessage {
    unsigned int message, owner, wParam, lParam;
    unsigned int tick;                 // 0: not sent yet
};
std::vector<SNetMessage> gNetMessages;

// 0x004B7BB0, so far message 5025: 0x00427610(x, y, player, type, 1).
void ProcessNetMessage(const SNetMessage &message)
{
    S4TRACE("CNetInputProcessor::Process(): msg %u, owner %u, wparam 0x%08x, lparam 0x%08x",
            message.message, message.owner, message.wParam, message.lParam);
    switch (message.message) {
    case kNetBuild:
        PlaceBuilding((int)(message.lParam & 0xFFFF), (int)message.lParam >> 16, (int)message.owner,
                      (int)message.wParam, 1);
        break;
    default:
        S4Log("unported: network message %u (0x004B7BB0)", message.message);
        break;
    }
}

}  // namespace

void InputSendNetMessage(unsigned int message, unsigned int wParam, unsigned int lParam)
{
    SNetMessage entry = {message, (unsigned int)g_nLocalPlayer, wParam, lParam, 0};

    gNetMessages.push_back(entry);
}

// The tick's network part of Logic::Update: messages due now run, new ones
// go out.
void InputRunNetMessages(unsigned int tick)
{
    for (size_t i = 0; i < gNetMessages.size();) {
        SNetMessage message = gNetMessages[i];

        if (message.tick != 0 && NetRunTick(message.tick) <= tick) {
            gNetMessages.erase(gNetMessages.begin() + (long)i);
            ProcessNetMessage(message);
            continue;
        }
        ++i;
    }
    for (size_t i = 0; i < gNetMessages.size(); ++i)
        if (gNetMessages[i].tick == 0) {
            gNetMessages[i].tick = tick;
            S4TRACE("INetworkEngine::SendNetMessage(): msg %u, owner %u, wparam 0x%08x, wparam 0x%08x.",
                    gNetMessages[i].message, gNetMessages[i].owner, gNetMessages[i].wParam,
                    gNetMessages[i].lParam);
        }
}

void InputShutdown()
{
    gSelection.clear();
    gMessages.clear();
    gNetMessages.clear();
}

// The autotest's "net MESSAGE WPARAM LPARAM".
extern "C" void S4SendNetMessage(unsigned int message, unsigned int wParam, unsigned int lParam)
{
    InputSendNetMessage(message, wParam, lParam);
}
