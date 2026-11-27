// S4_Main.exe: CInputProcessor (InputProcessor.h; file name inferred).

#include <algorithm>
#include <vector>

#include "win32.h"
#include "s4_platform.h"
#include "MapObjects/MapObjectMgr.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Vehicle/Vehicle.h"
#include "Main/InputProcessor.h"
#include "Economy/EcoSector.h"
#include "GfxManager.h"
#include "GfxEngine/GfxEngine.h"
#include "MapObjects/Building/Building.h"
#include "s4_trace.h"
#include "EventEngine/EventEngine.h"
#include "Main/GameState.h"
#include "S4Main.h"
#include "Pathing/Tiling.h"
#include "MapObjects/Settler/Settler.h"

extern CGfxManager *g_pGfxManager;

int g_nLocalPlayer = 1;

namespace {

enum { kMaxSelected = 100 };

std::vector<unsigned short> gSelection;  // 0x00794C0C

enum {
    kNetDemolish = 0x138A, kNetSendSettlers = 0x1396, kNetBuild = 0x13A1, kNetSmithOrder = 0x13A9, kNetStore = 0x13B4,
    kNetSpecialists = 0x13AF, kNetVehicleOrder = 0x13B0, kNetWorkers = 0x13A3,
    kNetFoundVillage = 0x1393, kNetMorphCart = 0x1394
};

// The state machine's state (+0x50; the transitions 0x004A99F0) and the
// building type being placed (+0x10).
int gState;
int gPlaceType;

// The entity's player (settlers, vehicles and buildings: the owner +0x20
// >> 4), -1 without one.
int Player(const IEntity *entity)
{
    if (entity->m_nKind == 1)
        return static_cast<const CSettler *>(entity)->m_nOwner >> 4;
    if (entity->m_nKind == 2 || entity->m_nKind == 4)
        return static_cast<const CVehicle *>(entity)->m_nOwner >> 4;
    if (entity->m_nKind == 8)
        return static_cast<const CBuilding *>(entity)->m_nOwner >> 4;
    return -1;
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
// within 91 tiles the first own selectable entity or building of the
// moving layer (a settler only on the first two tiles), or an own building
// of the fixed layer where the moving layer is empty.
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
        if (found == 0) {
            found = g_pFixedLayer[py * g_nMapSize + px];
            IEntity *fixed = found != 0 ? GetEntity(found) : NULL;
            if (fixed != NULL && fixed->m_nKind == 8 && Player(fixed) == g_nLocalPlayer)
                return found;
            continue;
        }
        IEntity *entity = GetEntity(found);
        if (entity != NULL && Player(entity) == g_nLocalPlayer &&
            ((entity->m_nFlags & 0x6000) != 0 || entity->m_nKind == 8))
            return entity->m_nKind != 1 || entry < 2 ? found : 0;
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

unsigned int InputSelectionId(int index)
{
    return index >= 0 && index < (int)gSelection.size() ? gSelection[index] : 0;
}

void InputSelectAdd(unsigned int id)
{
    IEntity *entity = (int)id > 0 ? GetEntity(id) : NULL;

    if (entity == NULL || gSelection.size() >= kMaxSelected)
        return;
    gSelection.push_back((unsigned short)id);
    if (gState == 0)
        gState = 1;
    entity->m_nFlags |= (entity->m_nFlags & 0x2000) != 0 ? 0x200 : 0x400;
}

namespace {

void Send(unsigned int type, unsigned int wParam, unsigned int lParam);
void Deselect();

// 0x004B0320: the GUI for the selection: the object dialog closes (0x260),
// then a building's role shows its window (+0x58), a cart its own (+0x94).
// Not yet: the settlers' windows (0x00457970, 0x00457BC0, ...), the
// catapults' and war ships' group window (0x0046C500), the ships', and the
// refresh callback (0x00A32A28).
void UpdateSelectionGui()
{
    if (gSelection.empty())
        return;
    Send(0x260, 0, 0);
    IEntity *entity = GetEntity(gSelection[0]);
    if (entity != NULL && entity->m_nKind == 8) {
        CBuilding *building = static_cast<CBuilding *>(entity);
        if (building->m_pRole != NULL)
            building->m_pRole->ShowWindow(building, false);
    } else if (entity != NULL && entity->m_nKind == 4 && entity->m_nType == kVehicleCart) {
        static_cast<CCart *>(entity)->ShowWindow(false);
    }
}

}  // namespace

// 0x004AC6D0: one with flag 0x4000 (a vehicle that may not be sent) is
// selected as 0x400. Not yet: adding to a selection of the same group
// (0x004A9790), the empty click's events (0x191, 0x25B).
void InputSelectAt(unsigned int tile, bool add)
{
    int id = PickAt((int)(tile & 0xFFFF), (int)tile >> 16);
    IEntity *entity = id > 0 ? GetEntity((unsigned int)id) : NULL;

    gState = 1;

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
            if ((entity->m_nFlags & 0x4000) != 0) {
                entity->m_nFlags |= 0x400;
                UpdateSelectionGui();
                return;
            }
            entity->m_nFlags |= 0x200;
            // A building: its role's +0x30 (0x0041CED0, nothing, for the
            // military; port: no role has its own yet).
        }
    }
    UpdateSelectionGui();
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
    // Port: from state 4 the cursor first (the original's transition to
    // state 1 leaves it to the next state).
    if (gState == 4 && g_pGfxEngine != NULL)
        g_pGfxEngine->SetCursorShape(true, 0);
    gState = 1;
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

// 0x004AE010: a selected building (or flag 0x4000) is deselected
// (0x004AF560). Not yet: the order's sound (0x004F3640).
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
    IEntity *first = GetEntity(gSelection[0]);
    if (first != NULL && (first->m_nKind == 8 || (first->m_nFlags & 0x4000) != 0)) {
        Deselect();
        return;
    }
    InputSendNetMessage(kNetSendSettlers, tile, flags);
}

