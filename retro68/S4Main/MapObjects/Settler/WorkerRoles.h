// S4_Main.exe: the workers without a house: CDiggerRole (vtable 0x005C6BBC,
// constructor 0x004475C0), CBuilderRole (0x005C6720, 0x00444A60) and
// CFreeWorkerRole (0x005C715C, 0x0044A1D0); class and file names inferred
// from the role kinds. They stand and step aside until they get work.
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

// The digger: called by a building site (event 1) it walks there and
// digs the site's levelling record tile by tile, one height step per work
// goal (job list 0x44: to the site, goal 0x18 switches to list 0xA1).
class CDiggerRole : public CIdleWorkerRole {       // 0x00447770, 0x00447A10, 0x00447750
public:
    CDiggerRole() : m_nHeight(0), m_bDigging(false) {}
    void Update(CSettler &settler);                // 0x004477A0
    void StartGoal(CSettler &settler);             // 0x004477F0
    void ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event);  // 0x00447980
    void Abort(CSettler &settler);                 // 0x00447A60

private:
    // 0x00447D70: one step of the tile's height towards m_nHeight; false
    // when the tile is done or blocked (then the next one, 0x00447AB0).
    bool Dig(CSettler &settler);
    // 0x00447AB0: the next tile of the record from a random place.
    void NextTile(CSettler &settler);
    unsigned short m_nHeight;          // +0x2C: the tile's target height
    bool m_bDigging;                   // +0x2E
};

// The builder: called by a building site in state 5 (event 1) he walks to
// his place of the info's builder places (job list 0x95) and works there
// (goal 0x10) while the site has material; each work's frames count as the
// site's work (0x0042BB50).
class CBuilderRole : public CIdleWorkerRole {      // 0x00444CE0, 0x00444E60, 0x00444CC0
public:
    CBuilderRole() : m_nDirection(0), m_bWorking(false) {}
    void Init(CSettler &settler);                  // 0x00444CC0
    void Update(CSettler &settler);                // 0x00444D10
    void StartGoal(CSettler &settler);             // 0x00444DB0
    void ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event);  // 0x00444F70
    void Abort(CSettler &settler);                 // 0x00444EB0

private:
    signed char m_nDirection;          // +0x2C: the place's direction
    bool m_bWorking;                   // +0x2D: at the place, working
};

// What the workers with a house share: the way to the building and into it.
class CPile;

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
    CFreeWorkerRole() : m_nCarried(0), m_bWorking(false), m_nPlant(0), m_fStepX(0.0f), m_fStepY(0.0f) {}
    void StartGoal(CSettler &settler);
    void Update(CSettler &settler);                // 0x0044A580
    void UpdateJob(CSettler &settler);             // 0x0044AA70
    void ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event);  // 0x0044B0E0

private:
    // The home's pile for the good (its role +0x38).
    CPile *HomePile(int good);
    unsigned char m_nCarried;          // +0x2C: the good from a GET_GOOD or RESOURCE_GATHERING
    bool m_bWorking;                   // +0x2D: at WORK_ON_ENTITY on the target
    unsigned short m_nPlant;           // +0x2E: the object to sow (event 6)
    float m_fStepX, m_fStepY;          // +0x30, +0x34: a GO_VIRTUAL's step per tick
};

// The priests (role kind 9, vtable 0x005C7E0C, constructor 0x00452C70; file
// name inferred) as far as the port has them: they wait around their temple
// and walk where they are sent.
class CPriestRole : public CIdleWorkerRole {       // 0x004521E0, 0x004520D0
public:
    void MakeWalking(CSettler &settler);           // 0x00452100: mode 0, not only on own land
    void StartGoal(CSettler &settler);
    void Init(CSettler &settler);
    void Update(CSettler &settler);                // 0x00452130
    void ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event);  // 0x00452510
};

// The hunter (role kind 8, vtable 0x005C79F8; file name inferred): sent by
// his hut to an animal (event 5 {0, animal, place}, his second job list) he
// follows it, shoots (goal 0x1C), walks to the dead animal (list 0xB5),
// takes its meat (0xD) and puts it onto the hut's pile (0x15). When the
// animal is gone or leaves the hut's land he goes home (list 0x4D). Not
// yet: the arrow's effect (0x00450000 case 0x1C, DAT_00A32A28 +0x24).
// MakeWalking (0x0044FAA0) and NextGoal (0x00450280) are the house
// workers'.
class CHunterRole : public CHomeWorkerRole {     // 0x0044FA80 (Init), 0x00450460 (Abort)
public:
    CHunterRole() : m_nCarried(0) {}
    void Init(CSettler &settler);
    void Update(CSettler &settler);                // 0x0044FB30
    void UpdateJob(CSettler &settler);             // 0x0044FFB0
    void StartGoal(CSettler &settler);             // 0x00450000
    void ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event);  // 0x004502B0
    void Abort(CSettler &settler);

private:
    // 0x004504B0: the animal's tile, 0 none.
    unsigned int AnimalPosition() const;
    // 0x0044FAD0: the animal is still alive; without one any more he goes home.
    bool Chasing(CSettler &settler);
    // 0x0044FF50: home through the door (list 0x4D).
    void GoHome(CSettler &settler);
    // 0x0044FE80: to the shot animal (list 0xB5).
    void ToPrey(CSettler &settler);
    // The animal's and the settler's tiles are in different eco sectors.
    bool OutOfLand(unsigned int a, unsigned int b) const;
    CPile *HomePile(int good);
    unsigned char m_nCarried;          // +0x2C: the meat
};

// The house workers (role kind 4, vtable 0x005C7890, constructor 0x004586C0, file name
// inferred) as far as the port has them: they stand until their house has work.
class CHouseWorkerRole : public CHomeWorkerRole {  // 0x0044F040, 0x0044F6F0, 0x0044F3D0, 0x0044F020
public:
    CHouseWorkerRole() : m_fStepX(0.0f), m_fStepY(0.0f) {}
    void StartGoal(CSettler &settler);
    void Update(CSettler &settler);                // 0x0044F070
    void UpdateJob(CSettler &settler);             // 0x0044F300
    void ConvertEventIntoGoal(CSettler &settler, const SEntityEvent &event);  // 0x0044F720

private:
    CPile *HomePile(int good);
    float m_fStepX, m_fStepY;          // +0x2C, +0x30: a GO_VIRTUAL's step per tick in the house
};

#endif
