// S4_Main.exe: CStateGame (0x238 bytes, constructor 0x004C4950; file name
// inferred), the running game. Its constructor runs CGameRun::Init
// (0x004E4710: the engines' game mode, the map, the objects, settlers, the
// game GUI, the Lua script); so far only the landscape part is
// reconstructed: the map's tiles (chunk 0xD, 0x00402790) go to GfxEngine
// (0x004C64B0) and the camera (0x004CA8C0-0x004CAA30) is centred on the
// local player's start position. No objects, settlers, GUI or game logic
// yet (docs/todo.md, Phase 4).

#include <string>

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "CGameType.h"
#include "GfxManager.h"
#include "MapFile.h"
#include "Gui/GameGui.h"
#include "Script/GameScriptManager.h"
#include "BaseLib/FileEx.h"
#include "BB_Support/BBSupport.h"
#include "GuiEngine2/GuiEngine.h"
#include "GfxEngine/GfxEngine.h"
#include "Main/GameState.h"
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

DWORD gLastFrame;
unsigned int gTick;                    // port: the script's ticks, see Update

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
    bool m_bRunning;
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
    S4Log("unported: animals");
    g_pGfxEngine->SetObjectLayerAccess(GetEntityGfxInfo, g_pMovingLayer, g_pFixedLayer);
    BBSupportTracePrintF(1, "game: map objects loaded (%lu ms)", (unsigned long)(timeGetTime() - start));
}

CStateGame::CStateGame() : m_bRunning(false)
{
    S4Log("unported: CGameRun::Init 0x004E4710 (landscape only)");
    if (g_pGameSettings == NULL || !LoadLandscape(g_pGameSettings->m_mapPath))
        return;
    // 0x004EC900 / 0x004EC270: the reload callback and the engine.
    g_pGfxEngine->SetReloadCallback(CGfxManager::ReloadLandscape);
    if (!g_pGfxEngine->InitLandscape(kGuiWidth))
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
    if (gLastFrame + 30 < timeGetTime()) {
        gLastFrame = timeGetTime();
        // Port: one script tick per frame until the game's tick loop
        // (0x004E512F) is reconstructed.
        if (g_pScriptManager != NULL)
            g_pScriptManager->Tick(gTick);
        g_gameLogic.tick = ++gTick;
        g_pGuiEngine->RenderGui();
        g_pGfxEngine->RenderFrame(false, false);
        g_pGfxEngine->ShowFrame();
    }
    return true;
}

// Port until the game's input is reconstructed: Escape leaves to the main
// menu, the cursor keys scroll.
bool CStateGame::OnEvent(CEvn_Event &event)
{
    if (GameGuiOnEvent(event))
        return true;
    switch (event.m_event.type) {
    case kEvnChar:
        if (event.m_event.flags == 0x1B) {
            RequestGameState(CreateStateMainMenu, 0);
            return true;
        }
        break;
    case kEvnKeyDown:
        switch (event.m_event.flags) {
        case VK_LEFT: gCamera.x -= 32; break;
        case VK_RIGHT: gCamera.x += 32; break;
        case VK_UP: gCamera.y -= 32; break;
        case VK_DOWN: gCamera.y += 32; break;
        default: return false;
        }
        ApplyCamera(gCamera);
        return true;
    }
    return false;
}

}  // namespace

// 0x004C4850
CGameState *CreateStateGame(int)
{
    return new CStateGame;
}