namespace {

void Send(unsigned int type, unsigned int wParam, unsigned int lParam)
{
    if (g_pEventEngine == NULL)
        return;
    CEvn_Event event(type, wParam, lParam, 0);

    g_pEventEngine->SendAMessage(event);
}

// The placement markers (0x00681CEC): per map row a list of (x, icon)
// sorted by x, where a new entry goes before the older ones of its x and
// a look-up finds the newest. Port: one byte per tile, the newest entry
// in both.
std::vector<unsigned char> gIcons;
int gIconRow;                          // 0x00681CEC +0x14: the engine's row

// The marker fill's step (0x004AF680). Port: the original keeps it in the
// state (+0x50: 4 the start, 5 the first fill, 6 the refresh; states 5
// and 6 are placement as well); the port keeps state 4.
int gMarkerStep;
int gMarkerPass;                       // +0x20
int gMarkerRect[4];                    // +0x24-+0x30: x0, y0, x1, y1
int gRefreshRow;                       // 0x00794B8C
bool gRefreshNext;                     // 0x00794F00
bool gRefreshDone;                     // 0x00794C18
int gRefreshTicks;                     // 0x00794B90
int gHoverX, gHoverY;                  // 0x00794F0C, 0x00794F10
int gHoverIcon;                        // +0x1C: the marker under the pointer
SGfxObject gPreview;                   // 0x00794C20

void ClearMarkers()
{
    gIcons.assign((size_t)g_nMapSize * (size_t)g_nMapSize, 0);
}

// 0x004B0940
void SetMarker(int x, int y, unsigned char icon)
{
    if (x < 0 || y < 0 || x >= g_nMapSize || y >= g_nMapSize || gIcons.empty())
        return;
    gIcons[(size_t)y * (size_t)g_nMapSize + (size_t)x] = icon;
}

unsigned char Marker(int x, int y)
{
    if (x < 0 || y < 0 || x >= g_nMapSize || y >= g_nMapSize || gIcons.empty())
        return 0;
    return gIcons[(size_t)y * (size_t)g_nMapSize + (size_t)x];
}

// The first marker of the building type: 10 + size class - 1, mines 0x4A.
int MarkerBase(int type)
{
    return IsMine(type) ? 0x4A : 10;
}

bool PlayerOwnsBlock(int x, int y, int player)
{
    return g_pTiling != NULL &&
           (g_pTiling->BlockOwners(x >> 4, y >> 4) & (unsigned char)((1 << (player & 0x1F)) >> 1)) != 0;
}

// 0x004AFE70
void Clamp(int &value, int low, int high)
{
    if (value < low)
        value = low;
    else if (value > high)
        value = high;
}

// The screen's tiles (GetClosestMapPoint of (1, 1) and of the bottom right
// corner), 4 tiles off the map's edges.
void MarkerRect()
{
    unsigned int tile;
    int high = g_nMapSize - 5;

    if (IGfxEngine::GetClosestMapPoint(1, 1, tile)) {
        gMarkerRect[0] = (int)(tile & 0xFFFF);
        gMarkerRect[1] = (int)(tile >> 16);
    }
    if (g_pGfxEngine != NULL &&
        IGfxEngine::GetClosestMapPoint(g_pGfxEngine->GetOutputWidth() - 2, g_pGfxEngine->GetOutputHeight() - 2,
                                       tile)) {
        gMarkerRect[2] = (int)(tile & 0xFFFF);
        gMarkerRect[3] = (int)(tile >> 16);
    }
    for (int i = 0; i < 4; ++i)
        Clamp(gMarkerRect[i], 4, high);
}

// Passes 0-3 take the rows 0, 2, 1, 3 (of every 4).
int PassRow(int pass)
{
    return (pass >> 1 & 1) | (pass & 1) << 1 | (pass & ~3);
}

// 0x004AFB20: the markers where none is yet, one pass per call: passes 0-3
// the screen's rows (every 4th), then 4-19 the whole map (every 16th row);
// blocks the player owns nothing of are skipped. True once all passes ran.
bool FillMarkers(int player, int type, bool start)
{
    int base = MarkerBase(type);
    int high = g_nMapSize - 5;
    int x0, x1, y, y1, step;

    if (!start) {
        if (gMarkerPass > 0x13)
            return true;
    } else {
        gMarkerPass = 0;
        MarkerRect();
    }
    if (gMarkerPass < 4) {
        x0 = gMarkerRect[0];
        x1 = gMarkerRect[2];
        y = PassRow(gMarkerPass) + gMarkerRect[1];
        y1 = gMarkerRect[3];
        step = 4;
    } else {
        x0 = 4;
        x1 = high;
        y = gMarkerPass;
        y1 = high;
        step = 0x10;
    }
    for (; y <= y1; y += step) {
        for (int x = x0; x < x1; ++x) {
            if (!PlayerOwnsBlock(x, y, player)) {
                // the next block, past its first tile (as the original)
                x = (x + 0x10) & ~0xF;
                continue;
            }
            unsigned char icon = Marker(x, y);
            if ((icon >= 10 && icon <= 0x11) || icon == 0x4A)
                continue;
            int fit = PlaceBuilding(x, y, player, type, 0);
            if (fit > 0)
                SetMarker(x, y, (unsigned char)(base + fit - 1));
        }
    }
    ++gMarkerPass;
    return false;
}

// 0x004AFE90: the screen's markers again, two rows per call (every 4th
// row, 4 passes); true once the 4 passes ran (the next call starts over).
bool RefreshMarkers(int player, int type, bool start)
{
    int base = MarkerBase(type);

    if (!start) {
        if (gMarkerPass > 3)
            return true;
    } else {
        gMarkerPass = 0;
        MarkerRect();
    }
    if (start || gRefreshNext) {
        gRefreshRow = PassRow(gMarkerPass) + gMarkerRect[1];
        gRefreshNext = false;
    }
    for (int rows = 0; rows < 2; ++rows) {
        for (int x = gMarkerRect[0]; x < gMarkerRect[2]; ++x) {
            if (!PlayerOwnsBlock(x, gRefreshRow, player)) {
                // the next block, past its first tile (as the original)
                x = (x + 0x10) & ~0xF;
                continue;
            }
            int fit = PlaceBuilding(x, gRefreshRow, player, type, 0);
            SetMarker(x, gRefreshRow, fit < 1 ? 0 : (unsigned char)(base + fit - 1));
        }
        gRefreshRow += 4;
        if (gRefreshRow > gMarkerRect[3]) {
            ++gMarkerPass;
            gRefreshNext = true;
            break;
        }
    }
    return false;
}

// 0x004AF740: the tile under the pointer and its neighbours again, its
// marker the highlighted one (0x12 + size class - 1, mines 0x4B), and
// the building there as the engine's object. Not yet: the types 0x1F and
// 0x20 (their picture by 0x00427DD0).
void HoverMarker()
{
    static const int kNeighbours[6][2] = {{1, 0}, {1, 1}, {0, 1}, {-1, 0}, {-1, -1}, {0, -1}};  // 0x005F7F68
    int base = MarkerBase(gPlaceType);
    int x = 0, y = 0;
    unsigned int tile;
    POINT where;

    if (gHoverX >= g_nMapSize || gHoverY >= g_nMapSize)
        gHoverX = gHoverY = 0;
    // the game state's pointer position (0x00A32A04 +0x40, +0x44)
    GetCursorPos(&where);
    ScreenToClient(g_hMainWindow, &where);
    if (IGfxEngine::GetClosestMapPoint(where.x, where.y, tile)) {
        x = (int)(tile & 0xFFFF);
        y = (int)(tile >> 16);
        if (x >= g_nMapSize || y >= g_nMapSize)
            x = y = 0;
    }
    if (x != gHoverX || y != gHoverY) {
        if (gHoverIcon != 0) {
            SetMarker(gHoverX, gHoverY, (unsigned char)gHoverIcon);
            gHoverIcon = 0;
        }
        int fit = PlaceBuilding(x, y, g_nLocalPlayer, gPlaceType, 0);
        SetMarker(x, y, fit < 1 ? 0 : (unsigned char)(fit + base - 1));
        for (int i = 0; i < 6; ++i) {
            int nx = x + kNeighbours[i][0], ny = y + kNeighbours[i][1];
            if (nx >= g_nMapSize || ny >= g_nMapSize)
                continue;
            fit = PlaceBuilding(nx, ny, g_nLocalPlayer, gPlaceType, 0);
            SetMarker(nx, ny, fit < 1 ? 0 : (unsigned char)(fit + base - 1));
        }
    }
    int icon = Marker(x, y);
    if (icon == 0) {
        gPreview.visible = false;
        if (g_pGfxEngine != NULL)
            g_pGfxEngine->SetGfxObject(&gPreview);
        return;
    }
    if (icon >= 10 && icon <= 0x11) {
        gHoverIcon = icon;
        gHoverX = x;
        gHoverY = y;
        SetMarker(x, y, (unsigned char)(icon - base + 0x12));
    } else if (icon == 0x4A) {
        gHoverIcon = 0x4A;
        gHoverX = x;
        gHoverY = y;
        SetMarker(x, y, 0x4B);
    }
    gPreview.x = x;
    gPreview.y = y;
    gPreview.enable = 1;
    gPreview.visible = true;
    if (g_pGfxManager != NULL)
        g_pGfxManager->GetBuildingImage(&gPreview.info, PlayerTribe(g_nLocalPlayer), (unsigned int)gPlaceType, 1,
                                        NULL);
    if (g_pGfxEngine != NULL)
        g_pGfxEngine->SetGfxObject(&gPreview);
}

// 0x004AF420: the placement's end: a selected building's window again
// (role +0x58), the cursor, the icon layer off, the markers and the
// engine's object gone. Not yet: the info panel 0x00A32A28 +0x10-+0x18.
void LeavePlacement()
{
    gState = 0;
    IEntity *selected = !gSelection.empty() ? GetEntity(gSelection[0]) : NULL;
    if (selected != NULL && selected->m_nKind == 8) {
        CBuilding *building = static_cast<CBuilding *>(selected);
        if (building->m_pRole != NULL)
            building->m_pRole->ShowWindow(building, false);
    }
    gMarkerStep = 0;
    ClearMarkers();
    gPreview.visible = false;
    if (g_pGfxEngine != NULL) {
        g_pGfxEngine->SetCursorShape(true, 0);
        g_pGfxEngine->EnableIconLayer(false);
        g_pGfxEngine->SetGfxObject(&gPreview);
    }
}

// 0x004AF340 (handler 1): back to state 0; the GUI closes its object
// dialog (0x260) and lets go of the build buttons (0x259).
void ToStateNone()
{
    LeavePlacement();
    Send(0x260, 0, 0);
    Send(0x259, 0, 0);
}

// 0x004AF560: the placement's end, nothing selected and the GUI's
// selection window closed (0x25B).
void Deselect()
{
    LeavePlacement();
    InputClearSelection();
    Send(0x25B, 0, 0);
}

void SelectNextBuilding(unsigned int type)
{
    if (type == 0) {
        IEntity *selected = !gSelection.empty() ? GetEntity(gSelection[0]) : NULL;

        if (selected == NULL) {
            InputClearSelection();
            ToStateNone();
            return;
        }
        type = selected->m_nType;
    }
    InputClearSelection();
    unsigned int id = NextBuilding((int)g_nLocalPlayer, (int)type);
    IEntity *building = id != 0 ? GetEntity(id) : NULL;

    if (building == NULL) {
        ToStateNone();
        return;
    }
    gSelection.push_back((unsigned short)id);
    gState = 1;
    building->m_nFlags |= 0x200;
    UpdateSelectionGui();
    CEvn_Event centre(0x13, building->m_nPosition >> 16, building->m_nPosition & 0xFFFF, 0);

    g_pEventEngine->SendAMessage(centre);
}

// The selected building (the original takes the first selected entity
// as one), NULL without.
CBuilding *SelectedBuilding()
{
    IEntity *entity = !gSelection.empty() ? GetEntity(gSelection[0]) : NULL;
    return entity != NULL && entity->m_nKind == 8 ? static_cast<CBuilding *>(entity) : NULL;
}

}  // namespace

