// S4_Main.exe: the vehicle manager (MapObjects\Vehicle\VehicleMgr.cpp,
// from its assert; the object 0x00731EF8) and the static vehicle info
// (CVehicleInfoMgr, 0x00732B90). See Vehicle.h.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "ExeData.h"
#include "BaseLib/FileEx.h"
#include "Main/InputProcessor.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Vehicle/Vehicle.h"
#include "Pathing/TilesAndLinks.h"
#include "BB_Support/BBSupport.h"

namespace {

const int kTribes = 5, kTypes = 6, kPlayers = 9;

SVehicleInfo gInfo[kTribes * kTypes];  // 0x007320C8
bool gInfoLoaded;                      // 0x00732B98

// mgr +0x1C: per player and type {?, under construction, ready}
unsigned short gCounts[kPlayers][kTypes][3];
// mgr +0x160: the lists' first ids
unsigned short gListHead[kPlayers][kTypes];

// One record of the exe (0x58 bytes, little-endian ints).
void ReadRecord(const unsigned char *record, SVehicleInfo &info)
{
    info.boards = (int)S4ReadLE32(record + 0x00);
    info.ironbars = (int)S4ReadLE32(record + 0x04);
    info.kind = (int)S4ReadLE32(record + 0x08);
    info.type = (int)S4ReadLE32(record + 0x0C);
    info.flags = S4ReadLE32(record + 0x10);
    info.walking = (int)S4ReadLE32(record + 0x14);
    info.moveJob = (int)S4ReadLE32(record + 0x18);
    info.idleJob = (int)S4ReadLE32(record + 0x1C);
    info.turnJob = (int)S4ReadLE32(record + 0x20);
    info.stateAfterTask = (int)S4ReadLE32(record + 0x24);
    info.readyFlags = S4ReadLE32(record + 0x28);
    info.ticksPerStep = (int)S4ReadLE32(record + 0x2C);
    info.health = (int)S4ReadLE32(record + 0x30);
    info.armor = (int)S4ReadLE32(record + 0x34);
    info.hitpoints = 0;
    info.loaded = true;
}

// The value of tag in [from, to), or -1.
int XmlValue(const char *from, const char *to, const char *tag)
{
    char open[32];

    sprintf(open, "<%s>", tag);
    const char *at = strstr(from, open);
    if (at == NULL || at >= to)
        return -1;
    return atoi(at + strlen(open));
}

// 0x0046C810: GameData\VehicleInfo.xml, per <race id="RACE_..."> the
// <vehicle id="VEHICLE_..."> values. Not yet: Damage, ReadyToFireDelay,
// MaxAmmo (the war ships and catapults).
void LoadVehicleXml()
{
    static const char *const kRaces[kTribes] = {"RACE_ROMAN", "RACE_VIKING", "RACE_MAYA", "RACE_DARK",
                                                "RACE_TROJAN"};
    static const char *const kVehicles[kTypes] = {NULL, "VEHICLE_WARSHIP", "VEHICLE_FERRY", "VEHICLE_TRANSPORTSHIP",
                                                  "VEHICLE_WARMACHINE", "VEHICLE_CART"};
    unsigned int size;
    unsigned char *data = FileExLoad("GameData\\VehicleInfo.xml", &size);

    if (data == NULL) {
        BBSupportTracePrintF(3, "VehicleInfo.xml not found");
        return;
    }
    char *text = new char[size + 1];
    memcpy(text, data, size);
    text[size] = 0;
    delete[] data;
    int tribe = -1;
    static const char kRace[] = "<race id=\"", kVehicle[] = "<vehicle id=\"";
    for (const char *at = text; (at = strchr(at, '<')) != NULL; ++at) {
        if (strncmp(at, kRace, sizeof(kRace) - 1) == 0) {
            const char *name = at + sizeof(kRace) - 1;
            tribe = -1;
            for (int i = 0; i < kTribes; ++i) {
                if (strncmp(name, kRaces[i], strlen(kRaces[i])) == 0 && name[strlen(kRaces[i])] == '"')
                    tribe = i;
            }
        } else if (strncmp(at, kVehicle, sizeof(kVehicle) - 1) == 0 && tribe >= 0) {
            const char *name = at + sizeof(kVehicle) - 1, *end = strstr(at, "</vehicle>");
            if (end == NULL)
                break;
            for (int type = 1; type < kTypes; ++type) {
                if (strncmp(name, kVehicles[type], strlen(kVehicles[type])) != 0 ||
                    name[strlen(kVehicles[type])] != '"')
                    continue;
                SVehicleInfo &info = gInfo[type + tribe * kTypes];
                int value;
                if ((value = XmlValue(at, end, "Boards")) >= 0)
                    info.boards = value;
                if ((value = XmlValue(at, end, "Ironbars")) >= 0)
                    info.ironbars = value;
                if ((value = XmlValue(at, end, "Hitpoints")) >= 0)
                    info.hitpoints = value;
                if ((value = XmlValue(at, end, "Armor")) >= 0)
                    info.armor = value;
            }
            at = end;
        }
    }
    delete[] text;
}

// 0x0046BDC0: the vehicle of type; its id or 0.
int MakeVehicle(int x, int y, int player, int type, int direction, bool underConstruction)
{
    int id = GetFreeSlot();

    if (id < 0)
        return 0;
    switch (type) {
    case kVehicleCart:
    case kVehicleFoundationCart:
        new CCart(x, y, player, id, type, direction, underConstruction);
        return id;
    default:
        S4Log("unported: vehicle %d of player %d at (%d, %d) (0x0046BD00)", type, player, x, y);
        return 0;
    }
}

// 0x0046C1F0's test: the tile's region of layer 1 (0x009A4128; ids past
// 0x7FFF count as 0) has a ground sector.
unsigned int GroundOf(int x, int y)
{
    unsigned int region = g_pTileLayer[1][y * g_nMapSize + x];

    return RegionGround(g_pTileRegions[region > 0x7FFF ? 0 : region]);
}

}  // namespace

