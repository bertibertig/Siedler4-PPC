// S4_Main.exe: CLandAnimal (Animal.h).

#include <string.h>

#include "GfxManager.h"
#include "AI/AI_ResourceMap.h"
#include "MapObjects/Animal/Animal.h"
#include "MapObjects/Animal/AnimalMgr.h"
#include "MapObjects/Settler/Settler.h"
#include "Pathing/Walking.h"

extern CGfxManager *g_pGfxManager;
namespace {

enum { kAnimalTypes = 0x12, kGoalsPerType = 5 };

SAnimalGoal gGoals[kAnimalTypes][kGoalsPerType];
bool gGoalsMade[kAnimalTypes];

// 0x005F7F68 (dx, dy of the six neighbours).
const int kNeighbours[6][2] = {{1, 0}, {1, 1}, {0, 1}, {-1, 0}, {-1, -1}, {0, -1}};

SAnimalGoal MakeGoal(int task, int job)
{
    SAnimalGoal goal;

    goal.task = (unsigned char)task;
    goal.job = (unsigned short)job;
    // 0x00586120: the frames of file 8, direction 2
    goal.frames = (unsigned char)g_pGfxManager->GetJobFrameCount(8, (unsigned int)job, 2);
    return goal;
}

// 0x00416D10: the list is the same for all of a type; the original makes
// one per animal.
const SAnimalGoal *GoalsOf(int type)
{
    // type, then the jobs: standing, working, walking, the extra one or -1
    static const short kJobs[][5] = {
        {1, 2, 1, 2, 3},        {2, 5, 4, 5, -1},       {3, 7, 6, 7, -1},       {4, 9, 8, 9, 0xB},
        {5, 0xD, 0xC, 0xD, 0xF}, {6, 0x11, 0x10, 0x11, -1}, {7, 0x13, 0x12, 0x13, -1}, {8, 0x15, 0x14, 0x15, -1},
        {9, 0x17, 0x16, 0x17, 0x18}, {0xD, 0x1D, 0x1E, 0x1D, -1}, {0xE, 0x22, 0x23, 0x22, -1},
        {0x10, 0x26, 0x25, 0x26, 0x27}, {0x11, 0x28, 0x29, 0x28, -1},
    };

    if (!gGoalsMade[type]) {
        gGoalsMade[type] = true;
        for (unsigned int i = 0; i < sizeof(kJobs) / sizeof(kJobs[0]); ++i) {
            if (kJobs[i][0] != type)
                continue;
            SAnimalGoal *goals = gGoals[type];

            goals[0] = MakeGoal(0x11, kJobs[i][1]);
            goals[0].frames = 1;
            goals[1] = MakeGoal(0x10, kJobs[i][2]);
            goals[2] = MakeGoal(6, kJobs[i][1]);
            goals[3] = MakeGoal(6, kJobs[i][3]);
            if (kJobs[i][4] >= 0)
                goals[4] = MakeGoal(0x1B, kJobs[i][4]);
        }
    }
    return gGoals[type];
}

int TileOf(unsigned int position)
{
    return (int)(position >> 16) * g_nMapSize + (int)(position & 0xFFFF);
}

// 0x004177B0, 0x004190D0
bool TileFree(int tile)
{
    return (g_pBlocking[tile] & 1) == 0 && g_pFixedLayer[tile] == 0 && g_pMovingLayer[tile] == 0;
}

// 0x00418B90, 0x00418BA0: the directions an animal may go, each once.
struct SCandidates {
    int count;
    unsigned int mask;
    int list[6];

