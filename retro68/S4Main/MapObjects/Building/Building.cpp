// S4_Main.exe: CBuilding, CMilitaryBuildingRole and the map's buildings
// (Building.h; file names inferred).

#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "s4_trace.h"
#include "ExeData.h"
#include "X87.h"
#include "GfxManager.h"
#include "S4Main.h"
#include "MapObjects/Building/Building.h"
#include "Economy/EcoSector.h"
#include "Pathing/TilesAndLinks.h"
#include "MapObjects/Pile/Pile.h"
#include "MapObjects/Animal/AnimalMgr.h"
#include "MapObjects/DecoObject.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Settler/SettlerRole.h"
#include "MapObjects/Settler/TowerRoles.h"
#include "MapObjects/Vehicle/Vehicle.h"
#include "Pathing/Tiling.h"
#include "BaseLib/FileEx.h"
#include "BB_Support/BBSupport.h"
#include "EventEngine/EventEngine.h"
#include "Main/GameState.h"
#include "Main/InputProcessor.h"

extern CGfxManager *g_pGfxManager;

namespace {

enum { kTribes = 5, kTypes = 0x53, kLookoutTower = 9, kMilitary = 10, kCastle = 15, kEyeCatcher = 0x13 };

SBuildingInfo gInfo[kTribes][kTypes];  // 0x0068CFB0
int gBuildings;                        // +0x18: at most 4000
unsigned int gRoleReported;           // port: the roles logged as unported, a bit each
bool gLoading;                         // +0x2ECC: the map's buildings are loading

// 0x004262E0: the military buildings (role 10 or 15). It looks at tribe
// 0's table whatever the building's tribe.
bool IsMilitary(int type)
{
    if (type < 0 || type >= kTypes)
        return false;
    return gInfo[0][type].kind == kMilitary || gInfo[0][type].kind == 15;
}

// 0x00426310 / 0x00426340: the types shown as 0x20 / 0x1F.
bool IsType20(int type)
{
    return (type >= 0x34 && type <= 0x39) || (type >= 0x4E && type <= 0x4F);
}

bool IsType1F(int type)
{
    return (type >= 0x3A && type <= 0x3F) || (type >= 0x4C && type <= 0x4D);
}

// The XML scanner: the text of the first <tag> in [from, to), or NULL.
const char *FindTag(const char *from, const char *to, const char *tag)
{
    size_t length = strlen(tag);

    for (const char *at = from; at + length + 2 <= to; ++at) {
        if (at[0] == '<' && memcmp(at + 1, tag, length) == 0 && at[length + 1] == '>')
            return at + length + 2;
    }
    return NULL;
}

int TagInt(const char *from, const char *to, const char *tag, int fallback)
{
    const char *text = FindTag(from, to, tag);

    return text != NULL ? atoi(text) : fallback;
}

// The end of the element whose text starts at from: its closing tag.
const char *TagEnd(const char *from, const char *to, const char *tag)
{
    size_t length = strlen(tag);

    for (const char *at = from; at + length + 3 <= to; ++at) {
        if (at[0] == '<' && at[1] == '/' && memcmp(at + 2, tag, length) == 0 && at[length + 2] == '>')
            return at;
    }
    return to;
}

// The x/yOffset pair of the element tag.
void TagOffset(const char *from, const char *to, const char *tag, int *x, int *y)
{
    const char *text = FindTag(from, to, tag);

    if (text == NULL)
        return;
    const char *end = TagEnd(text, to, tag);
    *x = TagInt(text, end, "xOffset", 0);
    *y = TagInt(text, end, "yOffset", 0);
}

// The define of the text up to the next '<' (a job name).
int TagDefine(const char *text, const char *to)
{
    const char *end = text;

    while (end < to && *end != '<')
        ++end;
    return GetDefine(text, (size_t)(end - text));
}

// The XML loader's kind names (0x00492xxx, compared one by one) and
// their numbers; the number selects the role (0x00424AF0).
int HouseKind(const char *text, const char *to)
{
    static const struct {
        const char *name;
        int kind;
    } kKinds[] = {
        {"BUILDINGSITE", 0}, {"SIMPLE", 1}, {"WORKUP", 2}, {"ANIMALRANCH", 3}, {"PRODUCTION", 4}, {"WORKSHOP", 5}, {"GATHER", 6},
        {"MINE", 7}, {"FARM", 8}, {"LOOKOUTTOWER", 9}, {"MILITARY", 10}, {"BARRACK", 0xB},
        {"STORAGE", 0xC}, {"TRADE", 0xD}, {"RESIDENCE", 0xE}, {"CASTLE", 0xF}, {"SMALLTEMPLE", 0x10},
        {"BIGTEMPLE", 0x11}, {"DARKTEMPLE", 0x12}, {"EYECATCHER", 0x13}, {"MUSHROOMFARM", 0x14},
        {"MANAKOPTERHALL", 0x15},
    };
    const char *end = text;

    while (end < to && *end != '<')
        ++end;
    if (end - text < 11 || strncmp(text, "HOUSE_KIND_", 11) != 0)
        return 0;
    for (unsigned int i = 0; i < sizeof(kKinds) / sizeof(kKinds[0]); ++i)
        if (strlen(kKinds[i].name) == (size_t)(end - text - 11) && strncmp(text + 11, kKinds[i].name, end - text - 11) == 0)
            return kKinds[i].kind;
    return 0;
}

// The <value>s of the ground lines tag; signed in the file.
void TagLines(const char *from, const char *to, const char *tag, std::vector<unsigned int> &lines)
{
    const char *text = FindTag(from, to, tag);

    lines.clear();
    if (text == NULL)
        return;
    const char *end = TagEnd(text, to, tag);
    for (const char *at = text; (at = FindTag(at, end, "value")) != NULL; ++at)
        lines.push_back((unsigned int)strtol(at, NULL, 10));
}

void ParseBuilding(SBuildingInfo &info, const char *from, const char *to)
{
    int x, y;

    info = SBuildingInfo();
    info.known = true;
    info.hotX = TagInt(from, to, "iHotSpotX", 0);
    info.hotY = TagInt(from, to, "iHotSpotY", 0);
    info.stone = (unsigned char)TagInt(from, to, "stone", 0);
    info.boards = (unsigned char)TagInt(from, to, "boards", 0);
    info.gold = (unsigned char)TagInt(from, to, "gold", 0);
    info.builders = (unsigned char)TagInt(from, to, "builderNumber", 0);
    int builders = 0;
    for (const char *at = from; builders < 8 && (at = FindTag(at, to, "builderInfo")) != NULL; ++builders) {
        const char *end = TagEnd(at, to, "builderInfo");
        SBuildingInfo::SBuilderPlace &place = info.builderPlaces[builders];

        place.x = (signed char)TagInt(at, end, "xOffset", 0);
        place.y = (signed char)TagInt(at, end, "yOffset", 0);
        place.direction = (signed char)TagInt(at, end, "dir", 0);
        at = end;
    }
    TagLines(from, to, "buildingPosLines", info.buildingLines);
    TagLines(from, to, "digPosLines", info.digLines);
    std::vector<unsigned int> water;
    TagLines(from, to, "waterPosLines", water);
    for (unsigned int i = 0; i < water.size(); ++i)
        info.water = info.water || water[i] != 0;
    TagLines(from, to, "blockPosLines", info.blockLines);
    TagLines(from, to, "repealingPosLines", info.repealingLines);
    x = y = 0;
    TagOffset(from, to, "flag", &x, &y);
    info.flagX = (signed char)x;
    info.flagY = (signed char)y;
    x = y = 0;
    TagOffset(from, to, "door", &x, &y);
    info.doorX = (signed char)x;
    info.doorY = (signed char)y;
    x = y = 0;
    TagOffset(from, to, "workingpos", &x, &y);
    info.workingX = (signed char)x;
    info.workingY = (signed char)y;
    TagOffset(from, to, "miniflag", &info.miniflagX, &info.miniflagY);
    info.pileCount = TagInt(from, to, "pileNumber", 0);
    int piles = 0;
    for (const char *at = from; piles < 10 && (at = FindTag(at, to, "pile")) != NULL; ++piles) {
        const char *end = TagEnd(at, to, "pile"), *good = FindTag(at, end, "good");
        SBuildingInfo::SPile &pile = info.piles[piles];

        pile.x = (signed char)TagInt(at, end, "xOffset", 0);
        pile.y = (signed char)TagInt(at, end, "yOffset", 0);
        pile.good = good != NULL ? (signed char)TagDefine(good, end) : 0;
        pile.type = (signed char)TagInt(at, end, "type", 0);
        pile.appearance = (signed char)TagInt(at, end, "appearance", 0);
        at = end;
    }
    const char *inhabitant = FindTag(from, to, "inhabitant");
    info.inhabitant = inhabitant != NULL ? (signed char)TagDefine(inhabitant, to) : 0;
    info.productionDelay = (unsigned char)TagInt(from, to, "productiondelay", 0);
    info.workRadius = TagInt(from, to, "workingAreaRadius", 0);
    info.jobs.clear();
    for (const char *at = from; (at = FindTag(at, to, "animList")) != NULL;) {
        const char *end = TagEnd(at, to, "animList");

        info.jobs.push_back((unsigned char)TagDefine(at, end));
        at = end;
    }
    info.settlerNumber = TagInt(from, to, "dummyValue", 0);
    const char *kind = FindTag(from, to, "kind");
    info.kind = kind != NULL ? (unsigned char)HouseKind(kind, to) : 0;
    for (const char *at = from; (at = FindTag(at, to, "settler")) != NULL;) {
        const char *end = TagEnd(at, to, "settler");
        if (info.placeCount < 8) {
            SBuildingInfo::SPlace &place = info.places[info.placeCount++];
            const char *top = FindTag(at, end, "top");
            place.x = TagInt(at, end, "xOffset", 0);
            place.y = TagInt(at, end, "yOffset", 0);
            place.direction = (unsigned char)TagInt(at, end, "direction", 0);
            place.top = top != NULL && strncmp(top, "true", 4) == 0;
        }
        at = end;
    }
    // 0x00421C4E
    info.groundPlaces = info.topPlaces = 0;
    info.firstTop = -1;
    for (int i = 0; i < info.placeCount; ++i) {
        if (!info.places[i].top) {
            ++info.groundPlaces;
            continue;
        }
        ++info.topPlaces;
        if (info.firstTop < 0)
            info.firstTop = (signed char)i;
    }
    for (const char *at = from; (at = FindTag(at, to, "patch")) != NULL;) {
        const char *end = TagEnd(at, to, "patch");
        const char *type = FindTag(at, end, "type"), *job = FindTag(at, end, "job");
        if (info.patchCount < 10 && type != NULL && job != NULL && strncmp(type, "PERMANENT<", 10) == 0) {
            SBuildingInfo::SPatch &patch = info.patches[info.patchCount++];
            patch.slot = TagInt(at, end, "slot", 0);
            patch.job = TagDefine(job, end);
        }
        at = end;
    }
}

// 0x0041F570, a new building's ground, line by line from the hot spot's
// row. Not yet: the region updates of the blocked tiles (0x005226C0's
// 0x005227C0 and 0x0051F5C0), waterFreePosLines, the fixes for two types
// (0x0041F880).
void TakeGround(CBuilding *building, const SBuildingInfo &info)
{
    const int edge = g_nMapSize;
    int x = (int)(building->m_nPosition & 0xFFFF) - info.hotX, y = (int)(building->m_nPosition >> 16) - info.hotY;
    int player = building->m_nOwner >> 4;
    bool military = IsMilitary(building->m_nType);

    for (int pass = 0; pass < 3; ++pass) {
        const std::vector<unsigned int> &lines =
            pass == 0 ? info.repealingLines : pass == 1 ? info.buildingLines : info.blockLines;

        for (unsigned int row = 0; row < lines.size(); ++row) {
            for (int bit = 31; bit >= 0 && lines[row] != 0; --bit) {
                if ((lines[row] & (1u << bit)) == 0)
                    continue;
                int tx = x - bit + 0x1F, ty = y + (int)row;
                if ((unsigned int)tx >= (unsigned int)edge || (unsigned int)ty >= (unsigned int)edge)
                    continue;
                int tile = ty * edge + tx;
                if (pass == 0) {
                    g_pWalkFlags[tile] |= 7;
                    g_pBlocking[tile] |= 2;
                } else if (pass == 1) {
                    g_pBlocking[tile] |= 8;
                    if (military) {
                        g_pBlocking[tile] |= 0x80;
                        g_pTiling->SetOwner(tx, ty, player);
                    }
                } else {
                    g_pTiling->Block(tx, ty);
                }
            }
        }
    }
}

// 0x0042A160, the roles' common start (all 19 roles' vtable +0x18): the
// building is on the map (flag 0x2000000, 0x1000000 cleared; CFogging
// counts its sight) and in the moving layer at its place (a site is not:
// its diggers walk onto that tile). Not yet: 0x00429A30, the role's building info
// (0x0068CFB0) and 0x0042A210.
void RoleInit(CBuilding *building)
{
    building->m_nFlags = (building->m_nFlags & ~0x1000000u) | 0x2000000u;
    g_pMovingLayer[(building->m_nPosition >> 16) * (unsigned int)g_nMapSize + (building->m_nPosition & 0xFFFF)] =
        building->m_nId;
}

}  // namespace

const SBuildingInfo *GetBuildingInfo(int tribe, int type)
{
    if (tribe < 0 || tribe >= kTribes || type < 0 || type >= kTypes || !gInfo[tribe][type].known)
        return NULL;
    return &gInfo[tribe][type];
}

// The original reads the whole file with BaseLib's XML reader into the
// table 0x0068CFB0; the port scans for the fields it uses. The races'
// tribe numbers (Roman 0, Viking 1, Maya 2, Dark 3, Trojan 4) are
// inferred; buildings are stored by their define - 1 (the map's types).
void LoadBuildingInfo()
{
    static const char *const kRaces[kTribes] = {"RACE_ROMAN", "RACE_VIKING", "RACE_MAYA", "RACE_DARK",
                                                "RACE_TROJAN"};
    unsigned int size;
    unsigned char *data = FileExLoad("GameData\\buildingInfo.xml", &size);

    for (int tribe = 0; tribe < kTribes; ++tribe) {
        for (int type = 0; type < kTypes; ++type)
            gInfo[tribe][type] = SBuildingInfo();
    }
    if (data == NULL) {
        BBSupportTracePrintF(3, "buildingInfo.xml not found");
        return;
    }
    // the scanner needs the text NUL-terminated
    char *copy = new char[size + 1];
    memcpy(copy, data, size);
    copy[size] = 0;
    delete[] data;
    const char *text = copy, *end = text + size;
    int known = 0;
    static const char kRace[] = "<race id=\"", kBuilding[] = "<building id=\"";
    const char *race = text;
    while ((race = strstr(race, kRace)) != NULL && race < end) {
        const char *name = race + sizeof(kRace) - 1;
        const char *raceEnd = strstr(name, kRace);
        int tribe = -1;
        if (raceEnd == NULL || raceEnd > end)
            raceEnd = end;
        for (int i = 0; i < kTribes; ++i) {
            size_t length = strlen(kRaces[i]);
            if (strncmp(name, kRaces[i], length) == 0 && name[length] == '"')
                tribe = i;
        }
        for (const char *building = name; tribe >= 0;) {
            building = strstr(building, kBuilding);
            if (building == NULL || building >= raceEnd)
                break;
            const char *id = building + sizeof(kBuilding) - 1;
            const char *quote = strchr(id, '"');
            if (quote == NULL)
                break;
            const char *close = TagEnd(quote, raceEnd, "building");
            int type = GetDefine(id, (size_t)(quote - id));
            if (type >= 0 && type < kTypes) {
                ParseBuilding(gInfo[tribe][type], quote, close);
                ++known;
            }
            building = close;
        }
        race = raceEnd;
    }
    delete[] copy;
    BBSupportTracePrintF(1, "buildingInfo.xml: %d buildings (%u bytes)", known, size);
}

// 0x0041EBB0. Port: the original sets the building's id into the moving
// layer elsewhere (not identified; s4ref has the tower's id at its place).
CBuilding::CBuilding(int x, int y, int type, int player, int id, IBuildingRole *role)
    : IEntity(id), m_nOwner(0), m_nBuildingType((unsigned char)type), m_nFlagPosition(0), m_nDoorPosition(0),
      m_nWorkCenter(0), m_pRole(role)
{
    m_nPosition = (unsigned int)(y << 16 | x);
    m_nOwner = (unsigned char)(player << 4 | PlayerTribe(player));
    S4TRACE("CBuilding::CBuilding(): entity id %u, player %u, building type %u, position (%u, %u)", id, player, type, x, y);
    const SBuildingInfo *info = GetBuildingInfo(m_nOwner & 0xF, type);
    if (info != NULL) {
        m_nDoorPosition = (unsigned int)((y + info->doorY) << 16) + (unsigned int)(x + info->doorX);
        m_nFlagPosition = (unsigned int)((y + info->flagY) << 16) + (unsigned int)(x + info->flagX);
        m_nWorkCenter = m_nFlagPosition;
    }
    m_nType = (unsigned short)(IsType20(type) ? 0x20 : IsType1F(type) ? 0x1F : type);
    m_nKind = 8;
    BlockListAdd(this);
    m_nFlags |= 0x1100;
    if (IsMilitary(m_nType))
        m_nFlags |= 0xC;
    if (m_pRole != NULL)
        m_pRole->Init(this);
}

CBuilding::~CBuilding()
{
    delete m_pRole;
}

// 0x004203B0. Not yet: its events (0x00470CD0).
void CBuilding::LogicUpdate()
{
    if (m_pRole != NULL)
        m_pRole->LogicUpdate(this);
}

void CBuilding::Schedule(int ticks)
{
    m_nUpdateSlot = RegisterForLogicUpdate(ticks, m_nId);
}

// 0x0047A0E0 with the entity's +0x44
void CBuilding::Link(unsigned short id)
{
    IEntity *entity = GetEntity(id);

    m_links.push_back(id);
    if (entity->m_nKind == 1) {
        static_cast<CSettler *>(entity)->m_pRole->SetSlot(0, m_nId);
    } else if (entity->m_nKind == 0x10) {
        // 0x0041A980
        static_cast<CPile *>(entity)->m_nBuilding = m_nId;
        entity->m_nFlags |= 0x20;
    }
}

// 0x00420360 (0x0047A140, then the role's +0x7C, empty for the roles so far)
void CBuilding::Unlink(unsigned short id)
{
    for (unsigned int i = 0; i < m_links.size(); ++i) {
        if (m_links[i] == id) {
            m_links.erase(m_links.begin() + i);
            break;
        }
    }
    // 0x0047A140: the entity's +0x44 (slot 0, 0)
    IEntity *entity = GetEntity(id);
    if (entity == NULL)
        return;
    if (entity->m_nKind == 1) {
        static_cast<CSettler *>(entity)->m_pRole->SetSlot(0, 0);
        entity->m_nFlags &= ~0x20u;
    } else if (entity->m_nKind == 0x10) {
        static_cast<CPile *>(entity)->LeaveBuilding();
    }
}

