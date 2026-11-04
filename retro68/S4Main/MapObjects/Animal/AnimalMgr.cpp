// S4_Main.exe: CAnimalMgr (AnimalMgr.h). The manager's fields of the original
// are this file's globals.

#include <string.h>

#include <vector>

#include "BaseLib/ConfigManager/ConfigManager.h"
#include "BB_Support/BBSupport.h"
#include "AI/AI_ResourceMap.h"
#include "MapObjects/MapObjectMgr.h"
#include "MapObjects/Animal/Animal.h"
#include "MapObjects/Animal/AnimalMgr.h"
#include "MapObjects/Settler/Settler.h"

namespace {

enum { kAnimalTypes = 0x12 };

// 0x005F271C
const char *const kAnimalNames[kAnimalTypes] = {
    "ANIMAL_NO_ANIMAL", "ANIMAL_BOAR", "ANIMAL_DARKBUG", "ANIMAL_DARKBUGBIG", "ANIMAL_DEERFE", "ANIMAL_DEERMA",
    "ANIMAL_FOX", "ANIMAL_CHICKEN", "ANIMAL_JAGUAR", "ANIMAL_RABBIT", "ANIMAL_DOLPHIN", "ANIMAL_NESSY",
    "ANIMAL_SHARK", "ANIMAL_WILDBEAR", "ANIMAL_WOLF", "ANIMAL_FISH", "ANIMAL_RABBIT2", "ANIMAL_BULL",
};

SAnimalInfo gInfo[kAnimalTypes];
std::vector<int> gLists[kAnimalLands];  // +0x60: the animals per land type
int gBlocks;                           // +0x11C, +0x120
int gTick;                             // +0x174
int gPlainTrees, gLightTrees, gDeepTrees;  // +0xE8, +0xEC, +0xF0
int gLandPop;                          // +0xF4
int gCount;                            // +0xF8: all animals
int gNotHuntable;                      // +0xFC
int gMaxAnimals;                       // +0x100
int gMaxNotHuntable;                   // +0x104
int gMaxMystic;                        // +0x108

// 0x005202F0's count (0x009A40FC) with 0x004010D0's terrain flag 1
// (0x00681CF8): the tiles that are no land; the rest is land.
bool IsLand(unsigned char type)
{
    switch (type) {
    case 0x10: case 0x11: case 0x12: case 0x14: case 0x15: case 0x17: case 0x18: case 0x19: case 0x1C: case 0x1D:
    case 0x20: case 0x21: case 0x23: case 0x30: case 0x40: case 0x41: case 0x50: case 0x51:
    case 0x60: case 0x61: case 0x62: case 0x63: case 0x80: case 0x81: case 0x90: case 0x91:
        return true;
    default:
        return false;
    }
}

// 0x00522F10
int CountLand()
{
    int tiles = g_nMapSize * g_nMapSize, land = 0;

    for (int tile = 0; tile < tiles; ++tile) {
        if (IsLand(gLandscape[tile].type))
            ++land;
    }
    return land;
}

// 0x00416390. The effects' part is not yet there.
void LoadAnimalData()
{
    CConfigManager *config = CConfigManager::Instance();
    static const char kData[] = "ANIMAL_DATA";

    memset(gInfo, 0, sizeof(gInfo));
    gMaxAnimals = config->GetInt(kData, "MAX_ANIMALS", 1000);
    gMaxMystic = config->GetInt(kData, "MAX_MYSTIC", 4);
    gPlainTrees = config->GetInt(kData, "PLAIN_TREES", 1);
    gLightTrees = config->GetInt(kData, "LIGHT_TREES", 4);
    gDeepTrees = config->GetInt(kData, "DEEP_TREES", 8);
    gLandPop = config->GetInt(kData, "LAND_POP", 8);
    int radius = config->GetInt(kData, "SEARCH_RAD", 0);

    for (int land = 0; land < kAnimalLands; ++land)
        gLists[land].clear();
    for (int type = 1; type < kAnimalTypes; ++type) {
        const char *name = kAnimalNames[type];
        SAnimalInfo &info = gInfo[type];

        if (config->CountVariables(name) == 0) {
            BBSupportTracePrintF(2, "CAnimalMgr::LoadAnimalData(): No config for %s", name);
            continue;
        }
        info.mysticRace = config->GetInt(name, "RACE", -1);
        if (info.mysticRace >= 0) {
            // a mystic animal lives only where its tribe plays
            bool played = false;
            for (int player = 8; player > 0 && !played; --player)
                played = PlayerExists(player) && PlayerTribe(player) == info.mysticRace;
            if (!played)
                continue;
        }
        info.land = config->GetInt(name, "LAND_TYPE", 0);
        info.huntable = config->GetInt(name, "HUNTABLE", 0) != 0;
        info.runaway = config->GetInt(name, "RUNAWAY", 0) != 0;
        info.speedDivider = config->GetInt(name, "SPEED_DIVIDER", 0);
        info.sound = config->GetInt(name, "SOUND", 0);
        if (info.sound == -1)
            info.sound = 0;
        info.soundInterval = config->GetInt(name, "SOUND_INTERVAL", 100);
        info.searchRadius = radius;
        gLists[info.land].push_back(type);
        if (info.land == kAnimalLandPlain) {
            info.minTrees = gPlainTrees;
            info.maxTrees = gLightTrees - 1;
        } else if (info.land == kAnimalLandLightForest) {
            info.minTrees = gLightTrees - 1;
            info.maxTrees = gDeepTrees - 1;
        } else if (info.land == kAnimalLandDeepForest) {
            info.minTrees = gDeepTrees;
            info.maxTrees = 0xFF;
        }
    }
}

// 0x004177B0
bool TileFree(int tile)
{
    return (g_pBlocking[tile] & 1) == 0 && g_pFixedLayer[tile] == 0 && g_pMovingLayer[tile] == 0;
}

// 0x00415890
void AddAnimal(int x, int y, int type)
{
    if (!TileFree(g_nMapSize * y + x))
        return;
    CreateLandAnimal(x, y, type);
    ++gCount;
    if (!gInfo[type].huntable) {
        ++gNotHuntable;
        if (gInfo[type].mysticRace >= 0)
            ++gInfo[type].mysticCount;
    }
}

// 0x004159E0: the forest's animals, from a random place of the block the
// first tile below-right of a tree with a free tile before it.
void SpawnAtTree(int type, int blockX, int blockY)
{
    int size = g_nMapSize, base = (size * blockY + blockX) * 16;
    int x = (int)(g_gameLogic.Random() & 0xF), y = (int)(g_gameLogic.Random() & 0xF);

    for (int lines = 2; lines < 0x10; ++lines, ++y) {
        if (y >= 0x10)
            y -= 0x10;
        else if (y < 2)
            y = 2;
        for (int columns = 1; columns < 0x10; ++columns, ++x) {
            if (x >= 0x10)
                x -= 0x10;
            else if (x < 1)
                x = 1;
            unsigned char flags = g_pObjectFlags[y * size + x + base];

            if ((flags & 0xF0) != 0x70 || (flags & 0xF) == 0)
                continue;
            int tile = (y - 2) * size + x - 1 + base;

            if (TileFree(tile)) {
                AddAnimal(blockX * 16 - 1 + x, blockY * 16 - 2 + y, type);
                return;
            }
        }
    }
}

// 0x00415C70: the dark land's animals, the block's first free tile of it.
void SpawnOnDarkLand(int type, int blockX, int blockY)
{
    for (int y = 1; y < 0xF; ++y) {
        for (int x = 1; x < 0xF; ++x) {
            int tile = (blockY * 16 + y) * g_nMapSize + blockX * 16 + x;

            if ((g_pBlocking[tile] & 4) != 0 && TileFree(tile)) {
                AddAnimal(blockX * 16 + x, blockY * 16 + y, type);
                return;
            }
        }
    }
}

// 0x00417760: the blocks around (and with) this one that have a building.
int BlocksWithBuilding(int blockX, int blockY)
{
    int count = 0;

    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            if (BlockListHead(blockX + x, blockY + y, kBlockListBuildings) != 0)
                ++count;
        }
    }
    return count;
}