int InputState()
{
    return gState;
}

// 0x004AF230
void InputDeselectEntity(unsigned int id)
{
    if ((int)id <= 0)
        return;
    IEntity *entity = GetEntity(id);

    if (entity != NULL)
        entity->m_nFlags &= ~0x600u;
    std::vector<unsigned short>::iterator at = std::find(gSelection.begin(), gSelection.end(), (unsigned short)id);

    if (at == gSelection.end())
        return;
    gSelection.erase(at);
    if (gSelection.empty()) {
        ToStateNone();
        Deselect();
    }
}

// 0x004AB330 (handler 4, event 0x1B5): placing a building of type: the
// markers cleared, the icon layer on. Not yet: the player's flag
// 0x007D19DC (+0x28 of the player table; the port takes it as set).
void InputStartPlacement(int type)
{
    InputClearSelection();
    ClearMarkers();
    gState = 4;
    gMarkerStep = 4;
    gPlaceType = type;
    if (g_pGfxEngine != NULL) {
        g_pGfxEngine->EnableIconLayer(true);
        g_pGfxEngine->SetCursorShape(true, 3);
    }
}

// 0x004AF680 (from CInputProcessor's update 0x004AAA80, once per logic
// tick): the markers filled over 21 ticks, then the screen's every 6
// ticks; the pointer's tile every tick.
void InputUpdateMarkers()
{
    if (gState != 4)
        return;
    switch (gMarkerStep) {
    case 4:
        FillMarkers(g_nLocalPlayer, gPlaceType, true);
        gMarkerStep = 5;
        return;
    case 5:
        if (FillMarkers(g_nLocalPlayer, gPlaceType, false)) {
            gMarkerStep = 6;
            gRefreshDone = true;
            gRefreshTicks = 0;
        }
        break;
    case 6:
        if (++gRefreshTicks > 5) {
            gRefreshDone = RefreshMarkers(g_nLocalPlayer, gPlaceType, gRefreshDone);
            gRefreshTicks = 0;
        }
        break;
    default:
        return;
    }
    HoverMarker();
}

