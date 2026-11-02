// S4_Main.exe: the finite state machine behind the game host (class name
// and file inferred; no trace strings). 0x1C bytes, constructor
// 0x0059B810. A transition (from state, event) -> (to state, action)
// lives in an open hash table of 16-byte entries; an event queued with
// Post waits, Send queues it and works off the whole queue. An event
// without a transition from the current state runs action 0 with the
// event as its value and leaves the state as it is.
#ifndef FSM_H
#define FSM_H

#include <list>

// The owner's action table (the host's 2000-byte table at +4, filled by
// 0x00574290). The original calls the entries with the owner in ECX.
class IFsmOwner {
public:
    virtual ~IFsmOwner() {}
    virtual bool DoAction(int action, long value) = 0;
};

class CFsm {
public:
    CFsm(IFsmOwner *owner, int size, int start);   // 0x0059B810
    ~CFsm();

    void Add(int from, int to, int event, int action);  // 0x0059BA60
    void Post(int event, long value);                    // 0x0059BB90
    bool Send(int event, long value);                    // 0x0059BAB0
    int State() const { return m_nState; }

private:
    struct SEntry {
        int from, to, event, action;   // action -1: free
    };
    struct SQueued {
        int event;
        long value;
    };

    void Queue(int event, long value);   // 0x0059B920
    int FindFree(int from, int event);   // 0x0059B990
    int Find(int event);                 // 0x0059B9F0

    int m_nSize;                         // +0x00
    SEntry *m_pTable;                    // +0x04
    int m_nState;                        // +0x08
    std::list<SQueued> m_queue;          // +0x10, count +0x14
    IFsmOwner *m_pOwner;                 // +0x18
};

#endif
