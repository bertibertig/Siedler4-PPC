// S4_Main.exe: the settlers' job lists (constructor 0x00473030, accessor
// 0x004742F0; class not identified, the object is made first by
// CGameRun::Init 0x004E4710; file name inferred). Per tribe 0x10B lists of
// goals: index 1-0x42 a settler type's default list (it waits), 0x43-0x83
// a type's second default, the JOB_ defines from GameData\JobInfo.xml.
//
// Port: a tribe's lists are made when they are first asked for; the
// constructor makes all five, which loads all five settler files
// (20.gfx-24.gfx, 20 MB each). The original's other tribes share tribe
// 0's default lists when tribe 0 has the type; the port's use their own
// file's job and frames (the same when the files agree, see findings.md).
//
// Not yet: <trigger> (goal +0x09, the buildings' patches).
#ifndef S4MAIN_MAPOBJECTS_SETTLER_JOBINFO_H
#define S4MAIN_MAPOBJECTS_SETTLER_JOBINFO_H

#include <vector>

#include "MapObjects/Settler/SettlerRole.h"

typedef std::vector<SSettlerGoal> SSettlerGoalList;

// 0x004742F0: the list of tribe at index, NULL when it has none.
const SSettlerGoalList *GetJobList(int tribe, int index);
// Port: the lists of the last game released.
void JobInfoShutdown();

#endif
