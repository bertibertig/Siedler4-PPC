// GfxEngine.dll: the landscape of the software renderer, reconstructed
// (D3D7 hardware renderer: Phase 4 on the PowerBook). The game hands the
// engine its tile array (SetGfxLayerAccess), the triangle size and the
// scroll position; FUN_18C230F0 walks the visible rows of the rhombic
// grid, makes two Gouraud-lit, textured triangles per tile (one texture
// page per terrain class, transition cells between classes) and the
// rasterizer 0x18C2E8CB fills them, texel x diffuse + specular.
//
// Tables the original builds in its static constructor 0x18C27ED0 come
// from the user's GfxEngine.dll through S4ExeData.dat (the transition
// table, the class tables); the light colours, the light table and the
// texture coordinates are computed here as there.
//
// Not yet: the delta scroll's own row and column skipping (the port clips
// the triangles to the uncovered areas instead), the fog of war rows, the pixel-exact
// rasterizer set-up (the original clips polygons and steps x87/MMX fixed
// point; this one fills the same triangles from plane equations).

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "ddraw.h"
#include "ExeData.h"
#include "GfxEngine/GfxEngine.h"
#include "GfxEngine/Landscape.h"
#include "X87.h"
#include "BB_Support/BBSupport.h"

namespace {

enum { kPages = 44, kPageSize = 0x10000, kIndices = 39 };
enum { kClassDefault = 7, kClassSwamp = 16, kClassMud = 28, kClassMud2 = 29 };

// .rdata of the renderer.
const float kUvStep = 0.125f;          // 0x18C3396C: a tile in a texture page
const float kUvHalf = 0.0625f;         // 0x18C33970
const float kUvCell = 0.25f;           // 0x18C33968: a transition cell
const float kUvZero = 0.0f;            // 0x18C33978
const float kUvOne = 1.0f;             // 0x18C3397C
const float kHeightScale = 1.65f;      // 0x18C33974 (0x18C333F0)
const float kHeightUnit = 0.03125f;    // 0x18C3345C (0x18C33460: negative)

GfxReloadCallback gReload;             // 0x18C665C0
int gTriangle;                         // 0x18C38FF8: tile width, 16.16 pixels
int gRow;                              // 0x18C38FFC: row height (camera mode 1: half)
float gTriangleF;                      // 0x18C3A508
int gCameraMode = 1;                   // 0x18C386E8
int gMapSize;                          // 0x18C39008
T_GFX_MAP_ELEMENT *gMap;               // 0x18C3900C
int gScrollX, gScrollY;                // 0x18C39014 / 0x18C39018: tiles
int gFracX, gFracY;                    // 0x18C3901C / 0x18C39020: pixels
int gGuiWidth;                         // 0x18C39028: the GUI left of the landscape
bool gRedraw;                          // 0x18C3906B: draw everything again
bool gOn;
unsigned char *gRowHeight;             // 0x18C76790: the highest tile per row
int gFogRow;                           // 0x18C3A510 (Tutorial 1: 256)
int gFog = 15;                         // 0x18CA11F4

// The constructor's object 0x18C76B98.
unsigned int gColour[32];              // +0x000
const unsigned char *gTransition;      // +0x080: [39][39] {row, column, page, mask}
unsigned int gLight[16 * 16 * 64][2];  // +0x1844: [fog][light class][b3 & 7][b3 >> 3 & 7]
                                       //         {diffuse, specular}
// 0x18CA08C8: the texture coordinates of the transition cells,
// [column 4][row 4][triangle 6][u, v x 3]; one row more for the masks.
float gUv[5 * 4 * 6 * 6];
const unsigned char *gClass;           // 0x18C33A8C: terrain type -> class
const signed char *gPage;              // 0x18C3398C: class -> page of the plain texture
const unsigned char *gIndex;           // 0x18C33868: class -> transition table index

// The software pages: 256x256 colour indices each, and their RGB palettes.
const unsigned char *gPagePixels[kPages];   // 0x18CA0804
const unsigned char *gPalette[kPages];      // 0x18C983E4 + page * 0x300

unsigned short *gTarget;
int gPitch, gWidth, gHeight;
bool g555;

// The delta scroll (FUN_18C230F0 with 0x18C3906B clear): the old picture
// is moved by the scroll in whole pixels and only the uncovered areas are
// drawn. The move is counted from the scroll of the last full redraw, so
// the picture stays within a pixel of a full redraw. Port: the triangles
// are clipped to those areas (gClip, none: everything).
bool gFullRedraw = true;               // port: not only the scroll changed
int gBaseScrollX, gBaseScrollY;        // 0x18CA07EC / 0x18CA08C4: at the full redraw
int gBaseFracX, gBaseFracY;            // 0x18C76B90 / 0x18C7678C
int gMovedX, gMovedY;                  // 0x18CA08C0 / 0x18CA07FC: pixels moved since
unsigned short *gDrawnPixels;
int gDrawnPitch, gDrawnWidth, gDrawnHeight;
enum { kMaxClip = 3 };
struct SClip {
    int left, top, right, bottom;
};
SClip gClip[kMaxClip];
int gClipCount;

// x87 rounding to nearest (even on a tie), as fistp does.
int RoundNear(double value)
{
    double low = floor(value);
    double fraction = value - low;
    int result = (int)low;

    if (fraction > 0.5 || (fraction == 0.5 && (result & 1)))
        ++result;
    return result;
}

// 0x18C27D30: the light colours. 0: ambient, 1-8 a grey ramp, 16-24
// black, 25-31 the specular ramp.
void BuildColours()
{
    float red = 71.0f, green = 48.0f, blue = 23.0f;

    for (int i = 0x1F; i > 0x18; --i) {
        float r = red * 0.00390625f, g = green * 0.00390625f, b = blue * 0.00390625f;

        gColour[i] = 0xFF000000u | (unsigned int)RoundNear(r * 255.0f) << 16 |
                     (unsigned int)RoundNear(g * 255.0f) << 8 | (unsigned int)RoundNear(b * 255.0f);
        blue -= 8.875f;
        if (blue < 0.0f)
            blue = 0.0f;
        green -= 8.875f;
        if (green < 0.0f)
            green = 0.0f;
        red -= 8.875f;
        if (red < 0.0f)
            red = 0.0f;
    }
    for (int i = 0x10; i <= 0x18; ++i)
        gColour[i] = 0xFF000000u;
    for (int i = 8; i <= 0x0F; ++i)
        gColour[i] = 0xFFFFFFFFu;
    static const unsigned int kRamp[8] = {0, 0xFF000000u, 0xFF0A0A0Au, 0xFF161616u,
                                          0xFF232323u, 0xFF3F3F3Fu, 0xFF666666u, 0xFFA5A5A5u};
    for (int i = 1; i < 8; ++i)
        gColour[i] = kRamp[i];
    gColour[0] = 0xFF000000u | (unsigned int)RoundNear(0.28f * 255.0f) << 16 |
                 (unsigned int)RoundNear(0.144f * 255.0f) << 8 | (unsigned int)RoundNear(0.288f * 255.0f);
}

// A colour's channels scaled (the alpha byte is dropped).
unsigned int ScaleColour(unsigned int colour, float scale)
{
    unsigned int red = (unsigned int)RoundNear((float)(colour >> 16 & 0xFF) * scale);
    unsigned int green = (unsigned int)RoundNear((float)(colour >> 8 & 0xFF) * scale);
    unsigned int blue = (unsigned int)RoundNear((float)(colour & 0xFF) * scale);

    return ((red << 8) + green) * 0x100 + blue;
}

// 0x18C27ED0, the light table: per fog level and light class a diffuse
// colour (the class's brightness, dimmed by the light indices through the
// grey ramp) and a specular one (the specular ramp, fading with fog).
void BuildLightTable(const unsigned char *bright)
{
    for (int fog = 0; fog < 16; ++fog)
        for (int lightClass = 0; lightClass < 16; ++lightClass)
            for (int i = 0; i < 8; ++i)
                for (int j = 0; j < 8; ++j) {
                    int step = i * (15 - fog) + j * fog;
                    unsigned int b = bright[lightClass];
                    unsigned int diffuse = (b << 16) | (b << 8) | b;
                    unsigned int specular = gColour[lightClass + 0x10];
                    unsigned int *entry = gLight[((fog * 16 + lightClass) * 8 + i) * 8 + j];

                    if (lightClass == 0)
                        diffuse = gColour[0];
                    unsigned int q = (unsigned int)(step * 16) / 15;
                    if (q != 0) {
                        int k = 8 - (int)(q >> 4);
                        unsigned int low = gColour[k] & 0xFF;

                        if (k != 0)
                            low = gColour[k - 1] & 0xFF;
                        unsigned int level = ((15 - (q & 15)) * (gColour[k] & 0xFF) + (q & 15) * low) >> 4;
                        if ((diffuse & 0xFF) <= level)
                            level = diffuse & 0xFF;
                        float scale = (float)level * 0.003921568859368563f;
                        diffuse = ScaleColour(diffuse, scale);
                        float fade = 1.0f - (float)step * 0.009523809887468815f;
                        specular = ScaleColour(specular, fade);
                    }
                    entry[0] = diffuse;
                    entry[1] = specular;
                }
}

// 0x18C2BB80: the corners of triangle kind 0-5 in the transition cell
// (column, row) of a page (4 x 4 cells).
void CellCorners(float column, float row, int kind, float *uv)
{
    switch (kind) {
    case 0:
        uv[0] = kUvCell * column + kUvHalf + kUvStep;
        uv[1] = kUvCell * (row + 1.0f);
        uv[2] = (kUvCell * column + kUvStep) - kUvHalf;
        uv[3] = kUvCell * (row + 1.0f);
        uv[4] = kUvCell * column + kUvStep;
        uv[5] = kUvCell * (row + 1.0f) - kUvStep;
        break;
    case 1:
        uv[0] = kUvCell * column + kUvStep;
        uv[1] = kUvCell * row + kUvStep;
        uv[2] = kUvCell * column + kUvHalf;
        uv[3] = (row + 1.0f) * kUvCell;
        uv[4] = kUvCell * column;
        uv[5] = kUvCell * row + kUvStep;
        break;
    case 2:
        uv[0] = kUvCell * column + kUvStep;
        uv[1] = kUvCell * row + kUvStep;
        uv[2] = kUvCell * column;
        uv[3] = kUvCell * row + kUvStep;
        uv[4] = kUvCell * column + kUvHalf;
        uv[5] = kUvCell * row;
        break;
    case 3:
        uv[0] = kUvCell * column + kUvHalf + kUvStep;
        uv[1] = kUvCell * row;
        uv[2] = kUvCell * column + kUvStep;
        uv[3] = kUvCell * row + kUvStep;
        uv[4] = (kUvCell * column + kUvStep) - kUvHalf;
        uv[5] = kUvCell * row;
        break;
    case 4:
        uv[0] = (column + 1.0f) * kUvCell;
        uv[1] = kUvCell * row + kUvStep;
        uv[2] = kUvCell * column + kUvStep;
        uv[3] = kUvCell * row + kUvStep;
        uv[4] = kUvCell * column + kUvHalf + kUvStep;
        uv[5] = kUvCell * row;
        break;
    case 5:
        uv[0] = (column + 1.0f) * kUvCell;
        uv[1] = kUvCell * row + kUvStep;
        uv[2] = kUvCell * column + kUvHalf + kUvStep;
        uv[3] = (row + 1.0f) * kUvCell;
        uv[4] = kUvCell * column + kUvStep;
        uv[5] = kUvCell * row + kUvStep;
        break;
    }
}

// 0x18C27780 (software: no half texel bias).
void BuildUv()
{
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column)
            for (int kind = 0; kind < 6; ++kind)
                CellCorners((float)column, (float)row, kind, &gUv[column * 144 + row * 36 + kind * 6]);
}

