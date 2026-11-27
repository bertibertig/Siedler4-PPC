// S4_Main.exe: CStateGame (0x238 bytes, constructor 0x004C4950; file name
// inferred), the running game. Its constructor runs CGameRun::Init
// (0x004E4710: the engines' game mode, the map, the objects, settlers, the
// game GUI, the Lua script); so far only the landscape part is
// reconstructed: the map's tiles (chunk 0xD, 0x00402790) go to GfxEngine
// (0x004C64B0) and the camera (0x004CA8C0-0x004CAA30) is centred on the
// local player's start position. Since then: the map's objects, the game
// GUI, the script, the 71 ms logic tick and the soldiers' orders (the rest
// of the game logic: docs/todo.md).

#include <stdlib.h>
#include <string>

#include "win32.h"
#include "s4_trace.h"
#include "s4_platform.h"
#include "s4_prof.h"
#include "S4Main.h"
#include "Effects.h"
#include "CGameType.h"
#include "GfxManager.h"
#include "MapFile.h"
#include "Gui/GameGui.h"
#include "Script/GameScriptManager.h"
#include "BaseLib/FileEx.h"
#include "BaseLib/ConfigManager/ConfigManager.h"
#include "BB_Support/BBSupport.h"
#include "GuiEngine2/GuiEngine.h"
#include "GfxEngine/GfxEngine.h"
#include "Main/GameState.h"
#include "Main/InputProcessor.h"
#include "MapObjects/MapObjectMgr.h"
#include "MapObjects/Animal/AnimalMgr.h"
#include "AI/AI_ResourceMap.h"
#include "MapObjects/DecoObject.h"
#include "MapObjects/Building/Building.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Vehicle/Vehicle.h"
#include "MapObjects/Pile/Pile.h"
#include "Pathing/Fogging.h"
#include "Pathing/Tiling.h"
#include "Economy/EcoSector.h"
#include "BaseLib/LibManager.h"

extern CGfxManager *g_pGfxManager;
extern HWND g_hMainWindow;

T_GFX_MAP_ELEMENT *gLandscape;

namespace {

enum {
    kChunkObjects = 6, kChunkSettlers = 7, kChunkBuildings = 8, kChunkPiles = 9,
    kChunkLandscape = 0xD, kChunkScript = 0x10,
};

// Port: the GUI left of the landscape (GfxEngine 0x18C39028 in s4ref; the
// game's view rectangle 0x004CA9F0 starts at 0xD2) and the triangle size
// s4ref uses at the start of Tutorial 1 (the zoom setting, where the game
// takes it from is not reconstructed yet).
enum { kGuiWidth = 212, kTriangleSize = 0x17DC28 };

int gLandscapeSize;                    // 0x006829A8

// The minimap's display (0x004F0A60, StateGameII.cpp): per entity kind
// (0x10 settler 0x16: one with a class) its category (0x007D1790; 5 none)
// and the bit of the minimap buttons' mask that shows it (0x007D1580);
// per category whether it is shown (0x007D1508: 0 buildings, 1 the
// specialists and soldiers, 2 settlers, 3 the territories). The colours
// (0x007D1470, the MINIMAP_COLORS config vars R/G/B): the local player's,
// its allies' and the enemies' category-1 dots white (0x007D1404 per
// player, 0x004F0BC0), the other categories light blue (0x007D1494; the
// config vars' defaults read 0xBF, s4ref shows 98/186/254 in 565, where
// the values come from is not found yet).
struct SMiniMapKind {
    int kind, category;
    unsigned int mask;
};
const SMiniMapKind kMiniMapKinds[] = {
    {1, 2, 4}, {2, 1, 2}, {4, 1, 2}, {8, 0, 1}, {10, 0, 1}, {0x16, 1, 2}, {0x7F, 3, 8},
};
bool gMiniMapShown[6];                 // 0x007D1508
SGfxColor gMiniMapPlayer = {0xFF, 0xFF, 0xFF};  // 0x007D1404 + player * 12
SGfxColor gMiniMapOther = {98, 186, 254};      // 0x007D1494
SGfxColor gMiniMapColour;              // 0x00681E10: the callback's answer

int MiniMapCategory(int kind)
{
    for (unsigned int i = 0; i < sizeof(kMiniMapKinds) / sizeof(kMiniMapKinds[0]); ++i) {
        if (kMiniMapKinds[i].kind == kind)
            return kMiniMapKinds[i].category;
    }
    return 5;
}

// 0x004F0B70 (event 0x6A, the minimap's buttons): the categories of mask.
void SetMiniMapMask(unsigned int mask)
{
    for (unsigned int i = 0; i < sizeof(kMiniMapKinds) / sizeof(kMiniMapKinds[0]); ++i)
        gMiniMapShown[kMiniMapKinds[i].category] = (kMiniMapKinds[i].mask & mask) != 0;
}

// 0x00402DD0 (SetMiniMapColorCallback): the colour of the settler or
// building on the tile, else (territories shown) the owner's; NULL for
// none. Not yet: the territory colours (0x007D1520; category 3 is off by
// default) and the entity kinds 2 and 4.
SGfxColor *MiniMapColour(unsigned int tile)
{
    if (g_pMovingLayer == NULL)
        return NULL;
    IEntity *entity = GetEntity(g_pMovingLayer[tile]);
    int owner = 0;

    if (entity != NULL && entity->m_nKind == 1)
        owner = static_cast<CSettler *>(entity)->m_nOwner;
    else if (entity != NULL && entity->m_nKind == 8)
        owner = static_cast<CBuilding *>(entity)->m_nOwner;
    if ((owner & 0xF0) != 0) {
        int kind = entity->m_nKind;

        if ((entity->m_nFlags & 0x10000000) == 0 && (entity->m_nFlags & 0xF) != 0 && kind == 1)
            kind = 0x16;
        int category = MiniMapCategory(kind);
        if (category < 5 && gMiniMapShown[category]) {
            gMiniMapColour = category == 1 ? gMiniMapPlayer : gMiniMapOther;
            return &gMiniMapColour;
        }
    }
    return NULL;
}

// 0x00402F90 (SetOwnerIDCallback): the tile owner's colour + 1.
int MiniMapOwner(int tile)
{
    if (g_pTiling == NULL || gLandscapeSize <= 0)
        return 0;
    return PlayerColour(g_pTiling->Owner(tile % gLandscapeSize, tile / gLandscapeSize)) + 1;
}

// The camera (the object 0x004CA8C0 works on; class name unknown).
struct SCamera {
    int mapWidth;                      // +0x2C
    int margin;                        // +0x30 (0 so far)
    int x, y;                          // +0x34, +0x38: pixels
    int triangle;                      // +0x3C: 16.16 pixels
};
SCamera gCamera;

// 0x004CA8C0: kept on the map, then GfxEngine's scroll position (the
// landscape starts a third of the screen to the left of the camera).
void ApplyCamera(SCamera &camera)
{
    int triangle = camera.triangle >> 16, low = camera.margin * triangle;

    if (camera.y < low)
        camera.y = low;
    else if (camera.y > camera.mapWidth * triangle / 2)
        camera.y = camera.mapWidth * triangle / 2;
    low -= camera.y;
    if (camera.x < low)
        camera.x = low;
    else if (camera.x > camera.mapWidth * triangle - camera.y)
        camera.x = camera.mapWidth * triangle - camera.y;
    int width = g_pGfxEngine->GetOutputWidth(), height = g_pGfxEngine->GetOutputHeight();
    g_pGfxEngine->SetTriangleSize(camera.triangle);
    g_pGfxEngine->SetScrollOffsets(camera.x - width / 3, camera.y - height / 2);
}

// 0x004CAA30: the tile (x, y) to the middle of the screen.
void CentreCamera(SCamera &camera, int x, int y)
{
    int screenX = 0, screenY = 0;

    IGfxEngine::GetScreenOffsetsByMapIndices(x, y, screenX, screenY);
    camera.x += screenX - g_pGfxEngine->GetOutputWidth() / 2;
    camera.y += screenY - g_pGfxEngine->GetOutputHeight() / 2;
    ApplyCamera(camera);
}

}  // namespace