// 0x0047A160: each one's +0x44 (slot 0, 0; a settler's 0x00454720 also
// clears its flag 0x20), then the list is empty.
void CBuilding::UnlinkAll()
{
    for (unsigned int i = 0; i < m_links.size(); ++i) {
        IEntity *entity = GetEntity(m_links[i]);

        if (entity != NULL && entity->m_nKind == 1) {
            static_cast<CSettler *>(entity)->m_pRole->SetSlot(0, 0);
            entity->m_nFlags &= ~0x20u;
        }
    }
    m_links.clear();
}

// 0x0047A240
void CBuilding::Broadcast(const SEntityEvent &event)
{
    for (unsigned int i = 0; i < m_links.size(); ++i)
        GetEntity(m_links[i])->SetEvent(event);
}

// 0x0041F8E0
SGfxObjectInfo *CBuilding::GetGfxInfo()
{
    if (m_pRole == NULL)
        return NULL;
    g_gfxInfo.image2 = NULL;
    g_gfxInfo.building = 0;
    m_pRole->GetGfxInfo(this, &g_gfxInfo);
    g_gfxInfo.kind = m_nKind;
    g_gfxInfo.visible = Shown();
    g_gfxInfo.icon[2] = (m_nFlags & 0x200) != 0 ? 0x1C : 0;
    return &g_gfxInfo;
}

CMilitaryBuildingRole::CMilitaryBuildingRole()
    : m_bFlag(false), m_nTopIn(0), m_nGroundIn(0), m_nTopCalled(0), m_nGroundCalled(0), m_nTopWanted(0),
      m_nGroundWanted(0), m_nDoor(0), m_nInhabitant(0), m_pInfo(NULL)
{
    memset(m_patches, 0, sizeof(m_patches));
    memset(m_soldiers, 0, sizeof(m_soldiers));
}

// 0x00432270, the part the port has: the PERMANENT patches, the door's
// tile walkable again (the site blocked it), the door (0x00433CF0) and the
// first update. Not yet: the window of a selected one (+0x58), the door's
// state (+0x94, +0x98, +0x150).
void CMilitaryBuildingRole::Init(CBuilding *building)
{
    RoleInit(building);
    building->m_nFlags = (building->m_nFlags & ~3u) | 0x203000C;
    m_bFlag = false;
    m_nTopIn = m_nGroundIn = m_nTopCalled = m_nGroundCalled = m_nTopWanted = m_nGroundWanted = 0;
    m_nInhabitant = 0;
    int x = (int)(building->m_nDoorPosition & 0xFFFF), y = (int)(building->m_nDoorPosition >> 16);

    m_pInfo = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);
    if (m_pInfo != NULL) {
        for (int i = 0; i < m_pInfo->patchCount; ++i) {
            const SBuildingInfo::SPatch &patch = m_pInfo->patches[i];
            if (patch.slot >= 0 && patch.slot < 10 && patch.job > 0)
                m_patches[patch.slot][0] = (unsigned int)patch.job;
        }
    }
    if (m_pInfo != NULL && g_pTiling != NULL) {
        int bx = (int)(building->m_nPosition & 0xFFFF), by = (int)(building->m_nPosition >> 16);
        g_pTiling->Unblock(bx + m_pInfo->doorX, by + m_pInfo->doorY);
    }
    if (x < g_nMapSize && y < g_nMapSize)
        AddDoorSettler(building);
    building->Schedule(0x10);
}

// 0x00433CF0 with 0 (the door shut; not yet: the door's state +0x94,
// +0x98, +0x150)
void CMilitaryBuildingRole::AddDoorSettler(CBuilding *building)
{
    int x = (int)(building->m_nDoorPosition & 0xFFFF), y = (int)(building->m_nDoorPosition >> 16);

    m_nDoor = (unsigned short)AddDoor(x, y, building->m_nOwner >> 4);
    CSettler *door = static_cast<CSettler *>(GetEntity(m_nDoor));
    if (door != NULL) {
        door->m_pRole->SetHome(building->m_nId);
        door->m_nFlags |= 0x10000;
    }
}

// 0x00433DA0
void CMilitaryBuildingRole::RemoveDoorSettler()
{
    unsigned short id = m_nDoor;

    if (id == 0)
        return;
    m_nDoor = 0;
    CSettler *door = static_cast<CSettler *>(GetEntity(id));
    door->m_nFlags &= ~0x100u;
    door->m_pRole->SetHome(0);
    KillEntity(id);
}

// 0x00433000. Not yet: the settler living here (+0x184, 0x00432710).
// 0x00432F80: not while enemies are near (0x00433290: 0x0051CDB0 within
// 10 tiles, 0x3C; then the local player's message 0x9F7 at the building).
// Port: the enemy search is not in yet, so none are near.
bool CMilitaryBuildingRole::MayDemolish(CBuilding *building)
{
    static bool reported;

    if (!reported) {
        reported = true;
        S4Log("unported: the enemies near building %u before the demolish (0x00433290)", building->m_nId);
    }
    return true;
}

// 0x00434300. The data is cleared first (0x004A95A0). Port: the health
// is not kept yet (no fights), so every soldier counts as 100 %.
void CMilitaryBuildingRole::ShowWindow(CBuilding *building, bool refresh)
{
    static SMilitaryWindow window;     // 0x00794250

    memset(&window, 0, sizeof(window));
    window.kind = kMilitaryWindowKind;
    window.tribe = building->m_nOwner & 0xF;
    window.type = (unsigned char)building->m_nType;
    window.working = (building->m_nFlags >> 12) & 1;
    window.sites = (unsigned char)BuildingAmount(building->m_nOwner >> 4, building->m_nType, 0);
    window.finished = (unsigned char)BuildingAmount(building->m_nOwner >> 4, building->m_nType, 1);
    window.flag = m_bFlag;
    for (int i = 0; i < m_nGroundWanted && i < kMilitaryWindowSoldiers; ++i)
        window.ground[i][0] = 0xFE;
    for (int i = 0; i < m_nTopWanted && i < kMilitaryWindowSoldiers; ++i)
        window.top[i][0] = 0xFE;
    int grounds = 0, tops = 0;
    for (int place = 0; place < m_pInfo->placeCount; ++place) {
        IEntity *soldier = m_soldiers[place] != 0 ? GetEntity(m_soldiers[place]) : NULL;
        if (soldier == NULL)
            continue;
        bool top = m_pInfo->places[place].top;
        int &count = top ? tops : grounds;
        if (count >= kMilitaryWindowSoldiers)
            continue;
        unsigned char *entry = top ? window.top[count] : window.ground[count];
        ++count;
        entry[0] = (unsigned char)soldier->m_nType;
        entry[1] = 100;
    }
    for (; grounds < m_nGroundCalled + m_nGroundIn && grounds < kMilitaryWindowSoldiers; ++grounds) {
        window.ground[grounds][0] = 0xFF;
        window.ground[grounds][1] = 0;
    }
    for (; tops < m_nTopCalled + m_nTopIn && tops < kMilitaryWindowSoldiers; ++tops) {
        window.top[tops][0] = 0xFF;
        window.top[tops][1] = 0;
    }
    if (g_pEventEngine != NULL) {
        CEvn_Event event(refresh ? 0x25C : 0x25A, 0, (unsigned int)&window, 0);

        g_pEventEngine->SendAMessage(event);
    }
}

void CMilitaryBuildingRole::Release(CBuilding *building)
{
    if (m_nInhabitant != 0)
        S4Log("unported: a military building's inhabitant on its demolish (0x00432710)");
    RemoveDoorSettler();
    for (int place = 0; m_pInfo != NULL && place < m_pInfo->placeCount && place < 8; ++place) {
        if (m_soldiers[place] != 0) {
            SendOut(building, place);
            m_soldiers[place] = 0;
        }
    }
}

// Not yet: the AI's event 0x15 (player, soldier, building).
void CMilitaryBuildingRole::SendOut(CBuilding *building, int place)
{
    unsigned int id = m_soldiers[place];

    m_soldiers[place] = 0;
    if (m_pInfo->places[place].top)
        --m_nTopIn;
    else
        --m_nGroundIn;
    CSettler *soldier = static_cast<CSettler *>(GetEntity(id));
    unsigned int settlerClass = (unsigned int)SettlerClass(soldier->m_nType);

    soldier->m_events.clear();
    UnregisterLogicUpdate(soldier->m_nUpdateSlot, id);
    soldier->m_nUpdateSlot = -1;
    soldier->m_nFlags = (soldier->m_nFlags & ~0xFu) | settlerClass | 0x30000;
    soldier->ReplaceRole(MakeSettlerRole(soldier->m_nOwner & 0xF, soldier->m_nType));
    PlaceSettlerNear(id, (int)(building->m_nDoorPosition & 0xFFFF), (int)(building->m_nDoorPosition >> 16));
    BlockListRemove(soldier);
    BlockListAdd(soldier);
    soldier->m_nFlags = (soldier->m_nFlags & ~0x8000u) | 0x2100;
}

// The land is counted again without the building (it is off the map now).
bool CMilitaryBuildingRole::Demolished(CBuilding *building)
{
    UpdateTerritory((int)(building->m_nPosition & 0xFFFF), (int)(building->m_nPosition >> 16));
    return true;
}

// 0x00432C00. Not yet: a damaged building (its hit points, vtable +0x28,
// below info +0x1F4) draws for its repair (0x00432AE0); the window of a
// selected one (role +0x58).
void CMilitaryBuildingRole::LogicUpdate(CBuilding *building)
{
    ReleaseSoldiers(building);
    CallSoldiers(building);
    building->Schedule(0xF);
}

// 0x00433180
bool CMilitaryBuildingRole::AddSoldierPlace(int settlerClass, bool test)
{
    if (settlerClass == 2) {
        if (m_nGroundWanted >= m_pInfo->groundPlaces ||
            (unsigned int)m_nGroundIn + m_nGroundCalled >= m_pInfo->groundPlaces)
            return false;
        if (!test) {
            ++m_nGroundWanted;
            ++m_nGroundCalled;
        }
        return true;
    }
    if (settlerClass == 3) {
        if (m_nTopWanted >= m_pInfo->topPlaces || (unsigned int)m_nTopIn + m_nTopCalled >= m_pInfo->topPlaces)
            return false;
        if (!test) {
            ++m_nTopWanted;
            ++m_nTopCalled;
        }
        return true;
    }
    return false;
}

// 0x004332C0. Not yet: the soldier sent out (0x00434680, 0x004335C0,
// 0x004337C0, 0x004336F0) and the check for enemies within 10 tiles that
// keeps it in (0x00433290, 0x0051CDB0).
void CMilitaryBuildingRole::ReleaseSoldiers(CBuilding *building)
{
    static bool reported;

    if ((m_nGroundWanted < m_nGroundIn || m_nTopWanted < m_nTopIn) && !reported) {
        reported = true;
        S4Log("unported: a military building sends a soldier out (building %u, 0x004332C0)", building->m_nId);
    }
}

namespace {

// 0x004338D0's search: the soldier of class at the door, else the nearest
// of the three ranks (best first) within 20, then 40, then 80 tiles.
bool CallSoldierOfClass(unsigned short building, int settlerClass)
{
    static const unsigned int kRadius[3] = {0x14, 0x28, 0x50};
    int best = settlerClass == 2 ? 0x1F : 0x22;

    if (CallDoorSoldier(building, settlerClass) != 0)
        return true;
    for (int r = 0; r < 3; ++r) {
        for (int type = best; type > best - 3; --type) {
            if (CallSoldier(building, type, kRadius[r]) != 0)
                return true;
        }
    }
    return false;
}

}  // namespace

// 0x004338D0. Not yet: the message 0x99D (no soldier in and none on the
// way, to the local player).
void CMilitaryBuildingRole::CallSoldiers(CBuilding *building)
{
    bool noneIn = m_nTopIn + m_nGroundIn == 0;
    bool noneCalled = m_nTopCalled + m_nGroundCalled == 0;
    bool noneWanted = m_nTopWanted + m_nGroundWanted == 0;
    bool empty = noneCalled && noneWanted && noneIn;

    if ((unsigned int)m_nGroundCalled + m_nGroundIn < m_nGroundWanted || empty) {
        if (CallSoldierOfClass(building->m_nId, 2)) {
            ++m_nGroundCalled;
            if (empty)
                m_nGroundWanted = 1;
        }
    }
    if ((unsigned int)m_nTopCalled + m_nTopIn < m_nTopWanted || (m_nGroundCalled == 0 && empty)) {
        if (CallSoldierOfClass(building->m_nId, 3)) {
            ++m_nTopCalled;
            if (m_nGroundCalled == 0 && empty)
                m_nTopWanted = 1;
        }
    }
}

namespace {

// 0x00432430, the first soldier in (an own one): the flag goes up and the
// building claims its territory, its door settler made anew; while the
// map's buildings load only the land the map gave its player is marked.
// Not yet: a building taken by another player's soldier (its events,
// 0x00476030, 0x004282D0, 0x0041F570), the AI's event 10 and the GUI's
// 0x2BD; a Dark Tribe soldier (the original removes it) is let in.
void Occupy(CMilitaryBuildingRole *role, CBuilding *building)
{
    int x = (int)(building->m_nPosition & 0xFFFF), y = (int)(building->m_nPosition >> 16);

    role->m_bFlag = true;
    if (gLoading) {
        MarkTerritory(x, y, building->m_nType, building->m_nOwner >> 4);
        return;
    }
    role->RemoveDoorSettler();
    UpdateTerritory(x, y);
    role->AddDoorSettler(building);
}

}  // namespace

// 0x00432790, a soldier taking its place: class 2 the first free ground
// place, class 3 the first free top one (0x004329F0), counted as in and
// no longer called. The first top place (info +0xDF) is the role's kind
// 1, the others kind 2.
bool CMilitaryBuildingRole::Enter(CBuilding *building, int id)
{
    CSettler *settler = static_cast<CSettler *>(GetEntity((unsigned int)id));

    if (settler == NULL || m_pInfo == NULL)
        return false;
    if (!m_bFlag)
        Occupy(this, building);
    // 0x0042A660 (0x0047A140): it no longer belongs to the building (no
    // event 9 when the building goes)
    building->Unlink((unsigned short)id);
    CTowerSoldierRole *role = new CTowerSoldierRole;
    settler->ReplaceRole(role);
    role->SetHome(building->m_nId);
    BlockListRemove(settler);
    settler->m_nPosition = building->m_nPosition;
    settler->AssignJob();
    settler->m_nFlags &= 0xFFFCFFDF;
    int settlerClass = SettlerClass(settler->m_nType);
    if (settlerClass != 2 && settlerClass != 3)
        return true;
    for (int i = 0; i < m_pInfo->placeCount && i < 8; ++i) {
        const SBuildingInfo::SPlace &place = m_pInfo->places[i];
        if (place.top != (settlerClass == 3) || m_soldiers[i] != 0)
            continue;
        m_soldiers[i] = (unsigned short)id;
        settler->m_fInsideX = (float)place.x;
        settler->m_fInsideY = (float)place.y;
        settler->m_nDirection = place.direction;
        role->SetPlace(i, !place.top ? 0 : i != m_pInfo->firstTop ? 2 : 1, place.direction);
        break;
    }
    if (settlerClass == 2) {
        ++m_nGroundIn;
        --m_nGroundCalled;
    } else {
        ++m_nTopIn;
        --m_nTopCalled;
    }
    return true;
}

// 0x00432CA0. Not yet: the update before (vtable +0x10, 0x00432F40), the
// door (+0x150), the heads (+0x190, 0x00586770).
void CMilitaryBuildingRole::GetGfxInfo(CBuilding *building, SGfxObjectInfo *info)
{
    int tribe = building->m_nOwner & 0xF, player = building->m_nOwner >> 4;

    g_pGfxManager->GetBuildingImage(info, tribe, building->m_nType, 9, &m_patches[0][0]);
    info->colour = (unsigned char)PlayerColour(player);
    for (int i = 0; i < 8 && m_pInfo != NULL && i < m_pInfo->placeCount; ++i) {
        unsigned short id = m_soldiers[i];
        if (id == 0 || id == m_nInhabitant)
            continue;
        CSettler *settler = static_cast<CSettler *>(GetEntity(id));
        if (settler != NULL)
            settler->GetInsideGfxInfo(&info->settlers[i]);
    }
    if (!m_bFlag)
        return;
    int job;
    switch (tribe) {
    case 0:
        job = 0x21D;
        break;
    case 1:
        job = 0x21F;
        break;
    case 2:
    case 4:
        job = 0x21E;
        break;
    default:
        info->flag = info->flagPalette = NULL;
        info->banner = info->bannerPalette = NULL;
        return;
    }
    SGfxGuiImage image;
    g_pGfxManager->GetObjectImage(&image, (unsigned int)job, 0, 1);
    info->flag = image.image;
    info->flagPalette = image.palette;
    g_pGfxManager->GetUserLogoImage(&image, player);
    info->banner = image.image;
    info->bannerPalette = image.palette;
    info->flagX = m_pInfo != NULL ? m_pInfo->miniflagX : 0;
    info->flagY = m_pInfo != NULL ? m_pInfo->miniflagY : 0;
}

// 0x0042DA00: the military part, and four values of 100 (+0x1B9..+0x1BF,
// not used by the port yet).
void CCastleRole::Init(CBuilding *building)
{
    CMilitaryBuildingRole::Init(building);
}

// 0x0042DA30: the castle's picture is its patch 0xAD (the static patch
// list 0x0072C290); the rest as a military building's.
void CCastleRole::GetGfxInfo(CBuilding *building, SGfxObjectInfo *info)
{
    static unsigned int patches[10][2] = {{0xAD, 0}};  // 0x0072C290

    patches[0][0] = 0xAD;
    g_pGfxManager->GetBuildingImage(info, building->m_nOwner & 0xF, building->m_nType, 1, &patches[0][0]);
    const unsigned char *image = info->parts[0];
    CMilitaryBuildingRole::GetGfxInfo(building, info);
    info->image = image;
}