    SCandidates() : count(0), mask(0) {}
    void Add(int direction)
    {
        if ((mask & (1u << direction)) == 0) {
            mask |= 1u << direction;
            list[count++] = direction;
        }
    }
};

// 0x0051C3E0: the blocks around (x, y) (up to 25) within radius of it.
int BlocksInRadius(int x, int y, int radius, int (*blocks)[2])
{
    int blockX = x >> 4, blockY = y >> 4, edge = g_nMapSize >> 4, count = 0;
    int localX = x & 0xF, localY = y & 0xF;

    for (int dy = -2; dy <= 2; ++dy) {
        if (blockY + dy < 0 || blockY + dy >= edge)
            continue;
        for (int dx = -2; dx <= 2; ++dx) {
            if (blockX + dx < 0 || blockX + dx >= edge)
                continue;
            // the block's nearest corner
            int nearX = dx == 0 ? 0 : (dx < 0 ? dx * 16 + 15 - localX : dx * 16 - localX);
            int nearY = dy == 0 ? 0 : (dy < 0 ? dy * 16 + 15 - localY : dy * 16 - localY);

            // 0x0051BCA0
            int absX = nearX < 0 ? -nearX : nearX, absY = nearY < 0 ? -nearY : nearY;
            int distance = (nearX ^ nearY) < 0 ? absX + absY : (absY <= absX ? absX : absY);

            if (distance <= radius) {
                blocks[count][0] = blockX + dx;
                blocks[count][1] = blockY + dy;
                ++count;
            }
        }
    }
    return count;
}

// 0x0051CAE0: the tile of the nearest settler of the classes (bits) and
// players (bits of player - 1) within radius; -1 none.
unsigned int NearestSettler(int x, int y, int radius, unsigned int classes, unsigned int players)
{
    int blocks[25][2];
    int count = BlocksInRadius(x, y, radius, blocks), best = 0x4000;
    unsigned int found = 0xFFFFFFFFu;

    for (int i = 0; i < count; ++i) {
        unsigned int id = BlockListHead(blocks[i][0], blocks[i][1], kBlockListSettlers);

        while (id != 0) {
            CSettler *settler = (CSettler *)GetEntity(id);

            if ((classes & (1u << (settler->m_nFlags & 0xF))) != 0 &&
                (players & ((1u << (settler->m_nOwner >> 4)) >> 1)) != 0) {
                int dx = (int)(settler->m_nPosition & 0xFFFF) - x, dy = (int)settler->m_nPosition >> 16;
                dy -= y;
                int absX = dx < 0 ? -dx : dx, absY = dy < 0 ? -dy : dy;
                int distance = (dx ^ dy) < 0 ? absX + absY : (absY <= absX ? absX : absY);

                if (distance < best) {
                    best = distance;
                    found = settler->m_nPosition;
                }
            }
            id = settler->m_nBlockNext;
        }
    }
    return best <= radius ? found : 0xFFFFFFFFu;
}

}  // namespace

// 0x00417F30, 0x00413310 and 0x00418910
CLandAnimal::CLandAnimal(int x, int y, int type, int id)
    : IEntity(id), m_nFrame(0), m_nAnimTick(0), m_nDirection(0), m_nProgress(0), m_pGoals(GoalsOf(type)), m_nGoal(0),
      m_nState(kStateStand), m_pInfo(&GetAnimalInfo(type)), m_nResult(0), m_nStepTicks(10), m_nTask(0), m_nFrames(0),
      m_nJob(0), m_nDeadTicks(0), m_nSearch(0), m_nWalked(0), m_nFleeSteps(0), m_nWrongGround(0), m_nSameTile(0),
      m_nEnemy(0), m_nFleeDirection(-1), m_nLastTile(0)
{
    m_nPosition = (unsigned int)(y << 16 | x);
    m_nKind = 0x80;
    m_nType = (unsigned short)type;
    m_nJob = (unsigned short)g_pGfxManager->GetAnimalFirstJob(type);
    m_nFlags |= m_pInfo->huntable ? 0x2020100u : 0x2000100u;
    m_pWalking = new CWalkingNormal(0, 0);
    m_pWalking->SetTarget(-1, 0);
    g_pMovingLayer[TileOf(m_nPosition)] = m_nId;
    BlockListAdd(this);
    m_nHome = m_nPosition;
    m_nDirection = (unsigned char)(g_gameLogic.Random() % 6);
    StartGoal(0, true);
}

