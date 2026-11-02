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
#include "s4_platform.h"
#include "s4_prof.h"
#include "S4Main.h"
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
#include "MapObjects/DecoObject.h"
#include "MapObjects/Building/Building.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Pile/Pile.h"

extern CGfxManager *g_pGfxManager;
extern HWND g_hMainWindow;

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

T_GFX_MAP_ELEMENT *gLandscape;         // 0x006829A0
int gLandscapeSize;                    // 0x006829A8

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

DWORD gLastFrame;
unsigned int gTick;                    // the logic ticks (0x00A32A04 +0x20)
DWORD gNextTick;                       // the time of the next logic tick

// 0x004C54A0: a logic tick every 71 ms (CGameRun::Run 0x004E5030: the
// network's messages, Logic::Update with CMapObjectMgr's logic update
// 0x00476470, the script, ...). Port: at most 4 ticks to catch up, then
// the time is dropped; not yet: the AI, tiling, animals, sound, economy
// sectors, minimap and statistics updates, the trace's seed lines.
enum { kTickTime = 71, kMaxCatchUp = 4 };

void LogicTick()
{
    InputRunMessages();
    MapObjectsLogicUpdate();
    if (g_pScriptManager != NULL)
        g_pScriptManager->Tick(gTick);
    g_gameLogic.tick = ++gTick;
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
    // 0x004EC900 with a game running: the game GUI's images are Gfx file 9.
    if (!g_pGfxManager->EnableGfxFile(9, 9, true))
        S4LogAlways("game: GUI graphics Gfx\\9.gfx not loaded");
    g_pGuiEngine = new IGuiEngine;
    if (g_pStartScreensGuiSet == NULL ||
        !g_pGuiEngine->Init(g_pGfxEngine, g_pGfxManager, g_pStartScreensGuiSet, 0, GameMainCallback,
                            g_nLanguage)) {
        S4LogAlways("game: GUI set %s not loaded", path);
        return;
    }
    S4Log("unported: GUI manager 0x0055F7A0 (opens the dialogs on event 0x272)");
    g_pGuiEngine->OpenDialog(0x42, TextWindowCallback);
    // 0x00561430 (the GUI manager's layout): the text window at the
    // bottom, right of the panel.
    SGuiRect rect;
    if (g_pGuiEngine->GetDialogRect(0x42, rect))
        g_pGuiEngine->MoveDialog(0x42, 0xD1, (rect.top - rect.bottom) + g_pGfxEngine->GetOutputHeight() - 1);
    g_pGuiEngine->OpenDialog(9, BuildMenuCallback);
    g_pGuiEngine->OpenDialog(3, GameMainCallback);
    // Port: the page the GUI manager starts with (s4ref: the basic page).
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
    g_pGfxManager->EnableGfxFile(0, 9, true);
    delete[] g_pStartScreensGuiSet;
    g_pStartScreensGuiSet = NULL;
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
    if (data != NULL) {
        // 0x0047EC40: without the blanks and control bytes at both ends
        // (the chunk ends with a NUL). Not yet: a "$name$" chunk naming a
        // script file.
        unsigned int start = 0;

        while (size > 0 && data[size - 1] <= 0x20)
            --size;
        while (start < size && data[start] <= 0x20)
            ++start;
        g_pScriptManager->LoadScript(data + start, size - start);
        delete[] data;
    } else {
        S4Log("game: no script (chunk 0x10) in %s", path.c_str());
    }
    g_pScriptManager->StartGame();
    gTick = 0;
    gNextTick = timeGetTime() + kTickTime;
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
    void OnLeftDown(int x, int y);
    void OnLeftUp(int x, int y);
    void OnRightDown(int x, int y);
    void OnRightUp(int x, int y);

    bool m_bRunning;
    bool m_bLeftDown;                  // +0xA8
    bool m_bRightDown;                 // +0xA9
    bool m_bDragging;                  // +0xAA: the right button scrolls
    int m_nRightX, m_nRightY;          // +0x98, +0x9C: where the right button went down
    int m_nLeftX, m_nLeftY;            // where the left button went down
    int m_nCentreX, m_nCentreY;        // +0xA0, +0xA4: the pointer's place while scrolling
    int m_nEdgeX, m_nEdgeY;            // +0xB4 (1 left, 2 right), +0xB8 (3 top, 4 bottom)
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
    g_landscapeObjects = CLandscapeObjectMgr();
    g_landscapeObjects.LoadObjectInfo();
    LoadBuildingInfo();
    for (unsigned int i = 0; i < sizeof(kChunks) / sizeof(kChunks[0]); ++i) {
        unsigned int size;
        unsigned char *data = MapFileLoadChunk(path.c_str(), kChunks[i], &size);

        if (data == NULL) {
            S4Log("game: no chunk %d in %s", kChunks[i], path.c_str());
            continue;
        }
        if (kChunks[i] == kChunkObjects)
            g_landscapeObjects.LoadMap(data, size, gLandscapeSize);
        else if (kChunks[i] == kChunkBuildings)
            LoadBuildings(data, size);
        else if (kChunks[i] == kChunkSettlers)
            LoadSettlers(data, size);
        else
            LoadPiles(data, size);
        delete[] data;
    }
    // 0x00402790: dark land (landscape flag 0x40) also in the blocking
    for (int tile = 0; tile < gLandscapeSize * gLandscapeSize; ++tile) {
        if ((gLandscape[tile].flags & 0x40) != 0)
            g_pBlocking[tile] |= 4;
    }
    S4Log("unported: animals");
    g_pGfxEngine->SetObjectLayerAccess(GetEntityGfxInfo, g_pMovingLayer, g_pFixedLayer);
    BBSupportTracePrintF(1, "game: map objects loaded (%lu ms)", (unsigned long)(timeGetTime() - start));
}