const SVehicleInfo *GetVehicleInfo(int tribe, int type)
{
    if (tribe < 0 || tribe >= kTribes || type < 1 || type >= kTypes)
        return NULL;
    return &gInfo[type + tribe * kTypes];
}

// 0x0046C790: the exe's records by their list (0x005CB058), once.
void LoadVehicleInfo()
{
    if (gInfoLoaded)
        return;
    unsigned int listSize, recordsSize;
    const unsigned char *list = GetExeTable("vehiclelist", &listSize);
    const unsigned char *records = GetExeTable("vehiclerecords", &recordsSize);

    if (list == NULL || records == NULL) {
        S4Log("game: no vehicle info in S4ExeData.dat");
        return;
    }
    memset(gInfo, 0, sizeof(gInfo));
    for (unsigned int at = 0; at + 12 <= listSize; at += 12) {
        int type = (int)S4ReadLE32(list + at), tribe = (int)S4ReadLE32(list + at + 4);
        unsigned int record = S4ReadLE32(list + at + 8) - 0x005CAC38;

        if (type == 0)
            break;
        if (type >= kTypes || tribe < 0 || tribe >= kTribes || record + 0x58 > recordsSize)
            continue;
        ReadRecord(records + record, gInfo[type + tribe * kTypes]);
    }
    LoadVehicleXml();
    gInfoLoaded = true;
}

void VehicleMgrInit()
{
    memset(gCounts, 0, sizeof(gCounts));
    memset(gListHead, 0, sizeof(gListHead));
    LoadVehicleInfo();
}

// 0x0046BD00
int AddVehicle(int x, int y, int player, int type, int direction, bool underConstruction)
{
    int counted = type == kVehicleFoundationCart ? kVehicleCart : type;
    int id = MakeVehicle(x, y, player, type, direction, underConstruction);

    if (id != 0) {
        ++gCounts[player][counted][underConstruction ? 1 : 2];
        ListVehicle(player, counted, (unsigned short)id);
    }
    return id;
}

void VehicleBuilt(int player, int type)
{
    if (gCounts[player][type][1] != 0)
        --gCounts[player][type][1];
    ++gCounts[player][type][2];
}

int VehicleCount(int player, int type, int which)
{
    if (player < 0 || player >= kPlayers || type < 0 || type >= kTypes || which < 0 || which > 2)
        return 0;
    return gCounts[player][type][which];
}

unsigned int VehicleListHead(int player, int type)
{
    if (player < 0 || player >= kPlayers || type < 0 || type >= kTypes)
        return 0;
    return gListHead[player][type];
}

// 0x0046C430
void ListVehicle(int player, int type, unsigned short id)
{
    IEntity *vehicle = GetEntity(id);
    unsigned short head = gListHead[player][type];

    vehicle->m_nSectorPrev = 0;
    if (head != 0)
        GetEntity(head)->m_nSectorPrev = id;
    vehicle->m_nSectorNext = head;
    gListHead[player][type] = id;
}

// 0x0046C480
void UnlistVehicle(int player, int type, unsigned short id)
{
    IEntity *vehicle = GetEntity(id);
    unsigned short prev = vehicle->m_nSectorPrev, next = vehicle->m_nSectorNext;

    if (prev != 0)
        GetEntity(prev)->m_nSectorNext = next;
    else if (gListHead[player][type] == id)
        gListHead[player][type] = next;
    if (next != 0)
        GetEntity(next)->m_nSectorPrev = prev;
    vehicle->m_nSectorPrev = vehicle->m_nSectorNext = 0;
}

// 0x0046C1F0
bool CanPlaceVehicle(int x, int y, int type)
{
    if ((unsigned int)x >= (unsigned int)g_nMapSize || (unsigned int)y >= (unsigned int)g_nMapSize)
        return false;
    switch (type) {
    case kVehicleWarShip:
    case kVehicleFerry:
    case kVehicleTransportShip:
        S4Log("unported: a ship's place (0x00526D40)");
        return false;
    case kVehicleWarMachine:
    case kVehicleCart: {
        int tile = y * g_nMapSize + x;

        if (GroundOf(x, y) == 0 || g_pMovingLayer[tile] != 0)
            return false;
        for (int i = 0; i < 6; ++i) {
            if (g_pMovingLayer[tile + DirectionIndexStep(i)] != 0)
                return false;
        }
        return true;
    }
    default:
        return false;
    }
}

// 0x0046C350
void KillVehicle(unsigned int id)
{
    IEntity *vehicle = GetEntity(id);

    if (vehicle == NULL || (vehicle->m_nKind != 2 && vehicle->m_nKind != 4))
        return;
    if ((vehicle->m_nFlags & 0x600) != 0)
        InputDeselectEntity(id);
    KillEntity(id);
}
