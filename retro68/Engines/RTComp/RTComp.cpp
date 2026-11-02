// RTComp.dll (RTComp.h).

// libpng first: on Linux it refuses a <setjmp.h> included before it.
#include "png.h"

#include <stdio.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "RTComp/RTComp.h"

namespace {

// The compile's error codes (0 = done).
enum {
    kNoFolder = 1, kNoPath = 2, kOpenPng = 3, kPngError = 4, kNoMemory = 5, kPngDepth = 6,
    kPngColourType = 7, kPngChannels = 8, kPngPalette = 9, kPngSize = 10, kPngEmpty = 11,
    kOpenOutput = 12, kCount = 13,
};

// The DLL's files are opened relative to the current directory (fopen in
// the original; here through the platform's Windows path translation).
FILE *OpenFile(const char *name, const char *mode)
{
    char hostPath[512];                // the platform's S4_HOST_PATH

    if (!S4TranslatePath(name, hostPath, sizeof(hostPath)))
        return NULL;
    return fopen(hostPath, mode);
}

void WriteLE16(FILE *file, unsigned int value)
{
    unsigned char bytes[2] = {(unsigned char)value, (unsigned char)(value >> 8)};

    fwrite(bytes, 2, 1, file);
}

void WriteLE32(FILE *file, unsigned int value)
{
    unsigned char bytes[4] = {(unsigned char)value, (unsigned char)(value >> 8),
                              (unsigned char)(value >> 16), (unsigned char)(value >> 24)};

    fwrite(bytes, 4, 1, file);
}

// 0x10001B70: a file's 0x14-byte header (+0 kind, +0x10 one).
void WriteHeader(FILE *file, unsigned int kind)
{
    unsigned char header[0x14];

    memset(header, 0, sizeof(header));
    header[0] = (unsigned char)kind;
    header[1] = (unsigned char)(kind >> 8);
    header[0x10] = 1;
    fwrite(header, sizeof(header), 1, file);
}

// Four colour planes (0x10003C40: size + 1 bytes each, zeroed).
struct SPlanes {
    unsigned char *c[4];

    SPlanes() { c[0] = c[1] = c[2] = c[3] = NULL; }
    void Alloc(unsigned int size)
    {
        for (int i = 0; i < 4; ++i) {
            c[i] = new unsigned char[size + 1];
            memset(c[i], 0, size + 1);
        }
    }
    void Free()                        // 0x10003C80
    {
        for (int i = 0; i < 4; ++i) {
            delete[] c[i];
            c[i] = NULL;
        }
    }
};

// A logo (0x2C bytes): its planes (B, G, R, 0 from a 24-bit PNG), the
// palette indexes, the bounding box of what is not magenta, the size.
struct SLogo {
    SPlanes planes;                    // +0x00
    unsigned char *index;              // +0x10
    unsigned int x0, y0, x1, y1;       // +0x14
    unsigned int width, height;        // +0x24

