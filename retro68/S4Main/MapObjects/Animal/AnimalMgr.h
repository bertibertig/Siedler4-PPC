// S4_Main.exe: CAnimalMgr (name from its trace "CAnimalMgr::LoadAnimalData";
// file name inferred), the map's wild animals: from Config\Animals.cfg which
// animals live where, and every tick maybe a new one on a random block.
//
// Not yet: the ambient effects (butterflies, birds, seagulls, ducks, fish
// jumps; 0x004172D0, 0x00417590, 0x00417860.., they draw the manager's own
// generator +0x17C, never the logic's), the animals of a saved game.
#ifndef S4MAIN_MAPOBJECTS_ANIMAL_ANIMALMGR_H
#define S4MAIN_MAPOBJECTS_ANIMAL_ANIMALMGR_H

// The land types of the animals' LAND_TYPE (the defines ANIMAL_LAND_*), the
// index of the manager's lists.
enum {
    kAnimalLandNone = 0, kAnimalLandGrass = 1, kAnimalLandPlain = 2, kAnimalLandLightForest = 3,
    kAnimalLandDeepForest = 4, kAnimalLandDark = 8, kAnimalLandTown = 9, kAnimalLands = 0x11,
};

// 0x0068C9A0: per animal type (ANIMAL_*, 0x12 of them).
struct SAnimalInfo {
    int land;                          // +0x00: LAND_TYPE
    bool huntable;                     // +0x04: HUNTABLE
    bool runaway;                      // +0x05: RUNAWAY
    int minTrees, maxTrees;            // +0x08, +0x0C: its land type's trees per block
    int speedDivider;                  // +0x10: SPEED_DIVIDER
    int mysticRace;                    // +0x14: RACE, the tribe it is mystic for; < 0 none
    int searchRadius;                  // +0x18: SEARCH_RAD
    int mysticCount;                   // +0x1C: how many of the mystic animal are there
    int sound;                         // +0x20: SOUND
    int soundInterval;                 // +0x24: SOUND_INTERVAL
};

// 0x00415340 (from 0x004E4710, the map's objects are there).
void AnimalMgrInit();
// 0x00415E80 (the tick's Animal::Update()).
void AnimalMgrUpdate();
void AnimalMgrShutdown();
// 0x00415970: the animal is gone from the map.
void AnimalMgrRemove(unsigned int id);
const SAnimalInfo &GetAnimalInfo(int type);

#endif