// 0x004C6690: the screen point (x, y) on the minimap, a rhombus of
// 160x160 at (15, 8) whose rows lean right by half a pixel per row
// upwards; (mx, my) the point in its square.
bool MiniMapPoint(int x, int y, int &mx, int &my)
{
    int row = y - 8;

    if (row > 0xA0)
        return false;
    int column = (x - 0xF) - (0xA0 - row) / 2;
    if (column > 0xA0 || column < 0 || row < 0)
        return false;
    mx = column;
    my = row;
    return true;
}

// 0x004CA970
void CameraTile(int &x, int &y)
{
    int triangle = gCamera.triangle >> 16;

    if (triangle <= 0) {
        x = y = 0;
        return;
    }
    y = gCamera.y / (gCamera.triangle >> 17);
    x = gCamera.x / triangle + y / 2;
}

// Not in the original: the autotests' "camera", the tile to the middle of
// the screen (what a click on the minimap does), and "tile", a tile's
// place in the game picture (0 when it is not in it).
extern "C" void S4CameraTo(int x, int y)
{
    CentreCamera(gCamera, x, y);
}

extern "C" int S4TileOnScreen(int x, int y, int *screenX, int *screenY)
{
    return IGfxEngine::GetScreenOffsetsByMapIndices(x, y, *screenX, *screenY) == 3;
}

// Not in the original: the autotests' "view", the camera on the index-th
// entity of kind.
extern "C" void S4ViewEntity(int kind, int index)
{
    for (int id = 1; id <= HighestEntityId(); ++id) {
        IEntity *entity = GetEntity((unsigned int)id);

        if (entity != NULL && entity->m_nKind == kind && index-- == 0) {
            CentreCamera(gCamera, (int)(entity->m_nPosition & 0xFFFF), (int)(entity->m_nPosition >> 16));
            return;
        }
    }
}