    SLogo() : index(NULL), x0(0), y0(0), x1(0), y1(0), width(0), height(0) {}
    void Free()                        // 0x10003B80
    {
        planes.Free();
        delete[] index;
        index = NULL;
    }
};

// 0x10003AC0: the rows of a 24-bit image (B, G, R after png_set_bgr).
void SplitRgb(SLogo *logo, const unsigned char *pixels)
{
    unsigned int count = logo->width * logo->height;

    logo->planes.Alloc(count);
    for (unsigned int i = 0; i < count; ++i, pixels += 3) {
        logo->planes.c[0][i] = pixels[0];
        logo->planes.c[1][i] = pixels[1];
        logo->planes.c[2][i] = pixels[2];
    }
}

// 0x10003B10: an 8-bit image through its palette (R, G, B: unlike the
// 24-bit image not swapped).
void SplitPalette(SLogo *logo, const unsigned char *pixels, const png_color *palette)
{
    unsigned int count = logo->width * logo->height;

    logo->planes.Alloc(count);
    for (unsigned int i = 0; i < count; ++i) {
        const png_color &colour = palette[pixels[i]];

        logo->planes.c[0][i] = colour.red;
        logo->planes.c[1][i] = colour.green;
        logo->planes.c[2][i] = colour.blue;
    }
}

// 0x10003BB0: the box of the pixels that are not magenta (FF 00 FF).
void FindBox(SLogo *logo)
{
    unsigned int at = 0;

    logo->x0 = logo->y0 = 1000;
    logo->x1 = logo->y1 = 0;
    for (unsigned int y = 0; y < logo->height; ++y, at += logo->width) {
        for (unsigned int x = 0; x < logo->width; ++x) {
            if (logo->planes.c[0][at + x] == 0xFF && logo->planes.c[1][at + x] == 0 &&
                logo->planes.c[2][at + x] == 0xFF)
                continue;
            if (x < logo->x0)
                logo->x0 = x;
            if (logo->x1 < x)
                logo->x1 = x;
            if (y < logo->y0)
                logo->y0 = y;
            if (logo->y1 < y)
                logo->y1 = y;
        }
    }
}

// 0x10003710: a logo PNG (20x20, 24 bits or 8 bits with 256 colours).
int LoadLogo(const char *name, SLogo *logo)
{
    png_structp png;
    png_infop info;
    unsigned char *pixels = NULL;
    png_bytep *rows = NULL;
    FILE *file = NULL;
    unsigned int rowBytes;
    int result = kPngError;

    *logo = SLogo();
    png = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (png == NULL)
        return kPngError;
    info = png_create_info_struct(png);
    if (setjmp(png->jmpbuf)) {
        png_destroy_read_struct(&png, &info, NULL);
        if (file)
            fclose(file);
        delete[] pixels;
        delete[] rows;
        return kPngError;
    }
    file = OpenFile(name, "rb");
    if (file == NULL) {
        png_destroy_read_struct(&png, &info, NULL);
        return kOpenPng;
    }
    png_init_io(png, file);
    png_read_info(png, info);
    if (info->pixel_depth != 0x18 && info->pixel_depth != 8)
        result = kPngDepth;
    else if (info->color_type != PNG_COLOR_TYPE_PALETTE && info->color_type != PNG_COLOR_TYPE_RGB)
        result = kPngColourType;
    else if (info->channels != 1 && info->channels != 3)
        result = kPngChannels;
    else if (info->color_type == PNG_COLOR_TYPE_PALETTE && info->num_palette != 0x100)
        result = kPngPalette;
    else if ((rowBytes = png_get_rowbytes(png, info)) != 0 && info->width * info->height != 0) {
        pixels = new unsigned char[info->height * rowBytes];
        rows = new png_bytep[info->height];
        for (unsigned int y = 0; y < info->height; ++y)
            rows[y] = pixels + y * rowBytes;
        png_set_bgr(png);
        png_read_image(png, rows);
        png_read_end(png, NULL);
        logo->width = info->width;
        logo->height = info->height;
        if (logo->width != 0x14 || logo->height != 0x14) {
            logo->Free();
            result = kPngSize;
        } else {
            if (info->pixel_depth == 0x18)
                SplitRgb(logo, pixels);
            else
                SplitPalette(logo, pixels, info->palette);
            FindBox(logo);
            if (logo->x1 != logo->x0 && logo->y1 != logo->y0) {
                result = 0;
            } else {
                logo->Free();
                result = kPngEmpty;
            }
        }
    }
    png_destroy_read_struct(&png, &info, NULL);
    fclose(file);
    delete[] pixels;
    delete[] rows;
    return result;
}

// 0x10003CB0: near magenta becomes magenta, then every channel 5 bits
// (x87: truncated, times 31/255 as a float).
void Quantise(SLogo *logo, int count)
{
    const float kScale = 0.12156862765550613f;      // 0x100190C0

    for (int i = 0; i < count; ++i) {
        unsigned char c0 = logo->planes.c[0][i], c1 = logo->planes.c[1][i], c2 = logo->planes.c[2][i];

        if (c0 > 200 && c1 < 110 && c2 > 200) {
            c0 = c2 = 0xFF;
            c1 = 0;
        }
        logo->planes.c[0][i] = (unsigned char)((int)((double)c0 * (double)kScale) << 3);
        logo->planes.c[1][i] = (unsigned char)((int)((double)c1 * (double)kScale) << 3);
        logo->planes.c[2][i] = (unsigned char)((int)((double)c2 * (double)kScale) << 3);
    }
}

// The colour reduction (0x10001000-0x10001B00): an octree over the four
// bytes of a colour. A node's child is chosen by bit 15 - level of each
// byte, so only levels 8 to 15 branch; the leaves are at level 16 until a
// reduction lowers the deepest level. Every node sums what passed it.
struct SNode {                         // 0x6C bytes (0x10001840)
    int level;                         // +0x00
    bool leaf;                         // +0x04
    bool listed;                       // +0x05: in its level's reducible list
    unsigned int count;                // +0x08
    unsigned int sum[4];               // +0x0C
    int index;                         // +0x1C: palette index
    int children;                      // +0x20
    SNode *child[16];                  // +0x24
    SNode *next, *prev;                // +0x64, +0x68
};

class COctree {
public:
    COctree() : m_maxLevel(0x10), m_leaves(0), m_root(NULL)
    {
        memset(m_reducible, 0, sizeof(m_reducible));
    }
    ~COctree() { Clear(); }            // 0x10001020

