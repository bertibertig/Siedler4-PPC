// EventEngine.dll, reconstructed (see EventEngine.h). One engine object
// exists (the game's, S4_Main 0x00A32A10); the window procedure and the
// event constructors find it through a global.

#include "win32.h"
#include "s4_platform.h"
#include "EventEngine/EventEngine.h"

namespace {

IEventEngine *gEngine;                 // 0x184041E0

unsigned int CurrentTick()
{
    return gEngine != NULL ? gEngine->GetCurrentTickCounter() : 0;
}

bool KeyDown(SHORT state)
{
    return (state & 0x8000) != 0;
}

// The modifier flags of a key event: 0x10 alt, 8 control, 4 shift; alt
// and control together (AltGr) count as alt only. Key down and system key
// down read shift asynchronously.
unsigned int KeyFlags(bool asyncShift)
{
    unsigned int flags = 0;

    if (KeyDown(GetKeyState(VK_MENU)))
        flags = 0x10;
    if (KeyDown(GetKeyState(VK_CONTROL)))
        flags |= 8;
    if (KeyDown(asyncShift ? GetAsyncKeyState(VK_SHIFT) : GetKeyState(VK_SHIFT)))
        flags |= 4;
    if (flags == 0x18)
        flags = 0x10;
    return flags;
}

}  // namespace

LRESULT CALLBACK EventWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

// 0x1840100A: the window procedure the game registers for its window
// (IEventEngine::GetEventFunction). Every message it knows becomes an
// event; the others, and the events nobody takes, go to DefWindowProc.
LRESULT CALLBACK EventWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    unsigned int type;
    unsigned int param = (unsigned int)lParam;

    switch (message) {
    case WM_COMMAND: type = kEvnCommand; break;
    case WM_DESTROY: type = kEvnDestroy; break;
    case WM_MOVE: type = kEvnMove; break;
    case WM_SIZE: type = kEvnSize; break;
    case WM_KILLFOCUS: type = kEvnKillFocus; break;
    case WM_CLOSE: type = kEvnClose; break;
    case WM_ACTIVATEAPP: type = kEvnActivateApp; break;
    case WM_NCMOUSEMOVE: type = kEvnNcMouseMove; break;
    case WM_MOUSEMOVE: type = kEvnMouseMove; break;
    case WM_KEYDOWN:
        type = kEvnKeyDown;
        param = KeyFlags(true);
        break;
    case WM_SYSKEYDOWN:
        type = kEvnSysKeyDown;
        param = KeyFlags(true);
        break;
    case WM_KEYUP:
        type = kEvnKeyUp;
        param = KeyFlags(false);
        break;
    case WM_CHAR:
        type = kEvnChar;
        param = KeyFlags(false);
        break;
    // Mouse buttons: the middle button flag (0x10) becomes alt.
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
        wParam &= ~0x10u;
        // fall through
    case WM_MOUSEWHEEL:
        type = message == WM_LBUTTONDOWN ? kEvnLeftDown : message == WM_LBUTTONUP ? kEvnLeftUp
             : message == WM_RBUTTONDOWN ? kEvnRightDown : message == WM_RBUTTONUP ? kEvnRightUp
             : kEvnWheel;
        if (KeyDown(GetKeyState(VK_MENU)))
            wParam |= 0x10;
        break;
    default:
        return DefWindowProcA(window, message, wParam, lParam);
    }
    if (gEngine == NULL || gEngine->IsEventEngineLocked())
        return 0;
    if (gEngine->SendRawWindowEvent(window, type, (unsigned int)wParam, param))
        return 0;
    return DefWindowProcA(window, message, wParam, lParam);
}

unsigned int GetEvnInterfaceVersion()
{
    return 5;
}

CEvn_Event::CEvn_Event()
{
    m_event.type = m_event.flags = m_event.position = 0;
    m_bFlag = 0;
    m_nTick = CurrentTick();
}

CEvn_Event::CEvn_Event(unsigned int type, unsigned int wParam, unsigned int lParam,
                       unsigned char flag)
{
    m_event.type = type;
    m_event.flags = wParam;
    m_event.position = lParam;
    m_bFlag = flag;
    m_nTick = CurrentTick();
}