bool BuildTables()
{
    static bool built, ok;
    unsigned int size;

    if (built)
        return ok;
    built = true;
    gClass = GetExeTable("gfx.class", &size);
    if (gClass == NULL || size != 256)
        return false;
    gPage = (const signed char *)GetExeTable("gfx.page", &size);
    if (gPage == NULL || size != 256)
        return false;
    gIndex = GetExeTable("gfx.index", &size);
    if (gIndex == NULL || size != 256)
        return false;
    gTransition = GetExeTable("gfx.transition", &size);
    if (gTransition == NULL || size != kIndices * kIndices * 4)
        return false;
    const unsigned char *bright = GetExeTable("gfx.bright", &size);
    if (bright == NULL || size != 16)
        return false;
    BuildColours();
    BuildLightTable(bright);
    BuildUv();
    ok = true;
    return true;
}

// 0x18C0F780 / 0x18C0FB50 / 0x18C0F520: the software pages from the
// reload callback's file: blocks {u16 flags, u8, u8 pages, u32 size}, the
// one with flags bit 1 (size 0: up to the end) holds 44 x {256x256
// indices, 256 RGB}.
bool LoadPages()
{
    const unsigned char *data;

    // The third argument: the screen is RGB555 (0x18C39024 == 1); the
    // game's CGfxManager picks its palettes (.p25/.pa5) by it.
    if (gReload == NULL || (data = (const unsigned char *)gReload(1, true, S4DDrawIsRGB555() != 0)) == NULL)
        return false;
    for (int guard = 0; guard < 16; ++guard) {
        unsigned int flags = S4ReadLE16(data), pages = data[3], size = S4ReadLE32(data + 4);

        if (flags & 2) {
            if (pages < kPages)
                return false;
            data += 8;
            for (int page = 0; page < kPages; ++page) {
                gPagePixels[page] = data + page * 0x10300;
                gPalette[page] = data + page * 0x10300 + kPageSize;
            }
            return true;
        }
        if (size == 0)
            return false;
        data += 8 + size;
    }
    return false;
}

