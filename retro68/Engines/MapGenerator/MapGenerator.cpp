// MapGenerator.dll (see MapGenerator.h). Reconstructed from the DLL; the
// globals keep their roles (addresses 0x1A809020..0x1A80907C), the
// classes are named after what they do (names inferred).
#include "MapGenerator.h"

#include <stdlib.h>
#include <string.h>

#include "X87.h"

namespace {

// ---------------------------------------------------------------------------
// x87 helpers: every result is cut toward zero to 24 bits (X87.h).

inline float FMul(float a, double b) { return X87Chop((double)a * b); }
inline float FAdd(float a, double b) { return X87Chop((double)a + b); }
inline float FSub(float a, double b) { return X87Chop((double)a - b); }
inline float FDiv(double a, double b) { return X87Chop(a / b); }

// ftol(sqrt(value)) for a non-negative int: the cut root never crosses an
// integer, so this is the integer square root.
int ISqrt(int value)
{
    int root = 0;
    while ((root + 1) * (root + 1) <= value)
        root++;
    return root;
}

const float kHalf = 0.5f;         // 0x1A80808C
const float kScaleFix = 50.0f;    // 0x1A8080B0
const float kOne = 1.0f;          // 0x1A8080B4

// ---------------------------------------------------------------------------
// The DLL's globals.

struct CRandom {                  // 0x1A80907C
    uint32_t seed, calls;
    uint32_t Next()
    {
        calls++;
        seed = seed * 0x6C078965u + 1;
        return seed >> 16;
    }
};

class CLandMass;
class CCoarseMap;
class CGrid16;
struct CPlayerSlot;

IMapGeneratorHost *gHost;         // 0x1A809058
uint8_t *gLandscape;              // 0x1A80905C (height, type, flags, -)
uint8_t *gObjects;                // 0x1A809060 (byte 3: resources)
int gSize;                        // 0x1A809034
uint8_t gPlayers;                 // 0x1A809038
int gLand;                        // 0x1A80903C (land share + 9)
uint8_t gResources;               // 0x1A809030
uint32_t gMirror;                 // 0x1A809054
uint32_t gSeed;                   // 0x1A809048
uint8_t gNoObjects;               // 0x1A809044
uint8_t gSnowLine;                // 0x1A809020 size / 15 + 80
float gScale;                     // 0x1A809050 tiles per coarse cell
int gLakes;                       // 0x1A80904C
CPlayerSlot **gSlots;             // 0x1A809068
CLandMass *gLandMass;             // 0x1A80906C
CCoarseMap *gCoarse;              // 0x1A809070
CGrid16 *gWork;                   // 0x1A809064
uint16_t *gPreview;               // 0x1A809074
int gPreviewSide;                 // 0x1A809078
CRandom *gRandom;                 // 0x1A80907C

inline uint8_t &Height(int tile) { return gLandscape[tile * 4]; }
inline uint8_t &Type(int tile) { return gLandscape[tile * 4 + 1]; }
inline uint8_t &Resource(int tile) { return gObjects[tile * 4 + 3]; }

// ---------------------------------------------------------------------------
// Hex spiral (0x1A807A30): offsets sorted by distance, six per step;
// read as x, y, x, y, ... (0x1A807CA0). One table serves all instances.

class CHexSpiral {
public:
    CHexSpiral() : m_index(0), m_second(0) { Build(); }
    void Reset() { m_index = 0; m_second = 0; }           // 0x1A807C90
    int Next()                                            // 0x1A807CA0
    {
        if (m_second) {
            m_second = 0;
            return gTable[m_index++][1];
        }
        m_second = 1;
        return gTable[m_index][0];
    }

private:
    static void Build();
    static int16_t gTable[8000][2];
    static bool gBuilt;
    int m_index, m_second;
};

int16_t CHexSpiral::gTable[8000][2];
bool CHexSpiral::gBuilt;

void CHexSpiral::Build()
{
    if (gBuilt)
        return;
    gBuilt = true;
    static int candidate[2000][3];   // weight, ring, step
    int ring = 1, step = 0;
    for (int i = 0; i < 2000; i++) {
        int b = ring * 2 - step;
        candidate[i][0] = step * step * 7569 + b * b * 2500;
        candidate[i][1] = ring;
        candidate[i][2] = step;
        if (++step == ring) {
            step = 0;
            ring++;
        }
    }
    gTable[0][0] = 0;
    gTable[0][1] = 0;
    int at = 1;
    do {
        int best = 0x7FFFFFFF, pick = 0;
        for (int i = 0; i < 2000; i++)
            if (candidate[i][0] < best) {
                best = candidate[i][0];
                pick = i;
            }
        candidate[pick][0] = 0x7FFFFFFF;
        int16_t x = (int16_t)candidate[pick][1], y = (int16_t)candidate[pick][2];
        int16_t (*e)[2] = &gTable[at];
        e[0][0] = x;          e[0][1] = y;
        e[1][0] = x - y;      e[1][1] = x;
        e[2][0] = -y;         e[2][1] = x - y;
        e[3][0] = -x;         e[3][1] = -y;
        e[4][0] = y - x;      e[4][1] = -x;
        e[5][0] = y;          e[5][1] = y - x;
        at += 6;
    } while (at < 0x1F3B);
}

CHexSpiral *gSpiral;              // 0x1A809080

// ---------------------------------------------------------------------------
// Byte grid (0x1A802A40) and word grid (0x1A801C90).

class CGrid8 {
public:
    explicit CGrid8(int n) : m_n(n)
    {
        m_data = new uint8_t[n * n];
        memset(m_data, 0, n * n);
    }
    ~CGrid8() { delete[] m_data; }
    int Get(int x, int y) const                           // 0x1A802A90
    {
        if (x < m_n && y < m_n)
            return m_data[m_n * y + x];
        return -1;
    }
    void Set(int x, int y, uint8_t value)                 // 0x1A802AC0
    {
        if (x < m_n && y < m_n)
            m_data[m_n * y + x] = value;
    }
    int GetAt(int i) const                                // 0x1A802AF0
    {
        if (i < m_n * m_n)
            return m_data[i];
        return -1;
    }
    uint8_t *m_data;
    int m_n;
};

// 256x256 marks of the shape being drawn. The original clears all of it
// for each shape (0x1A801D50); the port clears what the last shape set.
class CGrid16 {
public:
    explicit CGrid16(int n) : m_w(n), m_h(n)
    {
        m_data = new uint16_t[n * n];
        memset(m_data, 0, n * n * 2);
        m_x0 = m_y0 = n;
        m_x1 = m_y1 = -1;
    }
    ~CGrid16() { delete[] m_data; }
    uint16_t Get(int x, int y) const                      // 0x1A801CD0
    {
        if (x < m_w && x >= 0 && y < m_h && y >= 0)
            return m_data[m_w * y + x];
        return 0;
    }
    void Set(int x, int y, uint16_t value)                // 0x1A801D10
    {
        if (x < m_w && x >= 0 && y < m_h && y >= 0) {
            m_data[m_w * y + x] = value;
            if (x < m_x0) m_x0 = x;
            if (x > m_x1) m_x1 = x;
            if (y < m_y0) m_y0 = y;
            if (y > m_y1) m_y1 = y;
        }
    }
    void Clear()                                          // 0x1A801D50
    {
        for (int y = m_y0; y <= m_y1; y++)
            memset(&m_data[m_w * y + m_x0], 0, (m_x1 - m_x0 + 1) * 2);
        m_x0 = m_y0 = m_w;
        m_x1 = m_y1 = -1;
    }

private:
    uint16_t *m_data;
    int m_w, m_h;
    int m_x0, m_y0, m_x1, m_y1;
};

// ---------------------------------------------------------------------------
// Players (0x20 bytes, 0x1A8069D0).

struct CPlayerSlot {
    int x, y;                 // +0x00 place on the land mass grid
    int startX, startY;       // +0x08 start tile
    int nearX, nearY;         // +0x10 coarse cell for its resources
    int value;                // +0x18 (params +0x2C)
    uint8_t flag;             // +0x1C (params +0x30 & 1)
};

// ---------------------------------------------------------------------------
// Shapes (0x1A801630): a rectangle on the map, drawn as a diamond outline
// (0x1A8017E0) and filled from the middle. Virtual slots as the vtables:
// Fill (+0), Outline (+4), Paint (+8).

int ChooseStep(int dx, int dy)                            // 0x1A801B90
{
    uint32_t r = gRandom->Next() % 100;
    float ratio = dx < dy ? FDiv(dx, dy) : FDiv(dy, dx);
    int v = (int)FSub(80.0f, FMul(ratio, 100.0f));
    int a = v < 0 ? -v : v;
    int straight = a < 40 ? a + 10 : (80 - a) / 3;
    if ((int)r < straight)
        return 1;
    if ((int)r < a + straight)
        return 2;
    if ((int)r < 100)
        return 3;
    return -1;
}

class CShape {
public:
    CShape(int x1, int y1, int x2, int y2, int kind, int border, int size, CGrid16 *grid);
    virtual ~CShape() {}
    virtual void Fill(int x, int y);                      // +0 0x1A801A40
    virtual void Outline(int x, int y)                    // +4 0x1A801C60
    {
        m_grid->Set(x - m_ox, y - m_oy, 1);
    }
    virtual void Paint(int x, int y) = 0;                 // +8
    void Draw();                                          // 0x1A8017E0

protected:
    int m_kind;                // +0x04 terrain type or colour
    int m_border;              // +0x08
    int m_size;                // +0x0C map width
    int m_x1, m_y1, m_x2, m_y2;  // +0x10
    CGrid16 *m_grid;           // +0x20
    int m_ox, m_oy;            // +0x24 grid origin
};

CShape::CShape(int x1, int y1, int x2, int y2, int kind, int border, int size, CGrid16 *grid)
{
    m_grid = grid;
    grid->Clear();
    m_kind = kind;
    m_size = size;
    m_border = border;
    int shiftX = 0, shiftY = 0;
    if (border < x1) {
        m_x1 = x1;
    } else {
        uint32_t r = gRandom->Next();
        m_x1 = m_border;
        shiftX = (int)(r % (uint32_t)(m_border / 2)) - m_border / 4;
    }
    if (m_border < y1) {
        m_y1 = y1;
    } else {
        uint32_t r = gRandom->Next();
        m_y1 = m_border;
        shiftY = (int)(r % (uint32_t)(m_border / 2)) - m_border / 4;
    }
    int limit = m_size - m_border;
    if (x2 < limit) {
        m_x2 = x2;
    } else {
        uint32_t r = gRandom->Next();
        shiftX = (int)(r % (uint32_t)(m_border / 2)) - m_border / 4;
        m_x2 = limit;
    }
    if (y2 < limit) {
        m_y2 = y2;
    } else {
        uint32_t r = gRandom->Next();
        shiftY = (int)(r % (uint32_t)(m_border / 2)) - m_border / 4;
        m_y2 = m_size - m_border;
    }
    m_x1 += shiftX;
    m_ox = m_x1 - 10;
    m_y1 += shiftY;
    m_x2 += shiftX;
    m_y2 += shiftY;
    m_oy = m_y1 - 10;
}

void CShape::Draw()
{
    if (m_x2 - m_x1 < 14 || m_y2 - m_y1 < 14)
        return;
    int midX = (m_x2 - m_x1) / 2 + m_x1;
    int midY = (m_y2 - m_y1) / 2 + m_y1;
    const int px[4] = { midX, m_x1, midX, m_x2 };
    const int py[4] = { m_y1, midY, m_y2, midY };
    int last = m_size - 1;
    for (int i = 0; i < 4; i++) {
        int x = px[i], y = py[i];
        int tx = i == 3 ? px[0] : px[i + 1];
        int ty = i == 3 ? py[0] : py[i + 1];
        while (x != tx || y != ty) {
            int dx = tx - x, dy = ty - y;
            int step = ChooseStep(dx < 0 ? -dx : dx, dy < 0 ? -dy : dy);
            if (step == 1) {
                if (tx > x) {
                    if (x < last)
                        x++;
                } else if (tx < x) {
                    if (x > 0)
                        x--;
                }
            } else if (step == 2) {
                bool moved = false;
                if (tx < x) {
                    if (ty > y && y < last) {
                        y++;
                        moved = true;
                    }
                } else if (ty >= y && x < last && y < last) {
                    x++;
                    y++;
                    moved = true;
                }
                if (!moved) {
                    if (x < tx) {
                        if (ty < y && y > 0)
                            y--;
                    } else {
                        if (ty <= y && x > 0 && y > 0) {
                            x--;
                            y--;
                        }
                    }
                }
            } else if (step == 3) {
                bool done = false;
                if (x < tx) {
                    if (ty > y && y < last) {
                        y++;
                        done = true;
                    }
                } else if (ty >= y && x > 0) {
                    x--;
                    done = true;
                }
                if (!done) {
                    if (tx < x) {
                        if (ty < y && y > 0)
                            y--;
                    } else if (ty <= y && x < last) {
                        x++;
                    }
                }
            }
            Outline(x, y);
        }
    }
    Fill((m_x2 - m_x1) / 2 + m_x1, (m_y2 - m_y1) / 2 + m_y1);
}

// Flood fill over the hex neighbours (queue of 512; a neighbour off the
// map is tile 0, as in the original).
void CShape::Fill(int x, int y)
{
    static int queue[512];
    int count = m_size * m_size;
    unsigned head = 0, tail = 1;
    queue[0] = m_size * y + x;
    Paint(x, y);
    do {
        int tile = queue[head];
        head = (head + 1) & 0x1FF;
        for (int dir = 0; dir < 6; dir++) {
            int next = 0, t;
            switch (dir) {
            case 0: t = tile - m_size - 1; if (t >= 0) next = t; break;
            case 1: t = tile - m_size;     if (t >= 0) next = t; break;
            case 2: t = tile - 1;          if (t >= 0) next = t; break;
            case 3: t = tile + 1;          if (t < count) next = t; break;
            case 4: t = tile + m_size;     if (t < count) next = t; break;
            default: t = tile + m_size + 1; if (t < count) next = t; break;
            }
            int nx = next % m_size, ny = next / m_size;
            if (m_grid->Get(nx - m_ox, ny - m_oy) == 0) {
                queue[tail] = next;
                tail = (tail + 1) & 0x1FF;
                Paint(nx, ny);
            }
        }
    } while (head != tail);
}

// Land (0x1A802F60, vtable 0x1A8080A4): sets the terrain and raises the
// height, toward the middle by up to 20 when raise is set.
class CLandShape : public CShape {
public:
    CLandShape(int x1, int y1, int x2, int y2, bool raise, int kind, int border,
               int size, CGrid16 *grid)
        : CShape(x1, y1, x2, y2, kind, border, size, grid)
    {
        int h = m_y2 - m_y1;
        m_raise = raise;
        m_radius = ((m_x2 - m_x1) + h) / 2;
        m_factor = FDiv(20.0f, (float)m_radius);
        m_cx = (m_x2 - m_x1) / 2 + m_x1;
        m_cy = h / 2 + m_y1;
    }
    void Outline(int x, int y)                            // 0x1A803120
    {
        m_grid->Set(x - m_ox, y - m_oy, 1);
        int tile = m_size * y + x;
        if (Type(tile) != (uint8_t)m_kind)
            Type(tile) = (uint8_t)m_kind;
        Height(tile)++;
    }
    void Paint(int x, int y)                              // 0x1A803000
    {
        m_grid->Set(x - m_ox, y - m_oy, 1);
        int tile = m_size * y + x;
        if (Type(tile) != (uint8_t)m_kind)
            Type(tile) = (uint8_t)m_kind;
        if (!m_raise)
            return;
        int dx = x - m_cx, dy = y - m_cy;
        float d = FMul((float)((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy)), m_factor);
        if (d >= 20.0f) {
            Height(tile)++;
            return;
        }
        uint32_t r = gRandom->Next() % 3;
        float v = FAdd(FAdd(FSub(20.0f, d), (double)r), (double)Height(tile));
        Height(tile) = (uint8_t)(int)v;
    }

private:
    int m_radius;              // +0x2C
    int m_cx, m_cy;            // +0x30
    float m_factor;            // +0x38
    bool m_raise;              // +0x3C
};

// Mountain (0x1A8065D0 on 0x1A802B40, vtable 0x1A8080DC): the outline
// turns grass and water into raised grass, the inside is filled ring by
// ring inward (0x1A802BB0), each tile 3-4 above its lowest marked
// neighbour; above the snow line it becomes rock (0x80).
class CMountainShape : public CShape {
public:
    CMountainShape(int x1, int y1, int x2, int y2, int border, int size, CGrid16 *grid)
        : CShape(x1, y1, x2, y2, 0, border, size, grid) {}
    void Fill(int x, int y);
    void Outline(int x, int y)                            // 0x1A806610
    {
        int tile = m_size * y + x;
        uint8_t t = Type(tile);
        if (t == 0x10 || t == 7) {
            Type(tile) = 0x10;
            Height(tile) += 5;
        }
        m_grid->Set(x - m_ox, y - m_oy, 1);
    }
    void Paint(int x, int y)                              // 0x1A806680
    {
        uint8_t low = 0xFF;
        for (int d = 0; d < 6; d++) {
            int tile = (kDy[d] + y) * m_size + kDx[d] + x;
            if (Height(tile) < low && m_grid->Get(kDx[d] - m_ox + x, kDy[d] - m_oy + y) != 0)
                low = Height(tile);
        }
        int tile = m_size * y + x;
        if (low < 0xFA)
            Height(tile) = (uint8_t)(((gRandom->Next() & 0xFF) & 1) + low + 3);
        else
            Height(tile) = low;
        Type(tile) = Height(tile) < gSnowLine ? 0x20 : 0x80;
    }

private:
    uint16_t Mark(int x, int y) const { return m_grid->Get(x - m_ox, y - m_oy); }
    static const int kDx[6], kDy[6];
};

const int CMountainShape::kDx[6] = { -1, 0, 1, 1, 0, -1 };
const int CMountainShape::kDy[6] = { 0, 1, 1, 0, -1, -1 };

void CMountainShape::Fill(int x, int y)
{
    int dir = 0;
    unsigned level = 1;
    while (Mark(x + kDx[dir], y + kDy[dir]) == 0 && y > 0) {
        if (++dir == 6) {
            dir = 0;
            y--;
        }
    }
    int savedDir = 0;
    bool found;
    int count;
    for (;;) {
        // 0x1A802C28
        dir = 0;
        found = false;
        count = 0;
        for (;;) {
            // 0x1A802C33
            if (found && Mark(x + kDx[dir], y + kDy[dir]) == 0) {
                // 0x1A802E1A: step on along the ring
                if (count >= 7)
                    return;
                Paint(x, y);
                m_grid->Set(x - m_ox, y - m_oy, (uint16_t)level++);
                x += kDx[dir];
                y += kDy[dir];
                break;
            }
            if (count >= 7)
                return;
            if (Mark(x + kDx[dir], y + kDy[dir]) != 0)
                found = true;
            if (dir == 5)
                dir = 0;
            else
                dir++;
            savedDir = dir;
            if (++count != 7)
                continue;
            // enclosed: mark it, then walk back down the levels
            Paint(x, y);
            m_grid->Set(x - m_ox, y - m_oy, (uint16_t)level++);
            int nextX = 0, nextY = 0;
            bool done = false;
            for (;;) {
                // 0x1A802CFE
                if (done)
                    break;
                bool open = false;
                for (int d = 0; d < 6; d++) {
                    if (Mark(x + kDx[d], y + kDy[d]) == 0) {
                        open = true;
                        break;
                    }
                    if (Mark(x + kDx[d], y + kDy[d]) == Mark(x, y) - 1) {
                        nextX = x + kDx[d];
                        nextY = y + kDy[d];
                    }
                }
                if (open) {
                    count = 0;
                    if (level == 1)
                        done = true;
                    break;
                }
                x = nextX;
                y = nextY;
                level = Mark(x, y);
                if (level == 1)
                    done = true;
            }
            dir = savedDir;
        }
    }
}

// Objects (0x1A8067C0, vtable 0x1A8080E8): per tile one chance in
// (100 - density) for one of count types from first on tiles of the
// terrain group, not within 7 rows or columns of a start.
class CObjectShape : public CShape {
public:
    CObjectShape(int x1, int y1, int x2, int y2, int first, int count, int density,
                 int kind, int border, int size, CGrid16 *grid)
        : CShape(x1, y1, x2, y2, kind, border, size, grid),
          m_first(first), m_count(count), m_density(density) {}
    void Paint(int x, int y)                              // 0x1A806820
    {
        m_grid->Set(x - m_ox, y - m_oy, 1);
        uint32_t r = gRandom->Next();
        if ((uint32_t)r % (uint32_t)(100 - m_density) != 0)
            return;
        if (gPlayers != 0) {
            bool near = false;
            for (int p = 0; p < gPlayers; p++) {
                int sx = gSlots[p]->startX, sy = gSlots[p]->startY;
                int ax = x - sx, ay = y - sy;
                if ((ax < 0 ? -ax : ax) < 7 || (ay < 0 ? -ay : ay) < 7)
                    near = true;
            }
            if (near)
                return;
        }
        if ((Type(m_size * y + x) & 0xF0) != (uint32_t)m_kind)
            return;
        int type = m_first + (int)(gRandom->Next() % (uint32_t)m_count);
        gHost->PlaceObject(x, y, type);
        if (gMirror & 1)
            gHost->PlaceObject(y, x, type);
        if (gMirror & 2)
            gHost->PlaceObject(m_size - y - 1, m_size - x - 1, type);
        if ((gMirror & 1) && (gMirror & 2))
            gHost->PlaceObject(m_size - x - 1, m_size - y - 1, type);
    }

private:
    int m_first;               // +0x2C
    int m_count;               // +0x30
    int m_density;             // +0x34
};

// Preview (0x1A806AD0, vtable 0x1A8080F8): paints the colour into the
// preview work buffer.
class CPreviewShape : public CShape {
public:
    CPreviewShape(int x1, int y1, int x2, int y2, uint16_t colour, int border, int size,
                  CGrid16 *grid)
        : CShape(x1, y1, x2, y2, colour, border, size, grid) {}
    void Paint(int x, int y)                              // 0x1A806B60
    {
        m_grid->Set(x - m_ox, y - m_oy, 1);
        gPreview[m_size * y + x] = (uint16_t)m_kind;
    }
};

// ---------------------------------------------------------------------------
// The land mass (0x1A801000 / 0x1A806080): an n x n grid of land (1),
// water (0) and players (0x65).

class CLandMass {
public:
    CLandMass(int n, int land) : m_grid(n), m_land(land) {}
    virtual ~CLandMass() {}
    virtual void Place() = 0;
    CGrid8 m_grid;             // +0x04
    int m_land;                // +0x0C
};

class CLandMassFree : public CLandMass {       // vtable 0x1A80805C
public:
    CLandMassFree(int n, int land) : CLandMass(n, land) {}
    void Place();                                         // 0x1A801030
};

class CLandMassMirror : public CLandMass {     // vtable 0x1A8080D8
public:
    CLandMassMirror(int n, int land) : CLandMass(n, land) {}
    void Place();                                         // 0x1A8060A0
private:
    void RandomCell(uint32_t *x, uint32_t *y, bool anywhere);  // 0x1A806380
};

// Players as far apart as the distance sums allow, then land cells.
void CLandMassFree::Place()
{
    int n = m_grid.m_n;
    uint8_t *cells = m_grid.m_data;
    int x = (int)(gRandom->Next() % (uint32_t)n);
    int y = (int)(gRandom->Next() % (uint32_t)n);
    cells[n * y + x] = 0x65;
    gSlots[0]->x = x;
    gSlots[0]->y = y;
    int *sumX = new int[n];
    int *sumY = new int[n];
    memset(sumX, 0, n * 4);
    memset(sumY, 0, n * 4);
    if (gPlayers > 1) {
        int cube = n * n * n;
        int placed = 1;
        int best = 0;
        do {
            sumX[x] += cube;
            sumY[y] += cube;
            for (int i = 1; i < n; i++) {
                int v = (n - i) * (n - i) * (n - i);
                if (x - i >= 0) sumX[x - i] += v;
                if (x + i < n) sumX[x + i] += v;
                if (y - i >= 0) sumY[y - i] += v;
                if (y + i < n) sumY[y + i] += v;
            }
            int minX = 0, minY = 0;
            for (int i = 1; i < n; i++) {
                if (sumX[i] < sumX[minX]) minX = i;
                if (sumY[i] < sumY[minY]) minY = i;
            }
            gSlots[placed]->x = minX;
            gSlots[placed]->y = minY;
            int slackX = (int)FMul((float)sumX[minX], 0.4);
            int slackY = (int)FMul((float)sumY[minY], 0.4);
            x = minX;
            y = minY;
            best = 0;
            int pickX = minX;
            for (int u = 0; u < n; u++) {
                if (u == x || !(sumX[u] < sumX[minX] + slackX))
                    continue;
                int dMin = n * 2, dU = n * 2;
                for (int k = 0; k < placed; k++) {
                    int ax = gSlots[k]->x, ay = gSlots[k]->y;
                    int dy = ay - minY < 0 ? minY - ay : ay - minY;
                    int d1 = (ax - x < 0 ? x - ax : ax - x) + dy;
                    if (d1 < dMin) dMin = d1;
                    int d2 = (ax - u < 0 ? u - ax : ax - u) + dy;
                    if (d2 < dU) dU = d2;
                }
                if (dMin < dU && best < dU) {
                    pickX = u;
                    best = dU;
                }
            }
            x = pickX;
            int pickY = minY;
            for (int u = 0; u < n; u++) {
                if (u == y || !(sumY[u] < sumY[minY] + slackY))
                    continue;
                int dMin = n * 2, dU = n * 2;
                for (int k = 0; k < placed; k++) {
                    int ax = gSlots[k]->x, ay = gSlots[k]->y;
                    int dx = ax - x < 0 ? x - ax : ax - x;
                    int d1 = (ay - y < 0 ? y - ay : ay - y) + dx;
                    if (d1 < dMin) dMin = d1;
                    int d2 = (ay - u < 0 ? u - ay : ay - u) + dx;
                    if (d2 < dU) dU = d2;
                }
                if (dMin < dU && best < dU) {
                    pickY = u;
                    best = dU;
                }
            }
            y = pickY;
            cells[n * y + x] = 0x65;
            gSlots[placed]->x = x;
            gSlots[placed]->y = y;
            placed++;
        } while (placed < gPlayers);
    }
    delete[] sumX;
    delete[] sumY;
    uint32_t count = (uint32_t)(n * n);
    int fill = (int)FSub(FMul(FMul((float)m_land, 0.01f), (double)(int)count), (double)gPlayers);
    for (; fill > 0; fill--) {
        uint32_t at = gRandom->Next() % count;
        while (cells[at] != 0) {
            at++;
            if ((int)at >= (int)count)
                at = 0;
        }
        cells[at] = 1;
    }
}

void CLandMassMirror::RandomCell(uint32_t *x, uint32_t *y, bool anywhere)
{
    uint32_t n = (uint32_t)m_grid.m_n;
    if ((gMirror & 1) && !(gMirror & 2)) {
        if (!anywhere) {
            *x = gRandom->Next() % (n - 1);
            *y = gRandom->Next() % (n - *x - 1) + 1 + *x;
        } else {
            *x = gRandom->Next() % n;
            *y = gRandom->Next() % (n - *x) + *x;
        }
        return;
    }
    if (!(gMirror & 2))
        return;
    if (!(gMirror & 1)) {
        if (!anywhere) {
            *x = gRandom->Next() % (n - 1);
            *y = gRandom->Next() % (n - *x - 1);
        } else {
            *x = gRandom->Next() % n;
            *y = gRandom->Next() % (n - *x);
        }
        return;
    }
    if (anywhere) {
        *x = gRandom->Next() % (uint32_t)((int)n / 2);
        *y = gRandom->Next() % (n - *x * 2) + *x;
    } else {
        *x = gRandom->Next() % (uint32_t)(((int)n - 1) / 2);
        *y = gRandom->Next() % (n - (*x * 2 + 2)) + 1 + *x;
    }
}

// The land is drawn in one part of the map; the generator mirrors the
// landscape at the end. Starts: the drawn ones, then their mirror images.
void CLandMassMirror::Place()
{
    int n = m_grid.m_n;
    uint8_t *cells = m_grid.m_data;
    float area = FSub(FMul(FMul((float)m_land, 0.01f), (double)(n * n)), (double)gPlayers);
    int fill = (int)FMul(area, (gMirror & 2) && (gMirror & 1) ? 0.25f : 0.5f);
    for (; fill > 0; fill--) {
        uint32_t x = 0, y = 0;
        do
            RandomCell(&x, &y, true);
        while (cells[y * n + x] != 0);
        cells[y * n + x] = 1;
    }
    int lists[16];
    for (int i = 0; i < 16; i++)
        lists[i] = -1;
    uint32_t xs[8], ys[8];
    int nOrig = 0, nDiag = 0, nPoint = 0, nBoth = 0;
    int placed = 0;
    while (placed < gPlayers) {
        uint32_t x = 0, y = 0;
        for (int tries = 0; tries < 40; tries++) {
            RandomCell(&x, &y, false);
            uint8_t c = cells[y * n + x];
            if (c != 0x65 && c != 1)
                break;
        }
        xs[placed] = x;
        ys[placed] = y;
        cells[y * n + x] = 0x65;
        lists[nOrig++] = placed++;
        if ((gMirror & 2) && placed < gPlayers) {
            xs[placed] = n - y - 1;
            ys[placed] = n - x - 1;
            lists[8 + nPoint++] = placed++;
        }
        if ((gMirror & 1) && placed < gPlayers) {
            xs[placed] = y;
            ys[placed] = x;
            lists[4 + nDiag++] = placed++;
        }
        if ((gMirror & 1) && (gMirror & 2) && placed < gPlayers) {
            xs[placed] = n - x - 1;
            ys[placed] = n - y - 1;
            lists[12 + nBoth++] = placed++;
        }
    }
    int slot = 0;
    for (int i = 0; i < 16; i++)
        if (lists[i] != -1) {
            gSlots[slot]->x = (int)xs[lists[i]];
            gSlots[slot]->y = (int)ys[lists[i]];
            slot++;
        }
}

// ---------------------------------------------------------------------------
// The coarse map (0x1A801D70, 0x54 bytes): the land mass at twice the
// resolution with land (1), mountains (0x66), forest (0x68), stone
// country (0x69), desert (0x6A), river sources (0x67) and starts (0x65).

class CCoarseMap {
public:
    explicit CCoarseMap(int n) : m_grid(n), m_mountains(0), m_forests(0), m_stones(0) {}
    void Build();                                         // 0x1A801DC0
    bool Nearest(int *x, int *y, int value, bool overLand); // 0x1A8027D0
    CGrid8 m_grid;             // +0x00
    int m_mountains;           // +0x08
    int m_forests;             // +0x0C
    int m_stones;              // +0x10
    static const int kDx[8], kDy[8];  // +0x14, +0x34
};

const int CCoarseMap::kDx[8] = { -1, 0, 1, 1, 1, 0, -1, -1 };
const int CCoarseMap::kDy[8] = { -1, -1, -1, 0, 1, 1, 1, 0 };

// Breadth-first search (8 neighbours, queue of 256) for the cell with the
// value nearest to the start by |dx| + |dy|; overLand only crosses
// nonzero cells.
bool CCoarseMap::Nearest(int *x, int *y, int value, bool overLand)
{
    static const int kNx[8] = { -1, 0, 1, -1, 1, 0, 1, -1 };
    static const int kNy[8] = { -1, -1, -1, 0, 0, 1, 1, 1 };
    int n = m_grid.m_n;
    uint8_t *seen = new uint8_t[n * n];
    memset(seen, 0, n * n);
    int queue[256];
    unsigned head = 0, tail = 1;
    int bestX = 0x400, bestY = 0x400;
    queue[0] = *y * n + *x;
    seen[*y * n + *x] = 1;
    do {
        int cell = queue[head];
        head = (head + 1) & 0xFF;
        for (int d = 0; d < 8; d++) {
            int cx = cell % n, cy = cell / n;
            int nx = cx + kNx[d], ny = cy + kNy[d];
            if (nx < 0 || nx >= n || ny < 0 || ny >= n) {
                nx = cx;
                ny = cy;
            }
            uint8_t *s = &seen[ny * n + nx];
            if (*s != 0)
                continue;
            *s = 1;
            if (overLand && m_grid.m_data[ny * n + nx] == 0)
                continue;
            queue[tail] = ny * n + nx;
            tail = (tail + 1) & 0xFF;
            if (m_grid.m_data[ny * n + nx] == value) {
                int dn = abs(ny - *y) + abs(nx - *x);
                int db = abs(bestY - *y) + abs(bestX - *x);
                if (dn < db) {
                    bestY = ny;
                    bestX = nx;
                }
            }
        }
    } while (head != tail);
    delete[] seen;
    if (bestX == 0x400 && bestY == 0x400)
        return false;
    *x = bestX;
    *y = bestY;
    return true;
}

void CCoarseMap::Build()
{
    CGrid8 &mass = gLandMass->m_grid;
    int n = m_grid.m_n;
    uint8_t *cells = m_grid.m_data;
    int m = mass.m_n;
    int land = 0;
    for (int y = 0; y < m; y++)
        for (int x = 0; x < m; x++) {
            if (mass.Get(x, y) == 1) {
                uint32_t gap;
                if (x + 1 < m && x - 1 >= 0 && y + 1 < m && y - 1 >= 0) {
                    if (mass.Get(x + 1, y) != 0 && mass.Get(x - 1, y) != 0 &&
                        mass.Get(x, y + 1) != 0 && mass.Get(x, y - 1) != 0)
                        gap = 100;
                    else
                        gap = gRandom->Next() % 6;
                } else {
                    gap = gRandom->Next() % 6;
                }
                if (gap != 0) {
                    cells[(n * y + x) * 2] = 1;
                    land++;
                }
                if (gap != 1) {
                    cells[(n * y + x) * 2 + 1] = 1;
                    land++;
                }
                if (gap != 2) {
                    cells[(y * 2 + 1) * n + x * 2] = 1;
                    land++;
                }
                if (gap != 3) {
                    cells[(y * 2 + 1) * n + x * 2 + 1] = 1;
                    land++;
                }
            }
            if (mass.Get(x, y) == 0x65) {
                cells[(n * y + x) * 2] = 0x65;
                cells[(n * y + x) * 2 + 1] = 0x65;
                cells[(y * 2 + 1) * n + x * 2] = 0x65;
                cells[(y * 2 + 1) * n + x * 2 + 1] = 0x65;
            }
        }
    land -= gPlayers;
    float landF = (float)land;
    m_mountains = (int)FMul(landF, 0.15f);
    m_forests = (int)FMul(landF, kHalf);
    m_stones = m_mountains;
    if (gMirror & 3) {
        m_forests += gPlayers >> 1;
        m_stones = m_mountains + (gPlayers >> 1);
    }
    if ((gMirror & 2) && (gMirror & 1)) {
        m_forests += gPlayers >> 2;
        m_stones += gPlayers >> 2;
    }

    // mountains: a cell and a land neighbour
    for (int k = 0; k < m_mountains; k++) {
        int x = (int)(gRandom->Next() % (uint32_t)n);
        int y = (int)(gRandom->Next() % (uint32_t)n);
        if (!Nearest(&x, &y, 1, true)) {
            int tries = 0;
            bool ok = false;
            while (tries <= 4) {
                x = (int)(gRandom->Next() % (uint32_t)n);
                y = (int)(gRandom->Next() % (uint32_t)n);
                tries++;
                if (Nearest(&x, &y, 1, true)) {
                    ok = true;
                    break;
                }
            }
            if (!ok || tries >= 5)
                continue;
        }
        cells[n * y + x] = 0x66;
        int ox = x, oy = y;
        if (x + 1 < n && cells[n * y + x + 1] == 1)
            ox = x + 1;
        else if (y + 1 < n && cells[(y + 1) * n + x] == 1)
            oy = y + 1;
        else if (x - 1 > 0 && cells[n * y + x - 1] == 1)
            ox = x - 1;
        else if (y - 1 > 0 && cells[(y - 1) * n + x] == 1)
            oy = y - 1;
        cells[n * oy + ox] = 0x66;
    }

    // each start's nearest mountain, else a new one beside it
    for (int p = 0; p < gPlayers; p++) {
        int sx = gSlots[p]->x * 2, sy = gSlots[p]->y * 2;
        int fx = sx, fy = sy;
        bool ok = Nearest(&fx, &fy, 0x66, true);
        if (ok && abs(fy - sy) + abs(fx - sx) <= 2) {
            gSlots[p]->nearX = fx;
            gSlots[p]->nearY = fy;
            continue;
        }
        uint32_t first = gRandom->Next() & 7;
        uint32_t d = first + 1 > 7 ? 0 : first + 1;
        if (sx == 0) sx = 1;
        if (sx == n - 1) sx--;
        if (sy == 0) sy = 1;
        if (sy == n - 1) sy--;
        bool done = false;
        while (d != first && !done) {
            if ((gMirror & 1) && (gMirror & 2) && d == 4 && first != 5)
                d = 5;
            int cx = kDx[d] + sx, cy = kDy[d] + sy;
            if (cx >= 0 && cx < n && cy >= 0 && cy < n && cells[cy * n + cx] != 0x65) {
                cells[cy * n + cx] = 0x66;
                done = true;
                gSlots[p]->nearX = kDx[d] + sx;
                gSlots[p]->nearY = kDy[d] + sy;
            }
            if (++d == 8)
                d = 0;
        }
    }

    // forests and stone country
    int forests = 0, stones = 0;
    for (int k = land; k > 0; k--) {
        if (forests <= m_forests) {
            int x = (int)(gRandom->Next() % (uint32_t)n);
            int y = (int)(gRandom->Next() % (uint32_t)n);
            if (Nearest(&x, &y, 1, false)) {
                forests++;
                cells[n * y + x] = 0x68;
            }
        }
        if (stones <= m_stones) {
            int x = (int)(gRandom->Next() % (uint32_t)n);
            int y = (int)(gRandom->Next() % (uint32_t)n);
            if (Nearest(&x, &y, 1, false)) {
                stones++;
                cells[n * y + x] = 0x69;
            }
        }
    }

    // a forest next to each start
    for (int p = 0; p < gPlayers; p++) {
        uint32_t first = gRandom->Next() % 3;
        uint32_t d = first + 4 > 7 ? 0 : first + 4;
        int sx = gSlots[p]->x, sy = gSlots[p]->y * 2;
        bool done = false;
        while (d != first + 3 && !done) {
            int cx = kDx[d] + sx * 2;
            if (cx >= 0 && cx < n) {
                int cy = kDy[d] + sy;
                if (cy >= 0 && cy < n && cells[cy * n + cx] == 0x65) {
                    cells[cy * n + cx] = 0x68;
                    done = true;
                }
            }
            if (++d == 8)
                d = 0;
        }
    }

    // a desert near each start
    for (int p = 0; p < gPlayers; p++) {
        int sx = gSlots[p]->x * 2, sy = gSlots[p]->y * 2;
        int x = sx, y = sy;
        bool ok = Nearest(&x, &y, 1, true);
        if (!ok || abs(y - sy) + abs(x - sx) > 3) {
            x = sx;
            y = sy;
            Nearest(&x, &y, 0, false);
        }
        cells[y * n + x] = 0x6A;
    }

    // stone country next to each start
    for (int p = 0; p < gPlayers; p++) {
        uint32_t first = gRandom->Next() & 7;
        uint32_t d = first + 1 > 7 ? 0 : first + 1;
        int sx = gSlots[p]->x, sy = gSlots[p]->y;
        bool done = false;
        while (d != first && !done) {
            int cx = kDx[d] + sx * 2;
            if (cx >= 0 && cx < n) {
                int cy = kDy[d] + sy * 2;
                if (cy >= 0 && cy < n) {
                    uint8_t *c = &cells[cy * n + cx];
                    if (*c == 1 || *c == 0x65) {
                        *c = 0x69;
                        done = true;
                    }
                }
            }
            if (++d == 8)
                d = 0;
        }
    }
}

// ---------------------------------------------------------------------------
// Rivers.

// Breadth-first search over the hex neighbours (queue of 1024) for the
// nearest deep water tile (type 0); -1 when none (0x1A807460).
int NearestWater(int x, int y)
{
    static int queue[1024];
    int count = gSize * gSize;
    uint8_t *seen = (uint8_t *)malloc(count);
    memset(seen, 0, count);
    unsigned head = 0, tail = 1;
    queue[0] = gSize * y + x;
    seen[x + gSize * y] = 1;
    for (;;) {
        int tile = queue[head];
        head = (head + 1) & 0x3FF;
        for (int dir = 0; dir < 6; dir++) {
            int next = 0, t;
            switch (dir) {
            case 0: t = tile - gSize - 1; if (t >= 0) next = t; break;
            case 1: t = tile - gSize;     if (t >= 0) next = t; break;
            case 2: t = tile - 1;         if (t >= 0) next = t; break;
            case 3: t = tile + 1;         if (t < count) next = t; break;
            case 4: t = gSize + tile;     if (t < count) next = t; break;
            default: t = gSize + 1 + tile; if (t < count) next = t; break;
            }
            if (seen[next] == 0) {
                queue[tail] = next;
                seen[next] = 1;
                tail = (tail + 1) & 0x3FF;
                if (Type(next) == 0) {
                    free(seen);
                    return next;
                }
            }
        }
        if (head == tail) {
            free(seen);
            return -1;
        }
    }
}

// Water-like hex neighbours (deep water or river 0x60..0x63) of a tile
// (0x1A8075F0).
inline bool Wet(uint8_t t) { return (t >= 0x60 && t <= 0x63) || t == 0; }

int WaterNeighbours(int x, int y, int tile)
{
    int count = 0;
    if (y - 1 >= 0 && y - 1 < gSize) {
        if (x - 1 >= 0 && x - 1 < gSize)
            count = Wet(Type(tile - gSize - 1)) ? 1 : 0;
        if (x >= 0 && x < gSize)
            count += Wet(Type(tile - gSize)) ? 1 : 0;
    }
    if (y >= 0 && y < gSize && x + 1 >= 0 && x + 1 < gSize)
        count += Wet(Type(tile + 1)) ? 1 : 0;
    if (y + 1 >= 0 && y + 1 < gSize) {
        if (x + 1 >= 0 && x + 1 < gSize)
            count += Wet(Type(tile + gSize + 1)) ? 1 : 0;
        if (x >= 0 && x < gSize)
            count += Wet(Type(tile + gSize)) ? 1 : 0;
    }
    if (y >= 0 && y < gSize && x - 1 >= 0 && x - 1 < gSize)
        count += Wet(Type(tile - 1)) ? 1 : 0;
    return count;
}

// Joins a river's last tile to the nearest deep water by a straight cut
// (0x1A807780).
void JoinWater(int x, int y)
{
    gSpiral->Reset();
    int tries = 91;           // 0x1A80812C: the tiles of the first 5 rings
    int ex = 0, ey = 0, k;
    for (k = 0; k < tries; k++) {
        ex = gSpiral->Next() + x;
        ey = gSpiral->Next() + y;
        if (ex >= 0 && ex < gSize && ey >= 0 && ey < gSize) {
            int tile = gSize * ey + ex;
            if (Type(tile) == 0x63 && WaterNeighbours(ex, ey, tile) == 1)
                break;
        }
    }
    if (k == tries)
        return;
    gSpiral->Reset();
    bool found = false;
    int wx = 0, wy = 0;
    for (k = 0; k < tries; k++) {
        int cx = gSpiral->Next() + x;
        int cy = gSpiral->Next() + y;
        if (cx >= 0 && cx < gSize && cy >= 0 && cy < gSize) {
            found = Type(gSize * cy + cx) == 0;
            if (found) {
                wx = cx;
                wy = cy;
                break;
            }
        }
    }
    if (!found)
        return;
    int sy = wy - ey, sx = wx - ex;
    int ay = sy < 0 ? -sy : sy, ax = sx < 0 ? -sx : sx;
    if ((ax > ay ? ax : ay) == ax) {
        float ratio = sy != 0 ? FDiv(ay, ax) : 0.0f;
        int row = wy, col = wx;
        for (int i = 1; i <= ax; i++) {
            Type(gSize * row + col) = 0;
            float v = sy >= 0 ? FSub((float)wy, FMul((float)i, ratio))
                              : FAdd(FMul((float)i, ratio), (double)wy);
            row = (int)FAdd(v, kHalf);
            Type(gSize * row + col) = 0;
            if (sx < 0)
                col++;
            else
                col--;
        }
    } else {
        float ratio = sx != 0 ? FDiv(ax, ay) : 0.0f;
        int row = wy, col = wx;
        for (int i = 1; i <= ay; i++) {
            Type(gSize * row + col) = 0;
            float v = sx >= 0 ? FSub((float)wx, FMul((float)i, ratio))
                              : FAdd(FMul((float)i, ratio), (double)wx);
            col = (int)FAdd(v, kHalf);
            Type(gSize * row + col) = 0;
            if (sy < 0)
                row++;
            else
                row--;
        }
    }
}

// One river reach from (x0, y0) toward (x1, y1) over the hex directions,
// meandering at random, with fish (0x1A807080).
void RiverReach(int x0, int y0, int x1, int y1)
{
    static const int kDx[6] = { -1, 0, 1, 1, 0, -1 };
    static const int kDy[6] = { 0, 1, 1, 0, -1, -1 };
    int ddx = x1 - x0, ddy = y1 - y0;
    int part = ISqrt(ddy * ddy + ddx * ddx) / 4;
    int width = 0, next = part * 3, dir = 0, turn = 0, best;
    bool skip = false;
    int x = x0, y = y0;
    do {
        best = 0xFFFF7;
        for (int d = 0; d < 6; d++) {
            int ey = y1 - y - kDy[d], ex = x1 - x - kDx[d];
            int dist = ISqrt(ey * ey + ex * ex);
            if (dist < best) {
                best = dist;
                if (turn == 0)
                    dir = d;
            }
        }
        uint32_t r = gRandom->Next();
        if ((r & 3) == 0 && turn == 0 && best > 8) {
            if (++dir == 6)
                dir = 0;
            turn = 3;
        }
        if (best < next) {
            width++;
            next -= part;
        }
        int tile = gSize * y + x;
        if (Type(tile) == 0x10 && !skip) {
            Type(tile) = (uint8_t)(width + 0x60);
            Resource(gSize * y + x) = (uint8_t)(gRandom->Next() % gResources);
        } else {
            skip = false;
        }
        int px = x, py = y;
        y += kDy[dir];
        x += kDx[dir];
        if (turn != 0) {
            if (turn & 1) {
                if (--dir == -1)
                    dir = 5;
            }
            turn--;
        }
        for (int k = 0; k < 6; k++) {
            int ny = kDy[k] + y, nx = kDx[k] + x;
            uint8_t t = Type(ny * gSize + nx);
            uint8_t group = t & 0xF0;
            if ((group == 0x30 || group == 0x40 || group == 0x10 || t == 8) &&
                t != 0x10 && t != 0x11) {
                // As in the original: dx[j] on both axes.
                for (int j = 0; j < 6; j++)
                    if (Type((kDy[k] + kDx[j] + y) * gSize + kDx[k] + kDx[j] + x) == 0) {
                        best = 0;
                        Type(gSize * py + px) = 0x63;
                        Type(gSize * y + x) = 0x10;
                    }
                Type(ny * gSize + nx) = 0x10;
            }
            if (Type(ny * gSize + nx) == 0) {
                best = 0;
                Type(gSize * y + x) = 0x63;
            }
            if (Type(ny * gSize + nx) == 0x11)
                skip = true;
        }
    } while (best > 3);
    JoinWater(x, y);
}

// A river course (0x1A806BB0 / 0x1A806CF0): points in tiles.
struct CRiver {
    int count;
    int *xs, *ys;
    CRiver() : count(0), xs(0), ys(0) {}
    ~CRiver() { delete[] xs; delete[] ys; }     // 0x1A807020
    void Run()                                  // 0x1A807040
    {
        for (int i = 0; i < count - 1; i++)
            RiverReach(xs[i], ys[i], xs[i + 1], ys[i + 1]);
    }
    void FromStart(int x, int y);
    void FromLand(int x, int y, int points);
};

int CellToTile(int c, float offset)
{
    return (int)FAdd(FMul(FAdd((float)c, offset), gScale), kScaleFix);
}

// From a start's coarse cell to the nearest water.
void CRiver::FromStart(int x, int y)
{
    xs = new int[2];
    ys = new int[2];
    count = 2;
    int wx = x, wy = y;
    int n = gCoarse->m_grid.m_n;
    if (x != 0 && x != n - 2 && y != 0 && y != n - 2 &&
        !gCoarse->Nearest(&wx, &wy, 0, false)) {
        count = 0;
        return;
    }
    int ty = CellToTile(wy, kOne);
    int tx = CellToTile(wx, kOne);
    int tile = NearestWater(tx, ty);
    if (tile == -1) {
        count = 0;
        return;
    }
    xs[1] = tile % gSize;
    ys[1] = tile / gSize;
    xs[0] = CellToTile(x, kOne);
    ys[0] = CellToTile(y, kOne);
}

bool OpenCell(const CGrid8 &g, int x, int y)
{
    int v = g.Get(x, y);
    return v != 0 && v != 0x66 && v != 0x6A;
}

// From a land cell back to the water: the last point is the water, the
// others walk over land cells toward it.
void CRiver::FromLand(int x, int y, int points)
{
    xs = new int[points];
    ys = new int[points];
    count = points;
    int cx = x, cy = y;
    if (!gCoarse->Nearest(&cx, &cy, 0, false)) {
        count = 0;
        return;
    }
    CGrid8 &g = gCoarse->m_grid;
    int n = g.m_n;
    int ty = CellToTile(cy, kHalf);
    int tx = CellToTile(cx, kHalf);
    int tile = NearestWater(tx, ty);
    xs[count - 1] = tile % gSize;
    ys[count - 1] = tile / gSize;
    if (g.Get(cx, cy) == 1)
        g.Set(cx, cy, 0x67);
    for (int i = count - 2; i >= 0; i--) {
        bool moved = false;
        if (cx + 1 < n && OpenCell(g, cx + 1, cy)) {
            cx++;
            moved = true;
        } else if (cy + 1 < n && OpenCell(g, cx, cy + 1)) {
            cy++;
            moved = true;
        } else if (cx - 1 > 0 && OpenCell(g, cx - 1, cy)) {
            cx--;
            moved = true;
        } else if (cy - 1 > 0 && OpenCell(g, cx, cy - 1)) {
            cy--;
            moved = true;
        }
        if (g.Get(cx, cy) == 1)
            g.Set(cx, cy, 0x67);
        xs[i] = CellToTile(cx, kHalf);
        ys[i] = CellToTile(cy, kHalf);
        if (!moved)
            count = 0;
    }
}

// ---------------------------------------------------------------------------
// Terrain passes over the whole map.

// Tiles of one type with a neighbour of another become a third
// (0x1A8059F0).
void Border(int type, int neighbour, uint8_t result)
{
    int last = gHost->GetSize() - 1;
    for (int x = 1; x < last; x++)
        for (int y = 1; y < last; y++) {
            int tile = gSize * y + x;
            if (Type(tile) != type)
                continue;
            if (Type(tile + 1) == neighbour || Type(tile - 1) == neighbour ||
                Type((y - 1) * gSize + x) == neighbour ||
                Type((y + 1) * gSize + x) == neighbour ||
                Type((y + 1) * gSize + x + 1) == neighbour ||
                Type((y - 1) * gSize + x - 1) == neighbour)
                Type(tile) = result;
        }
}

// Like Border but 1-4 tiles wide in the neighbour's direction
// (0x1A805AF0).
void Spread(int type, int neighbour, uint8_t result)
{
    for (int x = 4; x < gSize - 4; x++)
        for (int y = 4; y < gSize - 4; y++) {
            if (Type(gSize * y + x) != type)
                continue;
            int width = (int)(gRandom->Next() & 3) + 1;
            if (Type(gSize * y + x + 1) == neighbour)
                for (int i = 0; i < width; i++) {
                    int t = gSize * y - i + x;
                    if (Type(t) == type) Type(t) = result;
                }
            if (Type(gSize * y + x - 1) == neighbour)
                for (int i = 0; i < width; i++) {
                    int t = gSize * y + i + x;
                    if (Type(t) == type) Type(t) = result;
                }
            if (Type((y - 1) * gSize + x) == neighbour)
                for (int i = 0, row = y; i < width; i++, row++) {
                    int t = row * gSize + x;
                    if (Type(t) == type) Type(t) = result;
                }
            if (Type((y + 1) * gSize + x) == neighbour)
                for (int i = 0, row = y; i < width; i++, row--) {
                    int t = row * gSize + x;
                    if (Type(t) == type) Type(t) = result;
                }
            if (Type((y + 1) * gSize + x + 1) == neighbour)
                for (int i = 0, row = y; i < width; i++, row--) {
                    int t = row * gSize - i + x;
                    if (Type(t) == type) Type(t) = result;
                }
            if (Type((y - 1) * gSize + x - 1) == neighbour)
                for (int i = 0; i < width; i++) {
                    int t = (y + i) * gSize + i + x;
                    if (Type(t) == type) Type(t) = result;
                }
        }
}

void Replace(int type, uint8_t result)                    // 0x1A805DB0
{
    for (int x = 1; x < gSize - 1; x++)
        for (int y = 1; y < gSize - 1; y++) {
            uint8_t *t = &Type(gSize * y + x);
            if (*t == type)
                *t = result;
        }
}

void MirrorDiagonal()                                     // 0x1A805E10
{
    for (int y = 0; y < gSize; y++)
        for (int x = 0; x < y; x++) {
            memcpy(&gLandscape[(gSize * x + y) * 4], &gLandscape[(gSize * y + x) * 4], 4);
            memcpy(&gObjects[(gSize * x + y) * 4], &gObjects[(gSize * y + x) * 4], 4);
        }
}

void MirrorPoint()                                        // 0x1A805E70
{
    for (int y = 0; y < gSize; y++)
        for (int x = 0; x < gSize - y - 1; x++) {
            int to = (gSize - x) * gSize - y - 1;
            memcpy(&gLandscape[to * 4], &gLandscape[(gSize * y + x) * 4], 4);
            memcpy(&gObjects[to * 4], &gObjects[(gSize * y + x) * 4], 4);
        }
}

// Slopes at most 5 up and 7 down toward the tiles above; rock and
// mountain grass follow the snow line (0x1A805EF0).
void Slopes()
{
    for (int y = 1; y < gSize; y++)
        for (int x = 1; x < gSize - 1; x++) {
            int above = (y - 1) * gSize + x;
            uint8_t a = Height(above - 1), b = Height(above);
            uint8_t low = b <= a ? b : a;
            uint8_t *h = &Height(gSize * y + x);
            int d = (int)low - (int)*h + 5;
            if (d < 0) {
                *h = (uint8_t)(*h + d);
                uint8_t *p = &gLandscape[(gSize * y + x) * 4];
                if (gSnowLine < p[0] && p[1] == 0x20) {
                    p[1] = 0x80;
                    Resource(gSize * y + x) = 0;
                } else if (p[0] < gSnowLine && p[1] == 0x80) {
                    p[1] = 0x20;
                }
            }
            a = Height(above - 1);
            b = Height(above);
            uint8_t high = a <= b ? b : a;
            h = &Height(gSize * y + x);
            d = (int)*h - (int)high + 7;
            if (d < 0) {
                *h = (uint8_t)(*h - d);
                uint8_t *p = &gLandscape[(gSize * y + x) * 4];
                if (gSnowLine < p[0] && p[1] == 0x20) {
                    p[1] = 0x80;
                    Resource(gSize * y + x) = 0;
                } else if (p[0] < gSnowLine && p[1] == 0x80) {
                    p[1] = 0x20;
                }
            }
        }
}

void FreeAll()
{
    delete gWork;
    gWork = 0;
    delete gLandMass;
    gLandMass = 0;
    delete gCoarse;
    gCoarse = 0;
    if (gSlots) {
        for (int i = 0; i < gPlayers; i++)
            delete gSlots[i];
        delete[] gSlots;
        gSlots = 0;
    }
    delete gRandom;
    gRandom = 0;
}

} // namespace