// 0x00415D50: the town's animals, between two buildings.
void SpawnInTown(int type, int blockX, int blockY)
{
    static const int kNeighbours[6][2] = {{1, 0}, {1, 1}, {0, 1}, {-1, 0}, {-1, -1}, {0, -1}};  // 0x005F7F68

    if (BlocksWithBuilding(blockX, blockY) <= 2)
        return;
    IEntity *first = GetEntity(BlockListHead(blockX, blockY, kBlockListBuildings));
    if (first == NULL)
        return;
    unsigned int other = first->m_nBlockNext;
    for (int i = 0; i < 6 && other == 0; ++i)
        other = BlockListHead(blockX + kNeighbours[i][0], blockY + kNeighbours[i][1], kBlockListBuildings);
    IEntity *second = GetEntity(other);
    if (second == NULL)
        return;
    int firstX = (int)(first->m_nPosition & 0xFFFF), firstY = (int)first->m_nPosition >> 16;
    int x = firstX + ((int)(second->m_nPosition & 0xFFFF) - firstX) / 2;
    int y = firstY + (((int)second->m_nPosition >> 16) - firstY) / 2;
    int tile = g_nMapSize * y + x;

    if (TileFree(tile) && (gLandscape[tile].type & 0xF0) == 0x10 && (g_pBlocking[tile] & 5) == 0)
        AddAnimal(x, y, type);
}

