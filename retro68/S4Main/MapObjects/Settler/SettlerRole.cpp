// S4_Main.exe: ISettlerRole (SettlerRole.h; file name inferred) and the
// role kinds of SettlerValues.xml.

#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "BaseLib/FileEx.h"
#include "BB_Support/BBSupport.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Settler/SettlerRole.h"
#include "MapObjects/Vehicle/Vehicle.h"
#include "MapObjects/Building/Building.h"
#include "Economy/EcoSector.h"
#include "Pathing/Tiling.h"
#include "Pathing/Walking.h"

namespace {

enum { kTribes = 5, kTypes = 0x46, kAnimLists = 12 };

signed char gRoleKind[kTribes][kTypes];
unsigned char gTool[kTribes][kTypes];
// <other>: the plant the type sows (the byte at 0x0072E14E; the names
// registered at 0x00493C89...), 0xFF none.
unsigned char gPlant[kTribes][kTypes];
struct SPlantName {
    const char *name;
    unsigned char kind;
};
// SUNFLOWER's 5 comes from a register there (inferred from 0x0040EE20's
// cases).
const SPlantName kPlantNames[] = {
    {"CDecoObjMgr::VINE", 0}, {"CDecoObjMgr::AGAVE", 1}, {"CDecoObjMgr::TREE", 2}, {"CDecoObjMgr::GRAIN", 3},
    {"CDecoObjMgr::MUSHROOM", 4}, {"CDecoObjMgr::SUNFLOWER", 5}, {"CDecoObjMgr::HIVE", 6},
};
unsigned short gAnimList[kTribes][kTypes][kAnimLists];
// The <searchType>s (the search object at 0x0072E154: entries of 8 bytes
// {function, type, x, y} from 0x00456AFD's loop).
struct SSearch {
    unsigned char count;
    unsigned char type[2];
};
SSearch gSearch[kTribes][kTypes];

// The search names (registered at 0x00492EA7...; GRAIN 2/3,
// TREE_SEED_POS_MAYA 7 and COAL 20 come from registers there, their values
// follow from the gaps and the table 0x00629228).
struct SSearchName {
    const char *name;
    int type;
};
const SSearchName kSearchNames[] = {
    {"SEARCH_NO_SEARCH", 0}, {"SEARCH_FISH", 1}, {"SEARCH_GRAIN_SEED_POS", 2}, {"SEARCH_GRAIN", 3},
    {"SEARCH_AGAVE_SEED_POS", 4}, {"SEARCH_AGAVE", 5}, {"SEARCH_TREE_SEED_POS", 6},
    {"SEARCH_TREE_SEED_POS_MAYA", 7}, {"SEARCH_TREE", 8}, {"SEARCH_VINE_SEED_POS", 9}, {"SEARCH_VINE", 10},
    {"SEARCH_BEEHIVE_SEED_POS", 11}, {"SEARCH_BEEHIVE", 12}, {"SEARCH_MUSHROOM_SEED_POS", 13},
    {"SEARCH_MUSHROOM", 14}, {"SEARCH_STONE", 15}, {"SEARCH_VENISON", 16}, {"SEARCH_WATER", 17},
    {"SEARCH_GOLD", 18}, {"SEARCH_IRON", 19}, {"SEARCH_COAL", 20}, {"SEARCH_GRANITE", 21},
    {"SEARCH_SULFUR", 22}, {"SEARCH_DARK_LAND", 23}, {"SEARCH_GREEN_LAND", 24},
    {"SEARCH_SUNFLOWER_SEED_POS", 25}, {"SEARCH_SUNFLOWER", 26},
};

int SearchByName(const char *name, size_t length)
{
    for (size_t i = 0; i < sizeof(kSearchNames) / sizeof(kSearchNames[0]); ++i) {
        if (strlen(kSearchNames[i].name) == length && memcmp(kSearchNames[i].name, name, length) == 0)
            return kSearchNames[i].type;
    }
    return 0;
}

// The role names SettlerValues.xml uses and their kinds (0x00493E00; the
// values of DIGGER_ROLE, BUILDER_ROLE and SOLDIER_ROLE are in registers
// there, these follow from the order and from 0x00455E70's cases).
struct SRoleName {
    const char *name;
    int kind;
};
const SRoleName kRoleNames[] = {
    {"CARRIER_ROLE", kRoleCarrier}, {"DIGGER_ROLE", kRoleDigger}, {"BUILDER_ROLE", kRoleBuilder},
    {"HOUSE_WORKER_ROLE", kRoleHouseWorker}, {"FREE_WORKER_ROLE", kRoleFreeWorker}, {"PLANTER_ROLE", 6}, {"SOLDIER_ROLE", kRoleSoldier}, {"HUNTER_ROLE", kRoleHunter},
    {"PRIEST_ROLE", 9}, {"SABOTEUR_ROLE", 0xA}, {"PIONEER_ROLE", 0xB}, {"GEOLOGIST_ROLE", kRoleGeologist},
    {"GARDENER_ROLE", 0xD}, {"DARK_GARDENER_ROLE", 0xE}, {"MUSHROOMFARMER_ROLE", 0xF},
    {"SHAMAN_ROLE", 0x10}, {"SLAVE_ROLE", 0x11}, {"FLEE_ROLE", 0x12}, {"THIEF_ROLE", 0x13},
    {"DONKEY_ROLE", 0x14}, {"DOOR_ROLE", 0x15}, {"TOWER_SOLDIER_ROLE", 0x16},
    {"SQUAD_LEADER_ROLE", kRoleSquadLeader},
};

int RoleKindByName(const char *name, size_t length)
{
    for (size_t i = 0; i < sizeof(kRoleNames) / sizeof(kRoleNames[0]); ++i) {
        if (strlen(kRoleNames[i].name) == length && memcmp(kRoleNames[i].name, name, length) == 0)
            return kRoleNames[i].kind;
    }
    return -1;
}

}  // namespace

