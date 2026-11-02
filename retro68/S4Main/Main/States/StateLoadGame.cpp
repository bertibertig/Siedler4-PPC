// S4_Main.exe: CStateLoadGame (Main\States\StateLoadGame.cpp, inferred;
// vtable 0x005D91A0), the list of saved games: dialog 6 of the start
// screens shows the Save\*.exe of one kind (campaigns, free games or
// network games, from chunk 0x82), 18 rows of file name and date, a
// scroll by the arrows or the wheel, a click selects. "Laden" loads the
// selected game (0x004D5C50, Phase 7), "Zurück" or Escape returns to
// "Spiel laden". The list's GUI side is 0x0053BD70-0x0053C500.

#include <string.h>
#include <string>

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "CGameType.h"
#include "ExtraCD.h"
#include "GameChunkGeneral.h"
#include "StringEngineEx.h"
#include "GuiEngine2/GuiEngine.h"
#include "GfxEngine/GfxEngine.h"
#include "Main/GameState.h"

namespace {

enum { kDialog = 6 };
enum { kBack = 0x5E, kLoad = 0x5F };
enum {
    kCtrlTitle = 0x922, kCtrlBack = 0x923, kCtrlUp = 0x924, kCtrlDown = 0x925, kCtrlLoad = 0x926,
    kCtrlFirstName = 0x927, kCtrlLastName = 0x939, kCtrlFirstDate = 0x93A, kCtrlLastDate = 0x94A,
};
enum { kRows = 18, kMaxSaves = 1000 };
enum { kTextTitle = 0x4D0, kTextLoadFailed = 0x960 };
enum { kFontName = 1, kFontSelected = 2, kFontDate = 0xC };

// A listed save (0x30 bytes): the file name, the name shown (without
// ".exe") and the date from chunk 0x82.
struct SSaveEntry {
    std::string file;                  // +0x00
    std::string name;                  // +0x10
    std::string date;                  // +0x20
};

SSaveEntry *gSaves[kMaxSaves];         // 0x007B6618
SSaveEntry **gList;                    // 0x007B65F4
int gSaveCount;                        // 0x007B65F8
std::string gSelectedName;             // 0x007B65FC: the game "Laden" loads
bool gNetworkGame;                     // 0x007B660C
int gSelected;                         // 0x00A15864
int gScroll;                           // 0x00A1586C: the first row's entry
DWORD gLastFrame;                      // 0x007B6610

// 0x005FE01C: per row the name and the date control.
const int kRowControls[kRows][2] = {
    {0x927, 0x928}, {0x929, 0x93A}, {0x92A, 0x93B}, {0x92B, 0x93C}, {0x92C, 0x93D}, {0x92D, 0x93E},
    {0x92E, 0x93F}, {0x92F, 0x940}, {0x930, 0x941}, {0x931, 0x942}, {0x932, 0x943}, {0x933, 0x944},
    {0x934, 0x945}, {0x935, 0x946}, {0x936, 0x947}, {0x937, 0x948}, {0x938, 0x949}, {0x939, 0x94A},
};

// 0x004CB600: whether the save belongs to the list, and its date. Free
// and network games must not be campaign games; saves of campaigns 5-10
// need the Mission CD (0x007B8B4C).
bool SaveMatches(const char *path, int kind, std::string &date)
{
    SGameChunkGeneral chunk;

    if (path == NULL || !LoadGameChunkGeneral(path, chunk))
        return false;
    date = chunk.m_date;
    switch (kind) {
    case 1:
    case 2:
    case 4:
        return kind == chunk.m_nKind && chunk.m_nCampaign == 0;
    case 3:
        if (chunk.m_nCampaign < 5 || chunk.m_nCampaign > 10)
            return chunk.m_nKind == kind;
        return chunk.m_nKind == kind && g_pMissionCD->IsAvailable();
    }
    return false;
}

// 0x004CB520
void ClearSaves()
{
    for (int i = 0; i < gSaveCount; ++i) {
        delete gSaves[i];
        gSaves[i] = NULL;
    }
}

// 0x004CB080: Save\*.exe in the order the folder lists them.
void FindSaves(int kind, int)
{
    _finddata_t found;
    int count = 0;

    ClearSaves();
    gSelectedName = "";
    if (g_pGameSettings != NULL) {
        gNetworkGame = g_pGameSettings->m_nGameKind == 2;
        if (gNetworkGame)
            S4Log("unported: the network game's name as the save name (settings +0x10)");
    }
    long handle = _findfirst("Save\\*.exe", &found);

    if (handle != -1) {
        do {
            std::string path = std::string("Save") + "\\" + found.name;
            std::string date;

            if (count < kMaxSaves && SaveMatches(path.c_str(), kind, date)) {
                SSaveEntry *entry = new SSaveEntry;
                char name[260];

                entry->file = found.name;
                strcpy(name, found.name);
                char *extension = strstr(name, ".exe");

                if (extension != NULL)
                    *extension = 0;
                entry->name = name;
                entry->date = date;
                gSaves[count++] = entry;
            }
        } while (_findnext(handle, &found) != -1);
        _findclose(handle);            // port: the original keeps the handle
    }
    gSaveCount = count;
    gList = gSaves;
}

// 0x0053BD70: the visible rows; the selected one in the bright font, and
// its name becomes the game to load.
void ShowRows()
{
    for (int row = 0; row < kRows; ++row) {
        const int *controls = kRowControls[row];

        int index = gScroll + row;

        // Port: the scroll is kept from an earlier, longer list (as in
        // the original, which then reads empty entries); rows past the end
        // stay hidden.
        if (row < gSaveCount && gList != NULL && index < gSaveCount) {
            int font = kFontName;

            if (index == gSelected) {
                gSelectedName = gList[index]->name;
                font = kFontSelected;
            }
            g_pGuiEngine->SetText(kDialog, controls[0], gList[index]->name.c_str());
            g_pGuiEngine->SetText(kDialog, controls[1], gList[index]->date.c_str());
            g_pGuiEngine->SetControlVisibility(kDialog, controls[0], true);
            g_pGuiEngine->SetControlVisibility(kDialog, controls[1], true);
            g_pGuiEngine->SetFontTemplate(kDialog, controls[0], font);
            g_pGuiEngine->SetFontTemplate(kDialog, controls[1], kFontDate);
        } else {
            g_pGuiEngine->SetControlVisibility(kDialog, controls[0], false);
            g_pGuiEngine->SetControlVisibility(kDialog, controls[1], false);
        }
    }
}

void SendLoadGameEvent(unsigned int type, unsigned int value)
{
    CEvn_Event event(type, value, 0, 0);

    g_pEventEngine->SendAMessage(event);
}

// 0x0053C070: dialog 6's callback.
bool LoadGameCallback(int event, int control, int value)
{
    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    case 0: {
        // 0x0053C040: the title.
        if (g_pStringEngine != NULL)
            g_pGuiEngine->SetText(kDialog, kCtrlTitle, g_pStringEngine->GetString(kTextTitle));
        gSelected = 0;
        g_pGuiEngine->EnableControl(kDialog, kCtrlLoad, gSaveCount > 0);
        bool scroll = false;

        if (gSaveCount > 0) {
            scroll = gSaveCount > kRows;
            ShowRows();
        }
        g_pGuiEngine->EnableControl(kDialog, kCtrlUp, scroll);
        g_pGuiEngine->EnableControl(kDialog, kCtrlDown, scroll);
        return true;
    }
    case 1:
        PlayGuiSound((control & 0x10000) ? 1 : 0);
        return true;
    case 3: {
        int id = control & 0xFFFF;

        if (id == kCtrlBack) {
            PlayGuiSound(2);
            SendLoadGameEvent(kBack, 0);
            return true;
        }
        if (id == kCtrlLoad) {
            PlayGuiSound(2);
            SendLoadGameEvent(kLoad, (unsigned int)gSelected);
            return true;
        }
        if (id == kCtrlUp) {
            if (gScroll < 1)
                return true;
            --gScroll;
        } else if (id == kCtrlDown) {
            if (gScroll + kRows >= gSaveCount)
                return true;
            ++gScroll;
        } else if (id >= kCtrlFirstName && id <= kCtrlLastName) {
            // 0x927 and 0x928 are row 0's name and date; then the names
            // 0x929.. and the dates 0x93A.. of rows 1-17.
            gSelected = gScroll + (id <= 0x928 ? 0 : id - 0x928);
        } else if (id >= kCtrlFirstDate && id <= kCtrlLastDate) {
            gSelected = gScroll + (id - 0x939);
        } else {
            return true;
        }
        break;
    }
    case 8:
        g_pGuiEngine->SetTooltip(value == -1 ? "" : g_pStringEngine->GetString(value));
        return true;
    case 9:
        g_pGuiEngine->SetTooltipExt(value == -1 ? "" : g_pStringEngine->GetString(value));
        return true;
    // The wheel: up scrolls back, down on.
    case 10:
        if ((short)((unsigned int)control >> 16) != 0 && control >= 0) {
            if (gScroll < 1)
                return true;
            --gScroll;
        } else {
            if (control >= 0 || gScroll + kRows >= gSaveCount)
                return true;
            ++gScroll;
        }
        break;
    default:
        return true;
    }
    PlayGuiSound(2);
    ShowRows();
    return true;
}