// A corner of a triangle (one tile).
struct SCorner {
    int height;                        // 16.16 pixels
    unsigned int diffuse, specular;
    int cls;
    unsigned char second;              // flag 0x40: the second texture set
};

void ReadCorner(int index, bool valid, int fog, SCorner &corner)
{
    if (valid && index >= 0 && index < gMapSize * gMapSize) {
        const T_GFX_MAP_ELEMENT &tile = gMap[index];
        // The game's x87 (S4Main/X87.h): float steps cut, fistp toward zero.
        float height = X87Chop((double)tile.height * gTriangleF);
        int lightClass = (tile.flags & 0x80) ? 0 : (tile.flags & 0x0F);
        const unsigned int *light = gLight[((fog * 16 + lightClass) * 8 + (tile.light & 7)) * 8 +
                                           (tile.light >> 3 & 7)];

        height = X87Chop((double)height * kHeightScale);
        corner.height = (int)((double)height * kHeightUnit);
        corner.diffuse = light[0];
        corner.specular = light[1];
        corner.cls = gClass[tile.type];
        corner.second = (tile.flags & 0x40) ? 1 : 0;
        // Dark mud: the swamp texture (light class 8's brightness).
        if ((corner.cls == kClassMud || corner.cls == kClassMud2) &&
            (gLight[((fog * 16 + 8) * 8 + (tile.light & 7)) * 8 + (tile.light >> 3 & 7)][0] & 0xFF) < 0x3C)
            corner.cls = kClassSwamp;
    } else {
        corner.height = 0;
        corner.cls = kClassDefault;
        corner.diffuse = gColour[1];
        corner.specular = gColour[17];
        corner.second = 0;
    }
}

struct SVertex {
    float x, y;
    unsigned int diffuse, specular;
    float u, v;
};

// ceilf for the screen's coordinates (|value| < 2^23), without the
// library call (port: the PowerPC has no rounding instruction for it).
inline int CeilToInt(float value)
{
    int i = (int)value;

    return (float)i < value ? i + 1 : i;
}

enum { kU, kV, kDR, kDG, kDB, kSR, kSG, kSB, kAttributes };