namespace {

// 0x00424AF0's roles whose +0x18 makes piles.
bool HasPiles(int kind)
{
    return kind == 2 || kind == 3 || kind == 4 || kind == 5 || kind == 6 || kind == 7 || kind == 8 || kind == 0xB ||
           kind == 0xC || kind == 0xD || kind == 0x10;
}

// Their +0x18 only start the update: simple 0x00438A70, residence 0x00437540, big temple
// 0x0041E870.
bool HasUpdate(int kind)
{
    return kind == 1 || kind == 0xE || kind == 0x11;
}

// 0x00457F10: (x, y) becomes the first tile of the spiral around it that is
// free and in its eco sector.
bool FreeTileInSector(int &x, int &y)
{
    unsigned int sector = RegionEco(g_pTileRegions[g_pTileLayer[0][y * g_nMapSize + x]]);
    int dx, dy;

    if (sector == 0)
        return false;
    for (int entry = 0; SpiralOffset(entry, dx, dy); ++entry) {
        unsigned int tx = (unsigned int)(x + dx), ty = (unsigned int)(y + dy);

        if (tx >= (unsigned int)g_nMapSize || ty >= (unsigned int)g_nMapSize)
            continue;
        int tile = (int)ty * g_nMapSize + (int)tx;

        if ((g_pBlocking[tile] & 0x21) == 0 && g_pMovingLayer[tile] == 0 &&
            RegionEco(g_pTileRegions[g_pTileLayer[0][tile]]) == sector) {
            x = (int)tx;
            y = (int)ty;
            return true;
        }
    }
    return false;
}

// The roles whose update starts with asking for the worker.
bool HasWorker(int kind)
{
    return kind == 1 || kind == 2 || kind == 3 || kind == 4 || kind == 5 || kind == 6 || kind == 7 || kind == 8 ||
           kind == 0x10;
}

}  // namespace

CEyeCatcherRole::CEyeCatcherRole()
{
    memset(m_patches, 0, sizeof(m_patches));
}

// 0x0042FA60 -> 0x0042A160 (the roles' common part). Port: the PERMANENT
// patches as the military role takes them.
void CEyeCatcherRole::Init(CBuilding *building)
{
    RoleInit(building);
    const SBuildingInfo *info = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);

    for (int i = 0; info != NULL && i < info->patchCount; ++i) {
        const SBuildingInfo::SPatch &patch = info->patches[i];
        if (patch.slot >= 0 && patch.slot < 10 && patch.job > 0)
            m_patches[patch.slot][0] = (unsigned int)patch.job;
    }
}

// The piles of the roles' +0x18 (0x00424AF0's kinds): all with the place's
// offsets, a gather hut and a farm only the first, a production building's
// type 0 the spiral's tiles around the flag, its others only type 1.
void CWorkBuildingRole::Init(CBuilding *building)
{
    CEyeCatcherRole::Init(building);
    const SBuildingInfo *info = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);
    int count = !HasPiles(m_nHouseKind) ? 0 : m_nHouseKind == 6 || m_nHouseKind == 8 ? 1
                : info != NULL ? info->pileCount : 0;
    int x = (int)(building->m_nPosition & 0xFFFF), y = (int)(building->m_nPosition >> 16), around = 0;

    for (int i = 0; i < count; ++i) {
        const SBuildingInfo::SPile &pile = info->piles[i];
        int tx = x + pile.x, ty = y + pile.y;

        if (m_nHouseKind == 4) {
            if (pile.type == 0) {
                int dx = 0, dy = 0;

                SpiralOffset(around++, dx, dy);
                tx = (int)(building->m_nFlagPosition & 0xFFFF) + dx;
                ty = (int)(building->m_nFlagPosition >> 16) + dy;
            } else if (pile.type != 1) {
                continue;
            }
        }
        // 0x0043C6F0: a trade building's piles start without a good
        int id = AddPile(tx, ty, m_nHouseKind == 0xD ? 0 : pile.good, 0, pile.type);
        IEntity *entity = id != 0 ? GetEntity((unsigned int)id) : NULL;

        if (entity != NULL && pile.appearance == 1 && m_nHouseKind != 4 && m_nHouseKind != 6 &&
            m_nHouseKind != 0xB)
            entity->m_nFlags &= ~0x100u;
        if (id != 0) {
            // 0x0041A400
            static_cast<CPile *>(entity)->m_nBuilding = building->m_nId;
            building->Link((unsigned short)id);
            if (pile.type == 1)
                m_inputs.push_back((unsigned short)id);
            else if (pile.type == 0)
                m_outputs.push_back((unsigned short)id);
            else if (pile.type == 4)
                m_tradePiles.push_back((unsigned short)id);
            // 0x00436370: what a production building can make
            if (pile.type == 0 && m_nHouseKind == 4)
                m_produce.push_back((unsigned char)pile.good);
        }
    }
    // 0x00470C70: storage and trade 0xE; barracks, residence and the temples 0x1F (a small
    // temple's 0x0042955A without a free priest); the others 2
    m_nDelta = m_nHouseKind == 0xC || m_nHouseKind == 0xD ? 0xE
               : m_nHouseKind == 0xB || m_nHouseKind == 0xE || m_nHouseKind == 0x10 || m_nHouseKind == 0x11 ? 0x1F
                                                                                                            : 2;
    building->Schedule(m_nDelta);
    if (HasWorker(m_nHouseKind))
        m_nState = 1;
    else if (m_nHouseKind == 0xE || m_nHouseKind == 0x11)
        m_nState = 3;
    if (m_nHouseKind == 7)
        InitMine(building);
    if (m_nHouseKind == 3)
        InitRanch(building);
}

// 0x0041D0C0, after the workup's 0x00444070: one animal in the pen (patch 0
// the building's first picture + 1 + animals) and the flag's tile an object
// for the walkers. Not yet: +0x9C = 1, +0x9E = 0 (read by nothing ported).
void CWorkBuildingRole::InitRanch(CBuilding *building)
{
    int tile = (int)(building->m_nFlagPosition >> 16) * g_nMapSize + (int)(building->m_nFlagPosition & 0xFFFF);

    m_nAnimals = 1;
    m_patches[0][0] = (unsigned int)(g_pGfxManager->GetBuildingFirstDirection(building->m_nOwner & 0xF,
                                                                              building->m_nType) + 1 + m_nAnimals);
    g_pWalkFlags[tile] |= 7;
    g_pBlocking[tile] |= 2;
}

// 0x00434FC0's end, 0x004355F0: ten tries before the first meal, the food
// piles in the order the mine eats them and the resource it looks for.
void CWorkBuildingRole::InitMine(CBuilding *building)
{
    static const struct {
        int type;
        unsigned char food[3];
        unsigned char resource;
    } kMines[] = {
        {0xE, {9, 0x18, 0xB}, 0x50},   // stone
        {0xF, {0x18, 9, 0xB}, 0x20},   // iron
        {0x10, {0xB, 9, 0x18}, 0x30},  // gold
        {0x11, {9, 0x18, 0xB}, 0x10},  // coal
        {0x12, {0x18, 9, 0xB}, 0x40},  // sulfur
    };

    m_nCharges = 10;
    m_nResource = 0;
    m_nEmpty = 0;
    memset(m_history, 0, sizeof(m_history));
    m_food.clear();
    for (size_t i = 0; i < sizeof(kMines) / sizeof(kMines[0]); ++i) {
        if (kMines[i].type != building->m_nBuildingType)
            continue;
        for (int f = 0; f < 3; ++f)
            m_food.push_back((unsigned short)InputPile(kMines[i].food[f]));
        m_nResource = kMines[i].resource;
    }
}

// 0x00444350, 0x00438BF0, 0x00436690, 0x004307F0, 0x0042FFC0, 0x004352E0,
// 0x00443110: state 1 asks for the worker, state 2 waits <productiondelay>
// times 14 ticks. Not yet: the selected flag (vtable +0x58) and the work
// (state 3; port: every 31 ticks as a house without goods); the other
// kinds only keep their rhythm.
void CWorkBuildingRole::LogicUpdate(CBuilding *building)
{
    const SBuildingInfo *info = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);

    if (m_nHouseKind == 0xE) {
        UpdateResidence(building);
        return;
    }
    if (m_nHouseKind == 0x11) {
        UpdateBigTemple(building);
        return;
    }
    if (m_nHouseKind == 7) {
        UpdateMine(building);
        return;
    }
    if (m_nHouseKind == 8 && m_nState == 3) {
        UpdateFarm(building);
        return;
    }
    if (m_nHouseKind == 4 && m_nState == 3) {
        UpdateProduction(building);
        return;
    }
    if (m_nHouseKind == 1 && m_nState == 3 && building->m_nBuildingType == 2) {
        UpdateForester(building);
        return;
    }
    if (m_nHouseKind == 0x10 && m_nState == 3) {
        UpdateSmallTemple(building);
        return;
    }
    switch (m_nState) {
    case 1:
        if (RequestInhabitant(building))
            m_nState = 3;
        else
            building->Schedule(0x1F);
        return;
    case 2:
        if (info->productionDelay < m_nWait) {
            m_nWait = 0;
            m_nState = 3;
            building->Schedule(1);
        } else {
            ++m_nWait;
            building->Schedule(0xE);
        }
        return;
    case 3:
        if (m_nHouseKind == 6) {
            UpdateGather(building);
            return;
        }
        if (m_nHouseKind == 2) {
            UpdateWorkup(building);
            return;
        }
        if (m_nHouseKind == 3) {
            UpdateRanch(building);
            return;
        }
        building->Schedule(0x1F);
        return;
    default:
        building->Schedule(m_nDelta);
        return;
    }
}

// 0x0042FFC0's state 3: the harvest (search 0) with room on the pile, else
// a place to sow (search 1), where the plant's footprint is reserved at
// once; the worker gets event 5 {0, value, place} or 6 {0, plant, place}
// and the building waits for him without an update. Not yet: the selected
// flag (+0x58).
void CWorkBuildingRole::UpdateFarm(CBuilding *building)
{
    if (!m_bInhabited || (building->m_nFlags & 0x1000) == 0) {
        building->Schedule(0x1F);
        return;
    }
    CSettler *worker = static_cast<CSettler *>(GetEntity(m_nWorker));
    SEntityEvent event;

    event.type = 0;
    event.data[0] = 0;
    if (!m_outputs.empty() && static_cast<CPile *>(GetEntity(m_outputs[0]))->m_nCount < 8 && Search(building, 0)) {
        worker->m_nFlags |= 0x100;
        event.event = 5;
        event.data[1] = m_nTarget;
        event.data[2] = m_nTargetPosition;
        worker->SetEvent(event);
        MarkInputs(true);
        return;
    }
    if (!Search(building, 1)) {
        building->Schedule(0x1F);
        return;
    }
    int tribe = worker->m_nOwner & 0xF;
    int dx, dy;

    SearchOffset(SettlerSearch(tribe, worker->m_nType, 1), dx, dy);
    int x = (int)(m_nTargetPosition & 0xFFFF) - dx, y = (int)(m_nTargetPosition >> 16) - dy;
    int plant = PlantObjectType(SettlerPlant(tribe, worker->m_nType), tribe, gLandscape[y * g_nMapSize + x].type);

    g_landscapeObjects.Reserve(x, y, plant);
    worker->m_nFlags |= 0x100;
    event.event = 6;
    event.data[1] = (unsigned int)plant;
    event.data[2] = m_nTargetPosition;
    worker->SetEvent(event);
    MarkInputs(true);
}

// 0x00438BF0's state 3 for the forester's hut (type 2): a place to plant
// (search 1) gets the tree's footprint at once; the worker steps out of the
// door and gets event 6 {0, tree, place}, and the hut waits for him without
// an update. Not yet: the selected flag (+0x58); type 0x1B's (the healer's)
// and the other simple houses' work.
void CWorkBuildingRole::UpdateForester(CBuilding *building)
{
    if (!m_bInhabited || (building->m_nFlags & 0x1000) == 0 || !Search(building, 1)) {
        building->Schedule(0x1F);
        return;
    }
    CSettler *worker = static_cast<CSettler *>(GetEntity(m_nWorker));
    int tribe = worker->m_nOwner & 0xF;
    int dx, dy;

    SearchOffset(SettlerSearch(tribe, worker->m_nType, 1), dx, dy);
    int x = (int)(m_nTargetPosition & 0xFFFF) - dx, y = (int)(m_nTargetPosition >> 16) - dy;
    int plant = PlantObjectType(SettlerPlant(tribe, worker->m_nType), tribe, gLandscape[y * g_nMapSize + x].type);

    if (plant == 0) {
        building->Schedule(0xE);
        return;
    }
    g_landscapeObjects.Reserve(x, y, plant);
    worker->m_nPosition = building->m_nDoorPosition;
    // 0x004202B0: the door's tile
    g_pMovingLayer[(int)(building->m_nDoorPosition >> 16) * g_nMapSize + (int)(building->m_nDoorPosition & 0xFFFF)] =
        worker->m_nId;
    worker->m_nFlags &= 0xFFFF7EFF;
    SEntityEvent event;

    event.event = 6;
    event.type = 0;
    event.data[0] = 0;
    event.data[1] = (unsigned int)plant;
    event.data[2] = m_nTargetPosition;
    worker->SetEvent(event);
}

// 0x00439810's state 3: with something on the input pile (+0x17C, the
// wine; 0x00439A80) the servant gets event 3 {0, the building's first
// job, 0} and the temple waits for him without an update. Not yet: the
// selected flag (+0x58).
void CWorkBuildingRole::UpdateSmallTemple(CBuilding *building)
{
    const SBuildingInfo *info = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);
    CPile *pile = !m_inputs.empty() ? static_cast<CPile *>(GetEntity(m_inputs[0])) : NULL;

    if (!m_bInhabited || (building->m_nFlags & 0x1000) == 0 || pile == NULL || pile->m_nCount == 0) {
        building->Schedule(0x1F);
        return;
    }
    SEntityEvent event;

    event.event = 3;
    event.type = 0;
    event.data[0] = 0;
    event.data[1] = !info->jobs.empty() ? info->jobs[0] : 0;
    event.data[2] = 0;
    static_cast<CSettler *>(GetEntity(m_nWorker))->SetEvent(event);
    MarkInputs(true);
}

// 0x00436690's state 3: with room on the output piles (0x00436810: less
// than 8 goods together), something on every input pile (0x00436B40) and
// a product (0x00436860) the worker gets event 3 {0, the building's job,
// 0} and the building waits for him without an update. Not yet: the
// selected flag (+0x58).
void CWorkBuildingRole::UpdateProduction(CBuilding *building)
{
    int stored = 0;

    for (size_t i = 0; i < m_outputs.size(); ++i)
        stored += static_cast<CPile *>(GetEntity(m_outputs[i]))->m_nCount;
    bool ready = m_bInhabited && (building->m_nFlags & 0x1000) != 0 && stored < 8;

    for (size_t i = 0; ready && i < m_inputs.size(); ++i) {
        if (static_cast<CPile *>(GetEntity(m_inputs[i]))->m_nCount == 0)
            ready = false;
    }
    CEcoSector *sector = ready ? EcoSectorAt(building->m_nFlagPosition) : NULL;

    if (sector == NULL || !sector->ChooseProduct(building->m_nBuildingType, m_produce, m_nLastOrder, m_nProduct)) {
        building->Schedule(0x1F);
        return;
    }
    const SBuildingInfo *info = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);
    SEntityEvent event;

    event.event = 3;
    event.type = 0;
    event.data[0] = 0;
    event.data[1] = info->jobs.empty() ? 0 : info->jobs[0];
    event.data[2] = 0;
    GetEntity(m_nWorker)->SetEvent(event);
    MarkInputs(true);
}

namespace {

// The toolsmith's goods (Goods.*).
enum {
    kGoodAxe = 4, kGoodHammer = 0x12, kGoodPickaxe = 0x19, kGoodRod = 0x1B, kGoodSaw = 0x1C, kGoodScythe = 0x1D,
    kGoodShovel = 0x1F
};

// The window and bar events: 0x25A/0x25F the first time, 0x25C/0x25E again.
void SendWindow(unsigned int type, const void *data)
{
    if (g_pEventEngine != NULL) {
        CEvn_Event event(type, 0, (unsigned int)data, 0);

        g_pEventEngine->SendAMessage(event);
    }
}

void PileEntries(const std::vector<unsigned short> &piles, unsigned char (*entries)[2])
{
    for (size_t i = 0; i < piles.size() && i < kResourceWindowPiles; ++i) {
        const CPile *pile = static_cast<const CPile *>(GetEntity(piles[i]));

        entries[i][0] = pile->m_nGood;
        entries[i][1] = pile->m_nCount;
    }
}

}  // namespace

// 0x00437120. The data is cleared first (0x004A95A0).
void CWorkBuildingRole::ShowWindow(CBuilding *building, bool refresh)
{
    static SResourceWindow window;     // 0x00794AB8

    if (m_nHouseKind != 4) {
        IBuildingRole::ShowWindow(building, refresh);
        return;
    }
    memset(&window, 0, sizeof(window));
    window.kind = kResourceWindowKind;
    window.tribe = building->m_nOwner & 0xF;
    window.type = (unsigned char)building->m_nType;
    window.stop = 1;
    window.working = (building->m_nFlags >> 12) & 1;
    window.sites = (unsigned char)BuildingAmount(building->m_nOwner >> 4, building->m_nType, 0);
    window.finished = (unsigned char)BuildingAmount(building->m_nOwner >> 4, building->m_nType, 1);
    window.flag = m_bInhabited;
    PileEntries(m_inputs, window.inputs);
    PileEntries(m_outputs, window.outputs);
    SendWindow(refresh ? 0x25C : 0x25A, &window);
}

// 0x00436E20: the sector's order of each of the building's goods.
void CWorkBuildingRole::ShowToolBar(CBuilding *building, bool refresh)
{
    static SToolBar bar;               // 0x00794A10
    CEcoSector *sector = EcoSectorAt(building->m_nFlagPosition);

    bar.kind = kToolBarKind;
    for (size_t i = 0; sector != NULL && i < m_produce.size(); ++i) {
        signed char order = (signed char)sector->Order(0x15, i);

        switch (m_produce[i]) {
        case kGoodAxe: bar.axe = order; break;
        case kGoodHammer: bar.hammer = order; break;
        case kGoodPickaxe: bar.pickaxe = order; break;
        case kGoodRod: bar.rod = order; break;
        case kGoodScythe: bar.scythe = order; break;
        case kGoodShovel: bar.shovel = order; break;
        case kGoodSaw: bar.saw = order; break;
        }
    }
    SendWindow(refresh ? 0x25E : 0x25F, &bar);
}

// 0x00436FF0: per good of the building its order and percentage.
void CWorkBuildingRole::ShowWeaponBar(CBuilding *building, bool refresh)
{
    static SWeaponBar bar;             // 0x00794828
    CEcoSector *sector = EcoSectorAt(building->m_nFlagPosition);

    if (sector == NULL)
        return;
    for (size_t i = 0; i < m_produce.size() && i < kWeaponBarWeapons; ++i) {
        bar.weapons[i].good = m_produce[i];
        bar.weapons[i].order = sector->Order(0x16, i);
        bar.weapons[i].percent = (unsigned char)sector->WeaponPercent(i);
    }
    bar.kind = kWeaponBarKind;
    bar.percentages = sector->WeaponPercentages();
    SendWindow(refresh ? 0x25E : 0x25F, &bar);
}

