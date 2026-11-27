// S4_Main.exe: CPile and CPileMgr (Pile.h; Pile.cpp inferred,
// MapObjects\Pile\PileMgr.cpp from an assert string).

#include <string.h>

#include "win32.h"
#include "s4_trace.h"
#include "s4_platform.h"
#include "GfxManager.h"
#include "MapObjects/Pile/Pile.h"
#include "Script/GameScriptManager.h"
#include "MapObjects/Building/Building.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Settler/SettlerRole.h"
#include "Economy/EcoSector.h"

extern CGfxManager *g_pGfxManager;

namespace {

int gPiles;                            // CPileMgr +0x18: at most 20000

}  // namespace

// 0x00419AD0
CPile::CPile(int x, int y, int good, int count, int kind, int id)
    : IEntity(id), m_nGood((unsigned char)good), m_nCount((unsigned char)count), m_nReserved(0), m_nIncoming(0),
      m_nBuilding(0), m_nFrame(0), m_nPileKind((unsigned char)kind), m_nReservations(0), m_bListable(false), m_nTradeState(0)
{
    m_nKind = 0x10;
    m_nFlags = (m_nFlags & 0xDFFFFFFF) | 0x1100;
    m_nPosition = (unsigned int)(y << 16 | x);
    int tile = y * g_nMapSize + x;

    SetFixedTile(tile, (unsigned short)id);
    g_pWalkFlags[tile] |= 7;
    g_pBlocking[tile] |= 2;
    CEcoSector *sector = EcoSectorAt(m_nPosition);

    if (sector != NULL)
        sector->AddStock(good, count);
    // the role's +0x24: 0x004194D0 for kind 3 (the map's piles, they wait
    // for the economy), the other kinds wait for a carrier
    if (m_nPileKind == 3) {
        m_bListable = true;
        m_nFlags |= 0x100;
        if (count != 0) {
            if (sector != NULL)
                sector->ListPile(good, m_nId);
            m_nUpdateSlot = RegisterForLogicUpdate(0x1F, m_nId);
        }
    } else if (m_nPileKind == 1) {
        // 0x00419940
        m_bListable = true;
    } else if (m_nPileKind == 0) {
        // 0x0041C1A0: a building's output, in its sector's list from the
        // start (0x0041A690), empty or not (kind 1, its input, and 4, a trade
        // building's, have no update)
        m_bListable = true;
        if (sector != NULL)
            sector->ListPile(good, m_nId);
        m_nUpdateSlot = RegisterForLogicUpdate(0x1F, m_nId);
    }
}

// 0x0041A130
void CPile::OnKilled()
{
    int tile = (int)(m_nPosition >> 16) * g_nMapSize + (int)(m_nPosition & 0xFFFF);

    SetFixedTile(tile, 0);
    g_pWalkFlags[tile] = (unsigned char)((g_pWalkFlags[tile] & 0xFA) | 2);
    g_pBlocking[tile] &= 0xFD;
    UnregisterLogicUpdate(m_nUpdateSlot, m_nId);
}

// The role's +0x14 and +0x0C (0x0041BEF0, 0x0041BF80): a pile with nothing
// free leaves its good's list; +0x18 and +0x08 (0x0041BF20, 0x0041BF50) it
// comes back.
void CPile::UpdateListed()
{
    CEcoSector *sector = EcoSectorAt(m_nPosition);

    if (sector == NULL)
        return;
    if ((m_nFlags & 0x40) != 0) {
        if (m_nCount <= m_nReserved)
            sector->UnlistPile(m_nGood, m_nId);
    } else if (m_bListable && m_nCount > m_nReserved)
        sector->ListPile(m_nGood, m_nId);
}

void CPile::SectorChanged(CEcoSector *from, CEcoSector *to)
{
    bool listed = (m_nFlags & 0x40) != 0;

    if (from != NULL) {
        from->AddStock(m_nGood, -(int)m_nCount);
        if (listed)
            from->UnlistPile(m_nGood, m_nId);
    }
    if (to != NULL) {
        to->AddStock(m_nGood, m_nCount);
        if (m_bListable && m_nCount > m_nReserved)
            to->ListPile(m_nGood, m_nId);
    }
}

