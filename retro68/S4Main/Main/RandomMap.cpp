// S4_Main.exe: the random map holder and MapGenerator.dll's host
// (RandomMap.h).

#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "Main/RandomMap.h"
#include "MapObjects/DecoObject.h"
#include "MapObjects/MapObjectMgr.h"

CRandomMap g_randomMap;

namespace {

enum { kPreviewSide = 160, kGeneral = 0x18, kStarts = 0x5C };
const unsigned int kChunkTypes[4] = {1, 0xD, 6, 0xDC};

// 0x004010D0's terrain flag 0x10 (0x00681CF8): water (types 0-8) and the
// types 0x50, 0x51, 0x80, 0x81 keep the objects off.
bool KeepsObjectsOff(unsigned char terrain)
{
    return terrain <= 8 || terrain == 0x50 || terrain == 0x51 || terrain == 0x80 || terrain == 0x81;
}

// The spiral's first entry of ring r (u16 0x0066E5BC + r * 4).
int RingStart(int ring)
{
    if (ring <= 1)
        return ring;
    return SpiralLimit(ring * 2 - 4);
}

}  // namespace

// 0x004F1640 (vtable 0x005E8DF8)
class CMapGeneratorHost : public IMapGeneratorHost {
public:
    explicit CMapGeneratorHost(const SRandomMapParams &params);
    int Version() { return 2; }        // 0x004F16E0
    void Alloc(int);                   // 0x004F1860
    void Finish();                     // 0x004F1930
    int GetSize() { return m_nEdge; }  // 0x004F16F0
    uint8_t *GetLandscape() { return m_landscape.empty() ? NULL : &m_landscape[0]; }  // 0x004F1700
    uint8_t *GetObjects() { return m_objects.empty() ? NULL : &m_objects[0]; }        // 0x004F1710
    bool PlaceObject(int x, int y, int type);   // 0x004F1990
    void SetStart(int player, int x, int y);    // 0x004F1C30
    bool Flag20() { return false; }    // 0x004F1720

    void ResetStarts();                // 0x004F1820
    void Slope(int tile);              // 0x004F1760

    bool m_bAllocated;                 // +0x04
    int m_nCount;                      // +0x08: tiles
    int m_nSize;                       // +0x14 (params +0x08, clamped)
    int m_nPlayers;                    // +0x2C (params +0x20, 1-9)
    int m_nEdge;                       // +0xD0 (the starts record's size)
    unsigned char m_starts[kStarts];   // +0xC4: the 0xDC chunk
    unsigned char m_general[kGeneral]; // +0x120: the 1 chunk
    std::vector<uint8_t> m_landscape;  // +0x138
    std::vector<uint8_t> m_objects;    // +0x13C
    // 0x0040EAC0: the landscape object manager's ObjectInfo.xml.
    SObjectFootprint m_footprints[kObjectDefines];
};

CMapGeneratorHost::CMapGeneratorHost(const SRandomMapParams &params)
    : m_bAllocated(false), m_nCount(0), m_nEdge(0)
{
    LoadObjectFootprints(m_footprints);
    ResetStarts();
    memset(m_general, 0, sizeof(m_general));
    m_nSize = params.size < 0x40 ? 0x40 : params.size > 0x400 ? 0x400 : params.size;
    m_nSize &= ~0x3F;
    m_nPlayers = params.players < 1 ? 1 : params.players > 9 ? 9 : params.players;
}

void CMapGeneratorHost::ResetStarts()
{
    memset(m_starts, 0, sizeof(m_starts));
    S4WriteLE32(m_starts, kStarts);
    S4WriteLE32(m_starts + 4, 1);
    S4WriteLE32(m_starts + 8, 9);
}

// The landscape (type 7 everywhere) and objects, both 4 bytes a tile.
void CMapGeneratorHost::Alloc(int)
{
    ResetStarts();
    m_bAllocated = true;
    m_nCount = m_nSize * m_nSize;
    S4WriteLE32(m_starts + 0x10, (unsigned int)m_nPlayers);
    S4WriteLE32(m_starts + 0x0C, (unsigned int)m_nSize);
    m_nEdge = m_nSize;
    memset(m_general, 0, sizeof(m_general));
    S4WriteLE32(m_general + 0x0C, (unsigned int)m_nSize);
    S4WriteLE32(m_general + 0x04, (unsigned int)m_nPlayers);
    m_landscape.assign((size_t)m_nCount * 4, 0);
    m_objects.assign((size_t)m_nCount * 4, 0);
    for (int tile = 0; tile < m_nCount; ++tile)
        m_landscape[tile * 4 + 1] = 7;
}