    bool Reset()                       // 0x10001050
    {
        Clear();
        m_maxLevel = 0x10;
        m_leaves = 0;
        memset(m_reducible, 0, sizeof(m_reducible));
        m_root = NewNode(0);
        return m_root != NULL;
    }
    void Clear()                       // 0x10001150
    {
        if (m_root)
            Free(m_root);
        m_root = NULL;
    }
    // 0x10001090: the pixels of four planes.
    bool Insert(const SPlanes &planes, unsigned int count)
    {
        if (m_root == NULL)
            return false;
        for (unsigned int i = 0; i < count; ++i) {
            unsigned char colour[4] = {planes.c[0][i], planes.c[1][i], planes.c[2][i], planes.c[3][i]};

            if (!Insert(m_root, colour)) {
                Free(m_root);
                return false;
            }
        }
        return true;
    }
    // 0x10001170: merges the leaves down to at most colours.
    void Reduce(unsigned int colours)
    {
        while (m_leaves > colours)
            ReduceOne();
    }
    // 0x10001220: the leaves' mean colours to palette entries 0.. (plane 0
    // from byte 2, plane 2 from byte 0).
    void GetPalette(SPlanes &palette)
    {
        unsigned int count = 0;

        Walk(m_root, palette, &count);
    }
    // 0x10001190: each pixel's palette index.
    void Map(const SPlanes &planes, unsigned char *out, unsigned int count)
    {
        for (unsigned int i = 0; i < count; ++i) {
            unsigned char colour[4] = {planes.c[0][i], planes.c[1][i], planes.c[2][i], planes.c[3][i]};
            SNode *node = m_root;

            // 0x10001720
            while (!node->leaf && node->level != m_maxLevel)
                node = node->child[ChildIndex(node, colour)];
            out[i] = (unsigned char)node->index;
        }
    }

private:
    // 0x10001460
    SNode *NewNode(int level)
    {
        SNode *node = new SNode;

        memset(node, 0, sizeof(*node));
        if (m_maxLevel <= level)
            ++m_leaves;
        node->level = level;
        node->leaf = m_maxLevel <= level;
        return node;
    }
    // 0x10001A00 with 0x10001B00 (a bit above 7 is never set).
    static unsigned int ChildIndex(const SNode *node, const unsigned char *colour)
    {
        int shift = 0xF - node->level;
        unsigned int index = 0;

        for (int i = 0; i < 4; ++i) {
            int bit = (int)((1u << (shift & 0x1F)) & colour[i]);

            index = index << 1 | (bit > shift ? 1u : 0u);
        }
        return index;
    }
    // 0x100013A0
    bool Insert(SNode *node, const unsigned char *colour)
    {
        int level = node->level;

        for (int i = 0; i < 4; ++i)
            node->sum[i] += colour[i];
        ++node->count;
        if (node->leaf || level >= m_maxLevel)
            return true;
        unsigned int index = ChildIndex(node, colour);
        SNode *child = node->child[index];

        if (child == NULL) {
            child = NewNode(level + 1);
            node->child[index] = child;
            ++node->children;
        }
        if (node->children > 1 && !node->listed)
            AddReducible(node);
        return Insert(child, colour);
    }
    // 0x100014E0
    void Free(SNode *node)
    {
        if (node == NULL)
            return;
        if (!node->leaf) {
            for (int i = 0; i < 16; ++i) {
                if (node->child[i]) {
                    Free(node->child[i]);
                    node->child[i] = NULL;
                    --node->children;
                }
            }
        } else {
            --m_leaves;
        }
        delete node;
    }
    // 0x10001540: in front of its level's list.
    void AddReducible(SNode *node)
    {
        SNode *head = m_reducible[node->level];

        node->next = head;
        if (head)
            head->prev = node;
        m_reducible[node->level] = node;
        node->listed = true;
    }
    // 0x100015F0: of the deepest non-empty level below the deepest level,
    // the first node with the fewest pixels, taken out of its list.
    SNode *TakeReducible()
    {
        int level = m_maxLevel - 1;
        SNode *best = NULL;

        while (m_reducible[level] == NULL)
            --level;
        for (SNode *node = m_reducible[level]; node; node = node->next) {
            if (best == NULL || node->count < best->count)
                best = node;
        }
        SNode *next = best->next, *prev = best->prev;

        if (prev == NULL)
            m_reducible[level] = next;
        else
            prev->next = next;
        if (next)
            next->prev = prev;
        best->next = best->prev = NULL;
        best->listed = true;
        return best;
    }
    // 0x10001580: a node's children merged into it.
    void ReduceOne()
    {
        SNode *node = TakeReducible();

        for (int i = 0; i < 16; ++i) {
            if (node->child[i]) {
                Free(node->child[i]);
                node->child[i] = NULL;
                --node->children;
            }
        }
        node->leaf = true;
        ++m_leaves;
        if (node->level < m_maxLevel - 1)
            m_maxLevel = node->level + 1;
    }
    // 0x100016A0 with the mean 0x10001900 (truncated per byte).
    void Walk(SNode *node, SPlanes &palette, unsigned int *count)
    {
        if (node == NULL)
            return;
        if (!node->leaf && node->level != m_maxLevel) {
            for (int i = 0; i < 16; ++i)
                Walk(node->child[i], palette, count);
            return;
        }
        if (*count <= 0xFF) {
            palette.c[0][*count] = (unsigned char)(node->sum[2] / node->count);
            palette.c[1][*count] = (unsigned char)(node->sum[1] / node->count);
            palette.c[2][*count] = (unsigned char)(node->sum[0] / node->count);
            palette.c[3][*count] = (unsigned char)(node->sum[3] / node->count);
        }
        node->index = (int)*count;
        ++*count;
    }