// ---------------------------------------------------------------------------

void InitRandomMap(IMapGeneratorHost *host, const SRandomMapParams *params)
{
    if (!gSpiral)
        gSpiral = new CHexSpiral;
    delete gLandMass;
    gLandMass = 0;
    delete gCoarse;
    gCoarse = 0;
    if (gSlots) {
        for (int i = 0; i < gPlayers; i++)
            delete gSlots[i];
        delete[] gSlots;
        gSlots = 0;
    }
    delete gRandom;
    gRandom = 0;

    gHost = host;
    host->Alloc(0x200);
    gLandscape = host->GetLandscape();
    gSize = host->GetSize();
    gObjects = host->GetObjects();
    gPlayers = params->players;
    gSlots = new CPlayerSlot *[gPlayers];
    gLand = params->land + 9;
    gResources = params->resources;
    gMirror = params->mirror;
    gSeed = params->seed;
    gNoObjects = params->noObjects;
    gSnowLine = (uint8_t)(gSize / 15 + 0x50);
    gRandom = new CRandom;
    gRandom->seed = gSeed;
    gRandom->calls = 0;

    int grid = ISqrt(gSize) / 2;
    int rest = grid % 4;
    if (rest != 0)
        grid += gSize <= 0x200 ? -rest : 4 - rest;
    gScale = FDiv(gSize - 100, grid);
    gLakes = gSize / (150 - gLand) - gPlayers;
    for (int p = 0; p < gPlayers; p++) {
        CPlayerSlot *s = new CPlayerSlot;
        memset(s, 0, sizeof *s);
        s->value = params->player[p].value;
        s->flag = params->player[p].flag & 1;
        gSlots[p] = s;
    }
    if ((gMirror & 3) == 0)
        gLandMass = new CLandMassFree(grid / 2, gLand);
    else
        gLandMass = new CLandMassMirror(grid / 2, gLand);
    gLandMass->Place();
    gCoarse = new CCoarseMap(grid);
    gCoarse->Build();
    for (int p = 0; p < gPlayers; p++) {
        int x = gSlots[p]->x, y = gSlots[p]->y;
        int sx = (int)FAdd(FMul(FAdd((float)(x + x), kOne), gScale), kScaleFix);
        int sy = (int)FAdd(FMul(FAdd((float)(y + y), kOne), gScale), kScaleFix);
        gSlots[p]->startX = sx;
        gSlots[p]->startY = sy;
        host->SetStart(p + 1, sx, sy);
    }
}