// The pixels of one row of a triangle from the attributes at its first
// pixel (the inner loop of 0x18C2E8CB). Port: the attributes in locals
// (registers) and the pixel format outside the loop.
void Span(unsigned short *out, int count, const int *value, const int *step, const unsigned char *pixels,
          const unsigned char *palette)
{
    int u = value[kU], vv = value[kV], dr = value[kDR], dg = value[kDG], db = value[kDB];
    int sr = value[kSR], sg = value[kSG], sb = value[kSB];
    const int su = step[kU], sv = step[kV], sdr = step[kDR], sdg = step[kDG], sdb = step[kDB];
    const int ssr = step[kSR], ssg = step[kSG], ssb = step[kSB];
    const int redShift = g555 ? 10 : 11, greenDrop = g555 ? 3 : 2;

    for (; count > 0; --count) {
        const unsigned char *rgb = palette + 3 * pixels[((vv >> 16) & 0xFF) << 8 | ((u >> 16) & 0xFF)];
        // pmulhw(texel << 7, diffuse << 7) + specular << 6, >> 6
        int r = ((((rgb[0] << 7) * (dr >> 9)) >> 16) + (sr >> 10)) >> 6;
        int g = ((((rgb[1] << 7) * (dg >> 9)) >> 16) + (sg >> 10)) >> 6;
        int b = ((((rgb[2] << 7) * (db >> 9)) >> 16) + (sb >> 10)) >> 6;
        if (r > 255) r = 255;
        if (g > 255) g = 255;
        if (b > 255) b = 255;
        if (r < 0) r = 0;
        if (g < 0) g = 0;
        if (b < 0) b = 0;
        *out++ = (unsigned short)((r >> 3) << redShift | (g >> greenDrop) << 5 | (b >> 3));
        u += su, vv += sv, dr += sdr, dg += sdg, db += sdb, sr += ssr, sg += ssg, sb += ssb;
    }
}

// 0x18C2E8CB: fills a triangle with page's texels, lit per pixel by the
// interpolated diffuse (texel x diffuse) and specular (added) colours.
void Rasterize(const SVertex *v0, const SVertex *v1, const SVertex *v2, int page)
{
    const SVertex *top = v0, *mid = v1, *bottom = v2;

    if (page < 0 || page >= kPages || gPagePixels[page] == NULL)
        return;
    if (mid->y < top->y) { const SVertex *t = top; top = mid; mid = t; }
    if (bottom->y < mid->y) { const SVertex *t = mid; mid = bottom; bottom = t; }
    if (mid->y < top->y) { const SVertex *t = top; top = mid; mid = t; }
    float x0 = top->x, y0 = top->y, x1 = mid->x, y1 = mid->y, x2 = bottom->x, y2 = bottom->y;
    float det = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
    if (det == 0.0f || y2 <= y0)
        return;
    if (gClipCount > 0) {
        // Port: nothing of the triangle in the areas to draw.
        float left = x0 < x1 ? (x0 < x2 ? x0 : x2) : (x1 < x2 ? x1 : x2);
        float right = x0 > x1 ? (x0 > x2 ? x0 : x2) : (x1 > x2 ? x1 : x2);
        bool hit = false;
        for (int c = 0; c < gClipCount && !hit; ++c)
            hit = CeilToInt(y0) < gClip[c].bottom && CeilToInt(y2) > gClip[c].top && left < (float)gClip[c].right &&
                  right >= (float)gClip[c].left - 1.0f;
        if (!hit)
            return;
    }
    // The attributes as planes: u, v (texels 16.16), diffuse and specular
    // R, G, B (8.16).
    float a[3][kAttributes];
    const SVertex *corner[3] = {top, mid, bottom};
    for (int i = 0; i < 3; ++i) {
        const SVertex *vx = corner[i];
        a[i][kU] = vx->u * 16777216.0f;
        a[i][kV] = vx->v * 16777216.0f;
        a[i][kDR] = (float)(vx->diffuse >> 16 & 0xFF) * 65536.0f;
        a[i][kDG] = (float)(vx->diffuse >> 8 & 0xFF) * 65536.0f;
        a[i][kDB] = (float)(vx->diffuse & 0xFF) * 65536.0f;
        a[i][kSR] = (float)(vx->specular >> 16 & 0xFF) * 65536.0f;
        a[i][kSG] = (float)(vx->specular >> 8 & 0xFF) * 65536.0f;
        a[i][kSB] = (float)(vx->specular & 0xFF) * 65536.0f;
    }
    float dx[kAttributes], dy[kAttributes];
    for (int k = 0; k < kAttributes; ++k) {
        float d1 = a[1][k] - a[0][k], d2 = a[2][k] - a[0][k];
        dx[k] = (d1 * (y2 - y0) - d2 * (y1 - y0)) / det;
        dy[k] = (d2 * (x1 - x0) - d1 * (x2 - x0)) / det;
    }
    int step[kAttributes];
    for (int k = 0; k < kAttributes; ++k)
        step[k] = (int)dx[k];
    const unsigned char *pixels = gPagePixels[page], *palette = gPalette[page];
    int yStart = CeilToInt(y0), yEnd = CeilToInt(y2);
    if (yStart < 0)
        yStart = 0;
    if (yEnd > gHeight)
        yEnd = gHeight;
    for (int y = yStart; y < yEnd; ++y) {
        float fy = (float)y;
        // the long edge top-bottom and the short one through mid
        float xa = x0 + (x2 - x0) * (fy - y0) / (y2 - y0), xb;
        if (fy < y1)
            xb = x0 + (x1 - x0) * (fy - y0) / (y1 - y0);
        else if (y2 > y1)
            xb = x1 + (x2 - x1) * (fy - y1) / (y2 - y1);
        else
            xb = x1;
        if (xb < xa) { float t = xa; xa = xb; xb = t; }
        int xs = CeilToInt(xa), xe = CeilToInt(xb);
        if (xs < 0)
            xs = 0;
        if (xe > gWidth)
            xe = gWidth;
        if (xs >= xe)
            continue;
        int value[kAttributes];
        for (int k = 0; k < kAttributes; ++k)
            value[k] = (int)(a[0][k] + dx[k] * ((float)xs - x0) + dy[k] * (fy - y0));
        unsigned short *line = (unsigned short *)((unsigned char *)gTarget + y * gPitch);
        if (gClipCount == 0) {
            Span(line + xs, xe - xs, value, step, pixels, palette);
            continue;
        }
        // Port: only the parts in the areas to draw, with the values the
        // whole span has there.
        for (int c = 0; c < gClipCount; ++c) {
            const SClip &clip = gClip[c];
            if (y < clip.top || y >= clip.bottom)
                continue;
            int from = xs > clip.left ? xs : clip.left, to = xe < clip.right ? xe : clip.right;
            if (from >= to)
                continue;
            int moved[kAttributes];
            for (int k = 0; k < kAttributes; ++k)
                moved[k] = value[k] + step[k] * (from - xs);
            Span(line + from, to - from, moved, step, pixels, palette);
        }
    }
}