// 0x0041BAC0
void CPile::AddReservation(unsigned short carrier, int delta, int slot)
{
    m_reservations[m_nReservations].carrier = carrier;
    m_reservations[m_nReservations].delta = (signed char)delta;
    m_reservations[m_nReservations].slot = (unsigned char)slot;
    ++m_nReservations;
    static_cast<CSettler *>(GetEntity(carrier))->m_pRole->SetSlot(slot, m_nId);
}

// 0x0041A910 (0x0041A5F0)
void CPile::Reserve(unsigned short carrier, int slot)
{
    AddReservation(carrier, -1, slot);
    ++m_nReserved;
    UpdateListed();
}

// 0x0041A950 (0x0041A650; the input role's +0x1C is empty)
void CPile::ReserveDelivery(unsigned short carrier)
{
    AddReservation(carrier, 1, 1);
    ++m_nIncoming;
}

// 0x0041BB10: the reservation's delta, 0 when the carrier has none.
int CPile::RemoveReservation(unsigned short carrier)
{
    for (int i = 0; i < m_nReservations; ++i) {
        if (m_reservations[i].carrier == carrier) {
            int delta = m_reservations[i].delta, slot = m_reservations[i].slot;

            --m_nReservations;
            if (i < m_nReservations)
                m_reservations[i] = m_reservations[m_nReservations];
            static_cast<CSettler *>(GetEntity(carrier))->m_pRole->SetSlot(slot, 0);
            return delta;
        }
    }
    return 0;
}

// 0x0041A420: count goods of those on their way are here; an input pile
// tells its building (role +0x08, 0x00419A20 -> 0x00420300).
void CPile::PutGoods(int count)
{
    int room = 8 - (int)m_nCount;

    if (room < 0) {
        room = 0;
        m_nCount = 8;
    }
    if (room < count)
        count = room;
    if ((int)m_nIncoming < count)
        count = m_nIncoming;
    if (count <= 0)
        return;
    m_nIncoming = (unsigned char)(m_nIncoming - count);
    m_nCount = (unsigned char)(m_nCount + count);
    // 0x0041AAE0
    CEcoSector *sector = EcoSectorAt(m_nPosition);

    if (sector != NULL)
        sector->AddStock(m_nGood, count);
    if (m_nPileKind == 1) {
        IEntity *building = GetEntity(m_nBuilding);

        if (building != NULL && building->m_nKind == 8) {
            // 0x00420300: the script's GOODARRIVE first
            if (g_pScriptManager != NULL && g_pScriptManager->Wants(kScriptGoodArrive))
                g_pScriptManager->SendEvent(kScriptGoodArrive, building->m_nType, m_nGood, 1);
            static_cast<CBuilding *>(building)->m_pRole->GoodsArrived(static_cast<CBuilding *>(building), m_nGood);
        }
    } else if (m_nPileKind == 4) {
        // 0x0041C780: a storage's pile (state 2) tells the script; with it
        // the good is to be had again. Not yet: states 1 and 3 (the
        // marketplace's, through its building's 0x00420300).
        IEntity *building = GetEntity(m_nBuilding);

        if (m_nTradeState == 2 && building != NULL && building->m_nKind == 8 && g_pScriptManager != NULL &&
            g_pScriptManager->Wants(kScriptGoodArrive))
            g_pScriptManager->SendEvent(kScriptGoodArrive, building->m_nType, m_nGood, 1);
        if (m_nTradeState == 1 || m_nTradeState == 3)
            S4Log("unported: a good to the marketplace's pile %u in state %d (0x0041C780)", m_nId, m_nTradeState);
        UpdateListed();
    } else {
        UpdateListed();
    }
}