CLandAnimal::~CLandAnimal()
{
    delete m_pWalking;
}

int CreateLandAnimal(int x, int y, int type)
{
    int id = GetFreeSlot();

    new CLandAnimal(x, y, type, id);
    return id;
}

void CLandAnimal::Schedule(int ticks)
{
    m_nUpdateSlot = RegisterForLogicUpdate(ticks, m_nId);
}

// 0x00413D90
void CLandAnimal::OnKilled()
{
    if ((m_nFlags & 0x8000) == 0) {
        m_nFlags |= 0x8000;
        g_pMovingLayer[TileOf(m_nPosition)] = 0;
    }
    if ((m_nFlags & 0x20000000) != 0)
        UnregisterLogicUpdate(m_nUpdateSlot, m_nId);
}

void CLandAnimal::WorkDone(int)
{
    if (m_nState == kStateDead)
        return;
    m_nFlags &= ~0x3000000u;
    // port: its next update is the dying one
    UnregisterLogicUpdate(m_nUpdateSlot, m_nId);
    m_pWalking->SetTarget(-1, 0);
    StartGoal(m_pGoals[4].task != 0 ? 4 : 0, false);
    m_nState = kStateDie;
    Schedule(m_nTask == 0x1B && m_nFrames > 1 ? m_nFrames - 1 : 1);
}

void CLandAnimal::TakeResource(int)
{
    AnimalMgrRemove(m_nId);
}

// 0x00413780
void CLandAnimal::Animate()
{
    unsigned char ticks = (unsigned char)(g_gameLogic.tick - m_nAnimTick);

    if (ticks == 0 || m_nState == kStateDead)
        return;
    m_nAnimTick = g_gameLogic.tick;
    switch (m_nTask) {
    case 6:
        if ((m_nResult & 8) == 0) {
            if (m_nFrames != 0)
                m_nFrame = (unsigned char)((ticks + m_nFrame) % m_nFrames);
            // 0x00479FF0
            unsigned int amount = ((unsigned int)ticks << 8) / m_nStepTicks;
            unsigned int progress = m_nProgress == 0xFF ? 0x100 : m_nProgress;
            m_nProgress = progress > amount ? (unsigned char)(progress - amount) : 0;
            break;
        }
        m_nFrame = 0;
        break;
    case 0x11:
        m_nFrame = 0;
        break;
    case 0x10:
    case 0x1B:
        if (m_nFrames != 0)
            m_nFrame = (unsigned char)((ticks + m_nFrame) % m_nFrames);
        break;
    }
}

SGfxObjectInfo *CLandAnimal::GetGfxInfo()
{
    if ((m_nFlags & 0x4000000) != 0)
        return NULL;
    Animate();
    SGfxGuiImage image;

    g_pGfxManager->GetAnimalImage(&image, m_nJob, m_nDirection, m_nFrame);
    g_gfxInfo.image = image.image;
    g_gfxInfo.palette = image.palette;
    g_gfxInfo.icon[2] = 0;
    g_gfxInfo.direction = m_nDirection;
    g_gfxInfo.progress = m_nProgress;
    g_gfxInfo.colour = 0;
    g_gfxInfo.visible = Shown();
    g_gfxInfo.kind = m_nKind;
    return &g_gfxInfo;
}

// 0x00413950 (vtable +0x80)
void CLandAnimal::StartGoal(int goal, bool schedule)
{
    const SAnimalGoal &current = m_pGoals[goal];

    m_nGoal = goal;
    m_nFlags |= 0x100;
    m_nTask = current.task;
    m_nFrames = current.frames;
    m_nProgress = 0;
    m_nFrame = 0;
    m_nJob = current.job;
    m_nResult = 0x48;
    if (!schedule)
        return;
    switch (m_nTask) {
    case 6:
    case 0x10:
        Schedule(m_nFrames);
        break;
    case 0x1B:
        Schedule(m_nFrames > 1 ? m_nFrames - 1 : 1);
        break;
    default:
        Schedule(1);
        break;
    }
}