class CStateLoadGame : public CGameState {
public:
    explicit CStateLoadGame(int kind);  // 0x004CAC50
    ~CStateLoadGame();                 // 0x004CAD70
    bool Update();                     // 0x004CAFF0
    bool OnEvent(CEvn_Event &event);   // 0x004CADC0

private:
    int m_nKind;                       // +0x04: 1 free games, 2 network games, 3 campaigns
    int m_nSecond;                     // +0x08
};

// Argument 0 and 1 list campaign games, 2 free games, 3 network games.
CStateLoadGame::CStateLoadGame(int kind)
{
    if (g_pGfxEngine == NULL || !g_pGfxEngine->IsGuiMode())
        S4Log("unported: switch GfxEngine to GUI mode (0x004ECC90)");
    g_pGfxEngine->SetCursorShape(true, 1);
    memset(gSaves, 0, sizeof(gSaves));
    m_nKind = 0;
    m_nSecond = 0;
    switch ((char)kind) {
    case 0:
        m_nKind = 3;
        m_nSecond = 4;
        break;
    case 1:
        m_nKind = 3;
        m_nSecond = 1;
        break;
    case 2:
        m_nKind = 1;
        break;
    case 3:
        m_nKind = 2;
        break;
    }
    FindSaves(m_nKind, m_nSecond);
    g_pGuiEngine->OpenDialog(kDialog, LoadGameCallback);
    g_pGfxEngine->SetCursorShape(true, 1);
}

