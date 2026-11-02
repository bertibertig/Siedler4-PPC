// S4_Main.exe: ISettlerRole (SettlerRole.h; file name inferred) and the
// role kinds of SettlerValues.xml.

#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "BaseLib/FileEx.h"
#include "BB_Support/BBSupport.h"
#include "MapObjects/Settler/Settler.h"
#include "MapObjects/Settler/SettlerRole.h"

namespace {

enum { kTribes = 5, kTypes = 0x46 };

signed char gRoleKind[kTribes][kTypes];

// The role names SettlerValues.xml uses and their kinds (0x00493E00;
// DIGGER_ROLE, BUILDER_ROLE and SABOTEUR_ROLE are registered with values
// in registers, not read yet).
struct SRoleName {
    const char *name;
    int kind;
};
const SRoleName kRoleNames[] = {
    {"CARRIER_ROLE", 1}, {"HOUSE_WORKER_ROLE", 4},
    {"FREE_WORKER_ROLE", 5}, {"PLANTER_ROLE", 6}, {"SOLDIER_ROLE", kRoleSoldier}, {"HUNTER_ROLE", 8},
    {"PRIEST_ROLE", 9}, {"PIONEER_ROLE", 0xB}, {"GEOLOGIST_ROLE", 0xC},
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
    static const char kRace[] = "<race id", kSettler[] = "<settler id=\"", kRole[] = "<role>";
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
            at = end;
        }
    }
    delete[] text;
    BBSupportTracePrintF(1, "SettlerValues.xml: %d settler roles (%u bytes)", known, size);
}

ISettlerRole::ISettlerRole()
    : m_nState(0), m_nResult(0), m_nStepTicks(0), m_nFrames(1), m_nTicks(0), m_nFrameZero(0), m_nX(0), m_nY(0)
{
}

// 0x00458C10. Not yet: state 0x11, the civil roles' walk (the walking's
// direction, then the goal's pictures as the step's ticks).
void ISettlerRole::LogicUpdate(CSettler &settler)
{
    Update(settler);
}

// 0x00458CE0. Not yet: the civil roles' states (1, 3, 6, 0x0D, 0x10, 0x11,
// 0x19, 0x1C-0x1F: the job's pictures and sounds).
void ISettlerRole::Animate(CSettler &settler)
{
    m_nTicks = (unsigned short)(g_gameLogic.tick - settler.m_nAnimTick);
    if (m_nTicks == 0)
        return;
    settler.m_nAnimTick = g_gameLogic.tick;
    UpdateJob(settler);
}

// 0x00459020. Not yet: the building the settler is in (goal +0x09,
// 0x0042A3C0), the goal's target entity (+0x10 into role +0x22) and +0x05
// (into role +0x0B).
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
    settler.m_nFrame = 0;
    settler.m_nJob = goal.job;
    m_nFrameZero = goal.frameZero;
    if (goal.frameZero == 0)
        settler.m_nFrame = (unsigned char)(m_nFrames - 1);
}
