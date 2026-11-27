// S4_Main.exe: CVehicle, CWheeler and CCart (Vehicle.h).
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "s4_trace.h"
#include "S4Main.h"
#include "ExeData.h"
#include "GfxManager.h"
#include "Economy/EcoSector.h"
#include "Main/InputProcessor.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Vehicle/Vehicle.h"
#include "BB_Support/BBSupport.h"
#include "EventEngine/EventEngine.h"
#include "Main/GameState.h"
#include "MapObjects/Pile/Pile.h"
#include "Pathing/TilesAndLinks.h"
#include "Pathing/Tiling.h"

namespace {

// 0x005CA870 (after the directions' steps 0x005CA84C): per turning step
// {turn job (0: the idle job), direction, frame, ...}.
int TurnEntry(int step, int field)
{
    unsigned int size;
    const unsigned char *table = GetExeTable("vehicleturns", &size);
    unsigned int at = 0x24 + (unsigned int)step * 0x14 + (unsigned int)field * 4;

    if (table == NULL || at + 4 > size)
        return 0;
    return (int)S4ReadLE32(table + at);
}

// 0x005CA84C: the turning step 0-15 of each direction.
int TurnStepOf(int direction)
{
    unsigned int size;
    const unsigned char *table = GetExeTable("vehicleturns", &size);

    if (table == NULL || (unsigned int)direction * 4 + 4 > size)
        return 0;
    return (int)S4ReadLE32(table + direction * 4);
}

// 0x00731EF4: an event of this update gave the vehicle a task.
bool g_taken = false;

const int kPositionStep[6] = {0x00001, 0x10001, 0x10000, -1, -0x10001, -0x10000};  // 0x005F7FC8

}  // namespace

// 0x00468F60
CVehicle::CVehicle(int x, int y, int player, int id, int type, int direction, bool underConstruction)
    : IEntity(id), m_nOwner(0), m_nHealth(0), m_nFrame(0), m_nJob(0), m_nAnimTick(0), m_nDirection(0),
      m_nProgress(0), m_nAction(0), m_pInfo(NULL), m_nWalkResult(8), m_nTurning(0), m_nTurn(0), m_nState(0),
      m_nSubFrame(0), m_nFrames(0), m_nTicksPerStep(0), m_nBoards(0), m_nBoardsMissing(0), m_nIronbars(0),
      m_nIronbarsMissing(0), m_nBuilt(0), m_nTotal(0), m_nBuildStep(0), m_nTask(0),
      m_nTaskLoop(0)
{
    int tribe = PlayerTribe(player);

    m_nAnimTick = g_gameLogic.tick;
    m_nType = (unsigned short)type;
    m_pInfo = GetVehicleInfo(tribe, type);
    m_nOwner = (unsigned char)(player << 4 | tribe);
    m_nKind = (unsigned char)m_pInfo->kind;
    if (direction == -1)
        direction = (int)(g_gameLogic.Random() % 6);
    m_nDirection = (unsigned char)direction;
    m_nPosition = (unsigned int)(y << 16 | x);
    m_nAction = 10;
    if (!underConstruction) {
        m_nFlags |= m_pInfo->readyFlags | 0x2030100;
    } else {
        StartConstruction();
        m_nJob = (unsigned short)g_pGfxManager->GetVehicleFirstJob(tribe, type);
        m_nFrames = (unsigned char)g_pGfxManager->GetVehicleFrameCount(tribe, m_nJob);
        Schedule(0x10);
    }
    m_nProgress = 0;
    m_nHealth = (unsigned char)m_pInfo->health;
    m_nJob = (unsigned short)g_pGfxManager->GetVehicleFirstJob(tribe, type);
    m_nFrames = (unsigned char)g_pGfxManager->GetVehicleFrameCount(tribe, m_nJob);
    m_nFlags |= m_pInfo->flags;
    // 0x005257F0 (kind 3 for the wheelers; kind 4, the ships, not yet)
    m_pWalking = new CWalkingNormal(m_pInfo->walking, player);
    m_pWalking->SetTarget(-1, 0);
    m_nTicksPerStep = (unsigned char)m_pInfo->ticksPerStep;
}

CVehicle::~CVehicle()
{
    delete m_pWalking;
}

// 0x00471130
void CVehicle::SetEvent(const SEntityEvent &event)
{
    S4TRACE("SetEvent(): id %u, event %u, type %u", m_nId, event.event, event.type);
    if ((m_nFlags & 0x20000000) == 0)
        Schedule(1);
    m_events.push_back(event);
}

// 0x0046A8F0
void CVehicle::HandleEvent(const SEntityEvent &event)
{
    if (event.event == 0xD)
        g_taken |= SetTarget((int)event.data[1], (int)event.data[2], event.data[0]);
    else if (event.event == 0x11 && event.type == 0xD)
        g_taken |= SetTarget((int)(event.data[1] & 0xFFFF), (int)event.data[1] >> 16, event.data[0]);
}