// The plan at twice the preview size (green land, grey mountains, brown
// desert on dark blue), then averaged 2x2 and mirrored.
void CreatePreview(IMapGeneratorHost *host, uint16_t *preview, int side)
{
    gRandom->seed = gSeed;
    gRandom->calls = 0;
    gPreviewSide = side;
    static const uint8_t kRgb[4][3] = {
        { 0, 0x16, 0x2F },        // 7 sea
        { 0, 100, 0 },            // 0x10 land
        { 0x28, 0x28, 0x1E },     // 0x20 mountains
        { 100, 0x46, 0 },         // 0x40 desert
    };
    uint16_t colour[4];
    for (int i = 0; i < 4; i++) {
        int r = (int)FMul((float)kRgb[i][0], 0.12156863f);
        int g = (int)FMul((float)kRgb[i][1], 0.12156863f);
        int b = (int)FMul((float)kRgb[i][2], 0.12156863f);
        colour[i] = (uint16_t)(((uint8_t)r * 0x20 + (uint8_t)g) * 0x20 + (uint8_t)b);
    }
    int work = side * 2;
    int area = work * work;
    gPreview = new uint16_t[area];
    for (int i = 0; i < area; i++)
        gPreview[i] = colour[0];
    int n = gCoarse->m_grid.m_n;
    float step = FDiv(work - 40, n);
    uint32_t spread = (uint32_t)(int)FMul(step, 0.125f);
    CGrid16 *grid = new CGrid16(0x100);
    int cells = n * n;
    for (int q = 0; q < cells; q++) {
        int px = (int)FAdd(FMul((float)(q % n), step), 20.0f);
        int py = (int)FAdd(FMul((float)(q / n), step), 20.0f);
        if (gCoarse->m_grid.GetAt(q) == 0)
            continue;
        uint16_t c = colour[1];
        int d = (int)(gRandom->Next() % spread + spread);
        {
            int y2 = (int)FAdd(FAdd((float)py, d), step);
            int x2 = (int)FAdd(FAdd((float)px, d), step);
            CPreviewShape s(px - d, py - d, x2, y2, c, 0x14, work, grid);
            s.Draw();
        }
        d = (int)(gRandom->Next() % spread + spread);
        {
            int y2 = (int)FAdd(FAdd((float)py, d), step);
            int x2 = (int)FAdd(FAdd((float)px, d), step);
            CPreviewShape s(px - d, py + d, x2, y2, c, 0x14, work, grid);
            s.Draw();
        }
        float pys = FAdd((float)py, step);
        d = (int)(gRandom->Next() % spread + spread);
        {
            int y2 = (int)FSub(pys, d);
            int x2 = (int)FAdd(FAdd((float)px, d), step);
            CPreviewShape s(px + d, py - d, x2, y2, c, 0x14, work, grid);
            s.Draw();
        }
        d = (int)(gRandom->Next() % spread + spread);
        {
            int y2 = (int)FAdd(FAdd((float)py, d), step);
            int x2 = (int)FAdd(FAdd((float)px, d), step);
            CPreviewShape s(px + d, py + d, x2, y2, c, 0x14, work, grid);
            s.Draw();
        }
        {
            int y2 = (int)pys;
            int x2 = (int)FAdd((float)px, step);
            CPreviewShape s(px, py, x2, y2, c, 0x14, work, grid);
            s.Draw();
        }
    }
    for (int q = 0; q < cells; q++) {
        int px = (int)FAdd(FMul((float)(q % n), step), 20.0f);
        int py = (int)FAdd(FMul((float)(q / n), step), 20.0f);
        int v = gCoarse->m_grid.GetAt(q);
        if (v == 0)
            continue;
        uint16_t c = v == 0x66 ? colour[2] : v == 0x6A ? colour[3] : colour[1];
        int y2 = (int)FAdd((float)py, step);
        int x2 = (int)FAdd((float)px, step);
        {
            CPreviewShape s(px, py, x2, y2, c, 0x14, work, grid);
            s.Draw();
        }
        if (v != 0x66)
            continue;
        if (q % n < n - 1 && gCoarse->m_grid.GetAt(q + 1) == 0x66) {
            int bx2 = (int)FAdd(FMul(step, 1.5), (double)px);
            int bx1 = (int)FAdd(FMul(step, kHalf), (double)px);
            CPreviewShape s(bx1, py, bx2, y2, c, 0x14, work, grid);
            s.Draw();
        }
        if (q < (n - 1) * n && gCoarse->m_grid.GetAt(n + q) == 0x66) {
            int by2 = (int)FAdd(FMul(step, 1.5), (double)py);
            int by1 = (int)FAdd(FMul(step, kHalf), (double)py);
            CPreviewShape s(px, by1, x2, by2, c, 0x14, work, grid);
            s.Draw();
        }
    }
    for (int y = 0; y < side; y++)
        for (int x = 0; x < side; x++) {
            uint32_t a = gPreview[(y * 2 + 1) * work + x * 2 + 1];
            uint32_t b = gPreview[(y * 2 + 1) * work + x * 2];
            uint32_t c = gPreview[(y * 2) * work + x * 2];
            uint32_t d = gPreview[(y * 2) * work + x * 2 + 1];
            preview[y * side + x] = (uint16_t)(
                (((int)((a & 0x3E0) + (b & 0x3E0) + (c & 0x3E0) + (d & 0x3E0)) >> 2) & 0x3E0) +
                (((int)((c & 0x7C00) + (d & 0x7C00) + (a & 0x7C00) + (b & 0x7C00)) >> 2) & 0x7C00) +
                (((int)((c & 0x1F) + (d & 0x1F) + (a & 0x1F) + (b & 0x1F)) >> 2) & 0x1F));
        }
    if (gMirror & 1)
        for (int y = 0; y < side; y++)
            for (int x = 0; x < y; x++)
                preview[x * side + y] = preview[y * side + x];
    if (gMirror & 2)
        for (int y = 0; y < side; y++)
            for (int x = 0; x < side - y - 1; x++)
                preview[(side - x) * side - y - 1] = preview[y * side + x];
    delete grid;
    delete[] gPreview;
    gPreview = 0;
}