unsigned int Average(unsigned int a, unsigned int b)
{
    return ((((a >> 16 & 0xFF) + (b >> 16 & 0xFF)) / 2) * 0x100 + ((a >> 8 & 0xFF) + (b >> 8 & 0xFF)) / 2) *
               0x100 +
           ((a & 0xFF) + (b & 0xFF)) / 2;
}

// 0x18C2BE80: three different classes in one triangle. Water and beach
// edges (0x60-0x63, 0) fold into one; otherwise the fixed three-way cells
// of grass (0x10), beach (0x30) and water (99) are used (*three = true:
// page +5). kind: 0 the upper triangle, 1 the lower.
void ThreeClasses(int *first, int *second, int *third, bool *three, int kind, const float **uv)
{
    int a = *first, b = *second, c = *third;
    int n61 = (c == 0x61) + (b == 0x61) + (a == 0x61);
    int n62 = (c == 0x62) + (b == 0x62) + (a == 0x62);
    int n63 = (c == 99) + (b == 99) + (a == 99);
    int n60 = (c == 0x60) + (b == 0x60) + (a == 0x60);

    *three = false;
    if (n63 + n62 + n61 + n60 == 2) {
        int edge = n63 ? 99 : n62 ? 0x62 : (n61 != 0) + 0x60;

        if (*first > 0x5F && *first < 100) {
            if (*second > 0x5F && *second < 100)
                *second = *first = edge;
            else
                *third = *first = edge;
        } else {
            *third = *second = edge;
        }
        return;
    }
    if ((a > 0x5F && a < 99) || a == 0)
        a = 99;
    if ((b > 0x5F && b < 99) || b == 0)
        b = 99;
    if ((c > 0x5F && c < 99) || c == 0)
        c = 99;
    if (a == b && b == c && c == 99) {
        const unsigned char *cell = gTransition + gIndex[0] * (kIndices + 1) * 4;

        *uv = gUv + (kind + (cell[1] + cell[0] * 4) * 6) * 6;
        return;
    }
    if (c == b || c == a || a == b) {
        *first = a;
        *second = b;
        *third = c;
        return;
    }
    *three = true;
    const unsigned char *cell = gTransition + (gIndex[7] * kIndices + gIndex[5]) * 4;
    int triangle = 0, column = 0;
    if (kind == 0) {
        if (a == 0x10 && b == 0x30 && c == 99)
            triangle = 2;
        else if (a == 0x10 && b == 99 && c == 0x30)
            column = 1, triangle = 4;
        else if (a == 0x30 && b == 99 && c == 0x10)
            triangle = 4;
        else if (a == 0x30 && b == 0x10 && c == 99)
            column = 1, triangle = 2;
        else if (a == 99 && b == 0x30 && c == 0x10)
            column = 1;
    } else {
        triangle = 5;
        if (a == 0x10 && b == 0x30 && c == 99)
            triangle = 1;
        else if (a == 0x10 && b == 99 && c == 0x30)
            column = 1, triangle = 3;
        else if (a == 0x30 && b == 99 && c == 0x10)
            triangle = 3;
        else if (a == 0x30 && b == 0x10 && c == 99)
            column = 1, triangle = 1;
        else if (a == 99 && b == 0x30 && c == 0x10)
            column = 1;
    }
    *uv = gUv + (triangle + (cell[1] + (cell[0] + column) * 4) * 6) * 6;
}

// The transition cell of two classes: pair is the class two corners
// share, single the third one's.
const unsigned char *Cell(int pair, int single, int kind, unsigned int parity, const float **uv)
{
    const unsigned char *cell = gTransition + (gIndex[pair] * kIndices + gIndex[single]) * 4;

    *uv = gUv + kind * 6 + ((cell[3] & parity & 0xFF) + cell[0] * 4 + cell[1]) * 36;
    return cell;
}