CEvn_Event::~CEvn_Event()
{
}

CEvn_Window::CEvn_Window(HWND window, unsigned int type, unsigned int wParam, unsigned int lParam)
    : CEvn_Event(type, wParam, lParam, 0)
{
    m_hWindow = window;
}

IEventEngine::IEventEngine()
{
    m_pHandles = NULL;
    gEngine = this;
    m_hRecordFile = NULL;
    m_b15 = false;
    m_bRecording = false;
    m_pTick = NULL;
    m_bLocked = false;
    m_pGuiProc = NULL;
    m_n20 = 0;
    m_nOSParam = m_nOSParam1 = 0;
}

IEventEngine::~IEventEngine()
{
    gEngine = NULL;
    delete m_pHandles;
    m_pHandles = NULL;
}

bool IEventEngine::SendAMessage(CEvn_Event &event)
{
    return OnEvent(event);
}

// 0x18401380, 0x18401300: the original keeps one static event of each kind.
bool IEventEngine::SendRawEvent(unsigned int type, unsigned int wParam, unsigned int lParam)
{
    CEvn_Event event(type, wParam, lParam, 0);

    return OnEvent(event);
}

bool IEventEngine::SendRawWindowEvent(HWND window, unsigned int type, unsigned int wParam,
                                      unsigned int lParam)
{
    CEvn_Window event(window, type, wParam, lParam);

    return OnEvent(event);
}

// The GUI sees every event first; then the handles in the order they
// were registered, until one takes it.
bool IEventEngine::OnEvent(CEvn_Event &event)
{
    if (m_bRecording)
        S4Log("unported: EventEngine event recording (0x1840143B)");
    if (m_pGuiProc != NULL && m_pGuiProc(event.m_event))
        return true;
    if (m_pHandles == NULL || m_pHandles->empty())
        return false;
    for (std::list<IEvn_Handle *>::iterator it = m_pHandles->begin(); it != m_pHandles->end(); ++it)
        if ((*it)->OnEvent(event))
            return true;
    return false;
}

// 0x184014E8: the newest handle first (insert at begin()), so it sees the
// events before the ones registered earlier (the game state's).
bool IEventEngine::RegisterHandle(IEvn_Handle *handle)
{
    if (handle == NULL)
        return false;
    if (m_pHandles == NULL)
        m_pHandles = new std::list<IEvn_Handle *>;
    m_pHandles->push_front(handle);
    return true;
}

// Removes every registration of the handle.
bool IEventEngine::UnRegisterHandle(IEvn_Handle *handle)
{
    if (handle == NULL || m_pHandles == NULL || m_pHandles->empty())
        return false;
    for (std::list<IEvn_Handle *>::iterator it = m_pHandles->begin(); it != m_pHandles->end(); ++it)
        if (*it == handle) {
            m_pHandles->remove(handle);
            return true;
        }
    return false;
}

// Dispatches every waiting message; false when WM_QUIT arrived.
bool IEventEngine::DispatchSystemMessages()
{
    MSG message;

    while (PeekMessageA(&message, NULL, 0, 0, PM_NOREMOVE)) {
        if (!GetMessageA(&message, NULL, 0, 0))
            return false;
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return true;
}

WNDPROC IEventEngine::GetEventFunction()
{
    return EventWindowProc;
}

void IEventEngine::SetGuiEventProc(GuiEventProc proc)
{
    m_pGuiProc = proc;
}

void IEventEngine::SetOSParam(unsigned int value)
{
    m_nOSParam = value;
}

void IEventEngine::SetOSParam1(unsigned int value)
{
    m_nOSParam1 = value;
}

void IEventEngine::LockEventEngine(bool locked)
{
    m_bLocked = locked;
}

bool IEventEngine::IsEventEngineLocked()
{
    return m_bLocked;
}

void IEventEngine::SetTickPointer(unsigned int *tick)
{
    m_pTick = tick;
}

unsigned int IEventEngine::GetCurrentTickCounter()
{
    return m_pTick != NULL ? *m_pTick : 0;
}