// 0x0046A520
bool CVehicle::SetTarget(int x, int y, unsigned int flags)
{
    if ((flags & 0x17) != 0) {
        S4Log("unported: a vehicle's task with flags 0x%X (0x0046A520)", flags);
        return false;
    }
    m_tasks.clear();
    m_nTask = 0;
    m_nTaskLoop = 0;
    STask task = {(unsigned char)(((~flags & 4) | 0x18) >> 2), -1, (short)x, (short)y,
                  (unsigned short)m_pInfo->moveJob, 0, true};
    m_tasks.push_back(task);
    m_nTask = 1;
    return true;
}

// 0x0046A3B0
void CVehicle::SetTask(const STask *task)
{
    unsigned int job;

    if (task == NULL) {
        m_nState = 0x11;
        m_nFlags |= 0x100;
        job = (unsigned int)m_pInfo->moveJob;
    } else {
        if (task->direction >= 0)
            m_nDirection = (unsigned char)task->direction;
        if (task->shown)
            m_nFlags |= 0x100;
        else
            m_nFlags &= ~0x100u;
        m_nState = task->kind;
        job = task->job;
    }
    SetJob(job);
    m_nWalkResult = 8;
    m_nTurning = 0;
    m_nProgress = 0;
}

// 0x0046A420
void CVehicle::TaskDone()
{
    if (m_nTask < m_tasks.size()) {
        ++m_nTask;
    } else {
        m_nTask = m_nTaskLoop;
        if (m_nTaskLoop == 0)
            m_tasks.clear();
    }
    NextTask();
}

// 0x0046A310
void CVehicle::Walked(unsigned int result, bool endTask)
{
    Step(result);
    if ((m_nWalkResult & 0x70) != 0 && endTask) {
        TaskDone();
        return;
    }
    unsigned int job = (unsigned int)m_pInfo->moveJob;

    m_nState = m_nState == 0x11 ? 0x11 : 6;
    if ((m_nWalkResult & 0xF) < 6)
        Schedule(m_nTicksPerStep + m_nTurning);
    else
        Schedule(1);
    if (m_nJob != job)
        SetJob(job);
}

// 0x0046A0E0
unsigned int CVehicle::Turn(int direction)
{
    int old = (signed char)m_nDirection, change = direction - old;

    if (change == 0) {
        m_nTurning = 0;
        return 0;
    }
    m_nDirection = (unsigned char)direction;
    bool clockwise = change < 1 ? change < -3 : change < 4;
    int to = TurnStepOf(direction);
    unsigned int step;

    if (clockwise) {
        step = (unsigned int)(TurnStepOf(old) + 1) & 0xF;
        m_nTurn = (unsigned char)(step | 0x80);
    } else {
        step = (unsigned int)(TurnStepOf(old) - 1) & 0xF;
        m_nTurn = (unsigned char)step;
    }
    int difference = (int)step - to;
    unsigned int turning = (unsigned int)(difference < 0 ? -difference : difference);

    if (turning > 8)
        turning = 0x10 - turning;
    m_nTurning = (unsigned char)turning;
    return turning;
}

// 0x00479FF0
void CVehicle::ProgressDown(unsigned int amount)
{
    unsigned char progress = m_nProgress;

    if (progress <= amount)
        m_nProgress = 0;
    else if (progress != 0xFF)
        m_nProgress = (unsigned char)(progress - amount);
    else
        m_nProgress = (unsigned char)(0 - amount);
}

// 0x004699F0
void CVehicle::StartConstruction()
{
    m_nFlags = (m_nFlags & 0xFDFFFFFF) | 0x1000100;
    m_nBoards = m_nBoardsMissing = (unsigned char)m_pInfo->boards;
    m_nIronbars = m_nIronbarsMissing = (unsigned char)m_pInfo->ironbars;
    m_nBuilt = 0;
    m_nTotal = (unsigned short)(m_nBoards + m_nIronbars);
    m_nBuildStep = m_nTotal != 0 ? (unsigned short)(0xFFFE / m_nTotal) : 0;
}

// 0x0046A250
void CVehicle::SetJob(unsigned int job)
{
    m_nJob = (unsigned short)job;
    m_nFrame = 0;
    m_nFrames = (unsigned char)g_pGfxManager->GetVehicleFrameCount(m_nOwner & 0xF, job);
}

// 0x0047A0E0 with the settler's +0x44 (its home)
void CVehicle::Link(unsigned short id)
{
    IEntity *entity = GetEntity(id);

    m_links.push_back(id);
    if (entity != NULL && entity->m_nKind == 1)
        static_cast<CSettler *>(entity)->m_pRole->SetSlot(0, m_nId);
}