// 0x00413B80 with 0x00413BC0(0)
void CLandAnimal::Stand(int ticks)
{
    if (m_nGoal != 0)
        StartGoal(0, false);
    m_nState = kStateStand;
    Schedule(ticks);
}

// 0x00413C10(1)
void CLandAnimal::Nibble()
{
    StartGoal(1, true);
    m_nState = kStateNibble;
}

// 0x00413A50
void CLandAnimal::Step(unsigned int direction)
{
    unsigned int step = direction & 0xF;

    if (step >= 6) {
        m_nResult = (unsigned char)direction;
        return;
    }
    unsigned int position = m_nPosition + (unsigned int)kDirectionStep[step];
    int next = TileOf(position);

    if (!m_pWalking->Allowed(next) || !m_pWalking->Free(next)) {
        m_nResult = (unsigned char)(direction | 0x88);
        return;
    }
    g_pMovingLayer[TileOf(m_nPosition)] = 0;
    g_pMovingLayer[next] = m_nId;
    m_nPosition = position;
    m_nDirection = (unsigned char)step;
    m_nProgress = 0xFF;
    BlockListMove(this);
    m_nResult = (unsigned char)direction;
}

// 0x00413B20
void CLandAnimal::WalkStep(unsigned int direction)
{
    Step(direction);
    Schedule((m_nResult & 0xF) < 6 ? m_nStepTicks : 1);
}

// 0x00413B60 with 0x00413C60(0)
void CLandAnimal::Walk(unsigned int direction)
{
    StartGoal(2, false);
    m_nState = kStateWalk;
    WalkStep(direction);
}

// 0x004138E0
void CLandAnimal::LogicUpdate()
{
    if (m_nState == kStateDead) {
        if ((m_nFlags & 0x4000000) != 0)
            return;
        m_nDeadTicks += 15;
        if (m_nDeadTicks > 0x1C1) {
            AnimalMgrRemove(m_nId);
            return;
        }
        Schedule(15);
        return;
    }
    if (m_nState == kStateDie) {
        Think();
        return;
    }
    unsigned int result = m_pWalking->Wander(m_nPosition, 0);

    if ((result & 8) == 0)
        Walk(result);
    else
        Think();
}

// 0x00419110
bool CLandAnimal::GroundFits(int tile) const
{
    bool land = (gLandscape[tile].type & 0xF0) == 0x10;

    switch (m_pInfo->land) {
    case 1:
    case 2:
    case 3:
    case 4:
        return land && (g_pBlocking[tile] & 4) == 0;
    case 8:
        return (g_pBlocking[tile] & 4) != 0;
    case 9:
        return (g_pBlocking[tile] & 4) == 0;
    default:
        return land;
    }
}

// 0x004191C0: another entity next to the place.
bool CLandAnimal::Crowded(unsigned int position) const
{
    for (int i = 0; i < 6; ++i) {
        unsigned int next = position + (unsigned int)kDirectionStep[i];

        if (next != m_nPosition && g_pMovingLayer[TileOf(next)] != 0)
            return true;
    }
    return false;
}

// 0x004187D0
bool CLandAnimal::BlockFits(int blockX, int blockY) const
{
    const SResourceBlock &block = ResourceBlockAt(blockX, blockY);

    if (m_pInfo->land == 9)
        return BlockListHead(blockX, blockY, kBlockListBuildings) != 0 && block.land[0] == 0;
    if (m_pInfo->minTrees > 0 && (block.resources[7] < m_pInfo->minTrees || m_pInfo->maxTrees <= block.resources[7]))
        return false;
    return m_pInfo->land == 8 ? block.land[0] > 0x78 : block.land[1] > 0x78;
}