// The low nibble of landscape byte 2: half the height difference between
// the tiles above and below, plus 8 (8 when flat; the edges use the tile
// itself).
void CMapGeneratorHost::Slope(int tile)
{
    uint8_t *at = &m_landscape[tile * 4];
    int height = at[0];
    int up = tile >= m_nSize ? at[-m_nSize * 4] : height;
    int down = tile < m_nCount - m_nSize ? at[m_nSize * 4] : height;
    int difference = up - down;
    int slope = difference != 0 ? (difference >> 1) + 8 : 8;

    at[2] = (uint8_t)((at[2] & 0xF0) | (slope & 0xF));
}

// The slopes, and objects byte 2 bit 0 where the terrain keeps objects
// off.
void CMapGeneratorHost::Finish()
{
    if (!m_bAllocated)
        return;
    for (int tile = 0; tile < m_nCount; ++tile) {
        Slope(tile);
        if (KeepsObjectsOff(m_landscape[tile * 4 + 1]))
            m_objects[tile * 4 + 2] |= 1;
    }
}

// The object on a free tile when its footprint fits: the inner rings
// (blocked, the tile itself only for the flat objects) must be on the
// map, without object and free; the outer rings (kept free) on the map
// and free. Free: objects byte 2 & 0x43 clear.
bool CMapGeneratorHost::PlaceObject(int x, int y, int type)
{
    unsigned int edge = (unsigned int)m_nEdge;

    if ((unsigned int)x >= edge || (unsigned int)y >= edge)
        return false;
    int tile = (int)edge * y + x;
    uint8_t *objects = &m_objects[0];

    if (objects[tile * 4] != 0 || (objects[tile * 4 + 2] & 0x43) != 0)
        return false;
    SObjectFootprint footprint = {false, 0, 0};

    if (type >= 0 && type < kObjectDefines)
        footprint = m_footprints[type];
    int inner = RingStart(footprint.inner), outer = RingStart(footprint.outer);
    int dx, dy;

    if (!footprint.flag) {
        for (int entry = 0; entry < inner; ++entry) {
            SpiralOffset(entry, dx, dy);
            unsigned int px = (unsigned int)(x + dx), py = (unsigned int)(y + dy);

            if (px >= edge || py >= edge)
                return false;
            const uint8_t *at = &objects[(edge * py + px) * 4];

            if (at[0] != 0 || (at[2] & 0x43) != 0)
                return false;
        }
    }
    for (int entry = inner; entry < outer; ++entry) {
        SpiralOffset(entry, dx, dy);
        unsigned int px = (unsigned int)(x + dx), py = (unsigned int)(y + dy);

        if (px >= edge || py >= edge || (objects[(edge * py + px) * 4 + 2] & 0x43) != 0)
            return false;
    }
    objects[tile * 4] = (uint8_t)type;
    if (!footprint.flag) {
        for (int entry = 0; entry < inner; ++entry) {
            SpiralOffset(entry, dx, dy);
            objects[((y + dy) * (int)edge + x + dx) * 4 + 2] |= 0x41;
        }
    } else {
        objects[tile * 4 + 2] |= 0x42;
    }
    for (int entry = inner; entry < outer; ++entry) {
        SpiralOffset(entry, dx, dy);
        objects[((y + dy) * (int)edge + x + dx) * 4 + 2] |= 0x40;
    }
    return true;
}

void CMapGeneratorHost::SetStart(int player, int x, int y)
{
    if (player > 0 && player < 9) {
        S4WriteLE32(m_starts + 0x14 + player * 4, (unsigned int)x);
        S4WriteLE32(m_starts + 0x38 + player * 4, (unsigned int)y);
    }
}

CRandomMap::CRandomMap() : m_bActive(false), m_pHost(NULL), m_bMapFile(false)
{
}

CRandomMap::~CRandomMap()
{
    Reset();
}

void CRandomMap::Init(const SRandomMapParams &params)
{
    Reset();
    m_bActive = true;
    m_pHost = new CMapGeneratorHost(params);
    m_preview.assign(kPreviewSide * kPreviewSide, 0);
    m_bMapFile = true;
    InitRandomMap(m_pHost, &params);
    CreatePreview(m_pHost, &m_preview[0], kPreviewSide);
}

void CRandomMap::Reset()
{
    m_bActive = false;
    delete m_pHost;
    m_pHost = NULL;
    m_preview.clear();
    m_bMapFile = false;
    for (int i = 0; i < 4; ++i)
        m_chunks[i].clear();
}