// 0x0047A140
void CVehicle::Unlink(unsigned short id)
{
    for (size_t i = 0; i < m_links.size(); ++i) {
        if (m_links[i] == id) {
            m_links.erase(m_links.begin() + (long)i);
            break;
        }
    }
    IEntity *entity = GetEntity(id);

    if (entity != NULL && entity->m_nKind == 1) {
        static_cast<CSettler *>(entity)->m_pRole->SetSlot(0, 0);
        entity->m_nFlags &= ~0x20u;
    }
}

// 0x00470C70
void CVehicle::Schedule(int ticks)
{
    m_nUpdateSlot = RegisterForLogicUpdate(ticks, m_nId);
}

// 0x00469A90
bool CVehicle::NeedsGood(int good) const
{
    if (good == 7)
        return m_nBoardsMissing != 0;
    if (good == 0x14)
        return m_nIronbarsMissing != 0;
    return false;
}

// 0x00469AC0
void CVehicle::AddGood(int good)
{
    if (good == 7) {
        ++m_nBuilt;
        --m_nBoardsMissing;
    } else if (good == 0x14) {
        ++m_nBuilt;
        --m_nIronbarsMissing;
    }
}

// 0x0046A160
unsigned int CVehicle::TurnStep(unsigned int ticks)
{
    unsigned int steps = ticks < m_nTurning ? ticks : m_nTurning;

    m_nTurning = (unsigned char)(m_nTurning - steps);
    unsigned int delta = (m_nTurn & 0x80) != 0 ? steps : 0u - steps;
    m_nTurn = (unsigned char)((((m_nTurn & 0x7F) + delta) & 0xF) | (m_nTurn & 0x80));
    return ticks - steps;
}

// 0x0046A020
void CVehicle::Animate()
{
    unsigned int tick = g_gameLogic.tick;
    unsigned int ticks = tick - m_nAnimTick;

    if (ticks == 0)
        return;
    m_nAnimTick = tick;
    if (m_nTurning != 0 && (ticks = TurnStep(ticks)) == 0)
        return;
    if (m_nState == 0x10) {
        if (m_nFrames != 0)
            m_nFrame = (unsigned char)((m_nFrame + ticks) % m_nFrames);
        return;
    }
    if (m_nState != 6 && m_nState != 0x11)
        return;
    if ((m_nWalkResult & 8) == 0 && m_nFrames != 0) {
        if ((m_nFlags & 0x40000) == 0) {
            m_nFrame = (unsigned char)((m_nFrame + ticks) % m_nFrames);
        } else {
            m_nSubFrame = (unsigned char)((m_nSubFrame + ticks) % ((unsigned int)m_nFrames << 1));
            m_nFrame = (unsigned char)(m_nSubFrame >> 1);
        }
        if (m_nTicksPerStep != 0)
            ProgressDown((ticks << 8) / m_nTicksPerStep);
    }
}

// 0x0046A1C0
void CVehicle::LogicUpdate()
{
    Animate();
    if (!UnderConstruction()) {
        m_nWalkResult = 8;
        m_nTurning = 0;
        m_nProgress = 0;
        g_taken = false;
        // 0x00470CD0 (its result unused here)
        while (!m_events.empty()) {
            SEntityEvent event = m_events.front();

            m_events.pop_front();
            m_nFlags &= 0x7FFFFFFF;
            S4TRACE("ConvertEventIntoGoal(): event %u, type %u, data %u, %u, %u", event.event, event.type,
                    event.data[0], event.data[1], event.data[2]);
            HandleEvent(event);
        }
        if (g_taken)
            NextTask();
        else
            Update();
        return;
    }
    if (m_nBuilt < m_nTotal) {
        Schedule(0x10);
        return;
    }
    S4TRACE("Vehicle %u is complete done", m_nId);
    BuildComplete();
}

// 0x0046A950
void CVehicle::Update()
{
    if (m_nState == 6)
        Walked(m_pWalking->Walk(m_nPosition), true);
    else if (m_nState == 0x11)
        Walked(m_pWalking->Wander(m_nPosition, 0), false);
}

// 0x00469AF0
void CVehicle::BuildComplete()
{
    int player = m_nOwner >> 4;

    UnlistVehicle(player, m_nType, m_nId);
    m_nFlags &= ~0x1000000u;
    VehicleBuilt(player, m_nType);
    m_nFlags |= m_pInfo->readyFlags | 0x2030100;
    ListVehicle(player, m_nType, m_nId);
    BlockListAdd(this);
    NextTask();
    if (player == g_nLocalPlayer && m_nType != kVehicleCart)
        S4Log("unported: the message of a finished vehicle type %d (0x004F5D40)", m_nType);
}

// 0x00469C70
void CVehicle::OnKilled()
{
    BlockListRemove(this);
    if ((m_nFlags & 0x8000) == 0) {
        m_nFlags |= 0x8000;
        FreeTiles(m_nPosition);
    }
    UnregisterLogicUpdate(m_nUpdateSlot, m_nId);
    UnlistVehicle(m_nOwner >> 4, m_nType, m_nId);
}