// 0x00418860: to a neighbour block of its kind; -1 none.
int CLandAnimal::DirectionToHome()
{
    int blockX = (int)(m_nPosition >> 4 & 0xFFF), blockY = (int)m_nPosition >> 20;
    int list[6], count = 0;

    for (int i = 0; i < 6; ++i) {
        if (BlockFits(blockX + kNeighbours[i][0], blockY + kNeighbours[i][1]))
            list[count++] = i;
    }
    if (count > 0)
        return list[g_gameLogic.Random() % (unsigned int)count];
    return -1;
}

// 0x00419010
int CLandAnimal::DirectionToward(unsigned int target) const
{
    int x = (int)(m_nPosition & 0xFFFF), y = (int)m_nPosition >> 16;
    int targetX = (int)(target & 0xFFFF), targetY = (int)target >> 16;
    int dx = targetX < x ? -1 : (x < targetX ? 1 : 0);
    int dy = targetY < y ? -1 : (y < targetY ? 1 : 0);

    if (dx == -1 && dy == 1)
        return 3;
    if (dx == 1 && dy == -1)
        return 0;
    for (int i = 0; i < 6; ++i) {
        if (kNeighbours[i][0] == dx && kNeighbours[i][1] == dy)
            return i;
    }
    return -1;
}

// 0x00418A70: away from the enemy, or a step to its side; with none of
// the three free the way away all the same.
int CLandAnimal::AwayFromEnemy()
{
    int toward = DirectionToward(m_nEnemy);
    int away = toward - 3 < 0 ? toward + 3 : toward - 3;
    int left = away - 1 < 0 ? away + 5 : away - 1;
    int right = away + 1 > 5 ? away - 5 : away + 1;
    int list[3], count = 0;

    if (TileFree(TileOf(m_nPosition + (unsigned int)kDirectionStep[away])))
        list[count++] = away;
    if (TileFree(TileOf(m_nPosition + (unsigned int)kDirectionStep[left])))
        list[count++] = left;
    if (TileFree(TileOf(m_nPosition + (unsigned int)kDirectionStep[right])))
        list[count++] = right;
    if (count == 0)
        return away;
    return list[g_gameLogic.Random() % (unsigned int)count];
}

// 0x00418BD0: the next step's direction, mostly straight on; -1 none.
int CLandAnimal::ChooseDirection()
{
    int direction = -1;

    if (m_nState == kStateFlee) {
        if (m_nFleeSteps < 0 || m_nFleeDirection == -1)
            m_nFleeDirection = AwayFromEnemy();
        direction = m_nFleeDirection;
        if (++m_nFleeSteps > 4)
            m_nFleeSteps = -1;
    } else if (m_nWalked > 8) {
        // 0x004187B0
        if (!BlockFits((int)(m_nPosition >> 4 & 0xFFF), (int)m_nPosition >> 20)) {
            direction = DirectionToHome();
            if (direction < 0)
                direction = DirectionToward(m_nHome);
        } else {
            m_nHome = m_nPosition;
        }
        m_nWalked = 0;
    }
    if (direction == -1)
        direction = m_nDirection;
    int left = direction != 0 ? direction - 1 : 5;
    int right = direction == 5 ? 0 : direction + 1;
    unsigned int chance = g_gameLogic.Random();
    SCandidates candidates;
    unsigned int position = m_nPosition + (unsigned int)kDirectionStep[left];
    int tile = TileOf(position);

    if (TileFree(tile) && GroundFits(tile) && !Crowded(position))
        candidates.Add(left);
    position = m_nPosition + (unsigned int)kDirectionStep[direction];
    tile = TileOf(position);
    if (TileFree(tile) && GroundFits(tile) && !Crowded(position) && chance < 0xB333) {
        if ((g_pWalkFlags[tile] & 7) < 7)
            return direction;
        candidates.Add(direction);
    }
    position = m_nPosition + (unsigned int)kDirectionStep[right];
    tile = TileOf(position);
    if (TileFree(tile) && GroundFits(tile) && !Crowded(position))
        candidates.Add(right);
    int x = (int)(m_nPosition & 0xFFFF), y = (int)m_nPosition >> 16;

    if (candidates.count == 0) {
        int turn = right;

        for (int i = 0; i < 3; ++i) {
            turn = turn == 5 ? 0 : turn + 1;
            tile = (kNeighbours[turn][1] + y) * g_nMapSize + kNeighbours[turn][0] + x;
            if (TileFree(tile) && GroundFits(tile))
                candidates.Add(turn);
        }
    }
    if (candidates.count == 0) {
        for (int i = 0; i < 6; ++i) {
            tile = (kNeighbours[i][1] + y) * g_nMapSize + kNeighbours[i][0] + x;
            if (TileFree(tile) && m_pWalking->Allowed(tile) && m_pWalking->Free(tile))
                candidates.Add(i);
        }
    }
    if (candidates.count > 0) {
        if (chance > 0xB332 || (candidates.mask & (1u << direction)) == 0)
            direction = candidates.list[chance % (unsigned int)candidates.count];
        if (!Crowded(m_nPosition + (unsigned int)kDirectionStep[direction]))
            return direction;
    }
    return -1;
}