// 0x004352E0: state 2 waits at least 4 times 14 ticks; state 3 works with
// room on the output pile. Not yet: the selected flag (+0x58), the message
// 0x9DE to the local player after 16 updates with an empty history.
void CWorkBuildingRole::UpdateMine(CBuilding *building)
{
    const SBuildingInfo *info = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);

    switch (m_nState) {
    case 1:
        if (RequestInhabitant(building)) {
            m_nState = 3;
            m_nWait = 0;
            return;
        }
        break;
    case 2: {
        int delay = info->productionDelay < 4 ? 4 : info->productionDelay;

        if (m_nWait <= delay) {
            ++m_nWait;
            building->Schedule(0xE);
        } else {
            m_nState = 3;
            m_nWait = 0;
            building->Schedule(1);
        }
        return;
    }
    case 3:
        if (m_bInhabited && (building->m_nFlags & 0x1000) != 0 && !m_outputs.empty() &&
            static_cast<CPile *>(GetEntity(m_outputs[0]))->m_nCount < 8) {
            // 0x00435EE0: the history's average
            int sum = 0;

            for (int i = 0; i < 15; ++i)
                sum += m_history[i];
            m_nEmpty = sum / 15 < 1 ? m_nEmpty + 1 : 0;
            if (m_nEmpty > 15)
                m_nEmpty = 0;
            MineWork(building);
            return;
        }
        break;
    default:
        return;
    }
    building->Schedule(0x1F);
}

// 0x00435890: a try for every charge; the worker's job (event 3) on a find,
// 14 ticks on a miss. Without food the mine sleeps until goods arrive
// (GoodsArrived).
void CWorkBuildingRole::MineWork(CBuilding *building)
{
    if (m_nCharges == 0)
        MineEat(building);
    if (m_nCharges == 0)
        return;
    --m_nCharges;
    if (!MineTry(building)) {
        MineHistory(false);
        building->Schedule(0xE);
    } else {
        const SBuildingInfo *info = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);
        SEntityEvent event;

        event.event = 3;
        event.type = 0;
        event.data[0] = 0;
        event.data[1] = info->jobs.empty() ? 0 : info->jobs[0];
        event.data[2] = 0;
        GetEntity(m_nWorker)->SetEvent(event);
        MineHistory(true);
    }
    m_nState = 2;
    m_nWait = 0;
}

// 0x004359E0: one good of the first food pile with an unpromised one, ten
// tries for the first food, two for the others. Not yet: the AI players'
// bonus (0x00507950, the AI table 0x00805F48; 0 for a human player).
void CWorkBuildingRole::MineEat(CBuilding *)
{
    for (size_t i = 0; i < m_food.size(); ++i) {
        CPile *pile = m_food[i] != 0 ? static_cast<CPile *>(GetEntity(m_food[i])) : NULL;

        if (pile != NULL && pile->m_nReserved < pile->m_nCount) {
            pile->TakeGoods(1);
            m_nCharges = (unsigned char)(m_nCharges + (i != 0 ? 2 : 10));
            return;
        }
    }
}

// 0x00435B30 with the AI value 0: one random tile of the spiral's first 64
// around the building; on its resource a second random number (at most 3)
// below the amount takes one away.
bool CWorkBuildingRole::MineTry(CBuilding *building)
{
    int dx = 0, dy = 0;

    SpiralOffset((int)((g_gameLogic.Random()) & 0x3F), dx, dy);
    unsigned int x = (building->m_nPosition & 0xFFFF) + (unsigned int)dx;
    unsigned int y = (unsigned int)((int)building->m_nPosition >> 16) + (unsigned int)dy;

    if (x >= (unsigned int)g_nMapSize || y >= (unsigned int)g_nMapSize)
        return false;
    unsigned char &tile = g_pObjectFlags[y * (unsigned int)g_nMapSize + x];

    if ((tile & 0xF0) != m_nResource)
        return false;
    int roll = (int)(g_gameLogic.Random() & 3);
    int amount = tile & 0xF;

    if (roll > 3)
        roll = 3;
    if (roll >= amount)
        return false;
    tile = (unsigned char)(m_nResource | (amount - 1));
    return true;
}

// 0x00435EA0
void CWorkBuildingRole::MineHistory(bool found)
{
    memmove(m_history, m_history + 1, 14);
    m_history[14] = (signed char)(found ? 100 : 0);
}

// 0x00437690. Not yet: the settlers' limit of the player (0x0072CDDC, 2500
// below 5 players), the statistics and the message of the last one, the
// selected flag.
void CWorkBuildingRole::UpdateResidence(CBuilding *building)
{
    const SBuildingInfo *info = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);

    if (m_nState == 2) {
        if (m_nWait <= info->productionDelay) {
            ++m_nWait;
            building->Schedule(0xE);
        } else if (m_nSettlers < info->settlerNumber) {
            m_nWait = 0;
            m_nState = 3;
            building->Schedule(1);
        }
        return;
    }
    if (m_nState != 3 || m_nSettlers >= info->settlerNumber)
        return;
    int x = (int)(building->m_nDoorPosition & 0xFFFF), y = (int)(building->m_nDoorPosition >> 16);

    if (FreeTileInSector(x, y) && AddSettler(x, y, building->m_nOwner >> 4, info->inhabitant) > 0 &&
        ++m_nSettlers >= info->settlerNumber)
        return;
    if (info->productionDelay == 0) {
        building->Schedule(0x1F);
    } else {
        m_nWait = 0;
        building->Schedule(0xE);
        m_nState = 2;
    }
}

// 0x0041E8C0, 0x0041E970: a new priest when the door's tile is free, up to 10.
void CWorkBuildingRole::UpdateBigTemple(CBuilding *building)
{
    const SBuildingInfo *info = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);

    if (m_nState == 2) {
        if (m_nWait <= info->productionDelay) {
            ++m_nWait;
            building->Schedule(0xE);
        } else {
            m_nWait = 0;
            m_nState = 3;
            building->Schedule(1);
        }
        return;
    }
    if (m_nState != 3)
        return;
    if ((building->m_nFlags & 0x1000) != 0) {
        int x = (int)(building->m_nDoorPosition & 0xFFFF), y = (int)(building->m_nDoorPosition >> 16);
        int tile = y * g_nMapSize + x;

        if ((g_pBlocking[tile] & 1) == 0 && g_pMovingLayer[tile] == 0) {
            AddSettlersAround(x, y, building->m_nOwner >> 4, info->inhabitant, 1);
            ++m_nSettlers;
        }
    }
    if (m_nSettlers >= 10)
        return;
    if (info->productionDelay != 0) {
        m_nWait = 0;
        building->Schedule(0xE);
        m_nState = 2;
    } else {
        building->Schedule(0x1F);
    }
}

// 0x004307F0's state 3: with room on the output pile the worker gets the
// next place of the search, event 5 {0, value, place} (6 without a value),
// and the building waits for him without an update; the hunter's hut (type
// 7) sends him to the nearest huntable animal of its land (0x0051CC30).
// Not yet: the selected flag (+0x58).
void CWorkBuildingRole::UpdateGather(CBuilding *building)
{
    m_nTarget = 0;
    m_nTargetPosition = 0;
    if (m_bInhabited && (building->m_nFlags & 0x1000) != 0 && !m_outputs.empty() &&
        static_cast<CPile *>(GetEntity(m_outputs[0]))->m_nCount < 8) {
        if (building->m_nBuildingType == 7)
            FindGame(building);
        else
            Search(building, 0);
    }
    if (m_nTargetPosition == 0) {
        building->Schedule(0x1F);
        return;
    }
    IEntity *worker = GetEntity(m_nWorker);
    SEntityEvent event;

    worker->m_nFlags &= ~0x100u;
    g_pBlocking[(int)(m_nTargetPosition >> 16) * g_nMapSize + (int)(m_nTargetPosition & 0xFFFF)] |= 0x20;
    event.event = m_nTarget == 0 ? 6 : 5;
    event.type = 0;
    event.data[0] = 0;
    event.data[1] = m_nTarget;
    event.data[2] = m_nTargetPosition;
    worker->SetEvent(event);
}

// 0x00444350's state 3: with room on the output pile and goods on every
// input pile (0x00444650) the worker gets event 3 {0, the building's job, 0}
// and the building waits for him without an update.
void CWorkBuildingRole::UpdateWorkup(CBuilding *building)
{
    const SBuildingInfo *info = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);
    bool ready = m_bInhabited && (building->m_nFlags & 0x1000) != 0 && !m_outputs.empty() &&
                 static_cast<CPile *>(GetEntity(m_outputs[0]))->m_nCount < 8;

    for (size_t i = 0; ready && i < m_inputs.size(); ++i) {
        CPile *pile = static_cast<CPile *>(GetEntity(m_inputs[i]));

        if (pile->m_nCount <= pile->m_nReserved)
            ready = false;
    }
    if (!ready) {
        building->Schedule(0x1F);
        return;
    }
    IEntity *worker = GetEntity(m_nWorker);
    int job = 0;
    SEntityEvent event;

    if (worker->m_nType == 0x15) {
        if (m_nJobTurn < 5) {
            job = 1;
            ++m_nJobTurn;
        } else {
            m_nJobTurn = 0;
        }
    }
    event.event = 3;
    event.type = 0;
    event.data[0] = 0;
    event.data[1] = (size_t)job < info->jobs.size() ? info->jobs[(size_t)job] : 0;
    event.data[2] = 0;
    worker->SetEvent(event);
    MarkInputs(true);
}

// 0x0041D140's state 3 (CAnimalRanchRole, vtable 0x005C41C0), with goods on
// every input pile (0x00444650):
// - the pig ranch (type 12) with room on the output pile: up to 5 animals
//   the worker gets event 3 {0, the building's job, 0}, then a draw above
//   0x3AE1 adds an animal to the pen; with 6 the ranch puts one onto the
//   output pile itself and waits 31 ticks.
// - the donkey ranch (type 13): event 3, then a draw below 0x4000 adds an
//   animal up to 3; with 3 a donkey (settler type 0x3C) leaves at the flag
//   when its tile is walkable and free.
void CWorkBuildingRole::UpdateRanch(CBuilding *building)
{
    const SBuildingInfo *info = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);
    bool ready = m_bInhabited && (building->m_nFlags & 0x1000) != 0;
    int tribe = building->m_nOwner & 0xF;

    for (size_t i = 0; ready && i < m_inputs.size(); ++i) {
        CPile *pile = static_cast<CPile *>(GetEntity(m_inputs[i]));

        if (pile->m_nCount <= pile->m_nReserved)
            ready = false;
    }
    if (!ready || (building->m_nBuildingType != 0xC && building->m_nBuildingType != 0xD)) {
        building->Schedule(0x1F);
        return;
    }
    SEntityEvent event;

    event.event = 3;
    event.type = 0;
    event.data[0] = 0;
    event.data[1] = info->jobs.empty() ? 0 : info->jobs[0];
    event.data[2] = 0;
    if (building->m_nBuildingType == 0xC) {
        CPile *output = m_outputs.empty() ? NULL : static_cast<CPile *>(GetEntity(m_outputs[0]));

        if (output == NULL || output->m_nCount >= 8) {
            building->Schedule(0x1F);
            return;
        }
        if (m_nAnimals >= 6) {
            --m_nAnimals;
            m_patches[0][0] = (unsigned int)(g_pGfxManager->GetBuildingFirstDirection(tribe, building->m_nType) + 1 +
                                             m_nAnimals);
            output->AddGoods(1);
            building->Schedule(0x1F);
            return;
        }
        GetEntity(m_nWorker)->SetEvent(event);
        if (g_gameLogic.Random() > 0x3AE1) {
            ++m_nAnimals;
            m_patches[0][0] = (unsigned int)(g_pGfxManager->GetBuildingFirstDirection(tribe, building->m_nType) + 1 +
                                             m_nAnimals);
        }
        MarkInputs(true);
        return;
    }
    GetEntity(m_nWorker)->SetEvent(event);
    MarkInputs(true);
    if (g_gameLogic.Random() >= 0x4000)
        return;
    if (m_nAnimals < 3) {
        ++m_nAnimals;
    } else {
        int x = (int)(building->m_nFlagPosition & 0xFFFF), y = (int)(building->m_nFlagPosition >> 16);
        int tile = y * g_nMapSize + x;

        if ((g_pBlocking[tile] & 1) != 0 || g_pMovingLayer[tile] != 0)
            return;
        --m_nAnimals;
        AddSettler(x, y, building->m_nOwner >> 4, 0x3C);
    }
    m_patches[0][0] = (unsigned int)(g_pGfxManager->GetBuildingFirstDirection(tribe, building->m_nType) + 1 + m_nAnimals);
}

void CWorkBuildingRole::MarkInputs(bool on)
{
    // the farm's 0x00430480: its pile (+0x17C); production 0x00437310:
    // the output piles, then the inputs
    for (int pass = 0; pass < 2; ++pass) {
        bool outputs = pass == 0 ? m_nHouseKind == 8 || m_nHouseKind == 4 : m_nHouseKind != 8;
        const std::vector<unsigned short> &piles = pass == 0 ? m_outputs : m_inputs;

        for (size_t i = 0; outputs && i < piles.size(); ++i) {
            IEntity *pile = GetEntity(piles[i]);

            if (on)
                pile->m_nFlags |= 0x10;
            else
                pile->m_nFlags &= ~0x10u;
        }
    }
}

namespace {

// The eco sector of the tile (0x004202D0 for a building's flag).
unsigned int TileEcoSector(int tile)
{
    return RegionEco(g_pTileRegions[g_pTileLayer[0][tile]]);
}

// The functions of the search table 0x00629228 (0x00438860): > 0 a find
// with its value, < 0 a place, 0 nothing. Not yet: all but the fish, the
// grain, the trees, the stones and the water (the hunter's animal is
// FindGame).
int SearchTile(int search, int x, int y)
{
    int tile = y * g_nMapSize + x;

    switch (search) {
    case 2: {  // SEARCH_GRAIN_SEED_POS, 0x00438040: flat grass, the tile and its ring free
        if ((gLandscape[tile].type & 0xF0) != 0x10 || tile <= g_nMapSize || tile + g_nMapSize + 1 >= g_nMapSize * g_nMapSize)
            return 0;
        // 0x00437B10: the steepest of the three axes through the tile
        const T_GFX_MAP_ELEMENT *land = gLandscape;
        int slope = abs((int)land[tile - 1].height - (int)land[tile + 1].height);
        int other = abs((int)land[tile - g_nMapSize].height - (int)land[tile + g_nMapSize].height);

        if (other > slope)
            slope = other;
        other = abs((int)land[tile - g_nMapSize - 1].height - (int)land[tile + g_nMapSize + 1].height);
        if (other > slope)
            slope = other;
        if (slope > 7)
            return 0;
        for (int entry = 0; entry < 7; ++entry) {
            int dx, dy;

            SpiralOffset(entry, dx, dy);
            if ((g_pBlocking[(y + dy) * g_nMapSize + x + dx] & 0x7F) != 0)
                return 0;
        }
        return -1;
    }
    case 8: {  // SEARCH_TREE, 0x00437BA0: a grown tree of the map gets an entity of its own
        IEntity *tree = g_pFixedLayer[tile] != 0 ? GetEntity(g_pFixedLayer[tile]) : NULL;

        if ((g_pBlocking[tile] & 0x24) != 0 || (g_pObjectFlags[tile] & 0xF0) != 0x70 || tree == NULL ||
            !static_cast<IDecoObject *>(tree)->m_bPooled)
            return 0;
        int id = GetFreeSlot();

        new CTree(*static_cast<CTree *>(tree), id, x, y);
        return id;
    }
    case 6: {  // SEARCH_TREE_SEED_POS, 0x00437C70: room for a tree on grass
        static const int kExtra[8] = {0, 0, 1, 1, 1, 1, 1, 2};  // 0x005C5FA4

        if (g_pMovingLayer[tile] != 0)
            return 0;
        // the third argument is always 0 (0x00429A50): the extra rings by chance
        int extra = kExtra[g_gameLogic.Random() & 7];

        if (!g_landscapeObjects.CanPlace(x, y, 1, false, extra))
            return 0;
        for (int entry = 0; entry < 7; ++entry) {
            int dx, dy;

            NearSpiralOffset(entry, dx, dy);
            unsigned char type = gLandscape[tile + dy * g_nMapSize + dx].type;

            if ((type & 0xF0) != 0x10 || type == 0x1D)
                return 0;
        }
        return -1;
    }
    case 3: {  // SEARCH_GRAIN, 0x004380E0: a ripe pooled field gets an entity of its own
        IEntity *field = g_pFixedLayer[tile] != 0 ? GetEntity(g_pFixedLayer[tile]) : NULL;

        if (field == NULL || field->m_nKind != 0x20 || (field->m_nType != 0xD1 && field->m_nType != 0xD2) ||
            (field->m_nFlags & 0x2000000) == 0 || !static_cast<IDecoObject *>(field)->m_bPooled)
            return 0;
        int id = GetFreeSlot();

        new CPlant(*static_cast<CPlant *>(field), id, x, y);
        return id;
    }
    case 15: {  // SEARCH_STONE, 0x00437E10: a stone of the map gets an entity of its own
        IEntity *stone = g_pFixedLayer[tile] != 0 ? GetEntity(g_pFixedLayer[tile]) : NULL;

        if ((g_pBlocking[tile] & 4) != 0 || (g_pObjectFlags[tile] & 0xF0) != 0x60 || stone == NULL ||
            !static_cast<IDecoObject *>(stone)->m_bPooled)
            return 0;
        int id = GetFreeSlot();

        new CStone(*static_cast<CStone *>(stone), id, x, y);
        return id;
    }
    case 1:  // SEARCH_FISH, 0x004385C0: fish (the tile flags 1-15) on water in the near spiral
        if ((unsigned int)(y - 2) >= (unsigned int)(g_nMapSize - 4) || (unsigned int)(x - 2) >= (unsigned int)(g_nMapSize - 4))
            return 0;
        for (int entry = 0; entry < 19; ++entry) {
            int dx, dy;

            NearSpiralOffset(entry, dx, dy);
            int at = tile + dy * g_nMapSize + dx;
            unsigned char fish = g_pObjectFlags[at], type = gLandscape[at].type & 0xF0;

            if ((unsigned char)(fish - 1) < 0xF && (g_pBlocking[at] & 4) == 0 && (type == 0 || type == 0x60)) {
                // a draw below 0x547A: no fish this time, the place only
                if (g_gameLogic.Random() < 0x547A)
                    return -1;
                g_pObjectFlags[at] = (unsigned char)(fish - 1);
                return 1;
            }
        }
        return 0;
    case 17:  // SEARCH_WATER, 0x004386F0
        return (gLandscape[y * g_nMapSize + x].type & 0xF0) == 0x60;
    default:
        return 0;
    }
}


}  // namespace

// The table's offsets from the tile searched to the place the worker goes.
void SearchOffset(int search, int &dx, int &dy)
{
    static const signed char kOffsets[27][2] = {
        {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, -1}, {0, -1}, {-1, -1}, {-1, -1}, {1, 1}, {-1, -1}, {1, 1}, {0, -1}, {0, 1}, {0, -1},
        {0, -1}, {2, 2}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, 0}, {0, -1}, {0, -1},
    };
    dx = search > 0 && search < 27 ? kOffsets[search][0] : 0;
    dy = search > 0 && search < 27 ? kOffsets[search][1] : 0;
}