// 0x0046DEA0
CWheeler::CWheeler(int x, int y, int player, int id, int type, int direction, bool underConstruction)
    : CVehicle(x, y, player, id, type, direction, underConstruction), m_nBoardAt(0), m_nFerry(0)
{
    OccupyTiles(m_nPosition);
    BlockListAdd(this);
}

// 0x0046E530
void CWheeler::OccupyTiles(unsigned int position)
{
    int tile = (int)(position >> 16) * g_nMapSize + (int)(position & 0xFFFF);

    g_pMovingLayer[tile] = m_nId;
    for (int i = 0; i < 6; ++i)
        g_pMovingLayer[tile + DirectionIndexStep(i)] = (unsigned short)(i + 1);
}

// 0x0046E590
void CWheeler::FreeTiles(unsigned int position)
{
    int tile = (int)(position >> 16) * g_nMapSize + (int)(position & 0xFFFF);

    g_pMovingLayer[tile] = 0;
    for (int i = 0; i < 6; ++i)
        g_pMovingLayer[tile + DirectionIndexStep(i)] = 0;
}

// 0x0046E230
void CWheeler::HandleEvent(const SEntityEvent &event)
{
    switch (event.event) {
    case 7:
        m_nFlags = (m_nFlags & ~0x8000u) | 0x2000;
        g_taken |= SetTarget((int)(m_nPosition & 0xFFFF), (int)m_nPosition >> 16, 0);
        m_nFerry = 0;
        m_nBoardAt = 0;
        return;
    case 0x11:
        // Port: no ferries yet (0x0046C610 finds one at the clicked tile).
        break;
    case 0x18:
        S4Log("unported: a wheeler boards a ferry (+0xE0)");
        return;
    case 0x19: {
        int x = (int)event.data[1], y = (int)event.data[2];

        if (!CanPlaceVehicle(x, y, m_nKind)) {
            m_nBoardAt = 0;
            S4Log("unported: a wheeler with no place off its ferry (0x00466E30)");
            return;
        }
        unsigned int position = (unsigned int)(y << 16 | x);

        OccupyTiles(position);
        m_nPosition = position;
        m_nBoardAt = 0;
        m_nFlags = (m_nFlags & ~0x8000u) | 0x2100;
        return;
    }
    default:
        break;
    }
    CVehicle::HandleEvent(event);
}

// 0x0046E400. Not yet: the ferry at the end of the way (+0xA8).
void CWheeler::Step(unsigned int result)
{
    unsigned int direction = result & 0xF;

    if (direction < 6) {
        unsigned int old = m_nPosition, position = old + (unsigned int)kPositionStep[direction];
        int tile = (int)(position >> 16) * g_nMapSize + (int)(position & 0xFFFF);

        FreeTiles(old);
        if (m_pWalking->Allowed(tile) && m_pWalking->Free(tile)) {
            OccupyTiles(position);
            if ((int)direction != (signed char)m_nDirection)
                Turn((int)direction);
            m_nPosition = position;
            m_nProgress = 0xFF;
            BlockListMove(this);
        } else {
            OccupyTiles(old);
            result |= 0x88;
        }
    }
    m_nWalkResult = (unsigned char)result;
}

// 0x0045F860
CCart::CCart(int x, int y, int player, int id, int type, int direction, bool underConstruction)
    : CWheeler(x, y, player, id, type == kVehicleFoundationCart ? kVehicleCart : type, direction, underConstruction),
      m_nPioneers(0), m_nCarriers(0), m_nPioneersToCall(0), m_nCarriersToCall(0), m_bFoundation(false),
      m_bOwnLand(false), m_nGoods(0), m_nGoodsWanted(0), m_nOrderedAt(0), m_nLastState(0)
{
    memset(m_bBusy, 0, sizeof(m_bBusy));
    if (!underConstruction)
        m_nFlags |= 0x2000100;
    // the land's sector is the player's
    m_bOwnLand = EcoSectorOfPlayer(m_nPosition, player) != NULL;
    m_nFlags &= 0xFFFCFFFF;
    UpdateFlags();
    if (type == kVehicleFoundationCart)
        S4Log("unported: a cart made as a foundation cart (0x00462D50)");
}

// 0x00461870
bool CCart::HasCargo() const
{
    // Not yet: the trade cargo (+0xE4), the goods (+0xC4) and passengers (+0xB4).
    return m_nGoods != 0 || m_nPioneers != 0 || m_nCarriers != 0;
}

// 0x00462C00
void CCart::ClearSelectFlags()
{
    if ((m_nFlags & 0x400) == 0)
        m_nFlags &= 0xFFFFDBFF;
    else
        m_nFlags &= 0xFFFFBBFF;
}