namespace {

// The settings the scrolling reads (GameSettings.cfg [GAMESETTINGS], the
// config variables 0x007B8D70 ScrollStepValue (10), 0x007B8E30
// BorderScroll (0), 0x007B8D90 Fullscreen (1)): the pointer at the
// screen's edges scrolls only with BorderScroll in full screen, dragging
// with the right button only without.
int ScrollStep()
{
    return CConfigManager::Instance()->GetInt("GAMESETTINGS", "ScrollStepValue", 10);
}

bool BorderScroll()
{
    return CConfigManager::Instance()->GetInt("GAMESETTINGS", "BorderScroll", 0) != 0 &&
           CConfigManager::Instance()->GetInt("GAMESETTINGS", "Fullscreen", 1) != 0;
}

// 0x004CA9B0: one step toward the edge the pointer is at.
void EdgeScroll(SCamera &camera, int edgeX, int edgeY)
{
    int step = ScrollStep();

    if (edgeX != 0)
        camera.x += edgeX == 2 ? step : -step;
    if (edgeY != 0)
        camera.y += edgeY == 4 ? step : -step;
    ApplyCamera(camera);
}

unsigned int gTick;                    // the logic ticks (0x00A32A04 +0x20)

// 0x00652250: the game speed. 0 pauses (Update draws nothing), 1 is a
// logic tick every 71 ms, 2 every 47 ms, n every 71 / (n - 1) ms; 99
// shows one more picture and pauses.
int g_nGameSpeed = 1;

namespace {

// The tile update's walk over the map (the logic object +0x28, +0x2C).
int gGroundX, gGroundY;

// 0x004B2DE0: per tick edge * edge / 2000 tiles, every 13th: a path's wear
// fades, a fish (the tile's objects flags, low nibble, high nibble clear)
// moves to a random neighbour with water and fish, and with a draw below
// 0x11EB an object 0xC1-0xD0 leaves the tile, below 0x1EB8 a pooled ripe
// plant on it ages (0x0040FCC0).
void UpdateGround()
{
    const int edge = gLandscapeSize;

    for (int count = edge * edge / 2000; count > 0; --count) {
        gGroundX += 13;
        if (gGroundX >= edge) {
            gGroundX -= edge;
            if (++gGroundY >= edge)
                gGroundY -= edge;
        }
        int tile = gGroundY * edge + gGroundX;
        FadePath(tile);
        unsigned char flags = g_pObjectFlags[tile];
        if ((flags & 0xF0) == 0 && (flags & 0xF) != 0) {
            int direction = (int)((g_gameLogic.Random() & 0xFF) % 6);
            unsigned int nx = (unsigned int)gGroundX + (direction == 0 || direction == 1 ? 1 : 0) -
                              (direction == 3 || direction == 4 ? 1 : 0);
            unsigned int ny = (unsigned int)gGroundY + (direction == 1 || direction == 2 ? 1 : 0) -
                              (direction == 4 || direction == 5 ? 1 : 0);
            if (nx < (unsigned int)edge && ny < (unsigned int)edge) {
                int next = (int)ny * edge + (int)nx;
                unsigned char other = g_pObjectFlags[next];

                if (gLandscape[next].type < 9 && (other & 0xF0) == 0 && (other & 0xF) != 0) {
                    g_pObjectFlags[next] = (unsigned char)(other + 1);
                    g_pObjectFlags[tile] = (unsigned char)(flags - 1);
                }
            }
        }
        unsigned int random = g_gameLogic.Random();

        if (random < 0x11EB && g_landscapeObjects.IsFading(tile))
            g_pFixedLayer[tile] = 0;
        if (random < 0x1EB8)
            g_landscapeObjects.Age(tile);
    }
}

}  // namespace

static void TraceRun(const char *text)
{
    S4TRACE("--> %s: seed 0x%08x, counter %u", text, g_gameLogic.seed, g_gameLogic.calls);
}

// CGameRun::Run 0x004E5030, with the original's trace lines; the tick runs
// from 1 (the network's gate 0x00579640 counts it before Run). The parts
// reconstructed so far: Logic::Update 0x004B2860's queued orders (0x004AAA80)
// and CMapObjectMgr's logic update 0x00476470, the script, the fog (where
// Tiling::Update's 0x005226A0 belongs). Not yet: camera follow 0x004E4BD0,
// 0x004CAF90, the rest of Logic::Update, the AI, tiling, animals, sound,
// economy sectors, minimap and statistics updates, the sync checks of
// 0x004C54A0 (every 256 ticks, messages 0xFA3/0xFA6).
void LogicTick()
{
    g_gameLogic.tick = ++gTick;
    g_nS4LogicTick = gTick;
    S4TRACE("==> GameRun::Run(): tick %u, seed 0x%08x, counter %u", gTick, g_gameLogic.seed, g_gameLogic.calls);
    TraceRun("Logic::Update()");
    // CInputProcessor's update 0x004AAA80
    InputUpdateMarkers();
    InputRunNetMessages(gTick);
    MapObjectsLogicUpdate();
    EcoSectorsUpdate();
    UpdateGround();
    TraceRun("AI::Update()");
    ResourceMapUpdate();
    TraceRun("Tiling::Update()");
    if (g_pFogging != NULL)
        g_pFogging->Tick(gTick);
    TraceRun("Script::Update()");
    if (g_pScriptManager != NULL)
        g_pScriptManager->Tick(gTick);
    TraceRun("Animal::Update()");
    AnimalMgrUpdate();
    TraceRun("Sound::Update()");
    TraceRun("EcoSector::Update()");
    TraceRun("Minimap::Update()");
    TraceRun("Statistic::Update()");
    TraceRun("End of CGameRun::Run()");
    if (g_nS4Trace)
        S4TraceFlush();
}

// The game GUI's dialogs open at the start (s4ref, Tutorial 1: layer 0
// dialog 0, layer 1 dialog 0x42, layer 2 dialog 9, layer 6 dialog 3).

// 0x004C6150: the GUI set of the local player's tribe, and 0x004C6F10: a
// new GUI engine on it with dialog 0; the GUI manager (0x0055F7A0, event
// 0x272) opens the others.
void InitGameGui()
{
    unsigned int size;
    int tribe = g_pGameSettings->m_nTribe[0];
    const char *path = tribe == 1   ? "Menu\\GUISetVikings.DAT"
                       : tribe == 2 ? "Menu\\GUISetMayas.DAT"
                       : tribe == 4 ? "Menu\\GUISetTrojans.DAT"
                                    : "Menu\\GUISetRomans.DAT";

    delete[] g_pStartScreensGuiSet;
    g_pStartScreensGuiSet = FileExLoad(path, &size);
    delete g_pGuiEngine;
    // The engine's switch to the game mode (0x004ECC90) makes new GUI
    // surfaces: the front end's keep their sizes otherwise.
    for (int layer = 0; layer < 14; ++layer)
        g_pGfxEngine->DestroyGuiSurface(layer);
    // 0x004ECC90 with a game running (0x00A32A04): the GUI images of the
    // local player's tribe, Gfx file 9 (Romans), 19 (Vikings), 29 (Mayas)
    // or 39 (Trojans); the menu's file 0 is closed until the menu.
    int gfxFile = tribe == 1 ? 19 : tribe == 2 ? 29 : tribe == 4 ? 39 : 9;
    if (!g_pGfxManager->EnableGfxFile(gfxFile, 9, true))
        S4LogAlways("game: GUI graphics Gfx\\%d.gfx not loaded", gfxFile);
    else
        g_pGfxManager->DisableGfxFile(0);
    g_pGuiEngine = new IGuiEngine;
    if (g_pStartScreensGuiSet == NULL ||
        !g_pGuiEngine->Init(g_pGfxEngine, g_pGfxManager, g_pStartScreensGuiSet, 0, GameMainCallback,
                            g_nLanguage)) {
        S4LogAlways("game: GUI set %s not loaded", path);
        return;
    }
    S4Log("unported: GUI manager 0x0055F7A0 (opens the dialogs on event 0x272)");
    // The text window (dialog 0x42) opens with the first text
    // (GameGuiOnEvent, event 0x263).
    g_pGuiEngine->OpenDialog(9, BuildMenuCallback);
    g_pGuiEngine->OpenDialog(3, BuildPagesCallback);
    ShowBasicBuildPage();
}

// Port: back to the main menu, the start screens' GUI is made again
// (the original frees it in 0x004C6430 and the menu reloads it).
void ShutdownGameGui()
{
    g_pGuiEngine->SetCtrlStatusCallback(NULL);
    for (int dialog = 0; dialog < 0x50; ++dialog)
        g_pGuiEngine->CloseDialog(dialog);
    delete g_pGuiEngine;
    g_pGuiEngine = NULL;
    for (int layer = 0; layer < 14; ++layer)
        g_pGfxEngine->DestroyGuiSurface(layer);
    // 0x004ECC90 without a game: the tribes' GUI files closed (0x00587EA0),
    // the menu's file 0 again.
    for (int file = 9; file <= 39; file += 10)
        g_pGfxManager->DisableGfxFile(file);
    g_pGfxManager->EnableGfxFile(0, 9, true);
    delete[] g_pStartScreensGuiSet;
    g_pStartScreensGuiSet = NULL;
}

// 0x004B2800: the start goods of a map that asks for them (settings
// +0x24 == 1, the free maps): for each slot of the game with a player
// (kind 1 a human, 2/3 an AI), the game's resources level (1 few - 3
// many) at its start position; AI 0 for a human, else kind - 1.
void CreateStartResources(const CGameSettings &settings)
{
    BBSupportTracePrintF(1, "game: start resources (map data %d, level %d, %d slots)", settings.m_nEditable,
                         settings.m_nResources, settings.m_nPlayerSlots);
    if (settings.m_nEditable != 1)
        return;
    for (int i = 0; i < settings.m_nPlayerSlots && i < kSettingsPlayers; ++i) {
        int kind = settings.m_nSlotKind[i];

        if (kind == 0)
            continue;
        g_pScriptManager->CreateStartResources(settings.m_nResources, settings.m_nStartX[i], settings.m_nStartY[i],
                                               i + 1, kind == 1 ? 0 : kind - 1);
    }
}

// 0x0047EC40: the script file Script\<folder><map>.txt (game.lib, or loose)
// goes before the map's chunk; a chunk "$folder\$" names only the folder.
unsigned char *ScriptFile(const std::string &path, const unsigned char *chunk, unsigned int size,
                          unsigned int *scriptSize)
{
    std::string name = "Script\\";
    unsigned int end = size, start = 0;

    while (chunk != NULL && end > 0 && chunk[end - 1] <= 0x20)
        --end;
    while (chunk != NULL && start < end && chunk[start] <= 0x20)
        ++start;
    if (end - start > 2 && chunk[start] == '$' && chunk[end - 1] == '$' && end - start - 2 < 0x40 &&
        chunk[end - 2] == '\\')
        name.append((const char *)chunk + start + 1, end - start - 2);
    // 0x0047EF90
    std::string::size_type slash = path.find_last_of("\\/");
    std::string file = slash == std::string::npos ? path : path.substr(slash + 1);

    if (file.size() <= 4 || (_stricmp(file.c_str() + file.size() - 4, ".map") != 0 &&
                             _stricmp(file.c_str() + file.size() - 4, ".edm") != 0))
        return NULL;
    name += file.substr(0, file.size() - 3) + "txt";

    FILE *loose = S4FOpen(name.c_str(), "rb");
    unsigned char *script = NULL;

    if (loose != NULL) {
        fseek(loose, 0, SEEK_END);
        *scriptSize = (unsigned int)ftell(loose);
        fseek(loose, 0, SEEK_SET);
        script = new unsigned char[*scriptSize];
        if (fread(script, 1, *scriptSize, loose) != *scriptSize) {
            delete[] script;
            script = NULL;
        }
        fclose(loose);
    } else if (const SLibFile *entry = LibFind(name.c_str())) {
        *scriptSize = entry->size;
        script = new unsigned char[*scriptSize];
        if (!LibRead(entry, script)) {
            delete[] script;
            script = NULL;
        }
    }
    return script;
}

// 0x0050CCE0 -> 0x00512650 -> 0x00503540 -> 0x005037D0: an AI's settlement starts with one
// draw of its attack module. Port: the AI is not in yet, so only the draw, once for every
// AI slot that owns a settler or building (Tutorial 5: player 2 of 2 AI slots).
void StartAIDraws(const CGameSettings &settings)
{
    for (int i = 0; i < settings.m_nPlayerSlots && i < kSettingsPlayers; ++i) {
        if (settings.m_nSlotKind[i] < 2)
            continue;
        for (unsigned int id = 1; id < 0x10000; ++id) {
            IEntity *entity = GetEntity(id);
            int owner = 0;

            if (entity != NULL && entity->m_nKind == 1)
                owner = static_cast<CSettler *>(entity)->m_nOwner >> 4;
            else if (entity != NULL && entity->m_nKind == 8)
                owner = static_cast<CBuilding *>(entity)->m_nOwner >> 4;
            if (owner == i + 1) {
                g_gameLogic.Random();
                break;
            }
        }
    }
}

// 0x004E480D, 0x0047EC40 (the map's script chunk) and 0x004E4A01: the
// map's Lua script, started with the game.
void StartScript(const std::string &path)
{
    unsigned int size;
    unsigned char *data = MapFileLoadChunk(path.c_str(), kChunkScript, &size);

    DWORD start = timeGetTime();

    delete g_pScriptManager;
    g_pScriptManager = new CGameScriptManager;
    DWORD created = timeGetTime();
    unsigned int scriptSize = 0;
    unsigned char *script = ScriptFile(path, data, size, &scriptSize);

    if (script != NULL) {
        g_pScriptManager->LoadScript(script, scriptSize);
        delete[] script;
    } else if (data != NULL) {
        // Without the blanks and control bytes at both ends (the chunk ends
        // with a NUL).
        unsigned int start = 0;

        while (size > 0 && data[size - 1] <= 0x20)
            --size;
        while (start < size && data[start] <= 0x20)
            ++start;
        if (size - start > 2 && data[start] == '$' && data[size - 1] == '$') {
            S4Log("game: no script file for %s", path.c_str());
        } else {
            g_pScriptManager->LoadScript(data + start, size - start);
        }
    } else {
        S4Log("game: no script (chunk 0x10) in %s", path.c_str());
    }
    delete[] data;
    if (g_pGameSettings != NULL)
        CreateStartResources(*g_pGameSettings);
    g_pScriptManager->StartGame();
    gTick = 0;
    BBSupportTracePrintF(1, "game: script started (%lu ms, tables %lu ms)",
                         (unsigned long)(timeGetTime() - start), (unsigned long)(created - start));
}

class CStateGame : public CGameState {
public:
    CStateGame();                      // 0x004C4950
    ~CStateGame();
    bool Update();
    bool OnEvent(CEvn_Event &event);

private:
    // 0x004C75F0, the camera's part: the mouse and the cursor keys.
    void OnMouseMove(int x, int y);
    void EnableGuiInput(bool enable);
    void OnLeftDown(int x, int y);
    void OnLeftUp(int x, int y);
    void OnRightDown(int x, int y);
    void OnRightUp(int x, int y);