    int m_maxLevel;                    // +0x00
    unsigned int m_leaves;             // +0x04
    SNode *m_root;                     // +0x08
    SNode *m_reducible[16];            // +0x0C
};

void CopyEntry(SPlanes &palette, int to, int from)
{
    for (int i = 0; i < 4; ++i)
        palette.c[i][to] = palette.c[i][from];
}

// 0x10003DF0: magenta (F8 00 F8) to entry 0, the colour there to its
// place; the place (the last one moved) is returned. Without one (or with
// magenta at 0 already) all entries move up by one.
int MagentaFirst(SPlanes &palette)
{
    int moved = 0;

    for (int i = 0; i < 0x100; ++i) {
        if (palette.c[0][i] != 0xF8 || palette.c[1][i] != 0 || palette.c[2][i] != 0xF8)
            continue;
        if (palette.c[0][0] == 0xF8 && palette.c[1][0] == 0 && palette.c[2][0] == 0xF8)
            continue;
        CopyEntry(palette, i, 0);
        palette.c[0][0] = 0xF8;
        palette.c[1][0] = 0;
        palette.c[2][0] = 0xF8;
        palette.c[3][0] = 0;
        moved = i;
    }
    if (moved == 0) {
        for (int i = 0xFE; i >= 0; --i)
            CopyEntry(palette, i + 1, i);
    }
    return moved;
}

// 0x10003EA0 (first = 1) and 0x10003F30 (first = 2): the entries from
// first on move up by one, first becomes black.
void InsertBlack(SPlanes &palette, int first)
{
    for (int i = 0xFE; i >= first; --i)
        CopyEntry(palette, i + 1, i);
    for (int i = 0; i < 4; ++i)
        palette.c[i][first] = 0;
}

// 0x10003D90: the indexes follow MagentaFirst.
void RemapMagenta(unsigned char *index, unsigned int count, unsigned char moved)
{
    for (unsigned int i = 0; i < count; ++i) {
        if (moved == 0)
            ++index[i];
        else if (index[i] == 0)
            index[i] = moved;
        else if (index[i] == moved)
            index[i] = 0;
    }
}

// 0x10003FC0: the box's pixels centred in the 20x20 picture.
void Centre(SLogo *logo)
{
    if (logo->x1 - logo->x0 == 0x13 && logo->y1 - logo->y0 == 0x13)
        return;
    unsigned char centred[0x191];
    int width = (int)(logo->x1 - logo->x0) + 1;
    int height = (int)(logo->y1 - logo->y0) + 1;

    memset(centred, 0, sizeof(centred));
    for (int x = 0; x < width; ++x) {
        for (int y = 0; y < height; ++y)
            centred[(10 - (height >> 1) + y) * 0x14 + (10 - (width >> 1)) + x] =
                logo->index[logo->x0 + (y + logo->y0) * 0x14 + x];
    }
    memcpy(logo->index, centred, sizeof(centred));
}

// 0x100040B0: a transparent border, 22x22.
void AddBorder(SLogo *logo)
{
    unsigned char *bordered = new unsigned char[0x1E5];

    memset(bordered, 0, 0x1E5);
    for (int y = 0; y < 0x14; ++y)
        memcpy(bordered + 0x17 + y * 0x16, logo->index + y * 0x14, 0x14);
    delete[] logo->index;
    logo->index = bordered;
    logo->width = logo->height = 0x16;
}

// 0x100044A0: the GUI images' run-length code. 0 (transparent) and 1
// (shadow) come as runs {value, count} of at most min(width, 255); a run
// of 1 ends with the row, a run of 0 does not; other values are literal.
// The last byte written becomes 1 and a 0 follows.
unsigned int Encode(const unsigned char *pixels, unsigned char *out, int width, int height)
{
    const unsigned char *end = pixels + width * height;
    unsigned char *start = out;
    int limit = width < 0x100 ? width : 0xFF;
    unsigned int count = 0;
    int state = 2;                     // 0: in a 0 run, 1: in a 1 run, 2: literal
    int column = width;

    while (pixels < end) {
        unsigned char value = *pixels++;

        if (column == 0)
            column = width;
        --column;
        if (value == 0) {
            if (state == 0) {
                if ((int)++count <= limit)
                    continue;
                *out++ = (unsigned char)(count - 1);
            } else if (state == 1) {
                *out++ = (unsigned char)count;
            }
            state = 0;
            count = 1;
            *out++ = 0;
        } else if (value == 1) {
            if (state != 1) {
                if (state == 0)
                    *out++ = (unsigned char)count;
                state = 1;
                *out++ = 1;
                count = 1;
                continue;
            }
            if (limit < (int)++count) {
                out[0] = (unsigned char)(count - 1);
                out[1] = 1;
                out += 2;
                count = 1;
            }
            if (column == 0) {
                *out++ = (unsigned char)count;
                state = 2;
            }
        } else {
            if (state != 2) {
                *out++ = (unsigned char)count;
                state = 2;
            }
            *out++ = value;
        }
    }
    out[-1] = 1;
    out[0] = 0;
    return (unsigned int)(out + 1 - start);
}

// A palette set (0x1005 bytes, 0x10001B90): 565 (0), 555 (1) or 4444 (2);
// with shades (variant 0) the colour and 0.85, 0.7 and 0.45 of it, else
// (variant 1) the colour and half of it.
struct SPaletteSet {
    int format;                        // +0x000
    bool halfOnly;                     // +0x004
    unsigned short entries[4][0x200];  // +0x005, 0x400 bytes apart (the first 0x100 used)
};

// floor(value * factor) as the x87 code truncates value * -factor.
int Shade(unsigned int value, float factor)
{
    return (int)((double)value * (double)factor);
}

unsigned short Pack(int format, unsigned int alpha, int r, int g, int b)
{
    switch (format) {
    case 0: return (unsigned short)((r * 0x40 + g) * 0x20 + b);
    case 1: return (unsigned short)((r * 0x20 + g) * 0x20 + b);
    default: return (unsigned short)(((int)alpha + r) * 0x100 + g * 0x10 + b);
    }
}

// 0x10001BD0: count entries from the planes (R, G, B, A).
void FillPalettes(SPaletteSet *set, const SPlanes &palette, unsigned int count)
{
    static const float kShades[3] = {0.85f, 0.7f, 0.45f};       // 0x1001908C-0x100190A0

    for (unsigned int i = 0; i < count; ++i) {
        unsigned int red = palette.c[0][i], green = palette.c[1][i], blue = palette.c[2][i];
        unsigned int alpha = palette.c[3][i] & 0xF0;
        int r, g, b;

        switch (set->format) {
        case 0: r = red >> 3; g = green >> 2; b = blue >> 3; break;
        case 1: r = red >> 3; g = green >> 3; b = blue >> 3; break;
        default: r = red >> 4; g = green >> 4; b = blue >> 4; break;
        }
        set->entries[0][i] = Pack(set->format, alpha, r, g, b);
        if (set->halfOnly) {
            set->entries[1][i] = Pack(set->format, alpha, Shade(r, 0.5f), Shade(g, 0.5f), Shade(b, 0.5f));
        } else {
            for (int s = 0; s < 3; ++s)
                set->entries[1 + s][i] = Pack(set->format, alpha, Shade(r, kShades[s]), Shade(g, kShades[s]),
                                              Shade(b, kShades[s]));
        }
    }
}

// 0x100023B0: the set's palettes (4, or 2 for halfOnly) to file; index
// gets their offset, which advances only with an index file.
unsigned int WritePalettes(const SPaletteSet *set, FILE *file, FILE *index, unsigned int offset)
{
    int palettes = set->halfOnly ? 2 : 4;

    if (index)
        WriteLE32(index, offset);
    for (int p = 0; p < palettes; ++p) {
        for (int i = 0; i < 0x100; ++i)
            WriteLE16(file, set->entries[p][i]);
        if (index)
            offset += 0x200;
    }
    return offset;
}

}  // namespace