// 0x00462B60: a loaded foundation cart not trading and not on a ferry
// may be sent (0x2000), else only selected (0x4000).
void CCart::UpdateFlags()
{
    unsigned int flags = m_nFlags;
    bool busy = m_bBusy[0] || m_bBusy[1] || m_bBusy[2];

    if ((flags & 0x1000000) != 0)
        return;
    ClearSelectFlags();
    if (m_bFoundation && Loaded() && !busy && m_nFerry == 0) {
        m_nFlags |= 0x2000;
        return;
    }
    if ((m_nFlags & 0x1000000) == 0) {
        m_nFlags |= 0x4000;
        if ((flags & 0x400) != 0)
            m_nFlags |= 0x400;
    }
}

// 0x004615C0
bool CCart::Loaded() const
{
    return !m_bFoundation || (m_nPioneers >= kFoundationPioneers && m_nGoods >= m_nGoodsWanted);
}

// 0x004612D0
bool CCart::CanMorph() const
{
    const CEcoSector *sector = EcoSectorAt(m_nPosition);

    return sector != NULL && sector->PileAmount(7) >= kFoundationBoards &&
           sector->PileAmount(0x20) >= kFoundationStones && sector->PileAmount(0x12) >= kFoundationHammers;
}

// 0x00461350. Not yet: the texts at the cart (0x004F5E80).
bool CCart::Morph()
{
    if (m_bFoundation || !m_bOwnLand)
        return false;
    const CEcoSector *sector = EcoSectorAt(m_nPosition);
    int player = m_nOwner >> 4;

    if (sector == NULL)
        return false;
    int text = sector->PileAmount(7) < kFoundationBoards     ? 0x9A2
               : sector->PileAmount(0x20) < kFoundationStones ? 0x9A3
               : sector->PileAmount(0x12) < kFoundationHammers ? 0x9A0
                                                               : 0;
    if (text != 0) {
        if (player == g_nLocalPlayer)
            S4Log("unported: the text 0x%X at the cart (0x004F5E80)", text);
        return false;
    }
    m_nPioneersToCall = kFoundationPioneers;
    m_nCarriersToCall = kFoundationCarriers;
    m_nGoods = 0;
    m_bFoundation = true;
    m_passengers.clear();
    m_goods.clear();
    static const int kGoods[3][2] = {{kFoundationBoards, 7}, {kFoundationStones, 0x20}, {kFoundationHammers, 0x12}};
    for (int i = 0; i < 3; ++i) {
        SGoods goods = {kGoods[i][0], kGoods[i][1], 0, 0, 0};
        m_goods.push_back(goods);
    }
    m_nGoodsWanted = (unsigned char)(kFoundationBoards + kFoundationStones + kFoundationHammers);
    m_nFlags |= 0x30000;
    InputDeselectEntity(m_nId);
    Schedule(0x10);
    m_nState = 0x1B;
    return true;
}

// 0x00460EE0
void CCart::ShowWindow(bool refresh)
{
    static SCartWindow window;         // 0x00794290

    window.loaded = Loaded();
    window.foundation = m_bFoundation;
    window.canMorph = m_bOwnLand && !m_bFoundation && CanMorph();
    if (!m_bFoundation) {
        window.loaded = false;
        window.passengers = 0;
        window.wanted = 0;
        // the trade slots (+0xE0, 6 x {good, amount, ...}). Not yet: trade.
        for (int i = 0; i < 6; ++i)
            window.goods[i][0] = window.goods[i][1] = 0;
    } else {
        window.passengers = m_nCarriers + m_nPioneers;
        window.wanted = kFoundationCarriers + kFoundationPioneers;
        window.loaded = VillagePossible();
        for (size_t i = 0; i < m_goods.size() && i < kCartWindowGoods; ++i) {
            window.goods[i][0] = m_goods[i].good;
            window.goods[i][1] = m_goods[i].arrived;
            window.goods[i][2] = m_goods[i].requested;
        }
    }
    window.kind = kCartWindowKind;
    CEvn_Event event(refresh ? 0x25C : 0x25A, 0, (unsigned int)(size_t)&window, 0);
    if (g_pEventEngine != NULL)
        g_pEventEngine->SendAMessage(event);
}

// 0x00460A30: a go-to task (7) drives only a loaded cart (state info
// +0x24, 6).
void CCart::NextTask()
{
    const STask *task = m_nTask != 0 ? &m_tasks[m_nTask - 1] : NULL;

    SetTask(task);
    if (m_nState == 7) {
        int target = task->y << 16 | (unsigned short)task->x;

        if (Loaded()) {
            m_nState = (unsigned char)m_pInfo->stateAfterTask;
            m_pWalking->SetTarget(target, 0);
            Update();
            return;
        }
        m_nState = 0x11;
    } else if (m_nState != 0x11) {
        SetTask(NULL);
    }
    Update();
}

