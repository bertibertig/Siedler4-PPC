// S4_Main.exe: the settlers' job lists (JobInfo.h; file name inferred).

#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "GfxManager.h"
#include "BaseLib/FileEx.h"
#include "BB_Support/BBSupport.h"
#include "MapObjects/Settler/JobInfo.h"

extern CGfxManager *g_pGfxManager;

namespace {

enum { kTribes = 5, kLists = 0x10B, kDefaultTypes = 0x43, kSecondTypes = 0x42 };

SSettlerGoalList *gLists[kTribes][kLists];
bool gMade[kTribes];

// 0x00493E00: the names CEntityTask registers and their values.
const struct {
    const char *name;
    int task;
} kTasks[] = {
    {"GO_VIRTUAL", 0}, {"WORK_VIRTUAL", 1}, {"WAIT_VIRTUAL", 2}, {"PRODUCE_VIRTUAL", 3}, {"PUT_GOOD_VIRTUAL", 4},
    {"GET_GOOD_VIRTUAL", 5}, {"GO", 6}, {"GO_TO_POS", 7}, {"GO_TO_DESTINATION", 8}, {"GUARD_DESTINATION", 9},
    {"GO_TO_TARGET", 10}, {"ENTER_TARGET", 11}, {"ATTACK_TARGET", 12}, {"RESOURCE_GATHERING", 13}, {"GO_HOME", 14},
    {"GO_TARGET_OFFSET", 15}, {"WORK", 16}, {"WAIT", 17}, {"GO_TO_SOURCE_PILE", 18}, {"GO_TO_DESTINATION_PILE", 19},
    {"GET_GOOD_CHANGE_JOB", 20}, {"PUT_GOOD", 21}, {"GET_GOOD", 22}, {"LOAD_GOOD", 23}, {"CHECKIN", 24},
    {"PLANT", 25}, {"CHANGE_JOB", 26}, {"IDLE", 27}, {"WORK_ON_ENTITY", 28}, {"WORK_ON_ENTITY_VIRTUAL", 29},
    {"RESOURCE_GATHERING_VIRTUAL", 30}, {"SEARCH", 31}, {"ATTACK_REACTION", 32}, {"GO_TO_POS_ROUGHLY", 33},
    {"HEAL_ENTITY", 34}, {"HEAL_ENTITY_VIRTUAL", 35}, {"GO_TO_TARGET_ROUGHLY", 37},
    {"CHANGE_TYPE_AT_BARRACKS", 38}, {"CHANGE_JOB_COME_TO_WORK", 39},
};

int TaskByName(const char *name, size_t length)
{
    static const char kPrefix[] = "CEntityTask::";

    if (length > sizeof(kPrefix) - 1 && memcmp(name, kPrefix, sizeof(kPrefix) - 1) == 0) {
        name += sizeof(kPrefix) - 1;
        length -= sizeof(kPrefix) - 1;
    }
    for (unsigned int i = 0; i < sizeof(kTasks) / sizeof(kTasks[0]); ++i) {
        if (strlen(kTasks[i].name) == length && memcmp(kTasks[i].name, name, length) == 0)
            return kTasks[i].task;
    }
    return -1;
}

SSettlerGoal MakeGoal(int task, int direction, int ticks, int frames, int job, bool forward)
{
    SSettlerGoal goal;

    memset(&goal, 0, sizeof(goal));
    goal.type = (unsigned char)task;
    goal.direction = (signed char)direction;
    goal.stepTicks = (signed char)ticks;
    goal.frames = (unsigned char)frames;
    goal.job = (unsigned short)job;
    goal.shown = 1;
    goal.frameZero = forward ? 1 : 0;
    return goal;
}

// The text of <tag> within [from, to) up to its '<'; NULL without it.
const char *Field(const char *from, const char *to, const char *tag, size_t *length)
{
    size_t tagLength = strlen(tag);

    for (const char *at = from; at + tagLength + 2 < to; ++at) {
        if (at[0] != '<' || memcmp(at + 1, tag, tagLength) != 0 || at[tagLength + 1] != '>')
            continue;
        const char *text = at + tagLength + 2, *end = text;
        while (end < to && *end != '<')
            ++end;
        *length = (size_t)(end - text);
        return text;
    }
    return NULL;
}

int IntField(const char *from, const char *to, const char *tag)
{
    size_t length;
    const char *text = Field(from, to, tag, &length);

    return text != NULL ? atoi(text) : 0;
}

// The job's <node>s, each a goal at the list's end.
void ParseJob(int tribe, int index, const char *from, const char *to)
{
    if (gLists[tribe][index] == NULL)
        gLists[tribe][index] = new SSettlerGoalList;
    for (const char *at = from; (at = strstr(at, "<node>")) != NULL && at < to;) {
        const char *end = strstr(at, "</node>");
        size_t length = 0;
        if (end == NULL || end > to)
            end = to;
        const char *task = Field(at, end, "task", &length);
        int taskId = task != NULL ? TaskByName(task, length) : -1;
        const char *part = Field(at, end, "jobPart", &length);
        int job = part != NULL ? GetDefine(part, length) : 0;
        int direction = IntField(at, end, "dir");
        int frames = (int)g_pGfxManager->GetJobFrameCount(tribe + 0x14, (unsigned int)job,
                                                          (unsigned int)(direction == -1 ? 0 : direction));
        int duration = IntField(at, end, "duration");
        SSettlerGoal goal = MakeGoal(taskId, direction, duration != 0 ? duration : frames, frames, job,
                                     IntField(at, end, "forward") != 0);
        goal.x = (unsigned short)IntField(at, end, "x");
        goal.y = (unsigned short)IntField(at, end, "y");
        goal.shown = IntField(at, end, "visible") != 0 ? 1 : 0;
        const char *entity = Field(at, end, "entity", &length);
        if (entity != NULL)
            goal.entity = (unsigned char)GetDefine(entity, length);
        gLists[tribe][index]->push_back(goal);
        at = end;
    }
}

// 0x00473030 for tribe.
void MakeTribe(int tribe)
{
    static const char *const kRaces[kTribes] = {"RACE_ROMAN", "RACE_VIKING", "RACE_MAYA", "RACE_DARK",
                                                "RACE_TROJAN"};
    gMade[tribe] = true;
    for (int type = 1; type < kDefaultTypes; ++type) {
        int job = g_pGfxManager->GetSettlerFirstJob(tribe, type);
        if (job == 0)
            continue;
        int frames = (int)g_pGfxManager->GetJobFrameCount(tribe + 0x14, (unsigned int)job, 2);
        gLists[tribe][type] = new SSettlerGoalList;
        gLists[tribe][type]->push_back(MakeGoal(0x11, -1, 1, frames, job, true));
        if (type < kSecondTypes) {
            SSettlerGoalList *second = new SSettlerGoalList;
            second->push_back(MakeGoal(10, 1, -1, frames, job, true));
            second->push_back(MakeGoal(0x18, 1, -1, frames, job, false));
            gLists[tribe][kDefaultTypes - 1 + type] = second;
        }
    }
    unsigned int size;
    unsigned char *data = FileExLoad("GameData\\JobInfo.xml", &size);
    if (data == NULL) {
        BBSupportTracePrintF(3, "JobInfo.xml not found");
        return;
    }
    char *text = new char[size + 1];
    memcpy(text, data, size);
    text[size] = 0;
    delete[] data;
    static const char kRace[] = "<race id=\"", kJob[] = "<job id=\"";
    const char *race = strstr(text, kRace);
    while (race != NULL) {
        const char *name = race + sizeof(kRace) - 1;
        const char *next = strstr(name, kRace);
        const char *raceEnd = next != NULL ? next : text + size;
        size_t length = strlen(kRaces[tribe]);
        if (strncmp(name, kRaces[tribe], length) == 0 && name[length] == '"') {
            for (const char *job = name; (job = strstr(job, kJob)) != NULL && job < raceEnd;) {
                const char *id = job + sizeof(kJob) - 1, *quote = strchr(id, '"');
                const char *end = quote != NULL ? strstr(quote, "</job>") : NULL;
                if (end == NULL)
                    break;
                int index = GetDefine(id, (size_t)(quote - id));
                if (index > 0 && index < kLists)
                    ParseJob(tribe, index, quote, end);
                else
                    BBSupportTracePrintF(2, "JobInfo.xml: unknown job %.*s", (int)(quote - id), id);
                job = end;
            }
        }
        race = next;
    }
    delete[] text;
}

}  // namespace

const SSettlerGoalList *GetJobList(int tribe, int index)
{
    if (tribe < 0 || tribe >= kTribes || index < 0 || index >= kLists)
        return NULL;
    if (!gMade[tribe])
        MakeTribe(tribe);
    return gLists[tribe][index];
}

void JobInfoShutdown()
{
    for (int tribe = 0; tribe < kTribes; ++tribe) {
        for (int index = 0; index < kLists; ++index) {
            delete gLists[tribe][index];
            gLists[tribe][index] = NULL;
        }
        gMade[tribe] = false;
    }
}