int SettlerRoleKind(int tribe, int type)
{
    if (tribe < 0 || tribe >= kTribes || type < 0 || type >= kTypes)
        return -1;
    return gRoleKind[tribe][type];
}

// Port: <race id = "RACE_..."> blocks of <settler id="SETTLER_..."> with
// their <role>. Not yet: the other values
// (animation lists, armor, damage, health, search, speed, tool).
void LoadSettlerValues()
{
    static const char *const kRaces[kTribes] = {"RACE_ROMAN", "RACE_VIKING", "RACE_MAYA", "RACE_DARK",
                                                "RACE_TROJAN"};
    memset(gRoleKind, -1, sizeof(gRoleKind));
    memset(gTool, 0, sizeof(gTool));
    memset(gPlant, 0xFF, sizeof(gPlant));
    memset(gAnimList, 0, sizeof(gAnimList));
    memset(gSearch, 0, sizeof(gSearch));
    unsigned int size;
    unsigned char *data = FileExLoad("GameData\\SettlerValues.xml", &size);
    if (data == NULL) {
        BBSupportTracePrintF(3, "SettlerValues.xml not found");
        return;
    }
    char *text = new char[size + 1];
    memcpy(text, data, size);
    text[size] = 0;
    delete[] data;
    int known = 0, tribe = -1;
    static const char kRace[] = "<race id", kSettler[] = "<settler id=\"", kRole[] = "<role>", kTool[] = "<tool>";
    for (const char *at = text; (at = strchr(at, '<')) != NULL; ++at) {
        if (strncmp(at, kRace, sizeof(kRace) - 1) == 0) {
            const char *quote = strchr(at, '"');
            tribe = -1;
            for (int i = 0; quote != NULL && i < kTribes; ++i) {
                if (strncmp(quote + 1, kRaces[i], strlen(kRaces[i])) == 0 && quote[1 + strlen(kRaces[i])] == '"')
                    tribe = i;
            }
        } else if (strncmp(at, kSettler, sizeof(kSettler) - 1) == 0 && tribe >= 0) {
            const char *name = at + sizeof(kSettler) - 1, *nameEnd = strchr(name, '"');
            const char *end = strstr(at, "</settler>");
            const char *role = strstr(at, kRole);
            if (nameEnd == NULL || end == NULL)
                break;
            int type = GetSettlerType(name, (size_t)(nameEnd - name));
            if (role != NULL && role < end && type > 0 && type < kTypes) {
                role += sizeof(kRole) - 1;
                const char *roleEnd = strchr(role, '<');
                int kind = roleEnd != NULL ? RoleKindByName(role, (size_t)(roleEnd - role)) : -1;
                gRoleKind[tribe][type] = (signed char)kind;
                if (kind >= 0)
                    ++known;
            }
            const char *tool = strstr(at, kTool);
            if (tool != NULL && tool < end && type > 0 && type < kTypes) {
                tool += sizeof(kTool) - 1;
                const char *toolEnd = strchr(tool, '<');
                if (toolEnd != NULL)
                    gTool[tribe][type] = (unsigned char)GetDefine(tool, (size_t)(toolEnd - tool));
            }
            static const char kOther[] = "<other>";
            const char *other = strstr(at, kOther);
            if (other != NULL && other < end && type > 0 && type < kTypes) {
                other += sizeof(kOther) - 1;
                const char *otherEnd = strchr(other, '<');
                for (size_t i = 0; otherEnd != NULL && i < sizeof(kPlantNames) / sizeof(kPlantNames[0]); ++i) {
                    if (strlen(kPlantNames[i].name) == (size_t)(otherEnd - other) &&
                        memcmp(kPlantNames[i].name, other, (size_t)(otherEnd - other)) == 0)
                        gPlant[tribe][type] = kPlantNames[i].kind;
                }
            }
            if (type > 0 && type < kTypes) {
                static const char kAnimList[] = "<animList>";
                int index = 0;

                for (const char *list = at; index < kAnimLists && (list = strstr(list, kAnimList)) != NULL && list < end;
                     ++index) {
                    list += sizeof(kAnimList) - 1;
                    const char *listEnd = strchr(list, '<');
                    if (listEnd != NULL)
                        gAnimList[tribe][type][index] = (unsigned short)GetDefine(list, (size_t)(listEnd - list));
                }
                static const char kSearchType[] = "<searchType>";

                gSearch[tribe][type].count = 0;
                for (const char *search = at; gSearch[tribe][type].count < 2 &&
                                              (search = strstr(search, kSearchType)) != NULL && search < end;) {
                    search += sizeof(kSearchType) - 1;
                    const char *searchEnd = strchr(search, '<');
                    if (searchEnd != NULL)
                        gSearch[tribe][type].type[gSearch[tribe][type].count++] =
                            (unsigned char)SearchByName(search, (size_t)(searchEnd - search));
                }
            }
            at = end;
        }
    }
    delete[] text;
    // The other tribes' blocks only name what differs from the Romans'.
    for (int other = 1; other < kTribes; ++other) {
        for (int type = 1; type < kTypes; ++type) {
            if (gRoleKind[other][type] >= 0)
                continue;
            gRoleKind[other][type] = gRoleKind[0][type];
            gTool[other][type] = gTool[0][type];
            gPlant[other][type] = gPlant[0][type];
            memcpy(gAnimList[other][type], gAnimList[0][type], sizeof(gAnimList[0][type]));
            gSearch[other][type] = gSearch[0][type];
        }
    }
    BBSupportTracePrintF(1, "SettlerValues.xml: %d settler roles (%u bytes)", known, size);
}