CStateGame::CStateGame()
    : m_bRunning(false), m_bLeftDown(false), m_bRightDown(false), m_bDragging(false), m_nRightX(0),
      m_nRightY(0), m_nLeftX(0), m_nLeftY(0), m_nCentreX(0), m_nCentreY(0), m_nEdgeX(0), m_nEdgeY(0)
{
    S4Log("unported: CGameRun::Init 0x004E4710 (landscape only)");
    if (g_pGameSettings == NULL || !LoadLandscape(g_pGameSettings->m_mapPath))
        return;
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
    // 0x004C64B0
    g_pGfxEngine->SetGfxLayerAccess(gLandscapeSize, gLandscape);
    LoadMapObjects(g_pGameSettings->m_mapPath);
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
    g_pGfxEngine->SetCursorShape(true, 0);
    m_bRunning = true;
}

CStateGame::~CStateGame()
{
    delete g_pScriptManager;
    InputShutdown();
    if (m_bRunning)
        ShutdownGameGui();
    g_pGfxEngine->EnableMiniMap(false, 15, 8, g_hMainWindow);
    g_pGfxEngine->SetObjectLayerAccess(NULL, NULL, NULL);
    MapObjectsShutdown();
    g_pGfxEngine->ShutdownLandscape();
    g_pGfxEngine->SetGfxLayerAccess(0, NULL);
    delete[] (unsigned char *)gLandscape;
    gLandscape = NULL;
}

bool CStateGame::Update()
{
    if (!m_bRunning) {
        RequestGameState(CreateStateMainMenu, 0);
        return true;
    }
    DWORD now = timeGetTime();
    if ((int)(now - gNextTick) >= 0) {
        S4_PROF_BEGIN(S4_PROF_LOGIC);
        for (int ticks = 0; ticks < kMaxCatchUp && (int)(now - gNextTick) >= 0; ++ticks) {
            LogicTick();
            gNextTick += kTickTime;
        }
        if ((int)(now - gNextTick) >= 0)
            gNextTick = now + kTickTime;
        S4_PROF_END(S4_PROF_LOGIC);
    }
    if (gLastFrame + 30 < now) {
        gLastFrame = now;
        // 0x004C553D
        if (BorderScroll())
            EdgeScroll(gCamera, m_nEdgeX, m_nEdgeY);
        S4_PROF_BEGIN(S4_PROF_GUI);
        g_pGuiEngine->RenderGui();
        S4_PROF_END(S4_PROF_GUI);
        g_pGfxEngine->RenderFrame(false, false);
        g_pGfxEngine->ShowFrame();
    }
    return true;
}

// 0x004C75F0, the parts reconstructed so far: the camera (cursor keys,
// the screen's edges, dragging with the right button). Port: Escape
// leaves to the main menu (the original opens its menu); the selection
// frame, clicks on the map and the minimap, and zooming with both
// buttons are not reconstructed yet.
bool CStateGame::OnEvent(CEvn_Event &event)
{
    if (GameGuiOnEvent(event))
        return true;
    int x = (int)(event.m_event.position & 0xFFFF), y = (int)(event.m_event.position >> 16);
    switch (event.m_event.type) {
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
void CStateGame::OnLeftDown(int x, int y)
{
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
    if (!m_bLeftDown)
        return;
    m_bLeftDown = false;
    if (m_bRightDown || x < kGuiWidth)
        return;
    if (abs(x - m_nLeftX) <= 4 && abs(y - m_nLeftY) <= 4) {
        unsigned int tile;
        if (IGfxEngine::GetClosestMapPoint(m_nLeftX, m_nLeftY, tile))
            InputSelectAt(tile, false);
        return;
    }
    InputSelectBox(m_nLeftX, m_nLeftY, x, y, false);
}

// Event 9. Not yet: the minimap (0x004C6690), both buttons (zoom).
void CStateGame::OnRightDown(int x, int y)
{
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
    if (!m_bDragging) {
        unsigned int tile;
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