// 0x00417070: a new animal on the block when it has room for one.
void SpawnOnBlock(int blockX, int blockY)
{
    if (BlockListCount(blockX, blockY, kBlockListAnimals) * 100 > gLandPop)
        return;
    const SResourceBlock &block = ResourceBlockAt(blockX, blockY);
    int land;

    if (BlockListHead(blockX, blockY, kBlockListBuildings) != 0) {
        land = kAnimalLandTown;
    } else if (block.land[0] > 100) {
        land = kAnimalLandDark;
    } else {
        if (block.land[1] <= 100)
            return;
        int trees = block.resources[7];

        if (trees >= gDeepTrees)
            land = kAnimalLandDeepForest;
        else if (trees >= gLightTrees)
            land = kAnimalLandLightForest;
        else
            land = gPlainTrees <= trees ? kAnimalLandPlain : kAnimalLandGrass;
    }
    const std::vector<int> &list = gLists[land];

    if (list.empty())
        return;
    int type = list[g_gameLogic.Random() % list.size()];

    if (type == 9 && g_gameLogic.Random() % 10 < 5)
        type = 0x10;
    const SAnimalInfo &info = gInfo[type];

    if (!info.huntable && (gNotHuntable >= gMaxNotHuntable || (info.mysticRace >= 0 && info.mysticCount >= gMaxMystic)))
        return;
    switch (land) {
    case kAnimalLandPlain:
    case kAnimalLandLightForest:
    case kAnimalLandDeepForest:
        SpawnAtTree(type, blockX, blockY);
        break;
    case kAnimalLandDark:
        SpawnOnDarkLand(type, blockX, blockY);
        break;
    case kAnimalLandTown:
        SpawnInTown(type, blockX, blockY);
        break;
    }
}

}  // namespace

const SAnimalInfo &GetAnimalInfo(int type)
{
    return gInfo[type];
}

void AnimalMgrInit()
{
    gBlocks = g_nMapSize >> 4;
    gTick = 0;
    gCount = 0;
    gNotHuntable = 0;
    ResourceMapInit();
    LoadAnimalData();
    int land = CountLand() * 100 / (g_nMapSize * g_nMapSize);

    if (land == 0)
        land = 1;
    int limit = gLandPop * land * gBlocks * gBlocks / 10000;

    if (limit < gMaxAnimals)
        gMaxAnimals = limit;
    int huntPercent = CConfigManager::Instance()->GetInt("ANIMAL_DATA", "HUNT_PERCENT", 0x32);

    gMaxNotHuntable = gMaxAnimals * (100 - huntPercent) / 100;
}

void AnimalMgrUpdate()
{
    ++gTick;
    if (gCount < gMaxAnimals) {
        unsigned int x = g_gameLogic.Random(), y = g_gameLogic.Random();

        SpawnOnBlock((int)(x % (unsigned int)gBlocks), (int)(y % (unsigned int)gBlocks));
    }
    if (gTick > 10)
        gTick = 0;
}

void AnimalMgrRemove(unsigned int id)
{
    IEntity *entity = GetEntity(id);

    if (id == 0 || entity == NULL)
        return;
    --gCount;
    const SAnimalInfo &info = gInfo[entity->m_nType];

    if (!info.huntable) {
        --gNotHuntable;
        if (info.mysticRace >= 0)
            --gInfo[entity->m_nType].mysticCount;
    }
    KillEntity(id);
}

void AnimalMgrShutdown()
{
    ResourceMapShutdown();
}