int CPile::AddGoods(int count)
{
    int room = 8 - (int)m_nIncoming - (int)m_nCount;

    if (count < 1 || room < 1)
        return 0;
    if (room < count)
        count = room;
    m_nCount = (unsigned char)(m_nCount + count);
    // 0x0041AAE0
    CEcoSector *sector = EcoSectorAt(m_nPosition);

    if (sector != NULL)
        sector->AddStock(m_nGood, count);
    // the role's +0x08: an output pile (0x0041C240) comes back into its
    // list (0x0041BF50). Not yet: its statistics (0x004B8F80).
    if (m_nPileKind == 1) {
        IEntity *building = GetEntity(m_nBuilding);

        if (building != NULL && building->m_nKind == 8) {
            // 0x00420300: the script's GOODARRIVE first
            if (g_pScriptManager != NULL && g_pScriptManager->Wants(kScriptGoodArrive))
                g_pScriptManager->SendEvent(kScriptGoodArrive, building->m_nType, m_nGood, 1);
            static_cast<CBuilding *>(building)->m_pRole->GoodsArrived(static_cast<CBuilding *>(building), m_nGood);
        }
    } else {
        UpdateListed();
    }
    return count;
}

void CPile::TakeGoods(int count)
{
    int free = (int)m_nCount - (int)m_nReserved;

    if (count < 1 || free < 1)
        return;
    if (free < count)
        count = free;
    m_nCount = (unsigned char)(m_nCount - count);
    CEcoSector *sector = EcoSectorAt(m_nPosition);

    if (sector != NULL)
        sector->AddStock(m_nGood, -count);
    // the role's +0x0C, and +0x10 when empty (only kind 3's goes)
    UpdateListed();
    if (m_nCount == 0) {
        m_nReserved = 0;
        if (m_nPileKind == 4)
            TradeEmptied();
        if (m_nPileKind == 3) {
            if (sector != NULL && (m_nFlags & 0x40) != 0)
                sector->UnlistPile(m_nGood, m_nId);
            --gPiles;
            KillEntity(m_nId);
        }
    }
}

// 0x0041A8C0, 0x0041A490: empty, kind 3 goes (0x00419550, 0x0041B5E0).
void CPile::TakeReserved(unsigned short carrier)
{
    int delta = RemoveReservation(carrier);

    if (delta > 0) {
        PutGoods(1);
        return;
    }
    if (delta == 0 || m_nCount == 0 || m_nReserved == 0)
        return;
    --m_nCount;
    --m_nReserved;
    CEcoSector *sector = EcoSectorAt(m_nPosition);

    if (sector != NULL)
        sector->AddStock(m_nGood, -1);
    UpdateListed();
    if (m_nCount == 0) {
        m_nReserved = 0;
        if (m_nPileKind == 4)
            TradeEmptied();
        if (m_nPileKind == 3) {
            if (sector != NULL && (m_nFlags & 0x40) != 0)
                sector->UnlistPile(m_nGood, m_nId);
            --gPiles;
            KillEntity(m_nId);
        }
    }
}

// 0x0041A890, 0x0041A620, 0x0041A670
void CPile::CancelReserved(unsigned short carrier)
{
    int delta = RemoveReservation(carrier);

    if (delta < 0 && m_nReserved != 0) {
        --m_nReserved;
        UpdateListed();
    } else if (delta > 0) {
        --m_nIncoming;
    }
}

