// S4_Main.exe: CLandAnimal (vtable 0x005C3558, constructor 0x00417F30) on
// CAnimal (vtable 0x005C2F90, constructor 0x00413310; file name inferred):
// a wild animal. It stands, nibbles and walks around at random, stays on its
// kind of land and flees from the settlers it is afraid of.
//
// Not yet: its events (0x00470CD0), the
// sounds (0x00413780; they draw the CRT's rand(), not the logic's), the
// smoke of an animal that drowns (0x00418570).
#ifndef S4MAIN_MAPOBJECTS_ANIMAL_ANIMAL_H
#define S4MAIN_MAPOBJECTS_ANIMAL_ANIMAL_H

#include "MapObjects/MapObjectMgr.h"

struct SAnimalInfo;
class CWalkingNormal;

// A goal of the animal's list (0x00416D10): the task (CEntityTask), the job,
// its pictures.
struct SAnimalGoal {
    unsigned char task;
    unsigned char frames;
    unsigned short job;
};

class CLandAnimal : public IEntity {
public:
    CLandAnimal(int x, int y, int type, int id);
    ~CLandAnimal();
    SGfxObjectInfo *GetGfxInfo();      // 0x00413710
    void LogicUpdate();                // 0x004138E0
    void OnKilled();                   // 0x00413D90
    // 0x00419220: the hunter's shot; it dies (0x00413CE0: its goal 4,
    // state 4) unless it is dead already.
    void WorkDone(int);
    // 0x00419240: the hunter takes it, it is gone.
    void TakeResource(int);
    // 0x00419260: meat.
    unsigned char ResourceGood() { return 0x18; }

private:
    enum { kStateStand, kStateNibble, kStateWalk, kStateFlee, kStateDie, kStateDead };

    void Animate();                    // 0x00413780
    void Schedule(int ticks);          // 0x00470C70
    void StartGoal(int goal, bool schedule);  // 0x00413950
    void Stand(int ticks);             // 0x00413B80
    void Nibble();                     // 0x00413C10
    void Walk(unsigned int direction); // 0x00413B60
    void WalkStep(unsigned int direction);  // 0x00413B20
    void Step(unsigned int direction); // 0x00413A50
    void Think();                      // 0x00418570
    int ChooseDirection();             // 0x00418BD0
    int AwayFromEnemy();               // 0x00418A70
    bool FindEnemy();                  // 0x00418F90
    int DirectionToward(unsigned int target) const;  // 0x00419010
    int DirectionToHome();             // 0x00418860
    bool BlockFits(int blockX, int blockY) const;  // 0x004187D0
    bool GroundFits(int tile) const;   // 0x00419110
    bool Crowded(unsigned int position) const;  // 0x004191C0

    unsigned char m_nFrame;            // +0x24
    unsigned int m_nAnimTick;          // +0x2C
    unsigned char m_nDirection;        // +0x44
    unsigned char m_nProgress;         // +0x45
    CWalkingNormal *m_pWalking;        // +0x54
    const SAnimalGoal *m_pGoals;       // +0x58
    int m_nGoal;                       // +0x5C
    int m_nState;                      // +0x60
    const SAnimalInfo *m_pInfo;        // +0x70
    unsigned char m_nResult;           // +0x74: the last step's result
    unsigned char m_nStepTicks;        // +0x75
    unsigned char m_nTask;             // +0x76
    unsigned char m_nFrames;           // +0x78
    unsigned short m_nJob;             // +0x26
    int m_nDeadTicks;                  // +0x7C
    int m_nSearch;                     // +0x88: thoughts since the last look for enemies
    int m_nWalked;                     // +0x8C: steps since the last look at the block
    int m_nFleeSteps;                  // +0x90
    int m_nWrongGround;                // +0x94
    int m_nSameTile;                   // +0x98
    unsigned int m_nEnemy;             // +0x9C: the nearest enemy's tile
    unsigned int m_nHome;              // +0xA0: the last tile on a block of its kind
    int m_nFleeDirection;              // +0xA4
    unsigned int m_nLastTile;          // +0xA8
};

// 0x00417240: a new animal of type at (x, y); its id.
int CreateLandAnimal(int x, int y, int type);

#endif