// 0x004611C0. Not yet: trade (events 9 and 7 from +0x130 / +0x134).
void CCart::HandleEvent(const SEntityEvent &event)
{
    if (event.event == 0x11 && event.type == 0xD)
        m_nOrderedAt = m_nPosition;
    CWheeler::HandleEvent(event);
}

// 0x00460DF0: idle a foundation cart loads (0x00461BE0 the passengers,
// 0x004623A0 the goods) every 16 ticks, any other cart stands or moves
// off a building's ground. Not yet: trade (0x00461A80 after a drive).
void CCart::Update()
{
    m_bOwnLand = EcoSectorOfPlayer(m_nPosition, m_nOwner >> 4) != NULL;
    UpdateFlags();
    if ((m_nFlags & 0x600) != 0)
        ShowWindow(true);
    if (m_nState == 0x11) {
        if (!m_bFoundation) {
            Walked(m_pWalking->Wander(m_nPosition, 0), false);
            return;
        }
    } else if (m_nState == 0x1B) {
        if (!m_bFoundation)
            return;
    } else {
        if ((m_nFlags & 0x2000000) != 0)
            CVehicle::Update();
        m_nLastState = m_nState;
        return;
    }
    CallPassengers();
    RequestGoods();
    Schedule(0x10);
}

// 0x00461BE0. The counts still to call shrink while the loop counts up, so
// one call asks about half of them (8 pioneers: 4, 2, 1, 1).
void CCart::CallPassengers()
{
    for (int i = 0; i < m_nPioneersToCall; ++i) {
        int id = CallSettlerToVehicle(m_nId, 0x2F);

        if (id > 0) {
            --m_nPioneersToCall;
            SPassenger passenger = {false, (unsigned short)id, 0x2F};
            m_passengers.push_back(passenger);
        }
    }
    if (m_nCarriersToCall == 0)
        return;
    CEcoSector *sector = EcoSectorAt(m_nPosition);

    if (sector == NULL)
        return;
    for (int i = 0; i < m_nCarriersToCall; ++i) {
        int id = sector->NearestSettler(1, (int)(m_nPosition & 0xFFFF), (int)(m_nPosition >> 16));

        if (id <= 0)
            continue;
        sector->UnlistSettler(id);
        IEntity *carrier = GetEntity((unsigned int)id);

        if (carrier == NULL || carrier->m_nKind != 1)
            return;
        SEntityEvent event = {0x18, 0, {m_nId, 0, 0}};
        carrier->SetEvent(event);
        carrier->m_nFlags &= ~0x2200u;
        --m_nCarriersToCall;
        SPassenger passenger = {false, (unsigned short)id, 1};
        m_passengers.push_back(passenger);
    }
}

// 0x004623A0. "requested" grows when a carrier takes the job, so every
// missing good is asked for on each call; the tick is only kept.
void CCart::RequestGoods()
{
    CEcoSector *sector = EcoSectorAt(m_nPosition);

    if (sector == NULL)
        return;
    for (size_t i = 0; i < m_goods.size(); ++i) {
        SGoods &goods = m_goods[i];

        for (int k = 0; k < goods.wanted - goods.requested; ++k) {
            sector->TransportToEntity(m_nId, goods.good);
            goods.tick = g_gameLogic.tick;
        }
    }
}

// 0x004626F0
bool CCart::VillagePossible() const
{
    int x = (int)(m_nPosition & 0xFFFF), y = (int)(m_nPosition >> 16);
    unsigned int player = m_nOwner >> 4;
    unsigned int sector = RegionGround(g_pTileRegions[g_pTileLayer[0][y * g_nMapSize + x]]);
    int last = SpiralLimit(3), count = 0;

    for (int entry = 0; entry <= last; ++entry) {
        int dx, dy;

        if (!SpiralOffset(entry, dx, dy))
            break;
        unsigned int tx = (unsigned int)(x + dx), ty = (unsigned int)(y + dy);

        if (ty >= (unsigned int)g_nMapSize || tx >= (unsigned int)g_nMapSize)
            continue;
        int tile = (int)(ty * (unsigned int)g_nMapSize + tx);
        const STileRegion &region = g_pTileRegions[g_pTileLayer[0][tile]];
        unsigned int owner = region.flags & 0xF;

        if (RegionGround(region) == sector && (owner == player || owner == 0) && (g_pBlocking[tile] & 1) == 0 &&
            g_pMovingLayer[tile] == 0)
            ++count;
    }
    return count > 0x1B;
}