// Kind 0, 0x0041C1D0: not yet the goods offered to the transports (0x0049D980).
void CPile::LogicUpdate()
{
    // 0x00470CD0, 0x0041A840: event 8, a building's worker has come: an input
    // pile's role +0x44 (0x00419980; not yet what it takes from the sector's
    // lists, 0x0041A790, 0x0041AA50) starts its update. Not yet: event 7.
    while (!m_events.empty()) {
        SEntityEvent event = m_events.front();

        m_events.erase(m_events.begin());
        S4TRACE("ConvertEventIntoGoal(): event %u, type %u, data %u, %u, %u", event.event, event.type, event.data[0],
                event.data[1], event.data[2]);
        if (event.event == 8 && m_nPileKind == 1) {
            m_bListable = false;
            m_nUpdateSlot = RegisterForLogicUpdate(0x1F, m_nId);
        }
    }
    // Kind 1, 0x004199B0: with room the building asks its sector for one
    // more; outside a sector the pile stops.
    if (m_nPileKind == 1 && !m_bListable && (int)m_nIncoming + (int)m_nCount < 8) {
        CEcoSector *sector = EcoSectorAt(m_nPosition);

        if (sector == NULL)
            return;
        sector->RequestGood(m_nBuilding, m_nGood);
    }
    // Kind 0, 0x0041C1D0: more than one good not promised; kind 3,
    // 0x00419530 -> 0x0041AA00: on a player's land with a good not promised.
    // Both go to a storage that takes them (0x0049D980).
    if ((m_nPileKind == 0 && (int)m_nCount - (int)m_nReserved > 1) ||
        (m_nPileKind == 3 && m_nReserved < m_nCount)) {
        CEcoSector *sector = EcoSectorAt(m_nPosition);

        if (sector != NULL)
            sector->OfferToStorage(m_nId);
    }
    if (m_nPileKind == 3 || m_nPileKind == 0 || (m_nPileKind == 1 && !m_bListable))
        m_nUpdateSlot = RegisterForLogicUpdate(0x1F, m_nId);
}

// 0x0041CAC0. Port: a kind 4 pile is a source (the role's +0x50) in state 2
// only; UpdateListed puts it into or out of its good's list.
void CPile::SetTradeState(int state)
{
    m_nTradeState = state;
    m_bListable = state == 2;
    UpdateListed();
}

void CPile::TradeEmptied()
{
    if (m_nIncoming != 0)
        return;
    CEcoSector *sector = EcoSectorAt(m_nPosition);

    if (sector != NULL && (m_nFlags & 0x40) != 0)
        sector->UnlistPile(m_nGood, m_nId);
    m_nTradeState = 0;
    m_bListable = false;
    m_nGood = 0;
    IEntity *building = GetEntity(m_nBuilding);

    // 0x004202D0, 0x0049AB10
    if (building != NULL && building->m_nKind == 8 && building->m_nType == 0x22) {
        CEcoSector *own = EcoSectorAt(static_cast<CBuilding *>(building)->m_nFlagPosition);

        if (own != NULL)
            own->AddFreeStoragePile(m_nBuilding, m_nId);
    }
}

// 0x00471130
void CPile::SetEvent(const SEntityEvent &event)
{
    S4TRACE("SetEvent(): id %u, event %u, type %u", m_nId, event.event, event.type);
    if ((m_nFlags & 0x20000000) == 0)
        m_nUpdateSlot = RegisterForLogicUpdate(1, m_nId);
    m_events.push_back(event);
}

// 0x0041A230
SGfxObjectInfo *CPile::GetGfxInfo()
{
    memset(&g_gfxInfo, 0, sizeof(g_gfxInfo));
    if (m_nGood != 0 && m_nGood < 0x2B && m_nCount != 0) {
        SGfxGuiImage image;

        g_pGfxManager->GetPileImage(&image, m_nGood, m_nCount, m_nFrame);
        g_gfxInfo.image = image.image;
        g_gfxInfo.palette = image.palette;
        g_gfxInfo.kind = m_nKind;
        g_gfxInfo.visible = Shown();
    }
    return &g_gfxInfo;
}

// 0x0041B1D0
int AddPile(int x, int y, int good, int count, int kind)
{
    if (gPiles >= 20000)
        return 0;
    ++gPiles;
    int id = GetFreeSlot();
    if (id <= 0)
        return 0;
    new CPile(x, y, good, count, kind, id);
    return id;
}