// The texture of a triangle of corner classes. Upper triangle (kind 0):
// a = A (top), b = B (lower left), c = C (lower right); lower (kind 1):
// a = A, b = D (right), c = C. Returns false for a plain texture (single
// class: *plainClass), else the page and corner coordinates.
bool Texture(int a, int b, int c, int kind, unsigned int parity, int pageBase, int *plainClass,
             int *page, const float **uv)
{
    if (a == b && b == c && gPage[a] >= 0) {
        *plainClass = a;
        return false;
    }
    int mud = (a == kClassMud) + (b == kClassMud) + (c == kClassMud);
    int mud2 = (a == kClassMud2) + (b == kClassMud2) + (c == kClassMud2);
    if (mud + mud2 == 3) {
        *plainClass = kClassMud2;
        return false;
    }
    if (mud && mud2) {
        if (a == kClassMud) a = kClassMud2;
        if (b == kClassMud) b = kClassMud2;
        if (c == kClassMud) c = kClassMud2;
    }
    const unsigned char *cell;
    for (int pass = 0; pass < 2; ++pass) {
        if (kind == 0) {
            // FUN_18C230F0: B = C, B = A, A = C
            if (b == c) {
                cell = Cell(b, a, 0, parity, uv);
                break;
            }
            if (b == a) {
                cell = Cell(b, c, 2, parity, uv);
                break;
            }
            if (pass == 1 || a == c) {
                cell = Cell(a, b, 4, parity, uv);
                break;
            }
        } else {
            // A = D, D = C, A = C
            if (a == b) {
                cell = Cell(a, c, 3, parity, uv);
                break;
            }
            if (b == c) {
                cell = Cell(b, a, 5, parity, uv);
                break;
            }
            if (pass == 1 || a == c) {
                cell = Cell(a, b, 1, parity, uv);
                break;
            }
        }
        bool three;
        if (kind == 0)
            ThreeClasses(&a, &b, &c, &three, 0, uv);
        else
            ThreeClasses(&a, &c, &b, &three, 1, uv);
        if (three) {
            *page = pageBase + 5;
            return true;
        }
    }
    *page = cell[2] + pageBase;
    return true;
}

// The corner's screen vertex.
void SetVertex(SVertex &vertex, int x, int y, const SCorner &corner)
{
    vertex.x = (float)(x >> 16);
    vertex.y = (float)(y >> 16);
    vertex.diffuse = corner.diffuse;
    vertex.specular = corner.specular;
}

// FUN_18C230F0, the full redraw: column, row the first visible tile.
void RenderLandscape(int startColumn, int startRow)
{
    const int size = gMapSize, tri = gTriangle, half = gRow, halfTri = gTriangle / 2;
    int columns = (((gWidth - gGuiWidth) * 0x4000 + tri) * 4) / tri;
    int y = -(gFracY * 0x10000 + half);
    int rowsEnd = (gHeight * 0x10000 + half) / half + 2 + startRow;
    int x0 = ((gGuiWidth - (tri >> 16)) - gFracX) * 0x10000;

    if (rowsEnd + 3 < size && rowsEnd > 0)
        rowsEnd += gRowHeight[rowsEnd + 3] / 5;
    for (int row = startRow; row < rowsEnd; ++row, y += half) {
        bool even = (row & 1) == 0;
        int x = even ? x0 - halfTri : x0;
        int odd = even ? 0 : 1;                       // 0x18CA11F1
        if (row < 0)
            odd = !odd;
        int fog = row < gFogRow ? 0 : gFog;
        int halfRow = row / 2;
        int columnEnd = columns + halfRow + 1 + startColumn;
        int column = startColumn + halfRow;
        int index = row * size + halfRow + startColumn + odd;
        unsigned int parity = (unsigned int)((column & 1) ^ odd);
        int modRow = abs(row) & 7, modColumn = (column - halfRow) % 8;
        float v = (float)modRow * kUvStep;           // 0x18C76784
        float u = (float)modColumn * kUvStep;        // 0x18C76788
        if (odd)
            u = u + kUvHalf;
        if (u < kUvZero)
            u = u + kUvOne;
        bool rowValid = row >= 0 && row < size, nextValid = row + 1 >= 0 && row + 1 < size;
        bool halfValid = halfRow >= 0 && halfRow < size;
        int fogNext = row == gFogRow - 1 ? 15 : fog;
        SCorner A, B, C, D;
        ReadCorner(index, rowValid && halfValid, fog, A);
        ReadCorner(index + size, halfValid && nextValid, fogNext, B);
        for (int c = column; c < columnEnd; ++c) {
            int right = odd + 1 + c;
            bool rightValid = right >= 0 && right < size;
            ReadCorner(index + size + 1, rightValid && nextValid, fogNext, C);
            ReadCorner(index + 1, rightValid && rowValid, fog, D);
            int top = y >> 16;
            // the upper triangle C, B, A
            if ((x != x0 - halfTri || odd) && top - A.height <= gHeight) {
                SVertex vx[6];
                int pageBase = (A.second | B.second | C.second) * 0x16, page, plain;
                const float *uv;

                SetVertex(vx[0], x + halfTri, y - C.height + half, C);
                SetVertex(vx[1], x - halfTri, y - B.height + half, B);
                SetVertex(vx[2], x, y - A.height, A);
                if (Texture(A.cls, B.cls, C.cls, 0, parity, pageBase, &plain, &page, &uv)) {
                    for (int i = 0; i < 3; ++i) {
                        vx[i].u = uv[i * 2];
                        vx[i].v = uv[i * 2 + 1];
                    }
                    Rasterize(&vx[0], &vx[1], &vx[2], page);
                } else {
                    // 0x18C278C0
                    page = gPage[plain] + pageBase;
                    vx[1].u = u;
                    vx[1].v = v + kUvStep;
                    vx[2].u = kUvHalf + u;
                    vx[2].v = v;
                    vx[0].v = v + kUvStep;
                    if (u + kUvStep <= kUvOne || !odd) {
                        vx[0].u = u + kUvStep;
                        Rasterize(&vx[0], &vx[1], &vx[2], page);
                    } else {
                        // The page ends between B and C: split there.
                        SVertex m = vx[0];
                        m.u = kUvOne;
                        m.x = (float)(x >> 16);
                        m.y = (float)((y - (B.height + C.height) / 2 + half) >> 16);
                        m.diffuse = Average(C.diffuse, B.diffuse);
                        m.specular = Average(C.specular, B.specular);
                        Rasterize(&m, &vx[1], &vx[2], page);
                        vx[0].u = kUvHalf;
                        vx[2].u = kUvZero;
                        m.u = kUvZero;
                        Rasterize(&vx[0], &m, &vx[2], page);
                    }
                }
            }
            // the lower triangle D, C, A
            if ((c != columnEnd - 1 || !odd) && (top - A.height <= gHeight || top - D.height <= gHeight)) {
                SVertex vx[3];
                int pageBase = (A.second | C.second | D.second) * 0x16, page, plain;
                const float *uv;

                SetVertex(vx[0], x + tri, y - D.height, D);
                SetVertex(vx[1], x + halfTri, y - C.height + half, C);
                SetVertex(vx[2], x, y - A.height, A);
                if (Texture(A.cls, D.cls, C.cls, 1, parity, pageBase, &plain, &page, &uv)) {
                    for (int i = 0; i < 3; ++i) {
                        vx[i].u = uv[i * 2];
                        vx[i].v = uv[i * 2 + 1];
                    }
                    Rasterize(&vx[0], &vx[1], &vx[2], page);
                } else {
                    // 0x18C27AE0
                    float uA = u, uD = u + kUvStep + kUvHalf;
                    bool split = false;

                    page = gPage[plain] + pageBase;
                    if (uD > kUvOne) {
                        if (!odd) {
                            uD = kUvOne;
                            split = true;
                        } else {
                            uD = uD - kUvOne;
                            uA = u - kUvOne;
                        }
                    }
                    vx[0].u = uD;
                    vx[0].v = v;
                    vx[1].u = kUvStep + uA;
                    vx[1].v = v + kUvStep;
                    vx[2].u = kUvHalf + uA;
                    vx[2].v = v;
                    if (!split) {
                        Rasterize(&vx[0], &vx[1], &vx[2], page);
                    } else {
                        // The page ends between A and D: split there.
                        SVertex m = vx[0];
                        m.x = (float)((x + halfTri) >> 16);
                        m.y = (float)((y - (A.height + D.height) / 2) >> 16);
                        m.diffuse = Average(D.diffuse, A.diffuse);
                        m.specular = Average(D.specular, A.specular);
                        Rasterize(&m, &vx[1], &vx[2], page);
                        vx[0].u = kUvHalf;
                        vx[1].u = kUvZero;
                        m.u = kUvZero;
                        Rasterize(&vx[0], &vx[1], &m, page);
                    }
                }
            }
            x += tri;
            u = u + kUvStep;
            if (kUvOne <= u)
                u = u - kUvOne;
            parity ^= 1;
            A = D;
            B = C;
            ++index;
        }
    }
}

}  // namespace