IRTComp::IRTComp()
    : m_path(NULL), m_errorFile(NULL), m_bColours(false)
{
    memset(m_colours, 0, sizeof(m_colours));
}

IRTComp::~IRTComp()
{
    delete[] m_path;
    delete[] m_errorFile;
}

// RTComp.dll 0x10002720: the folder must exist (the current directory is
// changed to it and back).
int IRTComp::SetWorkingPath(const char *path)
{
    char current[0x400];

    if (path == NULL || path[0] == 0)
        return 1;
    GetCurrentDirectoryA(sizeof(current), current);
    if (!SetCurrentDirectoryA(path))
        return 1;
    SetCurrentDirectoryA(current);
    delete[] m_path;
    m_path = new char[strlen(path) + 1];
    strcpy(m_path, path);
    return 0;
}

// RTComp.dll 0x100027F0 (the compile does not use them)
int IRTComp::SetPlayerColours(const unsigned char *colours)
{
    memcpy(m_colours, colours, sizeof(m_colours));
    m_bColours = true;
    return 0;
}

// RTComp.dll 0x100036A0
void IRTComp::SetErrorFile(const char *name)
{
    delete[] m_errorFile;
    m_errorFile = NULL;
    if (name) {
        m_errorFile = new char[strlen(name) + 1];
        strcpy(m_errorFile, name);
    }
}