bool CRandomMap::Generate()
{
    if (!m_bActive || m_pHost == NULL)
        return false;
    bool generated = GenerateRandomMap(m_pHost);

    WriteChunks();
    return generated;
}

// The map file in memory: the general chunk, the landscape, the objects
// and the starts.
void CRandomMap::WriteChunks()
{
    const CMapGeneratorHost &host = *m_pHost;

    m_chunks[0].assign(host.m_general, host.m_general + kGeneral);
    m_chunks[1] = host.m_landscape;
    m_chunks[2] = host.m_objects;
    m_chunks[3].assign(host.m_starts, host.m_starts + kStarts);
}

bool CRandomMap::HasMapFile() const
{
    return m_bMapFile;
}

unsigned char *CRandomMap::LoadChunk(unsigned int type, unsigned int *size) const
{
    *size = 0;
    if (!m_bMapFile)
        return NULL;
    for (int i = 0; i < 4; ++i) {
        if (kChunkTypes[i] != type || m_chunks[i].empty())
            continue;
        unsigned char *data = new unsigned char[m_chunks[i].size() + 1];

        memcpy(data, &m_chunks[i][0], m_chunks[i].size());
        *size = (unsigned int)m_chunks[i].size();
        return data;
    }
    return NULL;
}

const unsigned short *CRandomMap::Preview() const
{
    return m_bActive && !m_preview.empty() ? &m_preview[0] : NULL;
}

const unsigned char *CRandomMap::Starts() const
{
    return m_bActive && m_pHost != NULL ? m_pHost->m_starts : NULL;
}

// The code's 8 characters are base 32 digits ('0'-'9', 'A'-'V'), least
// significant first, of: players - 1 (bits 0-2), resources / 5 - 1 (3-4),
// size / 64 - 4 (5-8), mirror (9-10), land / 10 - 1 (11-14), seed
// (15-34). The last digit must be '0'.
bool CRandomMap::Decode(const std::string &code, SRandomMapParams &params)
{
    char text[0x400];
    unsigned long long value = 0;

    memset(&params, 0, sizeof(params));
    strncpy(text, code.c_str(), 0x3FF);
    text[0x3FF] = 0;
    _strupr(text);
    for (int i = 0; i < 8; ++i) {
        signed char letter = (signed char)text[i];
        signed char digit = (signed char)(letter >= 'A' ? letter - 0x37 : letter - 0x30);

        value += (unsigned long long)(long long)digit << (i * 5);
    }
    int players = (int)(value & 7) + 1;
    int resources = ((int)(value >> 3) & 3) + 1;
    int size = (((int)(value >> 5) & 0xF) + 4) << 6;
    int mirror = (int)(value >> 9) & 3;
    int land = (((int)(value >> 11) & 0xF) + 1) * 10;
    int seed = (int)(value >> 15) & 0xFFFFF;

    resources *= 5;
    if (players < 1 || players > 8 || resources < 1 || resources > 15 || size % 0x40 != 0 ||
        size > 0x400 || size < 0x100 || mirror < 0 || mirror > 3 || land % 10 != 0 || land > 90 ||
        land < 10 || seed < 0 || seed > 999999 || text[7] != '0')
        return false;
    params.players = (uint8_t)players;
    params.resources = (uint8_t)resources;
    params.size = size;
    params.mirror = (uint32_t)mirror;
    params.land = land;
    params.seed = (uint32_t)seed;
    return true;
}

std::string CRandomMap::Encode(const SRandomMapParams &params)
{
    long long value = (long long)(params.land / 10 * 0x800 - 0x800) + ((params.size / 0x40 - 4) << 5) +
                      ((int)params.resources / 5 * 8 - 8) + ((int)(params.mirror & 3) << 9) +
                      ((int)params.players - 1) + (long long)(int)params.seed * 0x8000;
    char code[9];

    for (int i = 0; i < 8; ++i) {
        int digit = (int)(((unsigned long long)value >> (i * 5)) & 0x1F);

        code[i] = (char)(digit < 10 ? '0' + digit : '7' + digit);
    }
    code[8] = 0;
    return code;
}

bool CRandomMap::IsRandom(const std::string &path, std::string *inner)
{
    size_t length = path.size();
    bool random = length >= 2 && path[0] == '<' && path[length - 1] == '>';

    if (inner != NULL)
        *inner = random ? path.substr(1, length - 2) : std::string("random map");
    return random;
}

std::string CRandomMap::Path(const SRandomMapParams &params)
{
    return "<" + Encode(params) + ">";
}