void IGfxEngine::SetReloadCallback(GfxReloadCallback callback)
{
    gReload = callback;
}

// 0x18C05020 (the minimap's callback marks 0x18C11A40 and the object
// layer's copy 0x18C02050 are not reconstructed yet).
void IGfxEngine::SetGfxLayerAccess(int size, T_GFX_MAP_ELEMENT *elements)
{
    gMapSize = size;
    gMap = elements;
    gRedraw = gFullRedraw = true;
    delete[] gRowHeight;
    gRowHeight = new unsigned char[size > 0 ? size : 1];
    // 0x18C2C1F0
    for (int row = 0; row < size; ++row) {
        unsigned char highest = 0;

        for (int x = 0; x < size; ++x)
            if (highest <= elements[row * size + x].height)
                highest = elements[row * size + x].height;
        gRowHeight[row] = highest;
    }
    gFogRow = size;
    MiniMapSetMap(size);
}

void IGfxEngine::SetCameraMode(int mode)
{
    if (mode > -1)
        gCameraMode = mode;
    gRow = gTriangle;
    if (gCameraMode == 1)
        gRow = gTriangle / 2;
    gRedraw = gFullRedraw = true;
}

// The object layer's dependant 0x18C06D30 is not reconstructed yet.
void IGfxEngine::SetTriangleSize(int size)
{
    if (size != gTriangle && size > 0x1FFFF && size < 0xBE0001) {
        gTriangleF = (float)size;
        gTriangle = size;
        SetCameraMode(-1);
        gRedraw = gFullRedraw = true;
        MiniMapViewChanged();
    }
}

void IGfxEngine::SetScrollOffsets(int x, int y)
{
    int scrollX = (x << 15) / (gTriangle / 2), scrollY = (y << 15) / (gRow / 2);
    int fracX = ((x << 15) % (gTriangle / 2)) >> 15, fracY = ((y << 15) % (gRow / 2)) >> 15;

    if (scrollX != gScrollX || scrollY != gScrollY || fracX != gFracX || fracY != gFracY)
        gRedraw = true;
    gScrollX = scrollX;
    gScrollY = scrollY;
    gFracX = fracX;
    gFracY = fracY;
    MiniMapViewChanged();
}

void LandscapeView(SLandscapeView &view)
{
    view.map = gMap;
    view.size = gMapSize;
    view.scrollX = gScrollX;
    view.scrollY = gScrollY;
    view.triangle = gTriangle;
    view.row = gRow;
    view.width = gWidth;
    view.height = gHeight;
    view.fracX = gFracX;
    view.fracY = gFracY;
    view.guiWidth = gGuiWidth;
    view.fogRow = gFogRow;
    view.fog = gFog;
    view.triangleF = gTriangleF;
    view.rowHeight = gRowHeight;
}

// The object pass reads the table at 0x18C793DC: light class 8.
unsigned int LandscapeObjectLight(int fog, unsigned char light)
{
    return gLight[((fog * 16 + 8) * 8 + (light & 7)) * 8 + (light >> 3 & 7)][0] & 0xFF;
}