    bool RenderPicture();              // 0x004C6110

    bool m_bRunning;
    bool m_bLeftDown;                  // +0xA8
    bool m_bRightDown;                 // +0xA9
    bool m_bDragging;                  // +0xAA: the right button scrolls
    bool m_bMiniMap;                   // +0xAC: the left button went down on the minimap
    int m_nRightX, m_nRightY;          // +0x98, +0x9C: where the right button went down
    int m_nLeftX, m_nLeftY;            // where the left button went down
    int m_nCentreX, m_nCentreY;        // +0xA0, +0xA4: the pointer's place while scrolling
    int m_nEdgeX, m_nEdgeY;            // +0xB4 (1 left, 2 right), +0xB8 (3 top, 4 bottom)
    DWORD m_nNextTick;                 // +0x04: when the next logic tick is due (0: not yet)
    DWORD m_nRenderTime;               // +0x08: how long the last RenderFrame took
    DWORD m_nRendered;                 // +0x0C: bit 31 per Update that drew a picture, shifted each Update
    bool m_bSkipMinute;                // +0x1C: F12, the next Update runs 840 ticks without pictures
    bool m_bStarted;                   // +0x1D: the game runs (else Update only draws)
    bool m_bTicksStopped;              // +0x1E: no logic ticks (the pictures go on)
    bool m_bGuiInput;                  // +0x1F: the GUI takes input (1 from the constructor)
    bool m_bDrawn;                     // +0x85: this Update drew a picture
    bool m_bCheats;                    // +0xDA: the chat line "!incubation2" (not ported)
    bool m_bGameOver;                  // +0x54: event 0x37, the game is decided
    int m_nWinner;                     // +0x58: the winning team (event 0x37's wParam)
    bool m_bLeave;                     // +0xDB: event 0x17, the game ends at the next tick
    unsigned int m_nRenderSlice;       // 0x007B65B0: GFXOPTIONS RenderSlice
};

// 0x00402790, the landscape part: the tiles as the map has them.
bool LoadLandscape(const std::string &path)
{
    unsigned int size;
    unsigned char *data = MapFileLoadChunk(path.c_str(), kChunkLandscape, &size);
    int edge = g_pGameSettings->m_nSize;

    if (data == NULL || edge <= 0 || size < (unsigned int)(edge * edge * 4)) {
        delete[] data;
        S4LogAlways("game: no landscape (chunk 0xD) in %s", path.c_str());
        return false;
    }
    delete[] (unsigned char *)gLandscape;
    gLandscape = (T_GFX_MAP_ELEMENT *)data;
    gLandscapeSize = edge;
    return true;
}

// The map's entities: 0x00402790's object part (chunk 6), then (in the
// order of the ids s4ref gives them) the buildings (chunk 8),
// the settlers (chunk 7) and the piles (chunk 9).
void LoadMapObjects(const std::string &path)
{
    static const int kChunks[] = {kChunkObjects, kChunkBuildings, kChunkSettlers, kChunkPiles};
    DWORD start = timeGetTime();

    g_pGfxManager->EnableGameFiles();
    MapObjectsInit(gLandscapeSize);
    gGroundX = gGroundY = 0;
    g_landscapeObjects = CLandscapeObjectMgr();
    g_landscapeObjects.LoadObjectInfo();
    LoadBuildingInfo();
    LoadSettlerValues();
    SettlerMgrInit();
    VehicleMgrInit();
    EcoSectorsInit();
    for (unsigned int i = 0; i < sizeof(kChunks) / sizeof(kChunks[0]); ++i) {
        unsigned int size;
        unsigned char *data = MapFileLoadChunk(path.c_str(), kChunks[i], &size);

        if (data == NULL) {
            S4Log("game: no chunk %d in %s", kChunks[i], path.c_str());
            continue;
        }
        if (kChunks[i] == kChunkObjects) {
            g_landscapeObjects.LoadMapTiles(data, size, gLandscapeSize, gLandscape);
            // 0x00402790: the owners (byte 1) into the tiling's start.
            if (g_pTiling == NULL)
                g_pTiling = new CTiling;
            g_pTiling->Init(gLandscape, gLandscapeSize, data, size);
            g_landscapeObjects.LoadMapObjects(data, size, gLandscapeSize);
        }
        else if (kChunks[i] == kChunkBuildings)
            LoadBuildings(data, size);
        else if (kChunks[i] == kChunkSettlers)
            LoadSettlers(data, size);
        else
            LoadPiles(data, size);
        delete[] data;
    }
    EcoSectorsStart();
    AnimalMgrInit();
    g_pGfxEngine->SetObjectLayerAccess(GetEntityGfxInfo, g_pMovingLayer, g_pFixedLayer);
    // The effects (the panel 0x00A32A28's +0x24, IGfxEffects for the engine).
    if (g_pEffects == NULL)
        g_pEffects = new CEffects;
    g_pEffects->Clear();
    g_nWorldCursor = 0;
    g_pGfxEngine->SetEffectSystemInterfacePtr(g_pEffects);
    BBSupportTracePrintF(1, "game: map objects loaded (%lu ms)", (unsigned long)(timeGetTime() - start));
}

CStateGame::CStateGame()
    : m_bRunning(false), m_bLeftDown(false), m_bRightDown(false), m_bDragging(false), m_bMiniMap(false), m_nRightX(0),
      m_nRightY(0), m_nLeftX(0), m_nLeftY(0), m_nCentreX(0), m_nCentreY(0), m_nEdgeX(0), m_nEdgeY(0),
      m_nNextTick(0), m_nRenderTime(0), m_nRendered(0), m_bSkipMinute(false), m_bStarted(false), m_bTicksStopped(false),
      m_bGuiInput(true), m_bDrawn(false), m_bCheats(false), m_bGameOver(false), m_nWinner(0), m_bLeave(false)
{
    g_nGameSpeed = 1;
    // 0x004C48C0: a config value (section, key, default 0x40).
    m_nRenderSlice = CConfigManager::Instance()->GetInt("GFXOPTIONS", "RenderSlice", 0x40);
    S4Log("unported: CGameRun::Init 0x004E4710 (landscape only)");
    S4TRACE("==> CGameRun::Init()...");
    if (g_pGameSettings == NULL || !LoadLandscape(g_pGameSettings->m_mapPath))
        return;
    // 0x004C7230: the sound settings and the local player's tribe's music.
    StartGameMusic(PlayerTribe(g_nLocalPlayer));
    // 0x004EC900 / 0x004EC270: the reload callback and the engine.
    g_pGfxEngine->SetReloadCallback(CGfxManager::ReloadLandscape);
    // GameSettings.cfg LandscapeHardware / TextureQuality (CGameSettings
    // hands them to InitEngine; ObjectHardware is not done).
    if (!g_pGfxEngine->InitLandscape(kGuiWidth,
                                     CConfigManager::Instance()->GetInt("GAMESETTINGS", "LandscapeHardware", 0) != 0,
                                     CConfigManager::Instance()->GetInt("GAMESETTINGS", "TextureQuality", 0) != 0))
        return;
    // 0x004EC21A: the minimap in the GUI's top left corner.
    g_pGfxEngine->EnableMiniMap(true, 15, 8, g_hMainWindow);
    // 0x004EC900: the owners' colours; 0x004F0A60 and the minimap
    // buttons' first event 0x6A (port: s4ref's start shows the buildings,
    // specialists and settlers, mask 7; the event's source is not found).
    g_pGfxEngine->SetOwnerIDCallback(MiniMapOwner);
    SetMiniMapMask(7);
    // 0x004C64B0
    g_pGfxEngine->SetMiniMapColorCallback(MiniMapColour);
    g_pGfxEngine->SetGfxLayerAccess(gLandscapeSize, gLandscape);
    // 0x004C64B0: the placement markers' icons and callbacks.
    if (g_pGfxManager != NULL)
        g_pGfxManager->PutIcons();
    g_pGfxEngine->SetIconCallbacks(InputIconRow, InputIcon);
    LoadMapObjects(g_pGameSettings->m_mapPath);
    // Port: the border stones (0x00587400); the original hands them over
    // in the reload callback, the port's game Gfx files (EnableGameFiles in
    // LoadMapObjects) are only there from now on.
    g_pGfxManager->LoadLandscapeObjects();
    // 0x00522500 (the tiling's start): the fog on the landscape.
    g_pFogging = new CFogging;
    g_pFogging->Init(gLandscape, gLandscapeSize);
    gCamera.mapWidth = gLandscapeSize;
    gCamera.margin = 0;
    gCamera.x = gCamera.y = 0;
    gCamera.triangle = kTriangleSize;
    g_pGfxEngine->SetCameraMode(1);
    ApplyCamera(gCamera);
    CentreCamera(gCamera, g_pGameSettings->m_nStartX[0], g_pGameSettings->m_nStartY[0]);
    BBSupportTracePrintF(1, "game: start (%d, %d), camera %d %d", g_pGameSettings->m_nStartX[0],
                         g_pGameSettings->m_nStartY[0], gCamera.x, gCamera.y);
    InitGameGui();
    GuiLockInit();
    StartScript(g_pGameSettings->m_mapPath);
    StartAIDraws(*g_pGameSettings);
    // 0x004C64B0's end: the fog from the start resources' sight.
    g_pFogging->Reset();
    g_pGfxEngine->SetCursorShape(true, 0);
    m_bRunning = true;
    // Port: the original sets +0x1D once the game may start (not found
    // yet; a local game starts at once).
    m_bStarted = true;
}

CStateGame::~CStateGame()
{
    GuiLockShutdown();
    delete g_pScriptManager;
    InputShutdown();
    if (m_bRunning)
        ShutdownGameGui();
    g_pGfxEngine->EnableMiniMap(false, 15, 8, g_hMainWindow);
    g_pGfxEngine->SetMiniMapColorCallback(NULL);
    g_pGfxEngine->SetOwnerIDCallback(NULL);
    g_pGfxEngine->SetObjectLayerAccess(NULL, NULL, NULL);
    g_pGfxEngine->SetEffectSystemInterfacePtr(NULL);
    g_nWorldCursor = 0;
    if (g_pEffects != NULL)
        g_pEffects->Clear();
    g_pGfxEngine->EnableIconLayer(false);
    g_pGfxEngine->SetIconCallbacks(NULL, NULL);
    g_pGfxEngine->SetGfxObject(NULL);
    // 0x00522660: the tiling's end clears the fog (vtable +0x0C).
    delete g_pFogging;
    g_pFogging = NULL;
    delete g_pTiling;
    g_pTiling = NULL;
    MapObjectsShutdown();
    g_pGfxEngine->ShutdownLandscape();
    g_pGfxEngine->SetGfxLayerAccess(0, NULL);
    delete[] (unsigned char *)gLandscape;
    gLandscape = NULL;
}

// 0x004C6110: RenderFrame, timed (the Update loop keeps drawing while the
// next tick is further away than this).
bool CStateGame::RenderPicture()
{
    DWORD start = timeGetTime();
    bool result = g_pGfxEngine->RenderFrame(false, false);

    m_bDrawn = true;
    m_nRenderTime = timeGetTime() - start;
    return result;
}

// 0x004C54A0: one logic tick per call. Ahead of time it draws pictures
// until the next one would end after the tick is due, shows each and
// sleeps the rest; behind time it skips the picture while the shifted
// history is at least RenderSlice (with the default 0x40: a picture in
// the last 25 calls), and it never drops ticks, so the game keeps its
// pace and catches up without pictures. Not yet:
// the first call's GUI messages (+0xD9), the network's tick gate
// (0x00579640), the sync checks, the extra picture of 0x007B93E4. With
// F12 (+0x1C) the call runs 840 ticks without pictures between them, the
// messages dispatched after each, then shows a picture and starts the
// clock anew.
bool CStateGame::Update()
{
    if (!m_bRunning) {
        RequestGameState(CreateStateMainMenu, 0);
        return true;
    }
    m_bDrawn = false;
    if (g_nGameSpeed == 0)
        return true;
    DWORD period;
    bool skip = false;

    if (g_nGameSpeed == 99) {
        period = 71;
        g_nGameSpeed = 0;
        RenderPicture();
        g_pGfxEngine->ShowFrame();
    } else if (g_nGameSpeed == 1) {
        period = 71;
    } else if (g_nGameSpeed == 2) {
        period = 47;
    } else {
        period = 71 / (unsigned int)(g_nGameSpeed - 1);
    }
    // 0x004CA9B0 (BorderScroll and full screen)
    if (BorderScroll())
        EdgeScroll(gCamera, m_nEdgeX, m_nEdgeY);
    if (!g_pEventEngine->DispatchSystemMessages())
        return false;
    if (!m_bStarted) {
        S4_PROF_BEGIN(S4_PROF_GUI);
        g_pGuiEngine->RenderGui();
        S4_PROF_END(S4_PROF_GUI);
        RenderPicture();
        g_pGfxEngine->ShowFrame();
        return true;
    }
    if (m_nNextTick == 0)
        m_nNextTick = timeGetTime();
    DWORD now = timeGetTime();

    S4_PROF_BEGIN(S4_PROF_GUI);
    g_pGuiEngine->RenderGui();
    S4_PROF_END(S4_PROF_GUI);
    m_nRendered >>= 1;
    if ((int)(now - m_nNextTick) < 0) {
        RenderPicture();
        m_nRendered |= 0x80000000;
        while (timeGetTime() + m_nRenderTime < m_nNextTick) {
            g_pGfxEngine->ShowFrame();
            if (!g_pEventEngine->DispatchSystemMessages())
                return false;
            S4_PROF_BEGIN(S4_PROF_GUI);
            g_pGuiEngine->RenderGui();
            S4_PROF_END(S4_PROF_GUI);
            RenderPicture();
        }
        int late = (int)(timeGetTime() - m_nNextTick);

        if (late < 0) {
            S4_PROF_BEGIN(S4_PROF_IDLE);
            Sleep((DWORD)-late);
            S4_PROF_END(S4_PROF_IDLE);
        }
    } else if (m_nRendered < m_nRenderSlice) {
        RenderPicture();
        m_nRendered |= 0x80000000;
    } else {
        skip = true;
    }
    if (!m_bTicksStopped) {
        if (!g_pEventEngine->DispatchSystemMessages())
            return false;
        // the port has no network game (+0x84), which ends the skip at once
        for (int ticks = 1;; ++ticks) {
            if (m_bLeave) {
                // 0x004C5B90: the game ends. A tutorial goes back to the
                // main menu in mode 3 (the tutorial list). Not yet: the
                // statistics, the network's end (0xFA2), the campaigns'
                // next missions and the other modes.
                m_bLeave = false;
                if (g_pGameSettings->m_nGameKind != 4)
                    S4Log("unported: the game's end (0x004C5B90) of game kind %d", g_pGameSettings->m_nGameKind);
                RequestGameState(CreateStateMainMenu, g_pGameSettings->m_nGameKind == 4 ? 3 : 0);
                return true;
            }
            S4_PROF_BEGIN(S4_PROF_LOGIC);
            LogicTick();
            S4_PROF_END(S4_PROF_LOGIC);
            if (!m_bSkipMinute)
                break;
            if (ticks >= 0x348) {
                if (!skip)
                    g_pGfxEngine->ShowFrame();
                g_pGfxEngine->RenderFrame(true, false);
                m_bSkipMinute = false;
                m_nNextTick = timeGetTime() + period;
                skip = false;
                break;
            }
            if (!g_pEventEngine->DispatchSystemMessages())
                return false;
        }
    }
    if (!skip)
        g_pGfxEngine->ShowFrame();
    m_nNextTick += period;
    return true;
}

// 0x004C75F0, the parts reconstructed so far: the camera (cursor keys,
// the screen's edges, dragging with the right button), F12 (0x004C91BF)
// and the speed on Numpad 1-6 (0x004C940E). Port: Escape
// leaves to the main menu (the original opens its menu); the selection
// frame, clicks on the map and the minimap, and zooming with both
// buttons are not reconstructed yet.
bool CStateGame::OnEvent(CEvn_Event &event)
{
    InputOnEvent(event);
    if (GameGuiOnEvent(event))
        return true;
    int x = (int)(event.m_event.position & 0xFFFF), y = (int)(event.m_event.position >> 16);
    switch (event.m_event.type) {
    case 0x12:
        // Tutorial.SetZoom: the zoom (+0x3C) and the view's size (+0x34,
        // +0x38) from the level; the port has one zoom only.
        if (event.m_event.position != 1)
            S4Log("unported: zoom level %u (0x004C75F0 event 0x12)", event.m_event.position);
        return true;
    case 0x17:
        m_bLeave = true;
        return true;
    case 0x37:
        // The game decided (Tutorial.Won, the victory checks): wParam the
        // winning team. A tutorial (0x005839F0: kind 4) keeps only that.
        // Not yet: the end dialog (0x261), the statistics (0x004F5BB0,
        // 0x0057BC80, 0x004BA860).
        if (!m_bGameOver) {
            m_nWinner = (int)event.m_event.flags;
            m_bGameOver = true;
            if (g_pGameSettings->m_nGameKind != 4)
                S4Log("unported: the game's end for team %d (0x004C75F0 event 0x37)", m_nWinner);
        }
        return true;
    case 0x13:
        // Map.SetScreenPos (0x004CAA30)
        CentreCamera(gCamera, (int)event.m_event.position, (int)event.m_event.flags);
        return true;
    case kEvnChar:
        if (event.m_event.flags == 0x1B) {
            RequestGameState(CreateStateMainMenu, 0);
            return true;
        }
        break;
    case kEvnMouseMove:
        // negative coordinates count as 0
        if ((int)event.m_event.position < 0)
            y = 0;
        if ((short)event.m_event.position < 0)
            x = 0;
        OnMouseMove(x, y);
        return true;
    case kEvnLeftDown:
        OnLeftDown(x, y);
        return true;
    case kEvnLeftUp:
        OnLeftUp(x, y);
        return true;
    case kEvnRightDown:
        OnRightDown(x, y);
        return true;
    case kEvnRightUp:
        OnRightUp(x, y);
        return true;
    case kEvnKeyDown: {
        // six steps per key (the key repeat moves on)
        int step = ScrollStep() * 6;
        switch (event.m_event.flags) {
        case VK_LEFT: gCamera.x -= step; break;
        case VK_RIGHT: gCamera.x += step; break;
        case VK_UP: gCamera.y -= step; break;
        case VK_DOWN: gCamera.y += step; break;
        case VK_F12:
            m_bSkipMinute = true;
            return true;
        case VK_NUMPAD0 + 1: case VK_NUMPAD0 + 2: case VK_NUMPAD0 + 3:
        case VK_NUMPAD0 + 4: case VK_NUMPAD0 + 5: case VK_NUMPAD0 + 6:
            // not in a network game, without cheats up to Numpad 3
            if (g_pGameSettings == NULL || g_pGameSettings->m_nGameKind == 2 ||
                (!m_bCheats && event.m_event.flags > VK_NUMPAD0 + 3))
                return false;
            g_nGameSpeed = (int)event.m_event.flags - VK_NUMPAD0;
            return true;
        default: return false;
        }
        ApplyCamera(gCamera);
        return true;
    }
    }
    return false;
}

// Event 5.
void CStateGame::OnMouseMove(int x, int y)
{
    if (!m_bLeftDown && !m_bRightDown) {
        int width = g_pGfxEngine->GetOutputWidth(), height = g_pGfxEngine->GetOutputHeight();

        m_nEdgeX = x == 0 ? 1 : x == width - 1 ? 2 : 0;
        m_nEdgeY = y == 0 ? 3 : y == height - 1 ? 4 : 0;
        return;
    }
    if (m_bLeftDown || BorderScroll())
        return;
    if (!m_bDragging) {
        // more than 4 pixels from where the button went down: scroll,
        // with the pointer held in the middle of the screen
        if (abs(x - m_nRightX) <= 4 && abs(y - m_nRightY) <= 4)
            return;
        m_bDragging = true;
        g_pGfxEngine->FixCursor(true);
        POINT where;
        GetCursorPos(&where);
        ScreenToClient(g_hMainWindow, &where);
        m_nRightX = where.x;
        m_nRightY = where.y;
        m_nCentreX = g_pGfxEngine->GetOutputWidth() / 2;
        m_nCentreY = g_pGfxEngine->GetOutputHeight() / 2;
        where.x = m_nCentreX;
        where.y = m_nCentreY;
        ClientToScreen(g_hMainWindow, &where);
        SetCursorPos(where.x, where.y);
        return;
    }
    int width = g_pGfxEngine->GetOutputWidth(), height = g_pGfxEngine->GetOutputHeight();
    if (x > width || y > height) {
        SetCursorPos(width / 2, height / 2);
        return;
    }
    gCamera.x += x - m_nCentreX;
    gCamera.y += y - m_nCentreY;
    ApplyCamera(gCamera);
    if (x != m_nCentreX || y != m_nCentreY) {
        POINT where = {m_nCentreX, m_nCentreY};
        ClientToScreen(g_hMainWindow, &where);
        SetCursorPos(where.x, where.y);
    }
}

// Event 7.
// 0x004C75F0 events 7-10: the GUI's input on or off (+0x1F), only on a
// change.
void CStateGame::EnableGuiInput(bool enable)
{
    if (m_bGuiInput == enable)
        return;
    g_pGuiEngine->EnableEventInput(enable);
    m_bGuiInput = enable;
}

void CStateGame::OnLeftDown(int x, int y)
{
    int mx, my;

    // 0x004C7D64: on the minimap the camera goes to the point (the
    // middle of the screen on that place), the map takes no click.
    if (!m_bTicksStopped && !m_bRightDown && MiniMapPoint(x, y, mx, my)) {
        int triangle = gCamera.triangle >> 16;

        EnableGuiInput(false);
        m_bMiniMap = true;
        gCamera.x = (int)((unsigned int)(triangle * mx * gCamera.mapWidth) / 0xA0);
        gCamera.y = (int)((unsigned int)(triangle * my * gCamera.mapWidth) / 0xA0);
        gCamera.x -= gCamera.y / 2;
        gCamera.y /= 2;
        ApplyCamera(gCamera);
        m_bLeftDown = false;
        return;
    }
    // The GUI takes no input while a button is held on the map; a menu
    // that left it off (the tutorials' list) is undone by the first click
    // on the map, which the GUI does not see.
    if (!m_bTicksStopped)
        EnableGuiInput(false);
    m_bLeftDown = true;
    m_nLeftX = x;
    m_nLeftY = y;
}

// Event 8: a click selects at the map point (event 0x1DD), a drag of more
// than 4 pixels in the rectangle (0x1DE). Not yet: the frame while
// dragging (DrawRectangle, 0x1DF), Shift to add (the event's flags), the
// minimap, both buttons.
void CStateGame::OnLeftUp(int x, int y)
{
    if (!m_bTicksStopped)
        EnableGuiInput(true);
    m_bMiniMap = false;
    if (!m_bLeftDown)
        return;
    m_bLeftDown = false;
    if (m_bRightDown || x < kGuiWidth)
        return;
    if (abs(x - m_nLeftX) <= 4 && abs(y - m_nLeftY) <= 4) {
        unsigned int tile;
        if (!IGfxEngine::GetClosestMapPoint(m_nLeftX, m_nLeftY, tile))
            return;
        // State 4: event 0x1DD places the building (handler 5).
        if (InputState() == 4)
            InputPlaceAt(tile);
        else
            InputSelectAt(tile, false);
        return;
    }
    InputSelectBox(m_nLeftX, m_nLeftY, x, y, false);
}

// Event 9: on the minimap (0x004C84B6) the selection goes to that tile
// (event 0x1E0, as a right click on the map). Not yet: both buttons (zoom).
void CStateGame::OnRightDown(int x, int y)
{
    int mx, my;

    if (!m_bTicksStopped && MiniMapPoint(x, y, mx, my)) {
        int triangle = gCamera.triangle >> 16, width = triangle * gCamera.mapWidth;
        int tileX = (int)((unsigned int)(mx * width) / 0xA0) / triangle;
        int tileY = (int)((unsigned int)(my * width) / 0xA0) / triangle;

        if (tileX <= 0 || tileY <= 0)
            tileX = tileY = 0;
        // State 4: event 0x1E0 ends the placement (handler 1).
        if (InputState() == 4)
            InputCancel();
        else
            InputSendSelection((unsigned int)tileY << 16 | (unsigned int)tileX, 0);
        return;
    }
    if (!m_bTicksStopped)
        EnableGuiInput(false);
    m_bRightDown = true;
    if (m_bLeftDown)
        return;
    SetCapture(g_hMainWindow);
    m_nRightX = x;
    m_nRightY = y;
}

// Event 10: the end of scrolling puts the pointer back where it was; a
// click without scrolling sends the selection to the map point (event
// 0x1E0, flags 0 without modifier keys).
void CStateGame::OnRightUp(int x, int y)
{
    if (!m_bRightDown)
        return;
    m_bRightDown = false;
    m_bLeftDown = false;
    ReleaseCapture();
    if (!m_bTicksStopped)
        EnableGuiInput(true);
    if (!m_bDragging) {
        unsigned int tile;
        // State 4: event 0x1E0 ends the placement (handler 1).
        if (InputState() == 4) {
            InputCancel();
            return;
        }
        if (x >= kGuiWidth && InputSelectionCount() > 0 && IGfxEngine::GetClosestMapPoint(x, y, tile))
            InputSendSelection(tile, 0);
    } else {
        POINT where = {m_nRightX, m_nRightY};

        m_bDragging = false;
        g_pGfxEngine->FixCursor(false);
        ClientToScreen(g_hMainWindow, &where);
        SetCursorPos(where.x, where.y);
    }
}

}  // namespace

// 0x004C4850
CGameState *CreateStateGame(int)
{
    return new CStateGame;
}