int SettlerTool(int tribe, int type)
{
    if (tribe < 0 || tribe >= kTribes || type < 0 || type >= kTypes)
        return 0;
    return gTool[tribe][type];
}

int SettlerPlant(int tribe, int type)
{
    if (tribe < 0 || tribe >= kTribes || type < 0 || type >= kTypes)
        return 0xFF;
    return gPlant[tribe][type];
}

int SettlerAnimList(int tribe, int type, int index)
{
    if (tribe < 0 || tribe >= kTribes || type < 0 || type >= kTypes || index < 0 || index >= kAnimLists)
        return 0;
    return gAnimList[tribe][type][index];
}

int SettlerSearch(int tribe, int type, int index)
{
    if (tribe < 0 || tribe >= kTribes || type < 0 || type >= kTypes || index < 0 || index >= gSearch[tribe][type].count)
        return -1;
    return gSearch[tribe][type].type[index];
}

ISettlerRole::ISettlerRole()
    : m_nState(0), m_nResult(0), m_nStepTicks(0), m_nFrames(1), m_nTicks(0), m_nFrameZero(0), m_nGood(0), m_nX(0),
      m_nY(0), m_nSelf(0), m_nDestination(0), m_nOrigin(0), m_nHome(0), m_nTarget(0)
{
}