CStateLoadGame::~CStateLoadGame()
{
    g_pGuiEngine->CloseDialog(kDialog);
}

bool CStateLoadGame::Update()
{
    static bool started;

    if (!started) {
        started = true;
        gLastFrame = timeGetTime();
    }
    if (gLastFrame + 30 < timeGetTime()) {
        gLastFrame = timeGetTime();
        g_pGuiEngine->RenderGui();
        g_pGfxEngine->RenderFrame(false, false);
        g_pGfxEngine->ShowFrame();
    }
    return true;
}

// 0x004D5C50: the saved game is loaded and started (Phase 7). Until then
// every save counts as unreadable.
bool LoadSavedGame(const std::string &name)
{
    S4Log("unported: load save game %s (0x004D5C50, Phase 7)", name.c_str());
    return false;
}

bool CStateLoadGame::OnEvent(CEvn_Event &event)
{
    switch (event.m_event.type) {
    case kEvnChar:
        if (event.m_event.flags == 0x1B)
            SendLoadGameEvent(kBack, 0);
        return true;
    case kBack:
        RequestGameState(CreateStateLoadType, 0);
        return true;
    case kLoad:
        g_pGfxEngine->SetCursorShape(true, 1);
        if (LoadSavedGame(gSelectedName))
            return true;
        // A save that does not load: the message, then the main menu.
        RequestGameState(CreateStateMessageBox, kTextLoadFailed);
        RequestGameState(CreateStateMainMenu, 0);
        return true;
    }
    return false;
}

}  // namespace

// 0x004CAB50
CGameState *CreateStateLoadGame(int kind)
{
    return new CStateLoadGame(kind);
}