// 0x00418F90
bool CLandAnimal::FindEnemy()
{
    unsigned int players = 0;

    if (m_pInfo->mysticRace < 0) {
        players = 0xFF;
    } else {
        for (int player = 1; player <= 8; ++player) {
            if (PlayerExists(player) && PlayerTribe(player) != m_pInfo->mysticRace)
                players |= 1u << (player - 1);
        }
    }
    m_nEnemy = NearestSettler((int)(m_nPosition & 0xFFFF), (int)m_nPosition >> 16, m_pInfo->searchRadius, 0xFF, players);
    return m_nEnemy != 0xFFFFFFFFu;
}

// 0x00418570 (vtable +0x7C)
void CLandAnimal::Think()
{
    if (m_nState == kStateDie) {
        // 0x00413D10
        m_nFrame = m_nFrames != 0 ? (unsigned char)(m_nFrames - 1) : 0;
        m_nState = kStateDead;
        m_nDeadTicks = 0;
        Schedule(1);
        return;
    }
    int tile = TileOf(m_nPosition);

    // the dark land's animals die off it, the others on it
    if (m_nType == 2 || m_nType == 3 ? (g_pBlocking[tile] & 4) == 0 : (g_pBlocking[tile] & 4) != 0) {
        if (++m_nWrongGround > 0) {
            AnimalMgrRemove(m_nId);
            return;
        }
    } else {
        m_nWrongGround = 0;
    }
    if (m_pInfo->runaway) {
        ++m_nSearch;
        if (m_nState == kStateFlee || m_nSearch > 1) {
            bool enemy = FindEnemy();

            m_nSearch = 0;
            m_nState = enemy ? kStateFlee : kStateWalk;
        }
        if (m_nState == kStateFlee) {
            int direction = ChooseDirection();

            if (direction >= 0) {
                // 0x00413CA0(0)
                StartGoal(3, false);
                m_nState = kStateFlee;
                WalkStep((unsigned int)direction);
                return;
            }
        }
    }
    bool walk = false;
    int direction = -1;

    if (!GroundFits(tile)) {
        direction = ChooseDirection();
        walk = direction >= 0;
    }
    if (!walk) {
        unsigned int chance = g_gameLogic.Random();

        if (chance < 0x4CCC) {
            Nibble();
        } else if (chance < 0xB333) {
            Stand((int)(g_gameLogic.Random() & 3) + 10);
        } else {
            direction = ChooseDirection();
            if (direction >= 0)
                walk = true;
            else
                Stand(5);
        }
    }
    if (walk) {
        Walk((unsigned int)direction);
        ++m_nWalked;
        return;
    }
    if (m_nLastTile == m_nPosition) {
        if (++m_nSameTile > 0x96) {
            AnimalMgrRemove(m_nId);
            m_nLastTile = m_nPosition;
            return;
        }
    } else {
        m_nSameTile = 0;
    }
    m_nLastTile = m_nPosition;
}