void CPile::LeaveBuilding()
{
    m_nFlags &= ~0x20u;
    if (m_nBuilding == 0)
        return;
    if (m_nReservations != 0 || m_nIncoming != 0 || m_nReserved != 0)
        S4Log("unported: the carriers of pile %u when it leaves its building (0x0041A790)", m_nId);
    m_nIncoming = 0;
    m_nReserved = 0;
    m_nBuilding = 0;
    if (m_nPileKind != 5) {
        S4Log("unported: a pile of kind %d leaves its building (0x0041A980)", m_nPileKind);
        return;
    }
    CEcoSector *sector = EcoSectorAt(m_nPosition);

    if (sector != NULL && (m_nFlags & 0x40) != 0)
        sector->UnlistPile(m_nGood, m_nId);
    m_nPileKind = 3;
    m_bListable = true;
    m_nFlags |= 0x100;
    if (m_nCount == 0) {
        RemovePile(m_nId);
        return;
    }
    if (sector != NULL)
        sector->ListPile(m_nGood, m_nId);
    m_nUpdateSlot = RegisterForLogicUpdate(0x1F, m_nId);
}

void RemovePile(int id)
{
    if (id == 0)
        return;
    --gPiles;
    KillEntity((unsigned int)id);
}

// 0x0041B6F0: count of good on the tiles nearest (x, y): entry k of the
// spiral tops up a pile of the same good (kind 3) there to 8, entry
// k - 50 takes a new pile with the rest (blocking & 0x39 clear, no
// object or settler there); k up to 9999. Not yet: the territory's tribe
// changing the good (0x0041B9D0) and the new pile's territory check
// (0x009040FC), the goods reserved on a pile (+0x47).
void AddPilesAround(int x, int y, int good, int count)
{
    for (int k = 0; count != 0 && k <= 9999; ++k) {
        int dx, dy;

        if (SpiralOffset(k, dx, dy)) {
            unsigned int tx = (unsigned int)(x + dx), ty = (unsigned int)(y + dy);

            if (tx < (unsigned int)g_nMapSize && ty < (unsigned int)g_nMapSize) {
                IEntity *entity = GetEntity(g_pFixedLayer[ty * g_nMapSize + tx]);

                if (entity != NULL && entity->m_nKind == 0x10) {
                    CPile *pile = static_cast<CPile *>(entity);

                    if (pile->m_nGood == good && pile->m_nPileKind == 3 && pile->m_nCount < 8) {
                        // 0x0041A500
                        int added = 8 - pile->m_nCount < count ? 8 - pile->m_nCount : count;

                        pile->m_nCount = (unsigned char)(pile->m_nCount + added);
                        CEcoSector *sector = EcoSectorAt(pile->m_nPosition);

                        if (sector != NULL)
                            sector->AddStock(good, added);
                        pile->UpdateListed();
                        count -= added;
                    }
                }
            }
        }
        if (count != 0 && k >= 50 && SpiralOffset(k - 50, dx, dy)) {
            unsigned int tx = (unsigned int)(x + dx), ty = (unsigned int)(y + dy);

            if (tx < (unsigned int)g_nMapSize && ty < (unsigned int)g_nMapSize) {
                int tile = (int)ty * g_nMapSize + (int)tx;

                if ((g_pBlocking[tile] & 0x39) == 0 && g_pFixedLayer[tile] == 0 && g_pMovingLayer[tile] == 0) {
                    AddPile((int)tx, (int)ty, good, count, 3);
                    count = 0;
                }
            }
        }
    }
}

// 0x0041B940
void LoadPiles(const unsigned char *chunk, unsigned int size)
{
    gPiles = 0;
    for (unsigned int at = 0; chunk != NULL && at + 8 <= size; at += 8) {
        int x = S4ReadLE16(chunk + at), y = S4ReadLE16(chunk + at + 2);

        if (x < g_nMapSize && y < g_nMapSize)
            AddPile(x, y, chunk[at + 4], chunk[at + 5], (chunk[at + 6] == 0xFE) + 2);
    }
}