// 0x00458C10
void ISettlerRole::LogicUpdate(CSettler &settler)
{
    if (m_nState != 0x11) {
        Update(settler);
        return;
    }
    settler.m_nProgress = 0;
    m_nFrames = 1;
    settler.m_pWalking->SetTarget(-1, 0);
    m_nResult = (unsigned char)settler.Step(settler.m_pWalking->Walk(settler.m_nPosition));
    settler.m_nFrame = 0;
    if ((m_nResult & 0xF) >= 6) {
        settler.Schedule((int)(g_gameLogic.Random() & 3) + 1);
        return;
    }
    m_nFrames = settler.CurrentGoal().frames;
    settler.m_nProgress = 0xFF;
    settler.Schedule(m_nFrames < 2 ? 1 : m_nFrames - 1);
}

// 0x00458F20
void ISettlerRole::UpdateWalk(CSettler &settler)
{
    m_nResult = (unsigned char)settler.WalkStep();
    if ((m_nResult & 0x20) != 0) {
        NextGoal(settler);
        return;
    }
    if ((m_nResult & 0x40) != 0) {
        Abort(settler);
        return;
    }
    if ((m_nResult & 0xF) > 5) {
        settler.Schedule(1);
        return;
    }
    settler.m_nProgress = 0xFF;
    m_nStepTicks = 9;
    if (settler.m_nType == 1 || settler.m_nType == 0x3C) {
        int ground = g_pWalkFlags[(settler.m_nPosition >> 16) * (unsigned int)g_nMapSize + (settler.m_nPosition & 0xFFFF)] & 7;

        if (ground == 1)
            m_nStepTicks = 8;
        else if (ground == 0)
            m_nStepTicks = 7;
    }
    settler.Schedule(m_nStepTicks);
}

// 0x00459470. Not yet: what the settler holds (its home's slot, a good),
// a civilian outside its land flees.
void ISettlerRole::Abort(CSettler &settler)
{
    settler.AssignJob();
}

bool ISettlerRole::LeaveWork(CSettler &settler)
{
    if (m_nHome != 0) {
        IEntity *home = GetEntity(m_nHome);

        // a building's role +0x50 (0x0042A8E0 for a site: empty), then its +0x40
        if (home != NULL && home->m_nKind == 8)
            static_cast<CBuilding *>(home)->Unlink(settler.m_nId);
        m_nHome = 0;
    }
    if (m_nDestination != 0)
        g_pBlocking[(m_nDestination >> 16) * (unsigned int)g_nMapSize + (m_nDestination & 0xFFFF)] &= 0xDF;
    if ((settler.m_nFlags & 0xF) == 0) {
        int x = (int)(settler.m_nPosition & 0xFFFF), y = (int)(settler.m_nPosition >> 16);

        if (g_pTiling->Owner(x, y) != settler.m_nOwner >> 4) {
            S4Log("unported: settler %u off its land flees (0x00449C20)", settler.m_nId);
        } else if ((settler.m_nFlags & 0x40) == 0) {
            CEcoSector *sector = EcoSectorAt(settler.m_nPosition);

            if (sector != NULL)
                sector->ListSettler(settler.m_nType, settler.m_nId);
        }
    }
    settler.AssignJob();
    return false;
}

bool ISettlerRole::FindFreeTile(CSettler &settler, int ring)
{
    int first = SpiralLimit(ring * 2 - 6), last = SpiralLimit(ring * 2 - 3);
    int x = (int)(settler.m_nPosition & 0xFFFF), y = (int)(settler.m_nPosition >> 16);
    CEcoSector *here = EcoSectorAt(settler.m_nPosition);

    for (int entry = last; entry >= first; --entry) {
        int dx = 0, dy = 0;

        SpiralOffset(entry, dx, dy);
        unsigned int tx = (unsigned int)(x + dx), ty = (unsigned int)(y + dy);
        if (tx >= (unsigned int)g_nMapSize || ty >= (unsigned int)g_nMapSize)
            continue;
        unsigned int position = ty << 16 | tx;
        if (EcoSectorAt(position) == here && (g_pBlocking[ty * (unsigned int)g_nMapSize + tx] & 0x77) == 0) {
            m_nOrigin = position;
            return true;
        }
    }
    return false;
}

// 0x00459750
bool ISettlerRole::CheckHome(CSettler &settler)
{
    if (m_nHome == 0) {
        Abort(settler);
        return false;
    }
    return true;
}

// 0x00458FE0
void ISettlerRole::SetDestination(CSettler &settler, unsigned int position)
{
    m_nOrigin = settler.m_nPosition;
    m_nDestination = position;
}