// 0x00462830 (the sector read once, the owner per tile after the ones
// before)
void CCart::ClaimLand()
{
    int x = (int)(m_nPosition & 0xFFFF), y = (int)(m_nPosition >> 16);
    int player = m_nOwner >> 4;
    unsigned int sector = RegionGround(g_pTileRegions[g_pTileLayer[0][y * g_nMapSize + x]]);
    int last = SpiralLimit(3);

    for (int entry = 0; entry <= last; ++entry) {
        int dx, dy;

        if (!SpiralOffset(entry, dx, dy))
            break;
        unsigned int tx = (unsigned int)(x + dx), ty = (unsigned int)(y + dy);

        if (ty >= (unsigned int)g_nMapSize || tx >= (unsigned int)g_nMapSize)
            continue;
        const STileRegion &region = g_pTileRegions[g_pTileLayer[0][ty * (unsigned int)g_nMapSize + tx]];
        int owner = (int)(region.flags & 0xF);

        // 0x00462940: the tile's ground sector
        if (RegionGround(region) == sector && (owner == player || owner == 0))
            g_pTiling->SetOwner((int)tx, (int)ty, player);
    }
}

// 0x00462140. The ones aboard: event 0x19 onto the tile two away (spiral
// entry 8 + (direction + 3) % 6), then the order to go there. The called
// ones: event 9; a carrier back into its sector's list, or killed off
// any sector.
void CCart::PassengersOut()
{
    for (size_t i = 0; i < m_passengers.size(); ++i) {
        const SPassenger &passenger = m_passengers[i];
        IEntity *settler = GetEntity(passenger.id);

        if (settler == NULL)
            continue;
        if (passenger.loaded) {
            int dx = 0, dy = 0;

            SpiralOffset(8 + ((signed char)m_nDirection + 3) % 6, dx, dy);
            unsigned int tile = (unsigned int)(((int)(m_nPosition >> 16) + dy) << 16) +
                                (unsigned int)((int)(m_nPosition & 0xFFFF) + dx);
            SEntityEvent out = {0x19, 0, {0, tile, 0}};
            settler->SetEvent(out);
            SEntityEvent order = {0x11, 0xD, {0, tile, 0}};
            settler->SetEvent(order);
            continue;
        }
        SEntityEvent back = {9, 0, {m_nId, 0, 0}};
        settler->SetEvent(back);
        if (settler->m_nType != 1)
            continue;
        unsigned int at = settler->m_nPosition;
        int tile = (int)(at >> 16) * g_nMapSize + (int)(at & 0xFFFF);

        if (RegionEco(g_pTileRegions[g_pTileLayer[0][tile]]) == 0) {
            KillEntity(passenger.id);
            continue;
        }
        CEcoSector *sector = EcoSectorAt(at);

        if (sector != NULL)
            sector->ListSettler(1, passenger.id);
    }
    m_passengers.clear();
}

// 0x004625E0: the wanted number (not the arrived one) of each good that
// arrived at all, in piles of at most 8.
void CCart::GoodsOut()
{
    int x = (int)(m_nPosition & 0xFFFF), y = (int)(m_nPosition >> 16);

    for (size_t i = 0; i < m_goods.size(); ++i) {
        SGoods &goods = m_goods[i];

        if (goods.arrived == 0 || goods.wanted == 0)
            continue;
        for (int done = 0; done < goods.wanted;) {
            int n = goods.wanted - done < 9 ? goods.wanted - done : 8;

            AddPilesAround(x, y, goods.good, n);
            done += n;
        }
        goods.wanted = 0;
    }
    m_goods.clear();
    m_nFlags &= 0xFFFCFFFF;
}

// 0x00461180 with 0x00461600 (passengers, goods) and 0x00461280 (the cart
// as boards). Not yet: CCart's OnKilled (0x00462970, the cargo left,
// none by then).
bool CCart::FoundVillage()
{
    if (!m_bFoundation || !VillagePossible())
        return false;
    ClaimLand();
    PassengersOut();
    GoodsOut();
    AddPile((int)(m_nPosition & 0xFFFF), (int)(m_nPosition >> 16), 7, kFoundationRecycledBoards, 3);
    m_nFlags &= ~0x100u;
    KillVehicle(m_nId);
    return true;
}

// 0x0045FBD0
unsigned int CCart::UnloadTile()
{
    if ((m_nFlags & 0x2000000) == 0)
        return 0;
    int k = m_nDirection;

    // Port: the original turns until it finds one; six turns see them all.
    for (int turn = 0; turn < 6; ++turn) {
        int dx = 0, dy = 0;

        SpiralOffset((k % 6 + 3) % 6 * 2 + 8, dx, dy);
        int x = (int)(m_nPosition & 0xFFFF) + dx, y = (int)(m_nPosition >> 16) + dy;
        unsigned short id = g_pMovingLayer[y * g_nMapSize + x];

        if (id == 0 || GetEntity(id)->m_nKind != 0)
            return (unsigned int)(y << 16 | x);
        k = k % 6 + 1;
    }
    return 0;
}