// 0x0051CC30 with 0x0051C3E0 (the blocks within the radius): the nearest
// living huntable animal around the work centre within the work radius in
// the flag's eco sector.
void CWorkBuildingRole::FindGame(CBuilding *building)
{
    const SBuildingInfo *info = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);
    int cx = (int)(building->m_nWorkCenter & 0xFFFF), cy = (int)(building->m_nWorkCenter >> 16);
    int radius = info->workRadius, edge = g_nMapSize >> 4, best = 0x4000;
    unsigned int sector = TileEcoSector((int)(building->m_nFlagPosition >> 16) * g_nMapSize +
                                        (int)(building->m_nFlagPosition & 0xFFFF));
    unsigned int found = 0;
    int reach = (radius >> 4) + 1;

    for (int by = (cy >> 4) - reach; by <= (cy >> 4) + reach; ++by) {
        for (int bx = (cx >> 4) - reach; bx <= (cx >> 4) + reach; ++bx) {
            if (bx < 0 || by < 0 || bx >= edge || by >= edge)
                continue;
            for (unsigned int id = BlockListHead(bx, by, kBlockListAnimals); id != 0;) {
                IEntity *animal = GetEntity(id);
                unsigned int position = animal->m_nPosition;
                int tile = (int)(position >> 16) * g_nMapSize + (int)(position & 0xFFFF);

                if (TileEcoSector(tile) == sector && GetAnimalInfo(animal->m_nType).huntable) {
                    int distance = HexDistance((int)(position & 0xFFFF) - cx, (int)(position >> 16) - cy);

                    if (distance < best) {
                        best = distance;
                        found = position;
                    }
                }
                id = animal->m_nBlockNext;
            }
        }
    }
    if (found == 0 || best > radius)
        return;
    IEntity *animal = GetEntity(g_pMovingLayer[(int)(found >> 16) * g_nMapSize + (int)(found & 0xFFFF)]);

    if (animal == NULL || animal->m_nKind != 0x80 || (animal->m_nFlags & 0x3000000) == 0)
        return;
    m_nTarget = animal->m_nId;
    m_nTargetPosition = found;
}

// 0x00429A50: the tiles of the work area in spiral order, from where the
// last search stopped: 75 from the near cursor, then 50 from the far one,
// in the flag's eco sector. Not yet: the messages 0x9FA and 0x9EF
// (woodcutter, stonecutter) of a search that found nothing twice.
bool CWorkBuildingRole::Search(CBuilding *building, int index)
{
    const SBuildingInfo *info = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);
    int search = SettlerSearch(building->m_nOwner & 0xF, info->inhabitant, index);
    int total = SpiralLimit(info->workRadius * 2 - 3);
    int cx = (int)(building->m_nWorkCenter & 0xFFFF), cy = (int)(building->m_nWorkCenter >> 16);
    int found = -1, foundAt = -1;
    unsigned short *cursor = m_cursors[index];

    if (search > 0) {
        int offsetX, offsetY;
        unsigned int sector = TileEcoSector((int)(building->m_nFlagPosition >> 16) * g_nMapSize +
                                            (int)(building->m_nFlagPosition & 0xFFFF));

        SearchOffset(search, offsetX, offsetY);
        if ((int)cursor[1] < (int)cursor[0] + 75)
            cursor[1] = (unsigned short)(cursor[0] + 75);
        for (int pass = 0; pass < 2; ++pass) {
            int start = cursor[pass], count = pass == 0 ? 75 : 50, i = 0;

            if (total <= start + count)
                count = total - start;
            for (; i < count; ++i) {
                int dx, dy;

                SpiralOffset(start + i, dx, dy);
                unsigned int x = (unsigned int)(cx + dx), y = (unsigned int)(cy + dy);

                if (x >= (unsigned int)g_nMapSize || y >= (unsigned int)g_nMapSize)
                    continue;
                int tx = (int)x + offsetX, ty = (int)y + offsetY;

                if (TileEcoSector(ty * g_nMapSize + tx) != sector)
                    continue;
                int value = SearchTile(search, (int)x, (int)y);

                if (value != 0) {
                    m_nTarget = (unsigned short)(value > 0 ? value : 0);
                    m_nTargetPosition = (unsigned int)(ty << 16) + (unsigned int)tx;
                    break;
                }
            }
            if (count > 0)
                cursor[pass] = (unsigned short)(cursor[pass] + i);
            if (i < count) {
                found = pass;
                foundAt = start + i;
                break;
            }
        }
    }
    if (found >= 0) {
        m_bNothingFound = false;
        if (found == 0 || foundAt < 0x97 || cursor[0] > 0x95)
            cursor[0] = 0;
        else
            cursor[1] = (unsigned short)foundAt;
        if (index == 1) {
            m_cursors[0][0] = 0;
            m_cursors[0][1] = 0;
        }
        return true;
    }
    int near = m_cursors[0][0];

    if (cursor[0] < total) {
        if (total <= cursor[1])
            cursor[1] = 0;
    } else {
        cursor[0] = 0;
        cursor[1] = 0;
    }
    if (total <= near)
        m_bNothingFound = !m_bNothingFound;
    return false;
}

namespace {

// 0x00429520, the roles' common +0x78 on their worker (+0x08)
bool RequestRoleWorker(CBuilding *building, unsigned short &worker)
{
    if (worker != 0)
        return true;
    CEcoSector *sector = EcoSectorAt(building->m_nFlagPosition);

    if (sector == NULL)
        return false;
    const SBuildingInfo *info = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);

    worker = (unsigned short)sector->RequestWorker(building, info->inhabitant);
    if (worker != 0)
        return true;
    building->Schedule(0x1F);
    return false;
}

}  // namespace

bool CWorkBuildingRole::RequestInhabitant(CBuilding *building)
{
    return RequestRoleWorker(building, m_nWorker);
}

bool CLookoutTowerRole::RequestInhabitant(CBuilding *building)
{
    return RequestRoleWorker(building, m_nWorker);
}

// 0x00430DD0 (0x0042A160 and the building info of +0x1C, 0x00430D90, as
// the eye catcher takes them)
void CLookoutTowerRole::Init(CBuilding *building)
{
    CEyeCatcherRole::Init(building);
    m_nState = 1;
    building->Schedule(2);
    m_bWarned = false;
    if ((building->m_nFlags & 0x200) != 0)
        ShowWindow(building, false);
}

void CLookoutTowerRole::LogicUpdate(CBuilding *building)
{
    if ((building->m_nFlags & 0x200) != 0)
        ShowWindow(building, true);
    if (m_nState == 1) {
        if (RequestInhabitant(building)) {
            // the inhabitant's Enter schedules the next update
            m_nState = 3;
            return;
        }
    } else if (m_nState == 3) {
        // no enemy within 0x20 tiles (0x0051CDB0, not in yet): the next
        // enemies are reported again
        if (m_bInhabited)
            m_bWarned = false;
    } else {
        m_nState = 3;
    }
    building->Schedule(0x1F);
}

bool CLookoutTowerRole::Enter(CBuilding *building, int)
{
    m_bInhabited = true;
    m_nState = 3;
    building->Schedule(0x1F);
    return true;
}

int CWorkBuildingRole::InputPile(int good)
{
    // gather 0x00425420, farm 0x00425650: its one pile (+0x17C), whatever the good
    if (m_nHouseKind == 6 || m_nHouseKind == 8)
        return m_outputs.empty() ? 0 : m_outputs[0];
    if (m_nHouseKind != 2 && m_nHouseKind != 3 && m_nHouseKind != 4 && m_nHouseKind != 5 && m_nHouseKind != 7)
        return 0;
    for (size_t i = 0; i < m_inputs.size(); ++i) {
        if (static_cast<CPile *>(GetEntity(m_inputs[i]))->m_nGood == good)
            return m_inputs[i];
    }
    for (size_t i = 0; m_nHouseKind != 5 && i < m_outputs.size(); ++i) {
        if (static_cast<CPile *>(GetEntity(m_outputs[i]))->m_nGood == good)
            return m_outputs[i];
    }
    return 0;
}

int CWorkBuildingRole::DeliveryPile(int good)
{
    if (m_nHouseKind != 5)
        return InputPile(good);
    for (size_t i = 0; i < m_inputs.size(); ++i) {
        CPile *pile = static_cast<CPile *>(GetEntity(m_inputs[i]));

        if (pile->m_nGood == good && (int)pile->m_nIncoming + (int)pile->m_nCount < 8)
            return m_inputs[i];
    }
    return 0;
}

void CWorkBuildingRole::GoodsArrived(CBuilding *building, int)
{
    if (m_nHouseKind == 7 && (building->m_nFlags & 0x20000000) == 0)
        building->Schedule(0x10);
}

// 0x004441F0, 0x00438B00, 0x00436520, 0x00430790, 0x0042FF50, 0x004351A0,
// 0x00442F40, the small temple's 0x004396B0. Not yet: a simple house's type
// 0x1B, the workshop's vehicle (+0x17E), the small temple's statistic
// 0x004B7430 for a servant who comes back.
bool CWorkBuildingRole::Enter(CBuilding *building, int id)
{
    CSettler *settler = static_cast<CSettler *>(GetEntity((unsigned int)id));
    const SBuildingInfo *info = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);
    // workup, production, workshop, mine, small temple: the piles start to
    // wait for goods and the worker is at the place of the door
    bool inside = m_nHouseKind == 2 || m_nHouseKind == 3 || m_nHouseKind == 4 || m_nHouseKind == 5 || m_nHouseKind == 7 ||
                  m_nHouseKind == 0x10;

    if (!m_bInhabited) {
        m_bInhabited = true;
        m_nWorker = (unsigned short)id;
        if (inside && (building->m_nFlags & 0x1000) != 0) {
            SEntityEvent event;

            event.event = 8;
            event.type = 0;
            event.data[0] = building->m_nId;
            event.data[1] = 0;
            event.data[2] = 0;
            building->Broadcast(event);
        }
    }
    settler->m_nAction = 10;
    settler->m_nFlags &= 0xFFFFFEFF;
    if (inside && m_nHouseKind == 7 && (building->m_nOwner & 0xF) == 0) {
        // 0x004351A0: a Roman's mine keeps its worker at the middle
        settler->m_nFlags |= 0x80000;
        settler->m_fInsideX = settler->m_fInsideY = 0.0f;
    } else if (inside) {
        settler->m_nFlags |= 0x80000;
        float dy = (float)((int)(building->m_nDoorPosition >> 16) - (int)(building->m_nPosition >> 16));

        settler->m_fInsideX = ((float)((int)(building->m_nDoorPosition & 0xFFFF) - (int)(building->m_nPosition & 0xFFFF)) -
                               dy * 0.5f) * 24.0f;
        settler->m_fInsideY = dy * 24.0f * 0.5f;
    }
    if (info->productionDelay != 0 || m_nHouseKind == 7) {
        m_nWait = 0;
        building->Schedule(0xE);
        m_nState = 2;
    } else {
        building->Schedule(0x1F);
        if (m_nHouseKind == 1 || m_nHouseKind == 8)
            m_nState = 2;
    }
    // workup: the inputs are free again (+0x48 with 0)
    if (m_nHouseKind == 2 || m_nHouseKind == 3 || m_nHouseKind == 4 || m_nHouseKind == 8 || m_nHouseKind == 0x10)
        MarkInputs(false);
    return true;
}

// 0x0042FAA0: the picture and its patches. Not yet: the update before
// (vtable +0x10) and the head (+0x164, 0x00586770).
void CEyeCatcherRole::GetGfxInfo(CBuilding *building, SGfxObjectInfo *info)
{
    g_pGfxManager->GetBuildingImage(info, building->m_nOwner & 0xF, building->m_nType, 1, &m_patches[0][0]);
}

namespace {

enum { kPlayers = 9, kLevelRecords = 30, kLevelRecord = 0x401, kGrid = 0x20, kGridEdge = 31 };

unsigned short gTypeHeads[kPlayers][kTypes];  // +0x1C: the players' buildings per type
unsigned int gTypeCursors[kPlayers][kTypes];  // +0x2320: the last one 0x00426090 gave
int gCounts[kPlayers][kTypes][2];             // +0xBC8: sites, finished
// +0x2ECD: per player 30 levelling records (byte 0: 1 in use; then the
// target heights, 0 none, of the 31x31 tiles around the site, xi * 0x20 +
// yi).
unsigned char gLevelRecords[kPlayers][kLevelRecords][kLevelRecord];
// +0x467DB, +0x46BDB: the levelling's heights and states (0 open, 1 to
// pass on, 100 done or fixed) of the same 31x31 tiles.
unsigned char gLevelHeight[0x400];
unsigned char gLevelState[0x400];

void LevelRecordFree(int player, int slot)
{
    if (player >= 0 && player < kPlayers && slot >= 0 && slot < kLevelRecords)
        gLevelRecords[player][slot][0] = 0;
}

}  // namespace

int BuildingAmount(int player, int type, int which)
{
    if (player < 0 || player >= kPlayers || type < 0 || type >= kTypes)
        return 0;
    if (which == 0 || which == 1)
        return gCounts[player][type][which];
    return which == 2 ? gCounts[player][type][0] + gCounts[player][type][1] : 0;
}

// 0x004262C0: the mines (tribe 0's table).
bool IsMine(int type)
{
    return type >= 0 && type < kTypes && gInfo[0][type].kind == 7;
}

// 0x00426020. Port: 0 outside the table.
unsigned int FirstBuilding(int player, int type)
{
    if (player < 0 || player >= kPlayers || type < 0 || type >= kTypes)
        return 0;
    return gTypeHeads[player][type];
}

// 0x00426090
unsigned int NextBuilding(int player, int type)
{
    if (player < 0 || player >= kPlayers || type < 0 || type >= kTypes)
        return 0;
    unsigned int &cursor = gTypeCursors[player][type];
    IEntity *entity = cursor != 0 ? GetEntity(cursor) : NULL;

    cursor = entity != NULL && entity->m_nKind == 8 ? entity->m_nSectorNext : 0;
    if (cursor == 0)
        cursor = gTypeHeads[player][type];
    return cursor;
}

// 0x00483560's loop over the player's list of type.
bool AllBuildingsInhabited(int player, int type)
{
    unsigned int id = FirstBuilding(player, type);
    if (id == 0)
        return false;
    for (; id != 0; id = GetEntity(id)->m_nSectorNext) {
        CBuilding *building = static_cast<CBuilding *>(GetEntity(id));
        if (building->m_pRole == NULL || !building->m_pRole->Inhabited())
            return false;
    }
    return true;
}

namespace {

// 0x00426100: the building at the head of player's list of type
// (entity +0x28 previous, +0x2A next).
void ListBuilding(int player, int type, int id)
{
    IEntity *entity = GetEntity((unsigned int)id);
    unsigned short &head = gTypeHeads[player][type];

    entity->m_nSectorPrev = 0;
    if (head != 0)
        GetEntity(head)->m_nSectorPrev = (unsigned short)id;
    entity->m_nSectorNext = head;
    head = (unsigned short)id;
}

// 0x00426250
void CountBuilding(int player, int type, int kind, int delta)
{
    if (kind == 0 || kind == 1)
        gCounts[player][type][kind] += delta;
}

}  // namespace

namespace {

// 0x00426150: out of player's list of type.
void UnlistBuilding(int player, int type, int id)
{
    IEntity *entity = GetEntity((unsigned int)id);

    if (entity->m_nSectorPrev == 0)
        gTypeHeads[player][type] = entity->m_nSectorNext;
    else
        GetEntity(entity->m_nSectorPrev)->m_nSectorNext = entity->m_nSectorNext;
    if (entity->m_nSectorNext != 0)
        GetEntity(entity->m_nSectorNext)->m_nSectorPrev = entity->m_nSectorPrev;
    entity->m_nSectorNext = 0;
    entity->m_nSectorPrev = 0;
}

}  // namespace

// Not yet: the fixed layer of a building with flag 0x1000000 (KillEntity
// has cleared it before), the building at +0x46, the GUI's cursor per
// type (+0x2320, 0x00426090), the statistic (0x004B9330), the AI's event
// 4. The event's second word is +0x25 (0 from the constructor).
void CBuilding::OnKilled()
{
    SEntityEvent event;

    event.event = 9;
    event.type = 0;
    event.data[0] = m_nId;
    event.data[1] = 0;
    event.data[2] = 0;
    Broadcast(event);
    UnlinkAll();
    UnregisterLogicUpdate(m_nUpdateSlot, m_nId);
    // 0x00424A40; the role's vtable +0x70 (its kind) tells sites (0) from
    // finished buildings
    int player = m_nOwner >> 4;
    UnlistBuilding(player, m_nType, m_nId);
    CountBuilding(player, m_nType, (m_nFlags & 0x10000) != 0 ? 1 : 0, -1);
    --gBuildings;
}

// 0x00424AF0: the role of a building of type (info), a site's when site.
IBuildingRole *MakeBuildingRole(const SBuildingInfo *info, int type, bool site)
{
    if (site)
        return new CBuildingSiteRole();
    if (info == NULL)
        return NULL;
    if (info->kind == kMilitary)
        return new CMilitaryBuildingRole();
    if (info->kind == kCastle)
        return new CCastleRole();
    if (info->kind == kLookoutTower)
        return new CLookoutTowerRole();
    if (info->kind == 0xC)
        return new CStorageRole();
    if (info->kind == 5)
        return new CWorkshopRole();
    if (HasPiles(info->kind) || HasUpdate(info->kind))
        return new CWorkBuildingRole(info->kind);
    // Port: the roles not reconstructed yet draw as the eye catcher (the
    // picture and its PERMANENT patches).
    if (info->kind != kEyeCatcher && (gRoleReported & (1u << (info->kind & 31))) == 0) {
        gRoleReported |= 1u << (info->kind & 31);
        S4Log("unported: building role %d (type 0x%X) drawn as an eye catcher (0x00424AF0)", info->kind, type);
    }
    return new CEyeCatcherRole();
}

namespace {

// 0x00424750: a building of type for player at (x, y), a site or
// finished; its id or 0. Not yet: the Manakopter hall (type 0x50,
// 0x00426020, 0x00428B90, 0x00425D50), the statistic (0x004B92C0).
int CreateBuilding(int x, int y, int player, int type, bool site)
{
    if (gBuildings >= 4000)
        return 0;
    if (type == 0x50)
        S4Log("unported: the Manakopter hall's place (0x00424750)");
    ++gBuildings;
    int tribe = PlayerTribe(player);
    const SBuildingInfo *info = GetBuildingInfo(tribe, type);
    IBuildingRole *role = MakeBuildingRole(info, type, site);
    int id = GetFreeSlot();
    if (id <= 0) {
        delete role;
        return 0;
    }
    CBuilding *building = new CBuilding(x, y, type, player, id, role);
    if (!site) {
        if (info != NULL)
            TakeGround(building, *info);
        building->m_nFlags |= 0x10000;
    }
    ListBuilding(player, type, id);
    CountBuilding(player, type, site ? 0 : 1, 1);
    return id;
}

}  // namespace