// RTComp.dll 0x10002830: HerFig_0..count-1.png of the working path to
// 1.gfx (each logo twice), 1.gil and the palettes 1.p24-1.p26 (2 each,
// index 1.pi2) and 1.p44-1.p46 (4 each, index 1.pi4).
int IRTComp::Compile(int count)
{
    // The files in the order they are opened, with their header kind.
    enum { kGfx, kGil, kPi2, kP25, kP26, kP24, kPi4, kP45, kP46, kP44, kFiles };
    static const char *const kNames[kFiles] = {
        "1.gfx", "1.gil", "1.pi2", "1.p25", "1.p26", "1.p24", "1.pi4", "1.p45", "1.p46", "1.p44",
    };
    static const unsigned short kKinds[kFiles] = {
        0x8000, 0x8003, 0x8003, 0x8001, 0x8001, 0x8001, 0x8003, 0x8001, 0x8001, 0x8001,
    };
    FILE *files[kFiles];
    char current[0x400];
    unsigned int gfxOffset, offset2 = 0x14, offset4 = 0x14;
    unsigned short imageTag = 0x170C;
    COctree octree;

    if (count < 1 || count > 8)
        return kCount;
    if (m_path == NULL)
        return kNoPath;
    GetCurrentDirectoryA(sizeof(current), current);
    if (!SetCurrentDirectoryA(m_path))
        return kNoFolder;
    memset(files, 0, sizeof(files));
    for (int f = 0; f < kFiles; ++f) {
        files[f] = OpenFile(kNames[f], "wb");
        if (files[f] == NULL) {
            SetCurrentDirectoryA(current);
            SetErrorFile(kNames[f]);
            for (int g = 0; g < f; ++g)
                fclose(files[g]);
            return kOpenOutput;
        }
        WriteHeader(files[f], kKinds[f]);
    }
    gfxOffset = 0x14;
    for (int n = 0; n < count; ++n) {
        char name[100];
        SLogo logo;
        SPlanes palette;
        int result;

        sprintf(name, "HerFig_%d.png", n);
        result = LoadLogo(name, &logo);
        if (result != 0) {
            SetCurrentDirectoryA(current);
            SetErrorFile(name);
            for (int f = 0; f < kFiles; ++f)
                fclose(files[f]);
            return result;
        }
        octree.Reset();
        palette.Alloc(0x100);
        Quantise(&logo, 400);
        octree.Insert(logo.planes, 400);
        octree.Reduce(0xFD);
        octree.GetPalette(palette);
        int moved = MagentaFirst(palette);

        InsertBlack(palette, 1);
        InsertBlack(palette, 2);
        logo.index = new unsigned char[0x191];
        octree.Map(logo.planes, logo.index, 400);
        RemapMagenta(logo.index, 400, (unsigned char)moved);
        // 0x10003F00 and 0x10003F90: the colours after the two blacks.
        for (int i = 0; i < 400; ++i) {
            if (logo.index[i] != 0)
                ++logo.index[i];
        }
        for (int i = 0; i < 400; ++i) {
            if (logo.index[i] != 0 && logo.index[i] != 1)
                ++logo.index[i];
        }
        octree.Clear();
        Centre(&logo);
        AddBorder(&logo);
        // Each logo twice: the image and its palettes.
        for (int copy = 0; copy < 2; ++copy) {
            unsigned char *code = new unsigned char[logo.width * logo.height + 1];
            unsigned int size;

            WriteLE32(files[kGil], gfxOffset);
            WriteLE16(files[kGfx], logo.width);
            WriteLE16(files[kGfx], logo.height);
            WriteLE16(files[kGfx], (unsigned short)(1 - (int)(logo.width >> 1)));
            WriteLE16(files[kGfx], (unsigned short)(1 - (int)(logo.height >> 1)));
            WriteLE16(files[kGfx], 0);
            WriteLE16(files[kGfx], ++imageTag);
            gfxOffset += 0xC;
            size = Encode(logo.index, code, (int)logo.width, (int)logo.height);
            fwrite(code, size, 1, files[kGfx]);
            gfxOffset += size;
            delete[] code;
            // 0x10002DEE: every entry opaque (the 4444 alpha), magenta and
            // the blacks included.
            memset(palette.c[3], 0xFF, 0x100);
            for (int half = 0; half < 2; ++half) {
                static SPaletteSet sets[3];
                FILE *const *target = half ? files + kP25 : files + kP45;
                unsigned int &offset = half ? offset2 : offset4;

                // 555 with the index, 565, 4444.
                static const int kFormats[3] = {1, 0, 2};
                for (int s = 0; s < 3; ++s) {
                    memset(&sets[s], 0, sizeof(sets[s]));
                    sets[s].format = kFormats[s];
                    sets[s].halfOnly = half != 0;
                    FillPalettes(&sets[s], palette, 0x100);
                }
                offset = WritePalettes(&sets[0], target[0], files[half ? kPi2 : kPi4], offset);
                WritePalettes(&sets[1], target[1], NULL, offset);
                WritePalettes(&sets[2], target[2], NULL, offset);
            }
        }
        logo.Free();
        palette.Free();
    }
    for (int f = 0; f < kFiles; ++f)
        fclose(files[f]);
    SetCurrentDirectoryA(current);
    return 0;
}

// RTComp.dll 0x10003580: png_read_info's width, height and pixel depth.
bool IRTComp::GetPngInfo(const char *path, unsigned int *width, unsigned int *height,
                         unsigned int *bits)
{
    png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    png_infop info;
    FILE *file = NULL;

    if (png == NULL)
        return false;
    info = png_create_info_struct(png);
    if (setjmp(png->jmpbuf)) {
        png_destroy_read_struct(&png, &info, NULL);
        if (file)
            fclose(file);
        return false;
    }
    file = OpenFile(path, "rb");
    if (file == NULL) {
        png_destroy_read_struct(&png, &info, NULL);
        return false;
    }
    png_init_io(png, file);
    png_read_info(png, info);
    *width = info->width;
    *height = info->height;
    *bits = info->pixel_depth;
    png_destroy_read_struct(&png, &info, NULL);
    fclose(file);
    return true;
}

IRTComp *RTCompGetLibInstance()
{
    static IRTComp instance;

    return &instance;
}
