// S4_Main.exe: CFsm (see Fsm.h).

#include "Net/Fsm.h"

// 0x0059B810: every entry free (all four words -1).
CFsm::CFsm(IFsmOwner *owner, int size, int start)
    : m_nSize(size), m_nState(start), m_pOwner(owner)
{
    m_pTable = new SEntry[size];
    for (int i = 0; i < size; ++i)
        m_pTable[i].from = m_pTable[i].to = m_pTable[i].event = m_pTable[i].action = -1;
}

CFsm::~CFsm()
{
    delete[] m_pTable;
}

// 0x0059B990: the first free entry from the hash of (event, from) on;
// -1 when the table is full.
int CFsm::FindFree(int from, int event)
{
    int hash = (event * 0x100 + from) % m_nSize;
    int probe = 0;

    while (m_pTable[(hash + probe) % m_nSize].action != -1) {
        if (probe >= m_nSize)
            return -1;
        ++probe;
    }
    return (hash + probe) % m_nSize;
}

// 0x0059B9F0: the transition of event from the current state; the probe
// does not stop at free entries.
int CFsm::Find(int event)
{
    int hash = (event * 0x100 + m_nState) % m_nSize;
    int probe = 0;

    while (m_pTable[(hash + probe) % m_nSize].from != m_nState ||
           m_pTable[(hash + probe) % m_nSize].event != event) {
        if (probe >= m_nSize)
            return -1;
        ++probe;
    }
    return (hash + probe) % m_nSize;
}

// 0x0059BA60
void CFsm::Add(int from, int to, int event, int action)
{
    int index = FindFree(from, event);

    if (index == -1)
        return;
    m_pTable[index].from = from;
    m_pTable[index].to = to;
    m_pTable[index].event = event;
    m_pTable[index].action = action;
}

// 0x0059B920
void CFsm::Queue(int event, long value)
{
    SQueued queued = {event, value};

    m_queue.push_back(queued);
}

// 0x0059BB90
void CFsm::Post(int event, long value)
{
    Queue(event, value);
}

// 0x0059BAB0: the result of the last action run.
bool CFsm::Send(int event, long value)
{
    bool result = false;

    Queue(event, value);
    while (!m_queue.empty()) {
        SQueued queued = m_queue.front();
        int index = Find(queued.event);

        if (index < 0 || m_pTable[index].action == -1) {
            result = m_pOwner->DoAction(0, queued.event);
        } else {
            result = m_pOwner->DoAction(m_pTable[index].action, queued.value);
            m_nState = m_pTable[index].to;
        }
        m_queue.pop_front();
    }
    return result;
}