// 0x00424750 for a new finished building (the original's last argument:
// from a save, 0 here).
int AddBuilding(int x, int y, int player, int type)
{
    return CreateBuilding(x, y, player, type, false);
}

int BuildingCount(int player, int type, int kind)
{
    if (player < 0 || player >= kPlayers || type < 0 || type >= kTypes)
        return 0;
    if (kind == 2)
        return gCounts[player][type][0] + gCounts[player][type][1];
    return kind == 0 || kind == 1 ? gCounts[player][type][kind] : 0;
}

// 0x00426710: the local player's numbers of the page's buildings (event
// 0x1AC, the input processor's handler 0x10), then event 0x25A to the GUI
// manager (0x25C a refresh). Not yet: the numbers of one sector
// (0x004A1D00, 0x00428390), the page stays at 0 then.
void FillBuildPage(SBuildPage &page, bool refresh, bool sector)
{
    int player = g_nLocalPlayer, tribe = PlayerTribe(player);

    page.sector = sector;
    if (sector)
        S4Log("unported: build page numbers of a sector (0x004A1D00, 0x00428390)");
    for (int i = 0; i < kBuildButtons; ++i) {
        SBuildButton &button = page.button[i];
        int type = button.type;

        button.count = 0;
        button.sites = 0;
        memset(button.costs, 0, sizeof(button.costs));
        if (type < 1 || type > 0x52)
            continue;
        if (!sector) {
            button.sites = (unsigned int)BuildingCount(player, type, 0);
            button.count = (unsigned int)BuildingCount(player, type, 1);
        }
        // The eyecatchers' costs are the ones of 0x3A and 0x34.
        const SBuildingInfo *info = GetBuildingInfo(tribe, type == 0x1F ? 0x3A : type == 0x20 ? 0x34 : type);
        if (info != NULL) {
            button.costs[0] = info->boards;
            button.costs[1] = info->stone;
            button.costs[2] = info->gold;
        }
    }
    page.kind = kBuildPageKind;
    if (g_pEventEngine != NULL) {
        CEvn_Event event(refresh ? 0x25C : 0x25A, 0, (unsigned int)&page, 0);

        g_pEventEngine->SendAMessage(event);
    }
}

void FillEyeCatcherBar(SEyeCatcherBar &bar, bool refresh)
{
    int player = g_nLocalPlayer, tribe = PlayerTribe(player);

    for (int i = 0; i < kEyeCatcherButtons; ++i) {
        SBuildButton &button = bar.button[i];

        if (button.type == 0)
            continue;
        button.count = (unsigned int)BuildingCount(player, button.type, 1);
        button.sites = (unsigned int)BuildingCount(player, button.type, 0);
        const SBuildingInfo *info = GetBuildingInfo(tribe, button.type);
        if (info != NULL) {
            button.costs[0] = info->boards;
            button.costs[1] = info->stone;
            button.costs[2] = info->gold;
        }
    }
    bar.kind = kEyeCatcherBarKind;
    if (g_pEventEngine != NULL) {
        CEvn_Event event(refresh ? 0x25E : 0x25F, 0, (unsigned int)&bar, 0);

        g_pEventEngine->SendAMessage(event);
    }
}

namespace {

// 0x00426C20: a soldier of kind (settler type kind + 0x1D) into the
// building when it has room for one: made on the first free tile around
// the flag, wanted, linked and in at once.
void AddSoldier(int buildingId, int kind)
{
    CBuilding *building = static_cast<CBuilding *>(GetEntity((unsigned int)buildingId));

    if (building == NULL || building->m_pRole == NULL)
        return;
    CMilitaryBuildingRole *military = dynamic_cast<CMilitaryBuildingRole *>(building->m_pRole);
    if (military == NULL || !military->AddSoldierPlace(SettlerClass(kind + 0x1D), true))
        return;
    int x = (int)(building->m_nFlagPosition & 0xFFFF), y = (int)(building->m_nFlagPosition >> 16);
    int limit = SpiralLimit(kSpiralWide);
    for (int entry = 0; entry <= limit; ++entry) {
        int dx, dy;

        if (!SpiralOffset(entry, dx, dy))
            return;
        unsigned int tx = (unsigned int)(x + dx), ty = (unsigned int)(y + dy);
        if (tx >= (unsigned int)g_nMapSize || ty >= (unsigned int)g_nMapSize)
            continue;
        int tile = (int)ty * g_nMapSize + (int)tx;
        if ((g_pBlocking[tile] & 1) != 0 || g_pMovingLayer[tile] != 0)
            continue;
        int id = AddSettler((int)tx, (int)ty, building->m_nOwner >> 4, kind + 0x1D);
        CSettler *settler = static_cast<CSettler *>(GetEntity((unsigned int)id));
        if (settler == NULL)
            return;
        military->AddSoldierPlace(settler->m_nFlags & 0xF, false);
        settler->m_nFlags &= ~0x2000u;
        UnregisterLogicUpdate(settler->m_nUpdateSlot, (unsigned int)id);
        BlockListRemove(settler);
        g_pMovingLayer[tile] = 0;
        settler->m_nFlags |= 0x8000;
        building->Link((unsigned short)id);
        building->m_pRole->Enter(building, id);
        return;
    }
}

}  // namespace

// 0x00424940: a finished building of type for player on the first tile
// near (x, y) where it may stand, within ring radius (-1: 0x18, at most
// 0x4A) of the spiral; a military one gets a soldier (0x00426C20 with
// kind 0). Its id or 0.
// Port: the placement check 0x00427610 (territory, ground, levelling) is
// not reconstructed. AddBuildingEx takes every result but 0 as success,
// the check's -1 ("not possible") included, so the original places the
// building on the first tile inside the map unless the levelling cost
// (0x00426D90) is 0; the port places it on the first tile inside the map.
int AddBuildingAround(int x, int y, int player, int type, int radius)
{
    if (radius < 0)
        radius = 0x18;
    else if (radius > 0x4A)
        radius = 0x4A;
    // 0x0066E5BE + radius * 4: the ring's last entry (spiralrings word
    // radius * 2 - 3).
    int limit = SpiralLimit(radius * 2 - 3);
    bool military = IsMilitary(type);

    for (int entry = 0; entry < limit; ++entry) {
        int dx, dy;

        if (!SpiralOffset(entry, dx, dy))
            break;
        unsigned int tx = (unsigned int)(x + dx), ty = (unsigned int)(y + dy);

        if (tx >= (unsigned int)g_nMapSize || ty >= (unsigned int)g_nMapSize)
            continue;
        int id = AddBuilding((int)tx, (int)ty, player, type);
        if (military && id != 0)
            AddSoldier(id, 0);
        return id;
    }
    return 0;
}

// 0x00426AD0
void LoadBuildings(const unsigned char *chunk, unsigned int size)
{
    gBuildings = 0;
    gRoleReported = 0;
    memset(gTypeHeads, 0, sizeof(gTypeHeads));
    memset(gTypeCursors, 0, sizeof(gTypeCursors));
    memset(gCounts, 0, sizeof(gCounts));
    memset(gLevelRecords, 0, sizeof(gLevelRecords));
    gLoading = true;
    for (unsigned int at = 0; chunk != NULL && at + 0x14 <= size; at += 0x14) {
        const unsigned char *record = chunk + at;
        int type = record[4];

        if (type == 0)
            continue;
        int id = AddBuilding(S4ReadLE16(record), S4ReadLE16(record + 2), record[5], type);
        if (id == 0)
            continue;
        IEntity *building = GetEntity((unsigned int)id);
        if (!IsMilitary(building->m_nType) || record[6] == 0)
            continue;
        for (int kind = 0; kind < 9; ++kind) {
            for (int i = 0; i < record[7 + kind]; ++i)
                AddSoldier(id, kind);
        }
    }
    gLoading = false;
}

namespace {

// CTiling vtable +0x40 (0x00523020): no tile under the lines (bit 31 the
// column x0, row 0 at y0) has a bit of mask in its blocking.
bool LinesFree(const std::vector<unsigned int> &lines, int x0, int y0, unsigned char mask)
{
    for (unsigned int row = 0; row < lines.size(); ++row) {
        for (int bit = 31; bit >= 0; --bit) {
            if ((lines[row] & (1u << bit)) != 0 && (g_pBlocking[(y0 + (int)row) * g_nMapSize + x0 + 31 - bit] & mask) != 0)
                return false;
        }
    }
    return true;
}

// One of a tile's six neighbours has a bit of mask in its blocking.
bool NeighbourBlocked(int tile, unsigned char mask)
{
    for (int direction = 0; direction < 6; ++direction) {
        if ((g_pBlocking[tile + DirectionIndexStep(direction)] & mask) != 0)
            return true;
    }
    return false;
}

// The levelling's rule from cell c to its neighbour n: the neighbour's
// height at most up below and down above c's; an open neighbour takes the
// new height and passes it on, a fixed one fails.
enum { kLevelOk, kLevelChanged, kLevelFail };

int LevelNeighbour(int n, unsigned int h, int up, int down)
{
    int result = kLevelOk;

    if ((unsigned int)gLevelHeight[n] + up < h) {
        if (gLevelState[n] == 0) {
            gLevelState[n] = 1;
            gLevelHeight[n] = (unsigned char)(h - up);
            result = kLevelChanged;
        } else if (gLevelState[n] == 1 || gLevelState[n] == 2 || gLevelState[n] == 100) {
            return kLevelFail;
        }
    }
    if ((int)h < (int)gLevelHeight[n] - down) {
        if (gLevelState[n] == 0) {
            gLevelState[n] = 1;
            gLevelHeight[n] = (unsigned char)(h + down);
            result = kLevelChanged;
        } else if (gLevelState[n] == 1 || gLevelState[n] == 2 || gLevelState[n] == 100) {
            return kLevelFail;
        }
    }
    return result;
}

// 0x00426D90: the ground a building of type for player needs at (x, y),
// its dig area levelled to height: the 31x31 tiles around it (heights
// gLevelHeight) settle so that no step to the next tile is more than 5-7
// up or down; the edge, other owners' land, blocked tiles and those of
// other sites' levelling stay. The height to dig summed over the inner
// 29x29 tiles (at least 1), 0 when it cannot be done.
int Level(int x, int y, int player, int owner, int type, int height)
{
    for (int yi = 0; yi < kGridEdge; ++yi) {
        int ty = y - 15 + yi;

        for (int xi = 0; xi < kGridEdge; ++xi) {
            int tx = x - 15 + xi, tile = ty * g_nMapSize + tx, c = xi * kGrid + yi;

            gLevelState[c] = 0;
            gLevelHeight[c] = gLandscape[tile].height;
            if (xi == 0 || yi == 0 || xi == 30 || yi == 30) {
                gLevelState[c] = 100;
            } else if ((g_pBlocking[tile] & 0x10) != 0) {
                // another site's levelling: the tile and its neighbours stay
                gLevelState[c] = 100;
                gLevelState[c + kGrid] = 100;
                gLevelState[c - kGrid] = 100;
                gLevelState[c + 1] = 100;
                gLevelState[c - 1] = 100;
                gLevelState[c + kGrid + 1] = 100;
                gLevelState[c - kGrid - 1] = 100;
            } else if ((g_pBlocking[tile] & 0x49) != 0 || g_pTiling->Owner(tx, ty) != owner ||
                       (gLandscape[tile].type & 0xF0) == 0x30) {
                gLevelState[c] = 100;
            }
        }
    }
    const SBuildingInfo *info = GetBuildingInfo(PlayerTribe(player), type);
    if (info != NULL) {
        for (unsigned int row = 0; row < info->digLines.size(); ++row) {
            for (int bit = 31; bit >= 0; --bit) {
                if ((info->digLines[row] & (1u << bit)) == 0)
                    continue;
                int c = (15 + 31 - info->hotX - bit) * kGrid + 15 + (int)row - info->hotY;
                gLevelHeight[c] = (unsigned char)height;
                gLevelState[c] = 1;
            }
        }
    }
    for (;;) {
        bool changed = false;

        for (int yi = 1; yi < 30; ++yi) {
            for (int xi = 1; xi < 30; ++xi) {
                int c = xi * kGrid + yi;

                if (gLevelState[c] != 1)
                    continue;
                gLevelState[c] = 100;
                unsigned int h = gLevelHeight[c];
                const int neighbours[4][3] = {
                    {c - kGrid - 1, 5, 7}, {c - 1, 5, 7}, {c + kGrid + 1, 7, 5}, {c + 1, 7, 5}};
                for (int i = 0; i < 4; ++i) {
                    int result = LevelNeighbour(neighbours[i][0], h, neighbours[i][1], neighbours[i][2]);

                    if (result == kLevelFail)
                        return 0;
                    if (result == kLevelChanged)
                        changed = true;
                }
            }
        }
        for (int xi = 1; xi < 30; ++xi) {
            for (int yi = 1; yi < 30; ++yi) {
                if (gLevelState[xi * kGrid + yi] == 1)
                    gLevelState[xi * kGrid + yi] = 0;
            }
        }
        if (changed)
            continue;
        int cost = 0;
        for (int yi = 1; yi < 30; ++yi) {
            for (int xi = 1; xi < 30; ++xi) {
                int ground = gLandscape[(y - 15 + yi) * g_nMapSize + x - 15 + xi].height;
                int target = gLevelHeight[xi * kGrid + yi];

                cost += ground < target ? target - ground : ground - target;
            }
        }
        return cost == 0 ? 1 : cost;
    }
}

// 0x00427DD0, 0x00427E30: the variants of types 0x1F/0x20 and the dark
// tribe's placement.
int PlaceUnported(const char *what, int type)
{
    S4Log("unported: %s for building type 0x%X", what, type);
    return -1;
}

}  // namespace

// 0x00427610 (CBuildingMgr): the ground check, the levelling, in mode 1
// the site and its levelling record.
int PlaceBuilding(int x, int y, int player, int type, int mode)
{
    if ((unsigned int)(y - 16) >= (unsigned int)(g_nMapSize - 32) ||
        (unsigned int)(x - 16) >= (unsigned int)(g_nMapSize - 32))
        return -1;
    if (type == 0x1F || type == 0x20)
        return PlaceUnported("the placement of the types 0x1F/0x20 (0x00427DD0)", type);
    int owner = player;
    if (mode > 1) {
        mode -= 2;
        owner = 0;
    }
    // the ground classes the tribe builds on (bit class >> 4)
    int tribe = PlayerTribe(player), placeClass = 0;
    unsigned int allowed = 10;
    switch (tribe) {
    case 1:
        placeClass = 2;
        allowed = 0x20A;
        break;
    case 2:
        placeClass = 1;
        allowed = 0x1A;
        break;
    case 3:
        return PlaceUnported("the dark tribe's placement (0x00427E30)", type);
    case 4:
        placeClass = 4;
        allowed = 0x21A;
        break;
    }
    if (IsMine(type)) {
        placeClass = 3;
        allowed = 4;
    }
    const SBuildingInfo *info = GetBuildingInfo(tribe, type);
    if (info == NULL)
        return -1;
    int tile = y * g_nMapSize + x, x0 = x - info->hotX, y0 = y - info->hotY;
    if ((g_pBlocking[tile] & 0x5F) != 0 || g_pTiling->Owner(x, y) != owner ||
        !LinesFree(info->buildingLines, x0, y0, 0x5F))
        return -1;
    // the building's tiles, row by row from the left
    for (unsigned int row = 0; row < info->buildingLines.size(); ++row) {
        for (int bit = 31; bit >= 0; --bit) {
            if ((info->buildingLines[row] & (1u << bit)) == 0)
                continue;
            int tx = x0 + 31 - bit, ty = y0 + (int)row, at = ty * g_nMapSize + tx;
            unsigned char ground = gLandscape[at].type;

            if (g_pTiling->Owner(tx, ty) != owner)
                return -1;
            if (placeClass == 3) {
                if (ground != 0x11 && (ground & 0xF0) != 0x20)
                    return -1;
                if (ground != 0x20 && NeighbourBlocked(at, 1))
                    return -1;
                continue;
            }
            if (ground == 0x15)
                return -1;
            if ((ground & 0xF0) == 0x30 && NeighbourBlocked(at, 0x5F))
                return -1;
            if ((allowed & (1u << ((ground & 0xF0) >> 4))) == 0)
                return -1;
        }
    }
    int cost = 1;
    if (placeClass != 3) {
        // the dig area's mean height
        int count = 0, sum = 0;
        for (unsigned int row = 0; row < info->digLines.size(); ++row) {
            for (int bit = 31; bit >= 0; --bit) {
                if ((info->digLines[row] & (1u << bit)) == 0)
                    continue;
                ++count;
                sum += gLandscape[(y0 + (int)row) * g_nMapSize + x0 + 31 - bit].height;
            }
        }
        cost = 0;
        if (count > 0)
            cost = Level(x, y, player, owner, type, ((count >> 1) + sum) / count);
        if (cost == 0)
            return 0;
    }
    if (mode == 1) {
        int slot = 0;
        if (placeClass != 3) {
            while (slot < kLevelRecords && gLevelRecords[player][slot][0] != 0)
                ++slot;
            if (slot == kLevelRecords)
                return 0;
        }
        int id = CreateBuilding(x, y, player, type, true);
        if (id == 0)
            return 0;
        if (placeClass != 3 && cost != 1) {
            CBuilding *building = static_cast<CBuilding *>(GetEntity((unsigned int)id));
            CBuildingSiteRole *site = static_cast<CBuildingSiteRole *>(building->m_pRole);
            unsigned char *record = gLevelRecords[player][slot];

            site->SetLevelling(slot, cost);
            record[0] = 1;
            for (int yi = 0; yi < kGridEdge; ++yi) {
                for (int xi = 0; xi < kGridEdge; ++xi) {
                    int at = (y - 15 + yi) * g_nMapSize + x - 15 + xi, c = xi * kGrid + yi;
                    int ground = gLandscape[at].height, target = gLevelHeight[c];

                    if (ground == target) {
                        record[1 + c] = 0;
                        continue;
                    }
                    g_pBlocking[at] |= 0x10;
                    record[1 + c] = (unsigned char)target;
                    if (target != 0)
                        site->m_nLevelled += ground > target ? ground - target : target - ground;
                }
            }
        }
    }
    if (cost < 0x28)
        return 1;
    if (cost < 0x5A)
        return 2;
    if (cost < 0x96)
        return 3;
    if (cost < 0xDC)
        return 4;
    if (cost < 300)
        return 5;
    if (cost < 0x186)
        return 6;
    return cost < 0x1EA ? 7 : 8;
}

