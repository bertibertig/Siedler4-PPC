// S4_Main.exe: CStateSlideshow (Main\States\StateSlideshow.cpp, inferred;
// vtable 0x005DA3B0) and the slides (Main\Slideshow.cpp, from its trace
// strings): full-screen bitmaps from the game folder, "upsell%d.bmp" or
// "downsell%d.bmp" (argument 1, after "Beenden"), 0 to 9, on a GUI
// surface of its own. Space, or a click (sent on as space), shows the
// next one; after the last the game ends. The GOG release ships no
// slides: the first search fails, and with argument 1 the game ends at
// once; the destructor then opens <folder>\DEMO.HTM (not shipped either).

#include <stdio.h>
#include <string>

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "GfxEngine/GfxEngine.h"
#include "Main/GameState.h"

bool ShowHtml(const std::string &url, const std::string &parameters);  // Main/ShowHtml.cpp

namespace {

enum { kSlides = 10 };

GFX_ENGINE_GUI_SURFACE_DESCRIPTION gSurface;  // 0x007B89F0: the screen, no colour key
int gDownsell;                         // 0x007B8A08: the state's argument
int gSlide;                            // 0x007B8A0C
int gLayer = -1;                       // 0x00653E60
bool gShowInit;                        // 0x007B8928 bit 0
DWORD gLastShow;                       // 0x007B892C

// 0x004E1E90: the first slide from the current number on that loads,
// drawn onto the layer; false when none is left.
bool ShowSlide()
{
    char name[260];
    HANDLE bitmap;

    for (;;) {
        if (gSlide > kSlides - 1)
            return false;
        sprintf(name, gDownsell == 0 ? "upsell%d.bmp" : "downsell%d.bmp", gSlide);
        bitmap = LoadImageA(NULL, name, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE);
        if (bitmap != NULL)
            break;
        ++gSlide;
    }
    HDC target = NULL;

    g_pGfxEngine->GetGuiSurfaceDC(gLayer, &target);
    HDC source = CreateCompatibleDC(NULL);
    HGDIOBJ previous = SelectObject(source, bitmap);

    if (!BitBlt(target, 0, 0, g_pGfxEngine->GetOutputWidth(), g_pGfxEngine->GetOutputHeight(), source, 0, 0,
                SRCCOPY))
        return false;
    SelectObject(source, previous);
    if (!DeleteDC(source))
        S4Log("SlideShow.cpp: Could not release DC");
    g_pGfxEngine->ReleaseGuiSurfaceDC(gLayer, target);
    DeleteObject(bitmap);
    return true;
}

// 0x004E1E80
bool NextSlide()
{
    ++gSlide;
    return ShowSlide();
}

// 0x004E1DB0: a GUI surface over the whole screen, visible, and the first
// slide.
bool InitSlideshow(int downsell)
{
    gDownsell = downsell;
    gSurface.left = 0;
    gSurface.top = 0;
    gSurface.keyed = false;
    gSlide = 0;
    gSurface.bottom = g_pGfxEngine->GetOutputHeight();
    gSurface.right = g_pGfxEngine->GetOutputWidth();
    gLayer = g_pGfxEngine->CreateGuiSurface(&gSurface);
    if (gLayer == -1) {
        S4Log("Slideshow.cpp: Error creating GUI surface");
        return false;
    }
    g_pGfxEngine->SetVisibilityOfGuiSurface(gLayer, true);
    return ShowSlide();
}

void SendSpace()
{
    CEvn_Event event(kEvnChar, 0x20, 0, 0);

    g_pEventEngine->SendAMessage(event);
}

class CStateSlideshow : public CGameState {
public:
    explicit CStateSlideshow(int downsell);  // 0x004DC940
    ~CStateSlideshow();                // 0x004DC9E0
    bool Update();                     // 0x004DCD70
    bool OnEvent(CEvn_Event &event);   // 0x004DCCA0

private:
    bool m_bNoSlides;                  // +0x04
    int m_nDownsell;                   // +0x08
};

CStateSlideshow::CStateSlideshow(int downsell)
{
    if (g_pGfxEngine == NULL || !g_pGfxEngine->IsGuiMode())
        S4Log("unported: switch GfxEngine to GUI mode (0x004ECC90)");
    m_bNoSlides = false;
    m_nDownsell = downsell;
    if (!InitSlideshow(downsell))
        m_bNoSlides = true;
}

// After "Beenden": the demo page next to the game.
CStateSlideshow::~CStateSlideshow()
{
    if (m_nDownsell == 1) {
        char folder[0x104];

        GetCurrentDirectoryA(sizeof(folder), folder);
        std::string page(folder);

        if (page.empty() || page[page.length() - 1] != '\\')
            page += "\\";
        page += "DEMO.HTM";
        ShowHtml(page, "");
    }
}

// Without slides "Beenden" ends here; otherwise a missing first slide
// counts as a space press (the next one, or the end). A picture at most
// every 30 ms.
bool CStateSlideshow::Update()
{
    if (m_bNoSlides) {
        if (m_nDownsell == 1)
            return false;
        SendSpace();
        m_bNoSlides = false;
    }
    if (!gShowInit) {
        gShowInit = true;
        gLastShow = timeGetTime();
    }
    if (gLastShow + 30 < timeGetTime()) {
        gLastShow = timeGetTime();
        g_pGfxEngine->RenderFrame(false, false);
        g_pGfxEngine->ShowFrame();
    }
    return true;
}

bool CStateSlideshow::OnEvent(CEvn_Event &event)
{
    if (event.m_event.type == kEvnLeftDown) {
        SendSpace();
        return true;
    }
    if (event.m_event.type != kEvnChar)
        return false;
    if (event.m_event.flags == 0x20 && !NextSlide())
        RequestGameStateChange();
    return true;
}

}  // namespace

// 0x004DC8E0
CGameState *CreateStateSlideshow(int argument)
{
    return new CStateSlideshow(argument);
}