// 0x00462480
void CCart::GoodRequested(int good, int n)
{
    for (size_t i = 0; i < m_goods.size(); ++i) {
        if (m_goods[i].good == good) {
            m_goods[i].requested += n;
            return;
        }
    }
}

// 0x004624E0 (one more than wanted is taken: "<=")
void CCart::GoodArrived(int good, int n)
{
    for (size_t i = 0; i < m_goods.size(); ++i) {
        if (m_goods[i].good == good) {
            if (m_goods[i].arrived <= m_goods[i].wanted) {
                m_goods[i].arrived += n;
                m_nGoods = (unsigned char)(m_nGoods + n);
            }
            ShowWindow(true);
            return;
        }
    }
}

// 0x00462560 (the goods aboard go down too, as in the original)
void CCart::GoodCancelled(int good, int n)
{
    for (size_t i = 0; i < m_goods.size(); ++i) {
        if (m_goods[i].good == good) {
            m_goods[i].requested -= n;
            m_nGoods = (unsigned char)(m_nGoods - n);
            ShowWindow(true);
            return;
        }
    }
}

// 0x00462010
void CCart::PassengerCancelled(unsigned short id)
{
    for (size_t i = 0; i < m_passengers.size(); ++i) {
        if (m_passengers[i].id != id || m_passengers[i].loaded)
            continue;
        if (m_passengers[i].type == 0x2F)
            ++m_nPioneersToCall;
        else if (m_passengers[i].type == 1)
            ++m_nCarriersToCall;
        m_passengers.erase(m_passengers.begin() + (long)i);
        return;
    }
}

// 0x00461FF0
void CCart::Release(unsigned short id)
{
    PassengerCancelled(id);
    Unlink(id);
}

// 0x00461DF0
void CCart::PassengerArrived(unsigned short id)
{
    if (!m_bFoundation || id == 0)
        return;
    for (size_t i = 0; i < m_passengers.size(); ++i) {
        SPassenger &passenger = m_passengers[i];

        if (passenger.id != id)
            continue;
        passenger.loaded = true;
        if (passenger.type == 0x2F)
            ++m_nPioneers;
        else if (passenger.type == 1)
            ++m_nCarriers;
        CSettler *settler = static_cast<CSettler *>(GetEntity(id));

        BlockListRemove(settler);
        g_pMovingLayer[(settler->m_nPosition >> 16) * (unsigned int)g_nMapSize + (settler->m_nPosition & 0xFFFF)] = 0;
        settler->m_nFlags |= 0x8000;
        if (passenger.type == 1) {
            CEcoSector *sector = EcoSectorAt(m_nPosition);

            if (sector == NULL)
                return;
            sector->AddSettlerCount(settler->m_nType, -1);
        }
        if ((settler->m_nFlags & 0x200) != 0)
            InputDeselectEntity(id);
        Unlink(id);
        ShowWindow(true);
    }
}

// 0x004629D0. Port: CDonkeyRole (0x004490A0) is not there yet; the cart
// is finished at once (the original's donkey walks to it first).
void CCart::BuildComplete()
{
    S4Log("unported: the cart's donkey (0x004629D0), finished at once");
    CVehicle::BuildComplete();
}

// 0x00460D70
void CCart::TurnGfxInfo()
{
    int step = m_nTurn & 0x7F, job = TurnEntry(step, 0);

    job = job == 0 ? m_pInfo->idleJob : m_pInfo->turnJob - 1 + job;
    if (!HasCargo())
        job += TurnEntry(step, 0) == 0 ? 1 : 8;
    SGfxGuiImage image;
    g_pGfxManager->GetVehicleImage(&image, m_nOwner & 0xF, (unsigned int)job, TurnEntry(step, 1),
                                   (unsigned int)TurnEntry(step, 2));
    g_gfxInfo.image = image.image;
    g_gfxInfo.palette = image.palette;
}

// 0x00460C30. Not yet: the markers' refresh (0x00470E50), the second part
// under construction (job 0x2E with the build mask), the selection icons.
SGfxObjectInfo *CCart::GetGfxInfo()
{
    if ((m_nFlags & 0x4000000) != 0 || !Shown())
        return NULL;
    Animate();
    if (m_nTurning == 0) {
        SGfxGuiImage image;
        g_pGfxManager->GetVehicleImage(&image, m_nOwner & 0xF, (HasCargo() ? 0u : 1u) + m_nJob, m_nDirection,
                                       m_nFrame);
        g_gfxInfo.image = image.image;
        g_gfxInfo.palette = image.palette;
    } else {
        TurnGfxInfo();
    }
    g_gfxInfo.icon[2] = 0;
    g_gfxInfo.colour = (unsigned char)PlayerColour(m_nOwner >> 4);
    g_gfxInfo.direction = m_nDirection;
    g_gfxInfo.progress = m_nProgress;
    g_gfxInfo.kind = 4;
    g_gfxInfo.visible = Shown();
    return &g_gfxInfo;
}