// 0x18C06910 / 0x18C06760
int IGfxEngine::GetScreenOffsetsByMapIndices(int x, int y, int &screenX, int &screenY)
{
    if ((x | y) < 0 || x >= gMapSize || y >= gMapSize)
        return 0;
    if (gMap == NULL) {
        screenX = screenY = 0;
    } else {
        bool even = (y & 1) == 0;
        int sy = gRow * -8 + gFracY * -0x10000;
        int sx = (((gGuiWidth - (gTriangle * 0x1E >> 16)) - (gTriangle >> 16)) - gFracX) * 0x10000;
        float height = X87Chop((double)gMap[gMapSize * y + x].height * gTriangleF);

        sy = ((y - gScrollY) + 7) * gRow + sy;
        if (even)
            sx -= gTriangle / 2;
        sx += ((((x - y / 2) - gScrollX) - (even ? 0 : 1)) + 0x1E) * gTriangle;
        height = X87Chop((double)height * kHeightScale);
        sy += (int)((double)height * -kHeightUnit);
        screenX = sx >> 16;
        screenY = sy >> 16;
    }
    if ((screenY | screenX) > -1 && screenX < gWidth && screenY < gHeight)
        return 3;
    return 0;
}

bool IGfxEngine::InitLandscape(int guiWidth)
{
    gGuiWidth = guiWidth;
    gWidth = GetOutputWidth();
    gHeight = GetOutputHeight();
    if (!BuildTables()) {
        S4LogAlways("GfxEngine: landscape tables missing (S4ExeData.dat, tools/make_exedata.py)");
        return false;
    }
    if (!LoadPages()) {
        S4LogAlways("GfxEngine: no landscape textures (Gfx\\2.gh5)");
        return false;
    }
    gOn = true;
    gRedraw = gFullRedraw = true;
    return true;
}

void IGfxEngine::ShutdownLandscape()
{
    gOn = false;
    if (gReload)
        gReload(0, true, S4DDrawIsRGB555() != 0);
    for (int page = 0; page < kPages; ++page)
        gPagePixels[page] = gPalette[page] = NULL;
}

bool LandscapeChanged()
{
    return gOn && gMap != NULL && gRedraw;
}

void LandscapeRender(unsigned short *pixels, int pitch, int width, int height, bool rgb555)
{
    gTarget = pixels;
    gPitch = pitch;
    gWidth = width;
    gHeight = height;
    g555 = rgb555;
    // How far the old picture moves (FUN_18C230F0): the pixels scrolled
    // since the full redraw minus those moved already (32-bit imul).
    int movedX = ((int)((unsigned int)(gScrollX - gBaseScrollX) * (unsigned int)gTriangle) >> 16) -
                 gBaseFracX + gFracX;
    int movedY = ((int)((unsigned int)(gScrollY - gBaseScrollY) * (unsigned int)(gTriangle / 2)) >> 16) -
                 gBaseFracY + gFracY;
    int dx = gMovedX - movedX, dy = gMovedY - movedY;
    bool delta = !gFullRedraw && pixels == gDrawnPixels && pitch == gDrawnPitch && width == gDrawnWidth &&
                 height == gDrawnHeight && abs(dx) < width - gGuiWidth && abs(dy) < height;

    if (!delta) {
        for (int y = 0; y < height; ++y)
            memset((unsigned char *)pixels + y * pitch, 0, width * 2);
        gClipCount = 0;
        RenderLandscape(gScrollX, gScrollY);
        gBaseScrollX = gScrollX;
        gBaseScrollY = gScrollY;
        gBaseFracX = gFracX;
        gBaseFracY = gFracY;
        movedX = movedY = 0;
    } else if (dx != 0 || dy != 0) {
        int keepTop = dy > 0 ? dy : 0, keepBottom = dy < 0 ? height + dy : height;

        // the old picture moved (rows in the order that keeps the source)
        for (int i = keepTop; i < keepBottom; ++i) {
            int y = dy > 0 ? keepBottom - 1 - (i - keepTop) : i;
            unsigned char *to = (unsigned char *)pixels + y * pitch;
            const unsigned char *from = (const unsigned char *)pixels + (y - dy) * pitch;
            if (dx >= 0)
                memmove(to + dx * 2, from, (size_t)(width - dx) * 2);
            else
                memmove(to, from - dx * 2, (size_t)(width + dx) * 2);
        }
        // the uncovered rows, the GUI's columns with the uncovered ones
        // left of the picture, the uncovered ones on the right
        gClipCount = 0;
        if (dy != 0) {
            SClip rows = {0, dy > 0 ? 0 : height + dy, width, dy > 0 ? dy : height};
            gClip[gClipCount++] = rows;
        }
        SClip left = {0, keepTop, gGuiWidth + (dx > 0 ? dx : 0), keepBottom};
        gClip[gClipCount++] = left;
        if (dx < 0) {
            SClip right = {width + dx, keepTop, width, keepBottom};
            gClip[gClipCount++] = right;
        }
        for (int c = 0; c < gClipCount; ++c)
            for (int y = gClip[c].top; y < gClip[c].bottom; ++y)
                memset((unsigned char *)pixels + y * pitch + gClip[c].left * 2, 0,
                       (size_t)(gClip[c].right - gClip[c].left) * 2);
        RenderLandscape(gScrollX, gScrollY);
        gClipCount = 0;
    }
    gMovedX = movedX;
    gMovedY = movedY;
    gDrawnPixels = pixels;
    gDrawnPitch = pitch;
    gDrawnWidth = width;
    gDrawnHeight = height;
    gFullRedraw = false;
    gRedraw = false;
}