bool GenerateRandomMap(IMapGeneratorHost *host)
{
    if (gLandscape == 0)
        return false;
    gRandom->seed = gSeed;
    gRandom->calls = 0;
    gHost = host;
    gWork = new CGrid16(0x100);
    int n = gCoarse->m_grid.m_n;
    gScale = FDiv(gSize - 100, n);
    gLakes = gSize / (150 - gLand) - gPlayers;
    int cells = n * n;
    uint32_t half = (uint32_t)(int)FMul(gScale, kHalf);
    CGrid8 &coarse = gCoarse->m_grid;

    // land: five overlapping raised squares per cell, one more toward
    // the next cells when they are land as well
    for (int q = 0; q < cells; q++) {
        int cx = q % n;
        int x0 = (int)FAdd(FMul((float)cx, gScale), kScaleFix);
        int y0 = (int)FAdd(FMul((float)(q / n), gScale), kScaleFix);
        if (coarse.GetAt(q) == 0)
            continue;
        if (q < (n - 1) * n && cx != n - 1 && coarse.GetAt(q + 1) != 0 &&
            coarse.GetAt(q + n) != 0 && coarse.GetAt(q + n + 1) != 0) {
            int y2 = (int)FAdd((float)(y0 + (int)half), gScale);
            int x2 = (int)FAdd((float)(x0 + (int)half), gScale);
            CLandShape s(x0 + half, y0 + half, x2, y2, true, 0x10, 0x32, gSize, gWork);
            s.Draw();
        }
        int d = (int)(gRandom->Next() % half);
        {
            CLandShape s(x0 + d - half, y0 + d - half, x0 + d + half, y0 + d + half,
                         true, 0x10, 0x32, gSize, gWork);
            s.Draw();
        }
        float y0f = (float)y0, x0f = (float)x0;
        d = (int)(gRandom->Next() % half);
        {
            int y2 = (int)FSub(FAdd(FMul(gScale, 1.5f), y0f), d);
            CLandShape s(x0 + d - half, y0 - d + half, x0 + d + half, y2,
                         true, 0x10, 0x32, gSize, gWork);
            s.Draw();
        }
        d = (int)(gRandom->Next() % half);
        {
            int x2 = (int)FSub(FAdd(FMul(gScale, 1.5f), x0f), d);
            CLandShape s(x0 - d + half, y0 + d - half, x2, y0 + d + half,
                         true, 0x10, 0x32, gSize, gWork);
            s.Draw();
        }
        d = (int)(gRandom->Next() % half);
        {
            float big = FMul(gScale, 1.5f);
            int y2 = (int)FSub(FAdd(big, y0f), d);
            int x2 = (int)FSub(FAdd(big, x0f), d);
            CLandShape s(x0 - d + half, y0 - d + half, x2, y2, true, 0x10, 0x32, gSize, gWork);
            s.Draw();
        }
        {
            int y2 = (int)FAdd(y0f, gScale);
            int x2 = (int)FAdd(x0f, gScale);
            CLandShape s(x0, y0, x2, y2, true, 0x10, 0x32, gSize, gWork);
            s.Draw();
        }
    }

    // mountains, stretched toward neighbouring mountain cells
    for (int q = 0; q < cells; q++) {
        if (coarse.GetAt(q) != 0x66)
            continue;
        int x0 = (int)FAdd(FMul((float)(q % n), gScale), kScaleFix);
        int y0 = (int)FAdd(FMul((float)(q / n), gScale), kScaleFix);
        int up = 1, down = 1, left = 1, right = 1;
        if (q - 1 > 0 && (coarse.GetAt(q - 1) == 1 || coarse.GetAt(q - 1) == 0x66))
            left = (int)FMul(gScale, kHalf);
        if (q - n > 0 && (coarse.GetAt(q - n) == 1 || coarse.GetAt(q - n) == 0x66))
            up = (int)FMul(gScale, kHalf);
        if (q + 1 < cells && coarse.GetAt(q + 1) == 0x66)
            right = (int)FMul(gScale, kHalf);
        if (q + n < cells && coarse.GetAt(q + n) == 0x66)
            down = (int)FMul(gScale, kHalf);
        gRandom->Next();
        uint32_t r = gRandom->Next();
        int y2 = (int)FAdd((float)(down + y0), gScale);
        int x2 = (int)FAdd((float)(right + x0), gScale);
        CMountainShape s(x0 - (int)(r % (uint32_t)left), y0 - (int)(r % (uint32_t)up),
                         x2, y2, 0x32, gSize, gWork);
        s.Draw();
    }

    // desert and swamp
    for (int q = 0; q < cells; q++) {
        int x0 = (int)FAdd(FMul((float)(q % n), gScale), kScaleFix);
        int y0 = (int)FAdd(FMul((float)(q / n), gScale), kScaleFix);
        int v = coarse.GetAt(q);
        if (v == 0x6A) {
            float x0f = (float)x0, inset = FMul(gScale, 0.25f);
            int y2 = (int)FAdd((float)y0, gScale);
            int x2 = (int)FAdd(x0f, gScale);
            int y1 = (int)FAdd(inset, (double)y0);
            int x1 = (int)FAdd(inset, x0f);
            CLandShape s(x1, y1, x2, y2, false, 0x40, 0x32, gSize, gWork);
            s.Draw();
        } else if (v == 1 || v == 0x68) {
            if (gRandom->Next() % 6 > 4) {
                float x0f = (float)x0, inset = FMul(gScale, kHalf);
                int y2 = (int)FAdd((float)y0, gScale);
                int x2 = (int)FAdd(x0f, gScale);
                int y1 = (int)FAdd((float)y0, inset);
                int x1 = (int)FAdd(x0f, inset);
                CLandShape s(x1, y1, x2, y2, false, 0x18, 0x32, gSize, gWork);
                s.Draw();
            }
        }
    }

    Border(0x40, 7, 0x10);
    Border(0x40, 0x20, 0x10);
    Border(0x18, 7, 0x10);
    Border(0x18, 0x20, 0x10);
    Border(7, 0x10, 0xFF);
    Border(7, 0xFF, 0xFE);
    Replace(0xFF, 0x30);
    Replace(0xFE, gHost->Flag20() ? 8 : 0x30);
    Border(0x20, 0x10, 0x11);
    Border(0x20, 0x11, 0x21);
    Border(7, gHost->Flag20() ? 8 : 0x30, 0xFF);
    Spread(7, 0xFF, 1);
    Spread(7, 1, 2);
    Spread(7, 2, 3);
    Spread(7, 3, 4);
    Spread(7, 4, 5);
    Spread(7, 5, 6);
    Replace(0xFF, 0);

    // rivers from the starts to the sea, then from random land
    int rivers = gPlayers;
    if ((gMirror & 1) && (gMirror & 2))
        rivers = (gPlayers > 4) + 1;
    if ((gMirror & 1) || (gMirror & 2))
        rivers = (int)FMul(FAdd((float)gPlayers, kOne), kHalf);
    for (int i = 0; i < rivers; i++) {
        CRiver river;
        river.FromStart(gSlots[i]->x * 2, gSlots[i]->y * 2);
        river.Run();
    }
    for (int i = 0; i < gLakes; i++) {
        int x, y;
        do {
            do {
                x = (int)(gRandom->Next() % (uint32_t)n);
                y = (int)(gRandom->Next() % (uint32_t)n);
            } while (coarse.Get(x, y) == 0);
        } while (coarse.Get(x, y) == 0x66);
        CRiver river;
        river.FromLand(x, y, 2);
        river.Run();
    }

    // resources near the starts: coal, iron, gold in that order
    CHexSpiral spiral;
    for (int p = 0; p < gPlayers; p++)
        for (int k = 0; k < 3; k++) {
            int x = 0, y = 0;
            for (int tries = 0; tries < 50; ) {
                x = gSlots[p]->nearX;
                y = gSlots[p]->nearY;
                uint32_t r = gRandom->Next();
                r %= (uint32_t)(int)gScale;
                x = (int)FAdd(FAdd(FMul((float)x, gScale), (double)r), kScaleFix);
                r = gRandom->Next();
                r %= (uint32_t)(int)gScale;
                y = (int)FAdd(FAdd(FMul((float)y, gScale), (double)r), kScaleFix);
                tries++;
                int tile = y * gSize + x;
                if (Type(tile) == 0x20 && Resource(tile) == 0)
                    break;
            }
            uint8_t kind = k == 0 ? 0x10 : k == 1 ? 0x20 : 0x50;
            spiral.Reset();
            for (int i = 0; i < 16; i++) {
                int tx = spiral.Next() + x;
                int ty = spiral.Next() + y;
                if (tx >= 0 && tx < gSize && ty >= 0 && ty < gSize &&
                    Type(ty * gSize + tx) == 0x20) {
                    uint32_t r = gRandom->Next() % (uint32_t)(0x10 - gResources);
                    Resource(ty * gSize + tx) = (uint8_t)((uint8_t)(r + gResources) | kind);
                }
            }
        }

    // more deposits in the mountains, fish in the water
    int tiles = gSize * gSize;
    for (int t = 0; t < tiles; t++) {
        if (Type(t) == 0x20 &&
            gRandom->Next() % (uint32_t)(0xFA - gResources * 10) == 0) {
            uint8_t kind = 1, count = 0;
            uint8_t r = (uint8_t)(gRandom->Next() % 0x14);
            if (r < 7) {
                kind = 0x10; count = 0x30;
            } else if (r < 12) {
                kind = 0x20; count = 0x18;
            } else if (r < 15) {
                kind = 0x30; count = 0x12;
            } else if (r < 17) {
                kind = 0x40; count = 0x18;
            } else if (r < 20) {
                kind = 0x50; count = 0x18;
            }
            int x = t % gSize, y = t / gSize;
            spiral.Reset();
            for (int i = count; i > 0; i--) {
                int tx = spiral.Next() + x;
                int ty = spiral.Next() + y;
                if (tx >= 0 && tx < gSize && ty >= 0 && ty < gSize &&
                    Type(ty * gSize + tx) == 0x20 && Resource(ty * gSize + tx) == 0) {
                    uint32_t v = gRandom->Next() % (uint32_t)(0x10 - gResources);
                    Resource(ty * gSize + tx) = (uint8_t)((uint8_t)(v + gResources) | kind);
                }
            }
        }
        if (Type(t) <= 6)
            Resource(t) = (uint8_t)(gRandom->Next() % (uint32_t)(0x10 - gResources) + gResources);
    }

    if (gMirror & 1)
        MirrorDiagonal();
    if (gMirror & 2)
        MirrorPoint();
    Slopes();
    Border(0x80, 0x20, 0x23);
    Border(0x80, 0x23, 0x81);
    Spread(0x18, 0x10, 0x19);
    Border(0x40, 0x10, 0x14);
    Spread(0x40, 0x14, 0x41);

    // grass around the starts
    for (int p = 0; p < gPlayers; p++) {
        int sx = gSlots[p]->startX, sy = gSlots[p]->startY;
        CHexSpiral around;
        around.Reset();
        for (int i = 0x60; i > 0; i--) {
            int tx = around.Next() + sx;
            int ty = around.Next() + sy;
            if (tx >= 0 && tx < gSize && ty >= 0 && ty < gSize) {
                Type(ty * gSize + tx) = 0x10;
                Resource(ty * gSize + tx) = 0;
            }
        }
    }
    gHost->Finish();

    // trees, stones and decoration by the plan
    if (gNoObjects == 0)
        for (int q = 0; q < cells; q++) {
            int x0 = (int)FAdd(FMul((float)(q % n), gScale), kScaleFix);
            int y0 = (int)FAdd(FMul((float)(q / n), gScale), kScaleFix);
            int v = (uint8_t)coarse.GetAt(q);
            int x2 = (int)FAdd((float)x0, gScale);
            int y2 = (int)FAdd((float)y0, gScale);
            if (v == 0x68) {
                int density = (int)(gRandom->Next() % 0x19) + 0x3C;
                { CObjectShape s(x0, y0, x2, y2, 1, 10, density, 0x10, 0x32, gSize, gWork); s.Draw(); }
                { CObjectShape s(x0, y0, x2, y2, 0xAE, 4, 0x28, 0x10, 0x32, gSize, gWork); s.Draw(); }
                { CObjectShape s(x0, y0, x2, y2, 0xB5, 3, 5, 0x10, 0x32, gSize, gWork); s.Draw(); }
            } else if (v == 0x69) {
                CObjectShape s(x0, y0, x2, y2, 0x7C, 0xB, 0x5A, 0x10, 0x32, gSize, gWork);
                s.Draw();
            }
            if (v == 0x68 || v == 0x69 || v == 1 || v == 0x65) {
                { CObjectShape s(x0, y0, x2, y2, 0x4C, 10, 0x50, 0x10, 0x32, gSize, gWork); s.Draw(); }
                { CObjectShape s(x0, y0, x2, y2, 0x2B, 7, 5, 0x10, 0x32, gSize, gWork); s.Draw(); }
            }
            if (v == 1 && gRandom->Next() % 10 == 0) {
                CObjectShape s(x0, y0, x2, y2, 0xB8, 5, 0x50, 0x10, 0x32, gSize, gWork);
                s.Draw();
            }
            if (v == 1 || v == 0x68 || v == 0x69) {
                if (gRandom->Next() % 0x14 == 0) {
                    CObjectShape s(x0, y0, x2, y2, 0x38, 0x14, 2, 0x10, 0x32, gSize, gWork);
                    s.Draw();
                }
            }
            if (v == 0x6A) {
                { CObjectShape s(x0, y0, x2, y2, 0x34, 2, -300, 0x40, 0x32, gSize, gWork); s.Draw(); }
                { CObjectShape s(x0, y0, x2, y2, 0x78, 3, 0, 0x40, 0x32, gSize, gWork); s.Draw(); }
            }
        }

    FreeAll();
    gLandscape = 0;
    gObjects = 0;
    gHost = 0;
    return true;
}

int GetRandomMapGeneratorInterfaceVersion()
{
    return 5;
}
