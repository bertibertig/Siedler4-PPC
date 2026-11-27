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

}  // namespace

// 0x00468F60
CVehicle::CVehicle(int x, int y, int player, int id, int type, int direction, bool underConstruction)
    : IEntity(id), m_nOwner(0), m_nHealth(0), m_nFrame(0), m_nJob(0), m_nAnimTick(0), m_nDirection(0),
      m_nProgress(0), m_nAction(0), m_pInfo(NULL), m_nWalkResult(8), m_nTurning(0), m_nTurn(0), m_nState(0),
      m_nSubFrame(0), m_nFrames(0), m_nTicksPerStep(0), m_nBoards(0), m_nBoardsMissing(0), m_nIronbars(0),
      m_nIronbarsMissing(0), m_nBuilt(0), m_nTotal(0), m_nBuildStep(0)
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
    // Not yet: the walking (0x005257F0 kind info +0x14).
    m_nTicksPerStep = (unsigned char)m_pInfo->ticksPerStep;
}

CVehicle::~CVehicle()
{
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

// 0x0046A3B0 without a task: idle on the map with the moving job.
void CVehicle::Idle()
{
    m_nState = 0x11;
    m_nFlags |= 0x100;
    SetJob((unsigned int)m_pInfo->moveJob);
    m_nWalkResult = 8;
    m_nTurning = 0;
    m_nProgress = 0;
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

// 0x0046A020. Port: no walking yet, so no progress.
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
        // Port: no events are queued for vehicles yet (ProcessEvents
        // 0x00470CD0 then NextTask).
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

// 0x0046A950. Not yet: walking (state 6) and the idle walk (0x11).
void CVehicle::Update()
{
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

// 0x0045F860
CCart::CCart(int x, int y, int player, int id, int type, int direction, bool underConstruction)
    : CWheeler(x, y, player, id, type == kVehicleFoundationCart ? kVehicleCart : type, direction, underConstruction),
      m_nPioneers(0), m_nCarriers(0), m_nPioneersToCall(0), m_nCarriersToCall(0), m_bFoundation(false),
      m_bOwnLand(false), m_nGoods(0), m_nGoodsWanted(0)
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
        // Not yet: 0x004626F0, the place allows a village.
        window.loaded = false;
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

// 0x00460A30. Not yet: the tasks (+0x8C; state 7 drives a loaded
// foundation cart), so only the idle part.
void CCart::NextTask()
{
    Idle();
    Update();
}

// 0x00460DF0. Not yet: walking (state 6), trade, the loading (state 0x1B:
// 0x00461BE0 the passengers, 0x004623A0 the goods).
void CCart::Update()
{
    static bool reported;

    m_bOwnLand = EcoSectorOfPlayer(m_nPosition, m_nOwner >> 4) != NULL;
    UpdateFlags();
    if ((m_nFlags & 0x600) != 0)
        ShowWindow(true);
    if (m_nState == 0x11 && !m_bFoundation) {
        // Port: the idle query of the walking (CWalkingCatapult +0x10,
        // 0x0046A310) is not there; the next look after one step's ticks.
        Schedule(m_nTicksPerStep != 0 ? m_nTicksPerStep : 1);
    } else if (m_nState == 0x1B && m_bFoundation) {
        if (!reported)
            S4Log("unported: the foundation cart's loading (0x00461BE0, 0x004623A0)");
        reported = true;
        Schedule(0x10);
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