// 0x0042A800
CBuildingSiteRole::CBuildingSiteRole()
    : m_nBuilding(0), m_nWorkers(0), m_pInfo(NULL), m_nLevelled(0), m_nSlot(-1), m_nDiggers(0), m_nCost(0),
      m_nState(0), m_nCalled(0), m_nBuilders(0), m_nBuildersCalled(0), m_nPlace(0), m_nWork(0), m_nTotal(0),
      m_nScale(0), m_nFrames(0), m_nProgress(0), m_bHolds(false), m_bUrgent(false), m_bUrgentBuilders(false),
      m_bBoardsHold(false), m_bStoneHold(false), m_nUsed(1), m_n1C4(0)
{
    memset(m_material, 0, sizeof(m_material));
    memset(m_piles, 0, sizeof(m_piles));
}

void CBuildingSiteRole::SetLevelling(int slot, int cost)
{
    if (cost < 2) {
        m_nCost = 0;
        m_nDiggers = 0;
        return;
    }
    m_nCost = cost;
    m_nSlot = slot;
    m_nDiggers = ((cost + 16) >> 5) + 1;
    if (m_nDiggers > 8)
        m_nDiggers = 8;
}

void SetGroundType(int x, int y, unsigned char type)
{
    int tile = y * g_nMapSize + x;

    gLandscape[tile].type = type;
    if ((TerrainFlags(type) & 0x10) != 0) {
        g_pTiling->Block(x, y);
        return;
    }
    g_pTiling->Unblock(x, y);
    g_pWalkFlags[tile] = (unsigned char)((g_pWalkFlags[tile] & 0xFA) | 2);
}

unsigned char *LevelRecord(int player, int slot)
{
    if (player < 0 || player >= kPlayers || slot < 0 || slot >= kLevelRecords)
        return NULL;
    return gLevelRecords[player][slot];
}

namespace {

// 0x0042CEE0: the site's ground: the building's tiles become a path
// (terrain 0x1C) where GfxEngine allows it, lose their objects and are a
// building's ground; a pole (object 0x7B) marks the farthest tile in each
// of the six directions; the piles for the material at the flag. Not yet:
// the types 0x31/0x50 (state 6) and the water lines (info +6, +0x334,
// +0x344).
void PrepareSite(CBuildingSiteRole *site, CBuilding *building)
{
    const SBuildingInfo &info = *site->m_pInfo;
    int x = (int)(building->m_nPosition & 0xFFFF), y = (int)(building->m_nPosition >> 16);

    if (building->m_nType == 0x31 || building->m_nType == 0x50) {
        S4Log("unported: the site of building type 0x%X (0x0042CEE0)", building->m_nType);
        g_pFixedLayer[y * g_nMapSize + x] = building->m_nId;
        site->m_nState = 6;
        return;
    }
    struct SFarthest {
        int distance, x, y;
    } farthest[6];
    memset(farthest, 0, sizeof(farthest));
    for (unsigned int row = 0; row < info.buildingLines.size(); ++row) {
        int ty = y - info.hotY + (int)row;

        for (int bit = 31; bit >= 0; --bit) {
            if ((info.buildingLines[row] & (1u << bit)) == 0)
                continue;
            int tx = x - info.hotX + 31 - bit, tile = ty * g_nMapSize + tx;
            if (g_pGfxEngine->CanChangeGround(tx, ty, 0x1C)) {
                SetGroundType(tx, ty, 0x1C);
                g_pGfxEngine->UpdateWorldPosition(tx, ty);
            }
            g_pFixedLayer[tile] = 0;
            g_pBlocking[tile] |= 8;
            if (tx == x && ty == y)
                continue;
            int entry = SpiralEntry(tx - x, ty - y), direction = SpiralDirection(entry);
            if (direction < 0 || direction >= 6)
                continue;
            if (farthest[direction].distance <= SpiralRing(entry)) {
                farthest[direction].distance = SpiralRing(entry);
                farthest[direction].x = tx;
                farthest[direction].y = ty;
            }
        }
    }
    for (int direction = 0; direction < 6; ++direction) {
        if (farthest[direction].distance > 0) {
            // 0x0040E8D0
            g_landscapeObjects.PlaceObject(farthest[direction].x, farthest[direction].y, 0x7B, 0, true);
            g_landscapeObjects.Reserve(farthest[direction].x, farthest[direction].y, 0x7B);
        }
    }
    g_pFixedLayer[y * g_nMapSize + x] = building->m_nId;
    int fx = x + info.flagX, fy = y + info.flagY;
    static const struct {
        int dx, good;
    } kMaterial[3] = {{1, 7}, {-1, 0x20}, {0, 0xE}};
    for (int i = 0; i < 3; ++i) {
        if (site->m_material[i * 2] == 0)
            continue;
        site->m_piles[i] = (unsigned short)AddPile(fx + kMaterial[i].dx, fy, kMaterial[i].good, 0, 5);
        // 0x0041A400
        if (site->m_piles[i] != 0)
            building->Link(site->m_piles[i]);
    }
    site->m_nState = IsMine(building->m_nType) ? 4 : 2;
    if (info.water)
        S4Log("unported: the water lines of a building site (0x0042CEE0)");
}

}  // namespace

// Not yet: the AI's event (CAIMain vtable +0x2C: 5, player, id, 0).
void CBuildingSiteRole::Init(CBuilding *building)
{
    int tribe = building->m_nOwner & 0xF;

    m_n1C4 = 0;
    m_pInfo = GetBuildingInfo(tribe, building->m_nBuildingType);
    if (m_pInfo == NULL)
        return;
    m_nBuilders = m_pInfo->builders;
    m_material[0] = m_pInfo->boards;
    m_material[1] = 0;
    m_material[2] = m_pInfo->stone;
    m_material[3] = 0;
    m_material[4] = m_pInfo->gold;
    m_material[5] = 0;
    // 0x00585FA0
    m_nFrames = (int)g_pGfxManager->GetJobFrameCount(tribe + 0x14, 0x35, 2);
    m_nTotal = (m_material[2] + m_material[4] + m_material[0]) * 200;
    m_nScale = m_nTotal != 0 ? 0x1FFFE / m_nTotal : 0;
    building->m_nFlags = (building->m_nFlags & ~0x2000000u) | 0x1001000u;
    m_nWorkers = 0;
    m_nBuilding = building->m_nId;
    PrepareSite(this, building);
    building->Schedule(0x10);
}


// The picture: the site (job direction 2), from half its work the
// building rising over it (3); +0x5C how much of it is still hidden. The
// picture's work follows the builders' by their number per update.
void CBuildingSiteRole::GetGfxInfo(CBuilding *building, SGfxObjectInfo *info)
{
    int step = m_nBuildersCalled;

    if (m_nProgress < m_nWork - step)
        m_nProgress = m_nProgress < m_nWork - step * 2 ? m_nWork : m_nProgress + step;
    int half = m_nTotal / 2;
    unsigned int hidden, parts;
    if (m_nProgress < half) {
        hidden = 0xFFFFu - (unsigned int)(m_nScale * m_nProgress);
        parts = 2;
    } else {
        hidden = 0xFFFFu - (unsigned int)((m_nProgress - half + 1) * m_nScale);
        parts = 3;
    }
    info->building = (unsigned short)(hidden > 0xFFFF ? 0 : hidden);
    g_pGfxManager->GetBuildingImage(info, building->m_nOwner & 0xF, building->m_nBuildingType, parts, NULL);
}

enum { kSettlerDigger = 2, kSettlerBuilder = 3 };

// 0x0042BD90: one more digger from the flag's sector while the levelling
// has work for more (at most m_nDiggers, one per 10 height still to dig).
void CBuildingSiteRole::CallDigger(CBuilding *building)
{
    if (m_nCost <= 0)
        return;
    CEcoSector *sector = EcoSectorAt(building->m_nFlagPosition);
    if (sector == NULL)
        return;
    if (!m_bUrgent && sector->SettlerCount(kSettlerDigger) <= sector->KeepDiggers())
        return;
    if ((m_nCalled == 0 || m_nCost / m_nCalled > 9) && m_nDiggers > m_nCalled &&
        sector->CallWorker(building, kSettlerDigger) != 0)
        ++m_nCalled;
}

// 0x0042BE60: one more builder from the flag's sector while material lies
// there and the info's builders are not all called.
void CBuildingSiteRole::CallBuilder(CBuilding *building)
{
    if (!HasMaterial())
        return;
    CEcoSector *sector = EcoSectorAt(building->m_nFlagPosition);
    if (sector == NULL)
        return;
    if (!m_bUrgentBuilders && sector->SettlerCount(kSettlerBuilder) <= sector->KeepBuilders())
        return;
    if ((m_nState > 3 || (m_nCost < 0x28 && m_nCalled != 0)) && m_nBuilders > m_nBuildersCalled &&
        sector->CallWorker(building, kSettlerBuilder) != 0)
        ++m_nBuildersCalled;
}

// 0x0042CA90: the ground is level; the record is free again, and an urgent
// site gives its diggers back to the sector (0x0042AC60: the flag's sector,
// 0x0042CEA0).
void CBuildingSiteRole::Levelled(CBuilding *building)
{
    m_nState = 4;
    if (m_nSlot != -1) {
        LevelRecordFree(building->m_nOwner >> 4, m_nSlot);
        m_nSlot = -1;
    }
    if (m_bUrgent && EcoSectorAt(building->m_nFlagPosition) != NULL)
        ReleaseHolds(0);
}

// 0x0042CDE0, 0x0042CE10, 0x0042CEA0, 0x0042CE40: the site gives back what
// it holds of the sector (+0x1C boards, +0x1D stone, +0x18 diggers, +0x1A
// builders; +0x14-+0x16 the counts) and 0x0042CDA0. Port: nothing sets
// the holds yet (the sector's urgent sites are not in).
void CBuildingSiteRole::ReleaseHolds(int)
{
    if (m_bBoardsHold || m_bStoneHold || m_bUrgent || m_bUrgentBuilders)
        S4Log("unported: an urgent building site's holds (0x0042CDE0-0x0042CEA0)");
    m_bBoardsHold = m_bStoneHold = m_bUrgent = m_bUrgentBuilders = false;
    m_bHolds = false;
}

// 0x0042BFD0: once the diggers are there (or past the levelling) each
// material pile asks the flag's sector for one more while what lies there
// and comes is below what the building still needs and 8. Not yet: the
// holds' part (+0x1B8: 0x0042CDE0, 0x0042CAE0, 0x0042CE10, 0x0042CBA0) and
// the sector's holds +0x1C/+0x1D (nothing sets them yet).
void CBuildingSiteRole::RequestMaterial(CBuilding *building)
{
    CEcoSector *sector = EcoSectorAt(building->m_nFlagPosition);

    if (sector == NULL || (m_nCalled == 0 && m_nState <= 2))
        return;
    static const int kGoods[3] = {7, 0x20, 0xE};
    for (int i = 0; i < 3; ++i) {
        CPile *pile = m_piles[i] != 0 ? static_cast<CPile *>(GetEntity(m_piles[i])) : NULL;

        if (pile == NULL)
            continue;
        // the pile's +0x28 is its count
        int there = (int)pile->m_nCount + (int)pile->m_nIncoming;
        if (there < (int)m_material[i * 2] - (int)m_material[i * 2 + 1] && there < 8)
            sector->RequestGood(building->m_nId, kGoods[i]);
    }
}

void CBuildingSiteRole::WorkerLeft(int type)
{
    if (type == kSettlerDigger)
        --m_nCalled;
    else if (type == kSettlerBuilder && m_nBuildersCalled != 0)
        --m_nBuildersCalled;
}

void CBuildingSiteRole::BuilderPlace(int &x, int &y, int &direction)
{
    CBuilding *building = static_cast<CBuilding *>(GetEntity(m_nBuilding));

    m_nPlace = (unsigned char)(m_nBuildersCalled - 1);
    const SBuildingInfo::SBuilderPlace &place = m_pInfo->builderPlaces[m_nPlace & 7];
    x = (int)(building->m_nPosition & 0xFFFF) + place.x;
    y = (int)(building->m_nPosition >> 16) + place.y;
    direction = place.direction;
    ++m_nPlace;
}

bool CBuildingSiteRole::HasMaterial() const
{
    for (int i = 0; i < 3; ++i) {
        CPile *pile = m_piles[i] != 0 ? static_cast<CPile *>(GetEntity(m_piles[i])) : NULL;

        if (pile != NULL && pile->m_nCount > pile->m_nReserved)
            return true;
    }
    return false;
}

void CBuildingSiteRole::Work(int ticks)
{
    m_nWork += ticks;
    if (m_nUsed * 200 > m_nWork)
        return;
    for (int i = 0; i < 3; ++i) {
        CPile *pile = m_piles[i] != 0 ? static_cast<CPile *>(GetEntity(m_piles[i])) : NULL;

        if (pile != NULL && pile->m_nReserved < pile->m_nCount) {
            ++m_nUsed;
            ++m_material[i * 2 + 1];
            pile->TakeGoods(1);
            return;
        }
    }
}

namespace {

// 0x00402970: nobody stands on the tile, and none of the six around it holds
// one of the entities 1-6.
bool TileFree(int x, int y)
{
    int tile = y * g_nMapSize + x;

    if (g_pMovingLayer[tile] != 0)
        return false;
    for (int entry = 1; entry <= 6; ++entry) {
        int dx = 0, dy = 0;

        NearSpiralOffset(entry, dx, dy);
        if ((unsigned int)(g_pMovingLayer[tile + dy * g_nMapSize + dx] - 1) <= 5)
            return false;
    }
    return true;
}

// The walkers keep off the tile and it is a building's.
bool CloseTile(int x, int y)
{
    int tile = y * g_nMapSize + x;

    g_pWalkFlags[tile] |= 7;
    g_pBlocking[tile] |= 2;
    return TileFree(x, y);
}

}  // namespace

// Not yet: the water lines (info +6, +0x334) and their door tile in the
// tiling's layer 1 for the types 0x3A-0x3F, 0x4C, 0x4D (0x00426340).
bool CBuildingSiteRole::TakeSite(CBuilding *building)
{
    const SBuildingInfo &info = *m_pInfo;
    int bx = (int)(building->m_nPosition & 0xFFFF), by = (int)(building->m_nPosition >> 16);
    bool busy = false;

    for (unsigned int row = 0; row < info.blockLines.size(); ++row) {
        for (int bit = 31; bit >= 0 && info.blockLines[row] != 0; --bit) {
            if ((info.blockLines[row] & (1u << bit)) != 0 && !CloseTile(bx - info.hotX - bit + 0x1F, by - info.hotY + (int)row))
                busy = true;
        }
    }
    if (info.water)
        S4Log("unported: the water lines of a building site's ground (0x0042B3C0 state 4)");
    bool military = IsMilitary(building->m_nType);
    if (military && !CloseTile(bx + info.doorX, by + info.doorY))
        return false;
    if (busy)
        return false;
    if (military)
        g_pTiling->Block(bx + info.doorX, by + info.doorY);
    m_nState = 5;
    g_pMovingLayer[by * g_nMapSize + bx] = building->m_nId;
    TakeGround(building, info);
    g_pFixedLayer[by * g_nMapSize + bx] = 0;
    return true;
}

// The objects left on the building's ground go, the piles (kind 0x10) stay.
void CBuildingSiteRole::ClearObjects(CBuilding *building)
{
    const SBuildingInfo &info = *m_pInfo;
    int bx = (int)(building->m_nPosition & 0xFFFF), by = (int)(building->m_nPosition >> 16);

    for (unsigned int row = 0; row < info.buildingLines.size(); ++row) {
        for (int bit = 31; bit >= 0 && info.buildingLines[row] != 0; --bit) {
            if ((info.buildingLines[row] & (1u << bit)) == 0)
                continue;
            int tile = (by - info.hotY + (int)row) * g_nMapSize + bx - info.hotX - bit + 0x1F;
            unsigned short id = g_pFixedLayer[tile];
            // 0x00402DB0
            IEntity *entity = id != 0 ? GetEntity(id) : NULL;
            if (entity == NULL || entity->m_nKind != 0x10)
                g_pFixedLayer[tile] = 0;
        }
    }
}

void IBuildingRole::Release(CBuilding *building)
{
    S4Log("unported: the demolish of building %u's settlers (0x00429670)", building->m_nId);
}

// 0x00429800: per good up to 8 on a pile (boards 7, stone 0x20, gold 0xE).
void IBuildingRole::DropMaterial(CBuilding *building)
{
    const SBuildingInfo *info = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);

    if (info == NULL)
        return;
    int x = (int)(building->m_nPosition & 0xFFFF), y = (int)(building->m_nPosition >> 16);
    static const unsigned char kGoods[3] = {7, 0x20, 0xE};
    const int counts[3] = {info->boards / 2, info->stone / 2, info->gold / 2};

    for (int good = 0; good < 3; ++good) {
        for (int left = counts[good]; left != 0; left -= left < 9 ? left : 8)
            AddPilesAround(x, y, kGoods[good], left < 9 ? left : 8);
    }
}

void IBuildingRole::ShowWindow(CBuilding *building, bool)
{
    S4Log("unported: the window of building %u type %u (role vtable +0x58)", building->m_nId, building->m_nType);
}

bool IBuildingRole::Demolished(CBuilding *building)
{
    S4Log("unported: after the demolish of building %u (role vtable +0x2C)", building->m_nId);
    return true;
}

namespace {

// 0x0041FE40: the building's lines are free ground again (a pile's tile
// stays blocked); the tiling unblocks them. Not yet: the water lines
// (info +0x06; 0x00420250).
void FreeGround(CBuilding *building, const SBuildingInfo &info)
{
    const int edge = g_nMapSize;
    int x = (int)(building->m_nPosition & 0xFFFF) - info.hotX, y = (int)(building->m_nPosition >> 16) - info.hotY;

    for (unsigned int row = 0; row < info.buildingLines.size(); ++row) {
        unsigned int line = info.buildingLines[row];

        for (int bit = 31; bit >= 0 && line != 0; --bit) {
            if ((line & (1u << bit)) == 0)
                continue;
            int tx = x - bit + 0x1F, ty = y + (int)row;
            int tile = ty * edge + tx;

            g_pWalkFlags[tile] = (unsigned char)((g_pWalkFlags[tile] & 2) | 0x52);
            g_pBlocking[tile] &= 0xC5;
            unsigned short id = g_pFixedLayer[tile];
            IEntity *pile = id != 0 ? GetEntity(id) : NULL;
            if (pile != NULL && pile->m_nKind == 0x10 && static_cast<CPile *>(pile)->m_nCount > 0) {
                g_pWalkFlags[tile] |= 7;
                g_pBlocking[tile] |= 2;
            }
            g_pTiling->Unblock(tx, ty);
        }
    }
    if (info.water)
        S4Log("unported: a demolished building's water lines (0x0041FE40)");
}

}  // namespace