// 0x00402F20, 0x00402F30: the engine's icon callbacks.
void InputIconRow(int row)
{
    gIconRow = row;
}

unsigned char InputIcon(int x)
{
    return Marker(x, gIconRow);
}

// 0x004ABBA0 (handler 5, event 0x1DD in state 4): where the site is
// possible (0x00427610 mode 0) it goes out as network message 5025, and
// the state machine gets event 0x191 (back to state 0).
void InputPlaceAt(unsigned int tile)
{
    int x = (int)(tile & 0xFFFF), y = (int)(tile >> 16);

    if (PlaceBuilding(x, y, g_nLocalPlayer, gPlaceType, 0) <= 0)
        return;
    InputSendNetMessage(0x13A1, (unsigned int)gPlaceType, (unsigned int)(y << 16 | x));
    ToStateNone();
    // The event 0x191 (0x0059BB90) runs handler 1 again.
    ToStateNone();
}

// Handler 1 (events 0x191, 0x1E0 in state 4).
void InputCancel()
{
    ToStateNone();
}

// The state machine's (0x0059B810) events from the GUI, the parts
// reconstructed so far. The event goes on to the other handlers.
void InputOnEvent(CEvn_Event &event)
{
    switch (event.m_event.type) {
    case 0x191:
        // Handler 1 in states 0, 1, 4.
        if (gState == 0 || gState == 1 || gState == 4)
            ToStateNone();
        break;
    case 0x192:
        // 0x004AF300 (handler 0x11): nothing selected, the info panel
        // (0x00A32A28) empty.
        InputClearSelection();
        ToStateNone();
        break;
    case 0x1AC:
        // 0x004AB2F0 (handler 0x10, states 0 and 4): a build page's
        // numbers. Not yet: the panel 0x00A32A28 keeps it for its refresh.
        if (gState == 0 || gState == 4) {
            SBuildPage *page = (SBuildPage *)event.m_event.position;

            if (page != NULL && page->kind == kBuildPageKind)
                FillBuildPage(*page, false, false);
        }
        break;
    case 0x1CA:
        // 0x004ACF00 (handler 0x41, states 0 and 4): the eye catcher bar;
        // the markers cleared, the bar's numbers. Not yet: the panel
        // 0x00A32A28 keeps 0x00426990 for its refresh.
        if (gState == 0 || gState == 4) {
            SEyeCatcherBar *bar = (SEyeCatcherBar *)event.m_event.position;

            ClearMarkers();
            gMarkerPass = 0;
            gMarkerRect[0] = 0;
            if (bar != NULL)
                FillEyeCatcherBar(*bar, false);
        }
        break;
    case 0x1B5:
        // Handler 4 in states 0, 1, 4.
        if (gState == 0 || gState == 1 || gState == 4)
            InputStartPlacement((int)event.m_event.position);
        break;
    case 0x194:
        // 0x004ABCA0 (handler 8, state 1): the window's bomb, the question
        // (0x0041F960). In state 3 handler 1.
        if (gState == 1) {
            CBuilding *building = SelectedBuilding();
            if (building != NULL)
                building->AskDemolish();
        } else if (gState == 3) {
            ToStateNone();
        }
        break;
    case 0x195:
        // 0x004ABCC0 (handler 9, state 1): the question's answer (wParam);
        // yes is network message 5002 with the selected building, then
        // nothing selected and state 0 (0x191); no the window again.
        if (gState == 1) {
            if (event.m_event.flags != 0) {
                if (!gSelection.empty())
                    InputSendNetMessage(0x138A, gSelection[0], 0);
                Deselect();
                ToStateNone();
            } else {
                UpdateSelectionGui();
            }
        }
        break;
    case 0x198:
        // 0x004AAF40 (handler 0xC, states 0 and 1): the next building of the
        // type (lParam; 0 the selected entity's type) selected, its window
        // shown and the camera to it (event 0x13).
        if (gState == 0 || gState == 1)
            SelectNextBuilding(event.m_event.position);
        break;
    case 0x1C4:
    case 0x1C5:
        // 0x004ACD70 / 0x004ACDC0 (handlers 0x3C, 0x3D, state 1): the
        // selected smith's bar (0x004268F0 / 0x00426910); in state 3
        // handler 1. Not yet: the panel 0x00A32A28 keeps it for its refresh.
        if (gState == 1) {
            CBuilding *building = SelectedBuilding();

            if (building != NULL && building->m_pRole != NULL && building->m_pRole->Kind() == 4) {
                CWorkBuildingRole *role = static_cast<CWorkBuildingRole *>(building->m_pRole);

                if (event.m_event.type == 0x1C4)
                    role->ShowToolBar(building, false);
                else
                    role->ShowWeaponBar(building, false);
            }
        } else if (gState == 3) {
            ToStateNone();
        }
        break;
    case 0x1C9:
        // 0x004ACEB0 (handler 0x40, state 1): the selected storage's side
        // bar (0x00426970); in state 3 handler 1. Not yet: the panel
        // 0x00A32A28 keeps it for its refresh.
        if (gState == 1) {
            CBuilding *building = SelectedBuilding();

            if (building != NULL && building->m_pRole != NULL && building->m_pRole->Kind() == 0xC)
                static_cast<CStorageRole *>(building->m_pRole)->ShowBar(false);
        } else if (gState == 3) {
            ToStateNone();
        }
        break;
    case 0x1A3:
        // 0x004AE540 (handler 0x4C, state 1): the selected cart becomes a
        // foundation cart, network message 5012 with its id.
        if (gState == 1 && !gSelection.empty())
            InputSendNetMessage(kNetMorphCart, gSelection[0], 0);
        break;
    case 0x1A5:
        // 0x004AE710 (handler 0x4D, state 1): the selected foundation cart
        // founds a village, network message 5011, then deselected.
        if (gState == 1 && !gSelection.empty()) {
            InputSendNetMessage(kNetFoundVillage, gSelection[0], 0);
            Deselect();
        }
        break;
    case 0x1CB:
        // 0x004AD000 (handler 0x42, state 1): the selected workshop's vehicle
        // bar (0x00443A40); in state 3 handler 1. Not yet: the panel
        // 0x00A32A28 keeps it for its refresh.
        if (gState == 1) {
            CBuilding *building = SelectedBuilding();

            if (building != NULL && building->m_pRole != NULL && building->m_pRole->Kind() == 5)
                static_cast<CWorkshopRole *>(building->m_pRole)->ShowBar(building, false);
        } else if (gState == 3) {
            ToStateNone();
        }
        break;
    case 0x1CE:
        // 0x004AB950 (handler 0x45, state 1): a smith's order, network
        // message 5033 with the selected building << 16 | the good
        // (wParam) and the amount (lParam).
        if (gState == 1 && !gSelection.empty())
            InputSendNetMessage(kNetSmithOrder, (unsigned int)gSelection[0] << 16 | (event.m_event.flags & 0xFFFF),
                                event.m_event.position);
        break;
    case 0x1CF:
        // 0x004AB7F0 (handler 0x46, state 1): the weapons' percentages,
        // message 5034 (0x0049DD10).
        if (gState == 1)
            S4Log("unported: weapon percentages 0x%X (0x004AB7F0, message 5034)", event.m_event.flags);
        break;
    case 0x1AF:
        // 0x004AB4E0 (handler 0x2E, state 0): the settler menu's data
        // (0x00457620). Not yet: the panel 0x00A32A28 keeps it for its
        // refresh (port: after the local player's orders, message 5039).
        if (gState == 0)
            ShowSpecialistMenu(false);
        break;
    case 0x1AE:
        // 0x004AB4A0 (handler 0x2D, state 0): the free carriers' menu
        // (0x00457800). Not yet: the panel 0x00A32A28 keeps it for its
        // refresh (port: after the local player's orders, message 5027).
        if (gState == 0)
            ShowWorkerMenu(false);
        break;
    case 0x1BA: {
        // 0x004AD470 (handler 0x31): the free carriers' menu's order,
        // network message 5027 with the sector near the camera << 16 | the
        // type (wParam) and the change (lParam).
        int sector = EcoSectorNearCamera();

        if (sector != 0)
            InputSendNetMessage(kNetWorkers, (unsigned int)(sector & 0xFFFF) << 16 | (event.m_event.flags & 0xFFFF),
                                event.m_event.position);
        break;
    }
    case 0x1D4:
        // 0x004AB730 (handler 0x48): the storage's side bar, network
        // message 5044 with the selected building << 16 | the good (wParam)
        // and on/off (lParam).
        if (!gSelection.empty())
            InputSendNetMessage(kNetStore, (unsigned int)gSelection[0] << 16 | (event.m_event.flags & 0xFFFF),
                                event.m_event.position);
        break;
    case 0x1D5:
        // 0x004AB670 (handler 0x49): the vehicle bar's order, network
        // message 5040 with the selected workshop << 16 | the vehicle type
        // (wParam) and the change (lParam: 100 endless, 0 none, else +-).
        if (!gSelection.empty())
            InputSendNetMessage(kNetVehicleOrder, (unsigned int)gSelection[0] << 16 | (event.m_event.flags & 0xFFFF),
                                event.m_event.position);
        break;
    case 0x1E1: {
        // 0x004ABAD0 (handler 0x4B): the settler menu's order, network
        // message 5039 with the sector near the camera << 16 | the type
        // (wParam) and the change (lParam).
        int sector = EcoSectorNearCamera();

        if (sector != 0)
            InputSendNetMessage(kNetSpecialists, (unsigned int)(sector & 0xFFFF) << 16 | (event.m_event.flags & 0xFFFF),
                                event.m_event.position);
        break;
    }
    case 0x1B6:
        // 0x004AB240 (handler 0xF, states 0, 4): a right click on a build
        // button.
        S4Log("unported: build button right click, type %u (0x004AB240)", event.m_event.position);
        break;
    }
}

