// S4_Main.exe: the workers without a house: CDiggerRole (vtable 0x005C6720,
// constructor 0x00444A60), CBuilderRole (0x005C6BBC, 0x004475C0) and
// CFreeWorkerRole (0x005C715C, 0x0044A1D0); class and file names inferred
// from the role kinds. So far they stand and step aside until they get
// work; building sites and the free workers' jobs are not reconstructed.
#ifndef S4MAIN_MAPOBJECTS_SETTLER_WORKERROLES_H
#define S4MAIN_MAPOBJECTS_SETTLER_WORKERROLES_H

#include "MapObjects/Settler/SettlerRole.h"

// The three start the same as far as the port has them.
class CIdleWorkerRole : public ISettlerRole {
public:
    void MakeWalking(CSettler &settler);           // +0x14
    void NextGoal(CSettler &settler);              // +0x24
    void StartGoal(CSettler &settler);             // +0x28
    void Init(CSettler &settler);                  // +0x2C
};

class CDiggerRole : public CIdleWorkerRole {       // 0x00444CE0, 0x00444E60, 0x00444DB0, 0x00444CC0
};

class CBuilderRole : public CIdleWorkerRole {      // 0x00447750 and following, 0x00447A10, 0x004477F0
};

// What the workers with a house share: the way to the building and into it.
class CHomeWorkerRole : public CIdleWorkerRole {
public:
    void Update(CSettler &settler);                // +0x1C
    void NextGoal(CSettler &settler);              // +0x24
    void ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event);  // +0x38

protected:
    void EnterHome(CSettler &settler);             // the goal 0x18
};

class CFreeWorkerRole : public CHomeWorkerRole {   // 0x0044A520 and following, 0x0044B0B0, 0x0044AB80
public:
    void StartGoal(CSettler &settler);
};

// The priests (role kind 9, vtable 0x005C7E0C, constructor 0x00452C70; file
// name inferred) as far as the port has them: they wait around their temple.
class CPriestRole : public CIdleWorkerRole {       // 0x004521E0, 0x004520D0
public:
    void StartGoal(CSettler &settler);
    void Init(CSettler &settler);
};

// The house workers (role kind 4, vtable 0x005C7890, constructor 0x004586C0, file name
// inferred) as far as the port has them: they stand until their house has work.
class CHouseWorkerRole : public CHomeWorkerRole {  // 0x0044F040, 0x0044F6F0, 0x0044F3D0, 0x0044F020
public:
    void StartGoal(CSettler &settler);
};

#endif