namespace {

// 0x00428250: player has at least count occupied military buildings
// (types 0x2E, 0x2F, 0x30, 0x32, 0x33, table 0x005C4890, on the map).
bool HasMilitaryBuildings(int player, int count)
{
    static const int kTypes[] = {0x2E, 0x2F, 0x30, 0x32, 0x33};

    if (count < 1)
        return true;
    int found = 0;
    for (size_t i = 0; i < sizeof(kTypes) / sizeof(kTypes[0]); ++i)
        for (unsigned int id = FirstBuilding(player, kTypes[i]); id != 0; id = GetEntity(id)->m_nSectorNext) {
            CBuilding *building = static_cast<CBuilding *>(GetEntity(id));
            if ((building->m_nFlags & 0x2000000) != 0 && building->m_pRole != NULL &&
                building->m_pRole->Inhabited() && ++found >= count)
                return true;
        }
    return false;
}

}  // namespace

// 0x0041F960
void CBuilding::AskDemolish()
{
    static SDemolishQuestion question;  // 0x007940E0

    if (m_pRole == NULL || !m_pRole->MayDemolish(this))
        return;
    question.kind = kDemolishQuestionKind;
    question.lastMilitary = 0;
    if ((m_nType == 0x2E || m_nType == 0x2F || m_nType == 0x30 || m_nType == 0x32 || m_nType == 0x33) &&
        (m_nFlags & 0x2000000) != 0 && m_pRole->Inhabited() && !HasMilitaryBuildings(m_nOwner >> 4, 2))
        question.lastMilitary = 1;
    if (g_pEventEngine != NULL) {
        CEvn_Event event(0x25A, 0, (unsigned int)&question, 0);

        g_pEventEngine->SendAMessage(event);
    }
}

// Not yet: the dust's effect (the GUI's +0x24 vtable +0x10, 0x3E/3 for a
// small building, 0x3C/2 else), the eco sector's needs of the building
// (0x0049C8A0, "CleanUpBuildingNeed"), the AI's event 4.
void CBuilding::Demolish()
{
    unsigned int tile = (m_nPosition >> 16) * (unsigned int)g_nMapSize + (m_nPosition & 0xFFFF);
    unsigned short at = g_pMovingLayer[tile];
    IEntity *entity = at != 0 ? GetEntity(at) : NULL;
    const SBuildingInfo *info = GetBuildingInfo(m_nOwner & 0xF, m_nBuildingType);

    // 0x00402D90
    if (entity != NULL && entity->m_nKind == 8)
        g_pMovingLayer[tile] = 0;
    m_pRole->Release(this);
    if (info != NULL)
        FreeGround(this, *info);
    m_pRole->DropMaterial(this);
    KillEntity(m_nId);
    m_pRole->Demolished(this);
}

// The site is done: its piles go, its builders get event 9 and the building
// takes the role of its type. This role is deleted on the way.
void CBuildingSiteRole::Ready(CBuilding *building)
{
    BBSupportTracePrintF(0, "Building nr %u ready", building->m_nId);
    if (EcoSectorAt(building->m_nFlagPosition) == NULL)
        return;
    ReleaseHolds(0);
    for (int i = 0; i < 3; ++i) {
        if (m_piles[i] != 0) {
            building->Unlink(m_piles[i]);
            RemovePile(m_piles[i]);
        }
    }
    SEntityEvent event;
    event.event = 9;
    event.type = 0;
    event.data[0] = 0;
    event.data[1] = 0;
    event.data[2] = 0;
    building->Broadcast(event);
    building->UnlinkAll();
    building->m_nFlags = (building->m_nFlags & ~0x1000000u) | 0x2000000u;
    building->Finish();
}

// 0x0042B3C0. Not yet: the selected site's window (vtable +0x58 with flag
// 0x200), the types 0x31/0x50 (states 6-8).
void CBuildingSiteRole::LogicUpdate(CBuilding *building)
{
    building->Schedule(0xF);
    if ((building->m_nFlags & 0x1000) == 0)
        return;
    if (building->m_nType != 0x31 && building->m_nType != 0x50 && EcoSectorAt(building->m_nFlagPosition) == NULL)
        return;
    switch (m_nState) {
    case 2:
        if (m_nCost < 1) {
            Levelled(building);
            return;
        }
        CallDigger(building);
        if (m_nCalled != 0 && m_nCost / m_nCalled < 0x19)
            m_nState = 3;
        break;
    case 3:
        if (m_nCost < 1) {
            Levelled(building);
            return;
        }
        CallDigger(building);
        RequestMaterial(building);
        break;
    case 4:
        RequestMaterial(building);
        TakeSite(building);
        break;
    case 5:
        CallBuilder(building);
        RequestMaterial(building);
        if (m_nTotal <= m_nWork) {
            ClearObjects(building);
            Ready(building);
            return;
        }
        break;
    default: {
        static bool reported;
        if (!reported) {
            reported = true;
            S4Log("unported: the building site's state %d (0x0042B3C0)", m_nState);
        }
        break;
    }
    }
}

// Not yet: the statistics (0x004B92C0, 0x004B9420), the AI's event 6, the
// local player's message 0x1FD for type 0x22.
void CBuilding::Finish()
{
    int player = m_nOwner >> 4;

    CountBuilding(player, m_nType, 0, -1);
    CountBuilding(player, m_nType, 1, 1);
    IBuildingRole *role = MakeBuildingRole(GetBuildingInfo(m_nOwner & 0xF, m_nBuildingType), m_nBuildingType, false);
    if (role != m_pRole) {
        delete m_pRole;
        m_pRole = role;
    }
    if (m_pRole != NULL)
        m_pRole->Init(this);
    m_nFlags |= 0x10000;
    if (m_nBuildingType == 0x22 && player == g_nLocalPlayer)
        S4Log("unported: the message 0x1FD for a finished building type 0x22 (0x0041F3D0)");
}

// CStorageRole

namespace {

CPile *PileOf(unsigned short id)
{
    IEntity *entity = id != 0 ? GetEntity(id) : NULL;

    return entity != NULL && entity->m_nKind == 0x10 ? static_cast<CPile *>(entity) : NULL;
}

}  // namespace

// 0x0043A150. Not yet: the window shown again when the building is the
// selection (+0x58 with flag 0x200).
void CStorageRole::Init(CBuilding *building)
{
    CWorkBuildingRole::Init(building);
    // 0x004202D0, 0x0043AED0
    CEcoSector *sector = EcoSectorAt(building->m_nFlagPosition);

    if (sector == NULL)
        return;
    for (size_t i = 0; i < m_tradePiles.size(); ++i) {
        const CPile *pile = PileOf(m_tradePiles[i]);

        if (pile == NULL)
            continue;
        if (pile->TradeState() == 0)
            sector->AddFreeStoragePile(building->m_nId, m_tradePiles[i]);
        else if (pile->TradeState() == 1 || pile->TradeState() == 2)
            sector->AddStoragePile(building->m_nId, m_tradePiles[i], pile->m_nGood);
    }
    for (int good = 1; good < 0x2B; ++good)
        if (m_store[good] != 0)
            sector->AddStorageGood(building->m_nId, good);
}

// 0x0043A6F0
int CStorageRole::InputPile(int good)
{
    if (good < 0 || good >= 0x2B)
        return 0;
    for (size_t i = 0; i < m_tradePiles.size(); ++i) {
        const CPile *pile = PileOf(m_tradePiles[i]);

        if (pile != NULL && pile->m_nGood == good && pile->m_nCount < 8 && (int)pile->m_nIncoming < 8 - pile->m_nCount)
            return m_tradePiles[i];
    }
    return 0;
}

// 0x0043ADA0
int CStorageRole::EmptyPile() const
{
    for (size_t i = 0; i < m_tradePiles.size(); ++i) {
        const CPile *pile = PileOf(m_tradePiles[i]);

        if (pile != NULL && pile->TradeState() == 0)
            return m_tradePiles[i];
    }
    return 0;
}

// 0x0043AD30
void CStorageRole::AssignPile(int good, unsigned short id)
{
    CPile *pile = PileOf(id);

    if (pile == NULL)
        return;
    pile->SetTradeState(2);
    pile->m_nGood = (unsigned char)good;
}

// 0x0043A7A0. Off: out of the sector's list, and the piles of the good that
// are empty (0x0043AC20, 0x0043B120) have no good again; on: into the list
// when the building works (flag 0x1000). Not yet: the events to the
// carriers on their way (0x0041A790).
void CStorageRole::SetStore(CBuilding *building, int good, bool on)
{
    if (good <= 0 || good >= 0x2B)
        return;
    CEcoSector *sector = EcoSectorAt(building->m_nFlagPosition);

    if (!on) {
        if (sector != NULL)
            sector->RemoveStorageGood(building->m_nId, good);
        for (size_t i = 0; i < m_tradePiles.size(); ++i) {
            CPile *pile = PileOf(m_tradePiles[i]);

            if (pile == NULL || pile->m_nGood != good)
                continue;
            if (pile->m_nIncoming != 0 || pile->m_nReserved != 0)
                S4Log("unported: the carriers of storage pile %u when its good is taken back (0x0041A790)",
                      m_tradePiles[i]);
            if (pile->m_nCount == 0) {
                if (sector != NULL) {
                    sector->RemoveStoragePile(building->m_nId, m_tradePiles[i], good);
                    sector->AddFreeStoragePile(building->m_nId, m_tradePiles[i]);
                }
                pile->m_nGood = 0;
                pile->SetTradeState(0);
            }
        }
    } else if ((building->m_nFlags & 0x1000) != 0 && sector != NULL) {
        sector->AddStorageGood(building->m_nId, good);
    }
    m_store[good] = on ? 1 : 0;
    if ((int)(building->m_nOwner >> 4) == g_nLocalPlayer && (building->m_nFlags & 0x200) != 0)
        ShowBar(true);
}

// 0x0043A630
void CStorageRole::ShowBar(bool refresh)
{
    static SStorageBar bar;            // 0x00794074

    bar.kind = kStorageBarKind;
    for (int good = 0; good < 0x2B; ++good) {
        bar.goods[good][0] = (unsigned char)good;
        bar.goods[good][1] = m_store[good];
    }
    SendWindow(refresh ? 0x25E : 0x25F, &bar);
}

// 0x0043A480
void CStorageRole::ShowWindow(CBuilding *building, bool refresh)
{
    static SStorageWindow window;      // 0x00794598

    window.kind = kStorageWindowKind;
    window.tribe = building->m_nOwner & 0xF;
    window.type = (unsigned char)building->m_nType;
    window.stop = 1;
    window.working = (building->m_nFlags >> 12) & 1;
    window.unknown0D = 0;
    window.sites = (unsigned char)BuildingAmount(building->m_nOwner >> 4, building->m_nType, 0);
    window.finished = (unsigned char)BuildingAmount(building->m_nOwner >> 4, building->m_nType, 1);
    window.unknown0A = 0;
    window.unknown11 = 0;
    for (size_t i = 0; i < m_tradePiles.size() && i < kStorageWindowPiles; ++i) {
        const CPile *pile = PileOf(m_tradePiles[i]);

        window.piles[i][0] = pile != NULL && pile->m_nCount != 0 ? pile->m_nGood : 0;
        window.piles[i][1] = pile != NULL ? pile->m_nCount : 0;
    }
    SendWindow(refresh ? 0x25C : 0x25A, &window);
}

// 0x00443370
void CWorkshopRole::SetOrder(int type, int amount)
{
    // the slots of the types (0x00629408 {type, slot}, until type 0)
    if (type < 1 || type > 5)
        return;
    unsigned char &order = m_orders[type - 1];

    if (amount == 0) {
        order = 0;
        return;
    }
    if (amount == 100 || order > 99) {
        order = 100;
        return;
    }
    amount += order;
    if (amount < 0)
        order = 0;
    else if (amount > 99)
        order = 99;
    else
        order = (unsigned char)amount;
}

// 0x00443400
bool CWorkshopRole::NextOrder()
{
    unsigned int slot = m_nSlot % 5;

    for (int i = 0; i < 5; ++i) {
        if (m_orders[slot] != 0) {
            // 0x00629460: the slots' types
            m_nVehicleType = (unsigned char)(slot + 1);
            m_nSlot = (unsigned char)((slot + 1) % 5);
            return true;
        }
        if (++slot > 4)
            slot = 0;
    }
    m_nVehicleType = 0;
    return false;
}

// 0x004434B0
void CWorkshopRole::VehiclePlace(CBuilding *building, int &x, int &y) const
{
    const SBuildingInfo *info = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);

    x = info->workingX + (int)(building->m_nPosition & 0xFFFF);
    y = info->workingY + (int)(building->m_nPosition >> 16);
}

// 0x004434F0
int CWorkshopRole::VehicleDirection(int type)
{
    switch (type) {
    case 0x3A:
        return 4;
    case 0x3B:
    case 0x3E:
        return -1;
    case 0x3C:
        return 5;
    case 0x3D:
        return 1;
    case 0x4C:
        return 0;
    case 0x4D:
        return 3;
    default:
        return 2;
    }
}

// 0x00443110
void CWorkshopRole::LogicUpdate(CBuilding *building)
{
    if ((building->m_nFlags & 0x200) != 0)
        ShowWindow(building, true);
    if (m_nState != 3) {
        CWorkBuildingRole::LogicUpdate(building);
        return;
    }
    if (m_bInhabited && (building->m_nFlags & 0x1000) != 0) {
        if (m_nVehicle == 0) {
            int x, y;

            VehiclePlace(building, x, y);
            // 0x00443460: the type is 1-5 and the place is free
            if (NextOrder() && CanPlaceVehicle(x, y, m_nVehicleType)) {
                m_nVehicle = (unsigned short)AddVehicle(x, y, building->m_nOwner >> 4, m_nVehicleType,
                                                       VehicleDirection(building->m_nBuildingType), true);
                if (m_nVehicle != 0) {
                    SetOrder(m_nVehicleType, -1);
                    // Port: the open bar's numbers again (the original's
                    // panel 0x00A32A28 refreshes it itself).
                    if ((building->m_nFlags & 0x200) != 0)
                        ShowBar(building, true);
                }
            }
        } else {
            const SBuildingInfo *info = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);
            CVehicle *vehicle = static_cast<CVehicle *>(GetEntity(m_nVehicle));

            for (int i = 0; i < info->pileCount && i < 10; ++i) {
                int good = info->piles[i].good;

                if (!vehicle->NeedsGood(good))
                    continue;
                CPile *pile = static_cast<CPile *>(GetEntity((unsigned int)InputPile(good)));

                if (pile == NULL || pile->m_nReserved >= pile->m_nCount)
                    continue;
                SEntityEvent event;

                event.event = 4;
                event.type = 0;
                event.data[0] = 0;
                event.data[1] = i < (int)info->jobs.size() ? info->jobs[i] : 0;
                event.data[2] = m_nVehicle;
                GetEntity(m_nWorker)->SetEvent(event);
                MarkInputs(true);
                return;
            }
            if (!vehicle->UnderConstruction())
                m_nVehicle = 0;
        }
    }
    building->Schedule(0x1F);
}

// 0x00442F40. Not yet: the AI's event 7 without orders (0x004435D0).
bool CWorkshopRole::Enter(CBuilding *building, int id)
{
    IEntity *vehicle = m_nVehicle != 0 ? GetEntity(m_nVehicle) : NULL;

    if (vehicle != NULL && (vehicle->m_nKind == 4 || vehicle->m_nKind == 2) && (vehicle->m_nFlags & 0x1000000) == 0) {
        m_nVehicle = 0;
        m_nVehicleType = 0;
    }
    bool result = CWorkBuildingRole::Enter(building, id);
    MarkInputs(false);
    return result;
}

namespace {

// 0x0046A990: a vehicle's construction in percent, 0-100 (x87: the float
// (built + total) / 100, 1 when 0; 100 - (total - built) / it, truncated).
int VehicleProgress(const CVehicle *vehicle)
{
    float scale = (float)((int)vehicle->m_nBuilt + (int)vehicle->m_nTotal) * 0.00999999978f;

    if (scale == 0.0f)
        scale = 1.0f;
    double left = (double)((int)vehicle->m_nTotal - (int)vehicle->m_nBuilt) / (double)scale;
    int progress = (int)X87Chop(100.0 - left);

    return progress > 100 ? 100 : progress < 0 ? 0 : progress;
}

}  // namespace

// 0x00443BA0
void CWorkshopRole::ShowWindow(CBuilding *building, bool refresh)
{
    static SWorkshopWindow window;     // 0x00794698
    const SBuildingInfo *info = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);

    memset(&window, 0, sizeof(window));
    window.kind = kWorkshopWindowKind;
    window.tribe = building->m_nOwner & 0xF;
    window.type = (unsigned char)building->m_nType;
    window.stop = 1;
    window.working = (building->m_nFlags >> 12) & 1;
    window.sites = (unsigned char)BuildingAmount(building->m_nOwner >> 4, building->m_nType, 0);
    window.finished = (unsigned char)BuildingAmount(building->m_nOwner >> 4, building->m_nType, 1);
    window.inhabited = m_bInhabited;
    if (m_bInhabited)
        window.inhabitant = info->inhabitant;
    for (size_t i = 0; i < m_inputs.size() && i < kWorkshopWindowPiles; ++i) {
        const CPile *pile = static_cast<const CPile *>(GetEntity(m_inputs[i]));

        window.piles[i][1] = pile != NULL ? pile->m_nCount : 0;
        window.piles[i][0] = pile != NULL ? pile->m_nGood : 0;
    }
    if (m_nVehicle != 0 && m_nVehicle <= HighestEntityId()) {
        const IEntity *vehicle = GetEntity(m_nVehicle);

        if (vehicle != NULL && (vehicle->m_nKind == 4 || vehicle->m_nKind == 2))
            window.progress = VehicleProgress(static_cast<const CVehicle *>(vehicle));
        window.vehicle = m_nVehicleType;
    }
    SendWindow(refresh ? 0x25C : 0x25A, &window);
}

// 0x00443A40: the types of the vehicle hall (0x0062944C: war machine,
// cart) or of a shipyard (0x00629438: war ship, ferry, transport ship).
void CWorkshopRole::ShowBar(CBuilding *building, bool refresh)
{
    static SVehicleBar bar;            // 0x007945C0
    static const unsigned char kHall[3] = {kVehicleWarMachine, kVehicleCart, 0};
    static const unsigned char kShipyard[3] = {kVehicleWarShip, kVehicleFerry, kVehicleTransportShip};
    const unsigned char *types = building->m_nType == 0x17 ? kHall : kShipyard;
    int tribe = PlayerTribe(g_nLocalPlayer);

    for (int i = 0; i < 3; ++i) {
        int type = types[i];

        bar.entries[i].type = (unsigned char)type;
        bar.entries[i].order = type != 0 ? m_orders[type - 1] : 0;
        const SVehicleInfo *info = GetVehicleInfo(tribe, type);

        bar.entries[i].boards = info != NULL ? (unsigned char)info->boards : 0;
        bar.entries[i].ironbars = info != NULL ? (unsigned char)info->ironbars : 0;
    }
    bar.kind = kVehicleBarKind;
    SendWindow(refresh ? 0x25E : 0x25F, &bar);
}