namespace {

// 0x004B7A90: the building id of player, NULL for another entity, a killed
// one or another player's.
CBuilding *BuildingOfPlayer(unsigned int id, unsigned int player)
{
    IEntity *entity = GetEntity(id);

    if (entity == NULL || entity->m_nKind != 8 || (entity->m_nFlags & 0x4000000) != 0)
        return NULL;
    CBuilding *building = static_cast<CBuilding *>(entity);
    return (unsigned int)(building->m_nOwner >> 4) == player ? building : NULL;
}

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
    std::vector<unsigned short> ids;   // 0x1396: the selected settlers
};
std::vector<SNetMessage> gNetMessages;

// 0x004B7BB0, so far messages 5002 (demolish, 0x0041FA60), 5014 (the
// selection's order), 5025
// (0x00427610(x, y, player, type, 1)), 5033 (a smith's order, 0x0049DD80,
// 0x0049DC50), 5039 (specialists, 0x0049BF00) and 5044 (a storage's good, 0x0043A7A0).
void ProcessNetMessage(const SNetMessage &message)
{
    S4TRACE("CNetInputProcessor::Process(): msg %u, owner %u, wparam 0x%08x, lparam 0x%08x",
            message.message, message.owner, message.wParam, message.lParam);
    switch (message.message) {
    case kNetSendSettlers:
        // wParam: the target y << 16 | x; lParam: the flags. CMapObjectMgr's
        // SendSettlers (vtable 0x005CC298 +0x28).
        if (!message.ids.empty())
            SendSettlers((int)message.ids.size(), &message.ids[0], (int)(message.wParam & 0xFFFF),
                         (int)message.wParam >> 16, message.lParam);
        break;
    case kNetDemolish: {
        CBuilding *building = BuildingOfPlayer(message.wParam, message.owner);

        if (building != NULL)
            building->Demolish();
        break;
    }
    case kNetSpecialists: {
        // wParam: the sector << 16 | the type; lParam: the change.
        CEcoSector *sector = EcoSectorNumber((int)(message.wParam >> 16), (int)message.owner);

        if (sector != NULL) {
            sector->ChangeSpecialistRequest((int)(message.wParam & 0xFFFF), (int)message.lParam);
            if ((int)message.owner == g_nLocalPlayer)
                ShowSpecialistMenu(true);
        }
        break;
    }
    case kNetWorkers: {
        // 0x0049C370 on the owner's sector (wParam: sector << 16 | type).
        CEcoSector *sector = EcoSectorNumber((int)(message.wParam >> 16), (int)message.owner);

        if (sector != NULL) {
            sector->ChangeWorkers((int)(message.wParam & 0xFFFF), (int)message.lParam);
            if ((int)message.owner == g_nLocalPlayer)
                ShowWorkerMenu(true);
        }
        break;
    }
    case kNetStore: {
        // wParam: the building << 16 | the good; lParam: on/off. A storage
        // of the owner (CStorageBuildingRole, 0x0043A7A0).
        CBuilding *building = BuildingOfPlayer(message.wParam >> 16, message.owner);

        if (building != NULL && building->m_pRole != NULL && building->m_pRole->Kind() == 0xC)
            static_cast<CStorageRole *>(building->m_pRole)
                ->SetStore(building, (int)(message.wParam & 0xFFFF), message.lParam != 0);
        break;
    }
    case kNetMorphCart:
    case kNetFoundVillage: {
        // 0x004B7AD0 / 0x004B7B10: a vehicle (kind 4 or 2) on the map
        // (flag 0x2000000), a cart: 5012 0x00461350, 5011 0x00461180.
        IEntity *entity = message.wParam != 0 && message.wParam <= (unsigned int)HighestEntityId()
                              ? GetEntity(message.wParam)
                              : NULL;

        if (entity == NULL || (entity->m_nKind != 4 && entity->m_nKind != 2) ||
            (entity->m_nFlags & 0x2000000) == 0 || entity->m_nType != kVehicleCart)
            break;
        if (message.message == kNetMorphCart)
            static_cast<CCart *>(entity)->Morph();
        else
            static_cast<CCart *>(entity)->FoundVillage();
        break;
    }
    case kNetVehicleOrder: {
        // wParam: the building << 16 | the vehicle type; lParam: the change.
        // A workshop of the owner (CWorkshopBuildingRole, 0x00443370).
        CBuilding *building = BuildingOfPlayer(message.wParam >> 16, message.owner);

        if (building == NULL || building->m_pRole == NULL || building->m_pRole->Kind() != 5)
            break;
        CWorkshopRole *role = static_cast<CWorkshopRole *>(building->m_pRole);

        role->SetOrder((int)(message.wParam & 0xFFFF), (int)message.lParam);
        // Port: the bar's numbers again at once (as the smiths' orders).
        if (message.owner == (unsigned int)g_nLocalPlayer && !gSelection.empty() && gSelection[0] == building->m_nId)
            role->ShowBar(building, true);
        break;
    }
    case kNetSmithOrder: {
        // wParam: the building << 16 | the good; lParam: the amount. A
        // finished production building (role kind 4) of the owner, the
        // toolsmith's or weaponsmith's order in its sector.
        CBuilding *building = BuildingOfPlayer(message.wParam >> 16, message.owner);

        if (building == NULL || (building->m_nFlags & 0x2000000) == 0 || building->m_pRole == NULL ||
            building->m_pRole->Kind() != 4)
            break;
        CEcoSector *sector = EcoSectorAt(building->m_nFlagPosition);

        if (sector == NULL || (building->m_nType != 0x15 && building->m_nType != 0x16))
            break;
        CWorkBuildingRole *role = static_cast<CWorkBuildingRole *>(building->m_pRole);

        sector->ChangeOrder(building->m_nType, role->Produce(), (int)(message.wParam & 0xFFFF), (int)message.lParam);
        // Port: the bar's numbers again at once (the original's panel
        // 0x00A32A28 refreshes the open bar itself, not reconstructed yet).
        if (message.owner == (unsigned int)g_nLocalPlayer && !gSelection.empty() &&
            gSelection[0] == building->m_nId) {
            if (building->m_nType == 0x15)
                role->ShowToolBar(building, true);
            else
                role->ShowWeaponBar(building, true);
        }
        break;
    }
    case kNetBuild:
        if (PlaceBuilding((int)(message.lParam & 0xFFFF), (int)message.lParam >> 16, (int)message.owner,
                          (int)message.wParam, 1) < 0)
            S4Log("network message 5025: type 0x%X at (%u, %u) not placed", message.wParam,
                  message.lParam & 0xFFFF, message.lParam >> 16);
        break;
    default:
        S4Log("unported: network message %u (0x004B7BB0)", message.message);
        break;
    }
}

}  // namespace

void InputSendNetMessage(unsigned int message, unsigned int wParam, unsigned int lParam)
{
    SNetMessage entry;

    entry.message = message;
    entry.owner = (unsigned int)g_nLocalPlayer;
    entry.wParam = wParam;
    entry.lParam = lParam;
    entry.tick = 0;
    // 0x1396 carries the selection (at most 100)
    if (message == kNetSendSettlers)
        entry.ids.assign(gSelection.begin(), gSelection.begin() + (gSelection.size() < kMaxSelected
                                                                       ? gSelection.size()
                                                                       : (size_t)kMaxSelected));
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
    gState = 0;
    gSelection.clear();
    gNetMessages.clear();
}

// The autotest's "net MESSAGE WPARAM LPARAM".
extern "C" void S4SendNetMessage(unsigned int message, unsigned int wParam, unsigned int lParam)
{
    InputSendNetMessage(message, wParam, lParam);
}