bool ISettlerRole::IntoVehicle(CSettler &settler, unsigned int vehicle)
{
    IEntity *entity = GetEntity(vehicle);

    if (entity == NULL || (entity->m_nKind != 2 && entity->m_nKind != 4))
        return false;
    unsigned int tile = static_cast<CVehicle *>(entity)->UnloadTile();

    if (tile == 0 || (entity->m_nFlags & 0x3000000) == 0)
        return false;
    SetDestination(settler, tile);
    settler.m_nFlags |= 0x100000;
    int index = SettlerAnimList(settler.m_nOwner & 0xF, settler.m_nType, 0);
    settler.SetJob(GetJobList(settler.m_nOwner & 0xF, index), index);
    return true;
}

// 0x00458CE0
void ISettlerRole::Animate(CSettler &settler)
{
    m_nTicks = (unsigned short)(g_gameLogic.tick - settler.m_nAnimTick);
    if (m_nTicks == 0)
        return;
    settler.m_nAnimTick = g_gameLogic.tick;
    switch (m_nState) {
    case 1: case 3: case 0xD: case 0x10: case 0x19: case 0x1C: case 0x1D: case 0x1E: case 0x1F: {
        unsigned int frames = m_nFrames != 0 ? m_nFrames : 1;

        if (m_nFrameZero != 0) {
            settler.m_nFrame = (unsigned char)((m_nTicks + settler.m_nFrame) % frames);
        } else {
            unsigned int back = m_nTicks % frames;

            settler.m_nFrame = back <= settler.m_nFrame ? (unsigned char)(settler.m_nFrame - back)
                                                        : (unsigned char)((settler.m_nFrame - back + frames) % frames);
        }
        return;
    }
    case 6:
    case 0x11:
        if ((m_nResult & 8) != 0) {
            settler.m_nFrame = 0;
            return;
        }
        settler.m_nFrame = (unsigned char)((m_nTicks + settler.m_nFrame) % (m_nFrames != 0 ? m_nFrames : 1));
        if (settler.m_nFrame == 0)
            settler.m_nFrame = 1;
        if (m_nState == 6)
            settler.ProgressDown((unsigned int)((int)((unsigned int)m_nTicks << 8) / (m_nStepTicks != 0 ? m_nStepTicks : 1)));
        else
            settler.ProgressDown((unsigned int)((int)((unsigned int)m_nTicks << 8) / (m_nFrames < 2 ? 1 : m_nFrames - 1)));
        return;
    default:
        UpdateJob(settler);
        return;
    }
}

// 0x00459020
void ISettlerRole::TakeGoal(CSettler &settler, const SSettlerGoal &goal)
{
    switch (goal.type) {
    case 0: case 1: case 2: case 4: case 5: case 0x1D: case 0x1E:
        settler.m_nFlags |= 0x800;
        break;
    default:
        settler.m_nFlags &= ~0x800u;
        break;
    }
    settler.m_nProgress = 0;
    m_nX = goal.x;
    m_nY = goal.y;
    if (goal.direction >= 0)
        settler.m_nDirection = (unsigned char)goal.direction;
    if (goal.shown != 0)
        settler.m_nFlags |= 0x100;
    else
        settler.m_nFlags &= ~0x100u;
    m_nResult = 0x48;
    m_nState = goal.type;
    m_nStepTicks = goal.stepTicks;
    m_nFrames = goal.frames;
    if (goal.target != 0)
        m_nTarget = goal.target;
    if (goal.entity != 0)
        m_nGood = goal.entity;
    settler.m_nFrame = 0;
    settler.m_nJob = goal.job;
    m_nFrameZero = goal.frameZero;
    if (goal.frameZero == 0)
        settler.m_nFrame = (unsigned char)(m_nFrames - 1);
}

// 0x00452F40
bool ISettlerRole::StartWalkGoal(CSettler &settler)
{
    const SSettlerGoal &goal = settler.CurrentGoal();

    if (goal.type != 7)
        return false;
    unsigned short job = settler.m_nJob;
    unsigned char frame = settler.m_nFrame;

    TakeGoal(settler, goal);
    if (job == settler.m_nJob && frame != 0 && frame < m_nFrames)
        settler.m_nFrame = frame;
    else
        settler.m_nFrame = 1;
    settler.m_pWalking->SetTarget((int)m_nDestination, 0);
    settler.m_nAction = 5;
    m_nState = 6;
    if (!settler.m_events.empty()) {
        m_nResult = 0x88;
        settler.Schedule(1);
        return true;
    }
    UpdateWalk(settler);
    return true;
}
