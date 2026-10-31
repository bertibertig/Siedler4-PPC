// EventEngine.dll (interface version 5): turns the window's messages into
// events and hands every event to the GUI first, then to the registered
// handles until one takes it. Reconstructed from the DLL (exports give
// the names and signatures); recording of events into a file (+0x10/+0x14)
// and CEvn_Logic (the network game's logic events) come with the game.
#ifndef EVENTENGINE_H
#define EVENTENGINE_H

#include <list>

#include "win32.h"

// The part of an event GuiEngine2_EventProc reads: CEvn_Event from +4.
// type (5 mouse move, 7/8 left button down/up, 0xD character, ...),
// wParam (key flags 4 shift, 8 control, 0x10 alt; or the key), lParam
// (the mouse position x | y << 16 in window coordinates).
struct SEventStruct {
    unsigned int type;
    unsigned int flags;
    unsigned int position;
};

// Event types the window procedure sends (0x1840100A).
enum {
    kEvnCommand = 0, kEvnMove = 2, kEvnSize = 3, kEvnDestroy = 4, kEvnMouseMove = 5,
    kEvnNcMouseMove = 6, kEvnLeftDown = 7, kEvnLeftUp = 8, kEvnRightDown = 9, kEvnRightUp = 10,
    kEvnKeyDown = 0xB, kEvnSysKeyDown = 0xC, kEvnChar = 0xD, kEvnWheel = 0xE, kEvnKeyUp = 0x14,
    kEvnTimer = 0x15, kEvnActivateApp = 0x16, kEvnKillFocus = 0x6E, kEvnClose = 0x75,
};

class CEvn_Event {
public:
    CEvn_Event();                      // 0x1840176F
    // 0x18401943: the tick is the engine's current one.
    CEvn_Event(unsigned int type, unsigned int wParam, unsigned int lParam, unsigned char flag);
    virtual ~CEvn_Event();             // 0x184016EE

    SEventStruct m_event;              // +0x04 type, +0x08 wParam, +0x0C lParam
    unsigned int m_nTick;              // +0x10
    unsigned char m_bFlag;             // +0x14
};

// A window message's event (vtable 0x184030B8): the window at +0x18.
class CEvn_Window : public CEvn_Event {
public:
    CEvn_Window(HWND window, unsigned int type, unsigned int wParam, unsigned int lParam);  // 0x18401986

    HWND m_hWindow;                    // +0x18
};

// A receiver of events; OnEvent returns true when it took the event.
class IEvn_Handle {
public:
    virtual bool OnEvent(CEvn_Event &event) = 0;
    virtual ~IEvn_Handle() {}
};

typedef bool (*GuiEventProc)(SEventStruct &event);

class IEventEngine {
public:
    IEventEngine();                    // 0x184011E4
    virtual ~IEventEngine();           // 0x1840120C

    bool SendAMessage(CEvn_Event &event);                         // 0x18401265
    bool OnEvent(CEvn_Event &event);                              // 0x1840142C
    bool SendRawEvent(unsigned int type, unsigned int wParam, unsigned int lParam);  // 0x18401380
    bool SendRawWindowEvent(HWND window, unsigned int type, unsigned int wParam,
                            unsigned int lParam);                 // 0x18401300
    bool RegisterHandle(IEvn_Handle *handle);                     // 0x184014E8
    bool UnRegisterHandle(IEvn_Handle *handle);                   // 0x18401559
    bool DispatchSystemMessages();                                // 0x1840159E
    WNDPROC GetEventFunction();                                   // 0x1840125D
    void SetGuiEventProc(GuiEventProc proc);                      // 0x1840160E
    void SetOSParam(unsigned int value);                          // 0x18401600
    void SetOSParam1(unsigned int value);                         // 0x18401804
    void LockEventEngine(bool locked);                            // 0x18401812
    bool IsEventEngineLocked();                                   // 0x18401842
    void SetTickPointer(unsigned int *tick);                      // 0x18401820
    unsigned int GetCurrentTickCounter();                         // 0x1840182E

private:
    std::list<IEvn_Handle *> *m_pHandles;  // +0x04 (CEvn_HandleList)
    unsigned int m_nOSParam;               // +0x08
    unsigned int m_nOSParam1;              // +0x0C
    HANDLE m_hRecordFile;                  // +0x10
    bool m_bRecording;                     // +0x14
    bool m_b15;                            // +0x15
    unsigned int *m_pTick;                 // +0x18
    bool m_bLocked;                        // +0x1C: window events are not sent
    unsigned int m_n20;                    // +0x20
    GuiEventProc m_pGuiProc;               // +0x24
};

unsigned int GetEvnInterfaceVersion();     // 0x18401000: 5

#endif
