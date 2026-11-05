// S4_Main.exe: CBuilding, CMilitaryBuildingRole and the map's buildings
// (Building.h; file names inferred).

#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "s4_trace.h"
#include "ExeData.h"
#include "GfxManager.h"
#include "MapObjects/Building/Building.h"
#include "Economy/EcoSector.h"
#include "Pathing/TilesAndLinks.h"
#include "MapObjects/Pile/Pile.h"
#include "MapObjects/DecoObject.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Settler/SettlerRole.h"
#include "MapObjects/Settler/TowerRoles.h"
#include "Pathing/Tiling.h"
#include "BaseLib/FileEx.h"
#include "BB_Support/BBSupport.h"

extern CGfxManager *g_pGfxManager;

namespace {

enum { kTribes = 5, kTypes = 0x53, kMilitary = 10, kCastle = 15, kEyeCatcher = 0x13 };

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
    TagLines(from, to, "buildingPosLines", info.buildingLines);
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
// counts its sight). Not yet: 0x00429A30, the role's building info
// (0x0068CFB0) and 0x0042A210.
void RoleInit(CBuilding *building)
{
    building->m_nFlags = (building->m_nFlags & ~0x1000000u) | 0x2000000u;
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
    g_pMovingLayer[y * g_nMapSize + x] = (unsigned short)id;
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
    if (entity->m_nKind == 1)
        static_cast<CSettler *>(entity)->m_pRole->SetSlot(0, m_nId);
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
    : m_bFlag(false), m_nDoor(0), m_nInhabitant(0), m_pInfo(NULL)
{
    memset(m_patches, 0, sizeof(m_patches));
    memset(m_soldiers, 0, sizeof(m_soldiers));
}

// 0x00432270, the part the port has: the PERMANENT patches, the door
// (0x00433CF0) and the first update. Not yet: the sight (tiling +0x14 at
// the door's tile), the door's state (+0x94, +0x98, +0x150).
void CMilitaryBuildingRole::Init(CBuilding *building)
{
    m_bFlag = false;
    RoleInit(building);
    building->m_nFlags = (building->m_nFlags & ~3u) | 0x203000C;
    int x = (int)(building->m_nDoorPosition & 0xFFFF), y = (int)(building->m_nDoorPosition >> 16);

    m_pInfo = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);
    if (m_pInfo != NULL) {
        for (int i = 0; i < m_pInfo->patchCount; ++i) {
            const SBuildingInfo::SPatch &patch = m_pInfo->patches[i];
            if (patch.slot >= 0 && patch.slot < 10 && patch.job > 0)
                m_patches[patch.slot][0] = (unsigned int)patch.job;
        }
    }
    if (x < g_nMapSize && y < g_nMapSize) {
        m_nDoor = (unsigned short)AddDoor(x, y, building->m_nOwner >> 4);
        CSettler *door = static_cast<CSettler *>(GetEntity(m_nDoor));
        if (door != NULL) {
            door->m_pRole->SetHome(building->m_nId);
            door->m_nFlags |= 0x10000;
        }
    }
    building->Schedule(0x10);
}

// 0x00432C00. A building at full health draws nothing here.
void CMilitaryBuildingRole::LogicUpdate(CBuilding *building)
{
    building->Schedule(0xF);
}

namespace {

// 0x00432430, the first soldier in (an own one): the flag goes up and the
// building claims its territory; while the map's buildings load only the
// land the map gave its player is marked. Not yet: a building taken by
// another player's soldier (its events, 0x00476030, 0x004282D0,
// 0x0041F570), the messages and 0x00433CF0; a Dark Tribe soldier (the
// original removes it) is let in.
void Occupy(CMilitaryBuildingRole *role, CBuilding *building)
{
    int x = (int)(building->m_nPosition & 0xFFFF), y = (int)(building->m_nPosition >> 16);

    role->m_bFlag = true;
    if (gLoading)
        MarkTerritory(x, y, building->m_nType, building->m_nOwner >> 4);
    else
        UpdateTerritory(x, y);
}

}  // namespace

// 0x00432790, a soldier taking its place: class 2 the first free ground
// place, class 3 the first free top one (0x004329F0). The first top place
// is the role's kind 1, the others kind 2 (info +0xDF, the port takes it
// as the first).
bool CMilitaryBuildingRole::Enter(CBuilding *building, int id)
{
    CSettler *settler = static_cast<CSettler *>(GetEntity((unsigned int)id));

    if (settler == NULL || m_pInfo == NULL)
        return false;
    if (!m_bFlag)
        Occupy(this, building);
    CTowerSoldierRole *role = new CTowerSoldierRole;
    settler->ReplaceRole(role);
    role->SetHome(building->m_nId);
    BlockListRemove(settler);
    settler->m_nPosition = building->m_nPosition;
    settler->AssignJob();
    settler->m_nFlags &= 0xFFFCFFDF;
    int settlerClass = settler->m_nFlags & 0xF;
    if (settlerClass != 2 && settlerClass != 3)
        return true;
    int firstTop = -1;
    for (int i = 0; i < m_pInfo->placeCount && i < 8; ++i) {
        const SBuildingInfo::SPlace &place = m_pInfo->places[i];
        if (place.top && firstTop < 0)
            firstTop = i;
        if (place.top != (settlerClass == 3) || m_soldiers[i] != 0)
            continue;
        m_soldiers[i] = (unsigned short)id;
        settler->m_fInsideX = (float)place.x;
        settler->m_fInsideY = (float)place.y;
        settler->m_nDirection = place.direction;
        role->SetPlace(i, !place.top ? 0 : i != firstTop ? 2 : 1, place.direction);
        break;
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
// and the building waits for him without an update. Not yet: the hunter's
// animal (0x0051CC30, type 7), the selected flag (+0x58).
void CWorkBuildingRole::UpdateGather(CBuilding *building)
{
    m_nTarget = 0;
    m_nTargetPosition = 0;
    if (m_bInhabited && (building->m_nFlags & 0x1000) != 0 && !m_outputs.empty() &&
        static_cast<CPile *>(GetEntity(m_outputs[0]))->m_nCount < 8 && building->m_nBuildingType != 7)
        Search(building, 0);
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
// with its value, < 0 a place, 0 nothing. Not yet: all but the grain and
// the water.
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

// 0x00429520
bool CWorkBuildingRole::RequestInhabitant(CBuilding *building)
{
    if (m_nWorker != 0)
        return true;
    CEcoSector *sector = EcoSectorAt(building->m_nFlagPosition);

    if (sector == NULL)
        return false;
    const SBuildingInfo *info = GetBuildingInfo(building->m_nOwner & 0xF, building->m_nBuildingType);

    m_nWorker = (unsigned short)sector->RequestWorker(building, info->inhabitant);
    if (m_nWorker != 0)
        return true;
    building->Schedule(0x1F);
    return false;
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

// 0x00424750 for a new finished building (the original's last argument:
// from a save, 0 here). Not yet: the Manakopter hall (type 0x50).
int AddBuilding(int x, int y, int player, int type)
{
    if (gBuildings >= 4000)
        return 0;
    ++gBuildings;
    int tribe = PlayerTribe(player);
    const SBuildingInfo *info = GetBuildingInfo(tribe, type);
    IBuildingRole *role = NULL;
    // 0x00424AF0
    if (info != NULL && info->kind == kMilitary) {
        role = new CMilitaryBuildingRole();
    } else if (info != NULL && info->kind == kCastle) {
        role = new CCastleRole();
    } else if (info != NULL && (HasPiles(info->kind) || HasUpdate(info->kind))) {
        role = new CWorkBuildingRole(info->kind);
    } else if (info != NULL) {
        // Port: the roles not reconstructed yet draw as the eye catcher
        // (the picture and its PERMANENT patches).
        role = new CEyeCatcherRole();
        if (info->kind != kEyeCatcher && (gRoleReported & (1u << (info->kind & 31))) == 0) {
            gRoleReported |= 1u << (info->kind & 31);
            S4Log("unported: building role %d (type 0x%X) drawn as an eye catcher (0x00424AF0)", info->kind, type);
        }
    }
    int id = GetFreeSlot();
    if (id <= 0) {
        delete role;
        return 0;
    }
    CBuilding *building = new CBuilding(x, y, type, player, id, role);
    if (info != NULL)
        TakeGround(building, *info);
    building->m_nFlags |= 0x10000;
    return id;
}

namespace {

// 0x00426C20: a soldier of kind (settler type kind + 0x1D) into the
// building: made on the first free tile around the flag, it goes in at
// once.
void AddSoldier(int buildingId, int kind)
{
    CBuilding *building = static_cast<CBuilding *>(GetEntity((unsigned int)buildingId));

    if (building == NULL || building->m_pRole == NULL)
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
        settler->m_nFlags &= ~0x2000u;
        UnregisterLogicUpdate(settler->m_nUpdateSlot, (unsigned int)id);
        g_pMovingLayer[tile] = 0;
        settler->m_nFlags |= 0x8000;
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
