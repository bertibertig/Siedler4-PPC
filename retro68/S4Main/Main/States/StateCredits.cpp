// S4_Main.exe: CStateCredits (Main\States\StateCredits.cpp, inferred;
// vtable 0x005D8D00), the credits: a scroll (dialogs 0xE background, 0x10
// top rod, 0x11 the paper with title and names, 0xF bottom roll) that
// unrolls, shows one page of the table the original keeps in its
// executable (S4ExeData.dat "credits"), rolls up and goes on to the next
// page. Any click or Escape returns to the main menu. The page logic is
// GUI code at 0x00534A70-0x00534F00.

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "ExeData.h"
#include "ExtraCD.h"
#include "StringEngineEx.h"
#include "X87.h"
#include "GuiEngine2/GuiEngine.h"
#include "GfxEngine/GfxEngine.h"
#include "Main/GameState.h"

namespace {

enum { kBack = 0x6D };
enum { kDialogBackground = 0xE, kDialogBottom = 0xF, kDialogTop = 0x10, kDialogPaper = 0x11 };
enum { kCtrlBody = 0x81C, kCtrlTitle = 0x81D, kCtrlSubtitle = 0x81E };
// The table's pages: the Mission CD 2 credits from 0, the add-on's from
// 0x18, the Mission CD's from 0x3F, the game's own from 0x65 to 0x9D.
enum { kPages = 0x9E, kAddOnPages = 0x18, kMissionCDPages = 0x3F, kGamePages = 0x65 };
enum { kRolledUp = 0x1B8 };

int gDirection;                        // 0x00A0AD38: -2 unrolling (up), +2 rolling down
int gPage;                             // 0x00A0AD3C
int gTicks;                            // 0x00A0AD40: ticks since the scroll last turned
int gTurnAfter;                        // 0x00A0AD48: 100 ticks
int gWait;                             // 0x00A0AD4C: ticks to stand still
int gPosition;                         // 0x00A0AD50: 1 unrolled .. 0x1B8 rolled up
float gSpeed;                          // 0x00661488
bool gRendered;                        // 0x007B4570: a picture waits to be shown
DWORD gNextShow;                       // 0x007B456C

// A page of the table: the title, a second title line, the body (text
// ids, 0 for none) and how many ticks it stays (half while unrolled).
int PageField(int page, int field)
{
    unsigned int size;
    const unsigned char *table = GetExeTable("credits", &size);

    if (table == NULL || (unsigned int)(page * 16 + field * 4 + 4) > size || page < 0)
        return 0;
    return (int)S4ReadLE32(table + page * 16 + field * 4);
}

const char *Text(int id)
{
    return g_pStringEngine->GetString(id);
}

// 0x00534AF0: the next page the installed products have (the add-on and
// Mission CD pages only with them), wrapping to the first.
void NextPage()
{
    if (g_pStringEngine == NULL)
        return;
    bool missionCD2 = g_pMissionCD2->IsAvailable();
    bool addOn = g_pAddOn->IsAvailable();
    bool missionCD = g_pMissionCD->IsAvailable();
    int first = missionCD2 ? 0 : addOn ? kAddOnPages : missionCD ? kMissionCDPages : kGamePages;
    int page = gPage < 0 ? first : gPage + 1;

    gPage = page;
    if (page >= kAddOnPages && page < kMissionCDPages && !addOn) {
        page = kMissionCDPages;
        gPage = page;
        if (!missionCD)
            gPage = page = kGamePages;
    } else if (page >= kMissionCDPages && page < kGamePages && !missionCD) {
        gPage = page = kGamePages;
    } else if (page == kMissionCDPages - 1) {
        if (missionCD)
            gPage = page = kMissionCDPages;
    } else if (page >= kPages) {
        gPage = page = first;
    }
    if (PageField(page, 0) > 0) {
        g_pGuiEngine->SetFontTemplate(kDialogPaper, kCtrlBody, 0xF);
        g_pGuiEngine->SetText(kDialogPaper, kCtrlTitle, Text(PageField(page, 0)));
    } else {
        g_pGuiEngine->SetFontTemplate(kDialogPaper, kCtrlBody, 0x10);
        g_pGuiEngine->SetText(kDialogPaper, kCtrlTitle, "");
    }
    g_pGuiEngine->SetText(kDialogPaper, kCtrlSubtitle, PageField(page, 1) > 0 ? Text(PageField(page, 1)) : "");
    g_pGuiEngine->SetText(kDialogPaper, kCtrlBody, Text(PageField(page, 2)));
}

void PlaceScroll()
{
    g_pGuiEngine->MoveDialog(kDialogTop, 0x64, gPosition + 0x14);
    g_pGuiEngine->MoveDialog(kDialogPaper, 0x7B, gPosition + 0x4A);
}

// 0x00534CB0, once per picture: the scroll moves fast (20 pixels a tick)
// for 15 ticks, then slows by 1.3 a tick down to 1; it turns at either
// end, and after 100 ticks wherever it is. Unrolled it stands half the
// page's time, rolled up 20 ticks before the next page.
void Tick()
{
    if (gWait > 0) {
        --gWait;
        return;
    }
    if (++gTicks < 15) {
        gSpeed = 20.0f;
    } else {
        // x87 (S4Main/X87.h): the difference is cut toward zero.
        gSpeed = X87Chop((double)gSpeed - (double)1.3f);
        if (gSpeed < 1.0f)
            gSpeed = 1.0f;
    }
    gPosition += (int)gSpeed * gDirection;
    bool turn;

    if (gPosition < 1) {
        gPosition = 1;
        turn = gTicks >= gTurnAfter;
    } else if (gPosition > kRolledUp) {
        gPosition = kRolledUp;
        turn = true;
    } else {
        turn = gTicks >= gTurnAfter;
    }
    if (turn) {
        gDirection = -gDirection;
        gTicks = 0;
        gWait = PageField(gPage, 3) >> 1;
        if (gPosition >= kRolledUp) {
            gWait = 0x14;
            NextPage();
        }
    }
    PlaceScroll();
}

// 0x00534DE0: the background dialog's callback; its opening starts the
// scroll rolled up.
bool BackgroundCallback(int event, int control, int value)
{
    if (g_pEventEngine == NULL)
        return false;
    switch (event) {
    case 0:
        gWait = 0x3C;
        gPage = 0;
        gPosition = kRolledUp;
        gDirection = -2;
        gTicks = 0;
        gTurnAfter = 100;
        PlaceScroll();
        break;
    case 1:
        PlayGuiSound((control & 0x10000) ? 1 : 0);
        break;
    case 8:
        g_pGuiEngine->SetTooltip(value == -1 ? "" : Text(value));
        break;
    case 9:
        g_pGuiEngine->SetTooltipExt(value == -1 ? "" : Text(value));
        break;
    }
    return true;
}

// 0x00534A70, 0x00534A80: the rod and the roll have no controls.
bool PlainCallback(int, int, int)
{
    return true;
}

// 0x00534A90: the paper starts blank (" ", 0x0062CC10) with the first page.
bool PaperCallback(int event, int, int)
{
    if (event == 0) {
        g_pGuiEngine->SetText(kDialogPaper, kCtrlBody, " ");
        g_pGuiEngine->SetText(kDialogPaper, kCtrlSubtitle, " ");
        gPage = -1;
        NextPage();
    }
    return true;
}

void SendCreditsEvent(unsigned int type)
{
    CEvn_Event event(type, 0, 0, 0);

    g_pEventEngine->SendAMessage(event);
}

class CStateCredits : public CGameState {
public:
    CStateCredits();                   // 0x004C32D0
    ~CStateCredits();                  // 0x004C3370
    bool Update();                     // 0x004C3620 (inferred)
    bool OnEvent(CEvn_Event &event);   // 0x004C3410

private:
    void Init();                       // 0x004C3690
};

CStateCredits::CStateCredits()
{
    if (g_pGfxEngine == NULL || !g_pGfxEngine->IsGuiMode())
        S4Log("unported: switch GfxEngine to GUI mode (0x004ECC90)");
    Init();
    g_pGuiEngine->EnableEventInput(false);
}

CStateCredits::~CStateCredits()
{
    g_pGuiEngine->EnableEventInput(true);
    StopMusic();
    g_pGuiEngine->CloseDialog(kDialogBottom);
    g_pGuiEngine->CloseDialog(kDialogTop);
    g_pGuiEngine->CloseDialog(kDialogPaper);
    g_pGuiEngine->CloseDialog(kDialogBackground);
}

void CStateCredits::Init()
{
    StartCreditsMusic();
    g_pGuiEngine->OpenDialog(kDialogBackground, BackgroundCallback);
    g_pGuiEngine->OpenDialog(kDialogPaper, PaperCallback);
    g_pGuiEngine->OpenDialog(kDialogTop, PlainCallback);
    g_pGuiEngine->OpenDialog(kDialogBottom, PlainCallback);
}

// A picture is drawn (and the scroll moved) once it was shown, at most
// every 15 ms.
bool CStateCredits::Update()
{
    if (!gRendered) {
        Tick();
        g_pGuiEngine->RenderGui();
        g_pGfxEngine->RenderFrame(false, false);
        gRendered = true;
    }
    DWORD now = timeGetTime();

    if (gRendered && (int)gNextShow < (int)now) {
        gNextShow = now + 15;
        g_pGfxEngine->ShowFrame();
        gRendered = false;
    }
    return true;
}

// A released mouse button or Escape leaves.
bool CStateCredits::OnEvent(CEvn_Event &event)
{
    switch (event.m_event.type) {
    case kEvnLeftUp:
    case kEvnRightUp:
        SendCreditsEvent(kBack);
        return true;
    case kEvnKeyDown:
        if ((event.m_event.flags & 0xFFFF) != 0x1B)
            return false;
        SendCreditsEvent(kBack);
        return true;
    case kBack:
        RequestGameState(CreateStateMainMenu, 0);
        return true;
    }
    return false;
}

}  // namespace

// 0x004C3270
CGameState *CreateStateCredits(int)
{
    return new CStateCredits;
}
