// GfxEngine.dll: the landscape, software and hardware renderer,
// reconstructed. The game hands the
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
// The hardware renderer (GameSettings LandscapeHardware, 0x18C38FCC bit 0)
// shares the walker: the original batches the same vertices (D3DTLVERTEX)
// per texture page and draws them with IDirect3DDevice7::DrawPrimitive
// into the landscape surface; the port makes the same calls on RAVE
// (QuickDraw 3D's engine interface, the ATI driver on the PowerBook):
// BeginScene -> QARenderStart, SetTexture -> kQATag_Texture,
// DrawPrimitive(TRIANGLELIST) -> QASubmitVerticesTexture +
// QADrawTriMeshTexture, EndScene -> QARenderEnd (no swap); the picture is
// read back into the landscape surface (QAAccessDrawBuffer) for the
// software object and GUI passes. Textures: the file's 16-bit pages
// (256x256, TextureQuality 0: 128x128), point sampled, affine, wrapping,
// Gouraud diffuse x texel + specular (the render states of 0x18C0DEA0).
// Verified on the PowerBook (ATI Rage LT Pro): 99.5% of the landscape's
// pixels equal the host engine's within one 5-bit step, 87% equal the
// original's D3D picture under Proton (the rest: settlers that moved).
//
// Not yet: the delta scroll's own row and column skipping (the port clips
// the triangles to the uncovered areas instead), the fog of war rows, the pixel-exact
// rasterizer set-up (the original clips polygons and steps x87/MMX fixed
// point; this one fills the same triangles from plane equations).

#include <math.h>
#include <stdlib.h>
#include <string.h>

// RAVE (Toolbox headers on the Mac) before win32.h.
#include "s4_rave.h"
#include "win32.h"
#include "s4_platform.h"
#include "ddraw.h"
#include "ExeData.h"
#include "GfxEngine/GfxEngine.h"
#include "GfxEngine/Landscape.h"
#include "X87.h"
#include "BB_Support/BBSupport.h"
#include "s4_prof.h"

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
int gFogStep = -1;                     // 0x18C40A64: the last fading step
int gFogFirst = 2000, gFogLast = -1;   // 0x18C38700/04: the rows the fog changed
// 0x18C39080/84 and 0x18C3906C: the rows to draw again for the fog.
int gFogDirtyFirst = 2000, gFogDirtyLast = -1;
bool gFogDirty;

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

// The hardware renderer (0x18C664F4: +0x14 the landscape device, +0x38
// its surface, +0x48 the 44 texture surfaces).
bool gHardware;                        // 0x18C38FCC bit 0
bool gHighTextures;                    // 0x18C38FCC bit 4: 256x256 pages
float gUvBias;                         // 0x18C3A514: half a texel
TQAEngine *gEngine;
TQADrawContext *gContext;
TQATexture *gTexture[kPages];
bool gReadAfterEnd;                    // port: the engine gives its buffer only after QARenderEnd
// The vertex buffer (0x18C664F4 +0: D3DTLVERTEX; the port keeps RAVE's
// vertices), drawn whenever the page changes or it is full.
enum { kBatch = 3 * 512 };
TQAVTexture gBatch[kBatch];
TQAIndexedTriangle gMesh[kBatch / 3];
int gBatchCount;
int gBatchPage = -1;
// D3D samples a pixel at its integer coordinates, RAVE at the centre
// (x + 0.5, y + 0.5; the ATI engine also snaps the vertices to whole
// pixels): the texture coordinates are moved back by half a pixel's
// gradient instead (see Draw).
const float kSampleShift = 0.5f;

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
enum { kMaxClip = 4 };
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

// 0x18C27780: hardware adds half a texel of a 256x256 page (1/512).
void BuildUv(float bias)
{
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column)
            for (int kind = 0; kind < 6; ++kind) {
                float *uv = &gUv[column * 144 + row * 36 + kind * 6];

                CellCorners((float)column, (float)row, kind, uv);
                for (int i = 0; i < 6; ++i)
                    uv[i] += bias;
            }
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
    ok = true;
    return true;
}

bool HardwareTextures(const unsigned char *data);

// 0x18C0F780 / 0x18C0FB50 / 0x18C0F520: the pages from the reload
// callback's file: blocks {u16 flags, u8, u8 pages, u32 size}; the one
// with flags bit 1 (size 0: up to the end) holds the software pages, 44 x
// {256x256 indices, 256 RGB}, the other the hardware pages, 44 x 16-bit
// pixels (2.gh5: 256x256, 2.gl5: 128x128), loaded into the texture
// surfaces.
bool LoadPages()
{
    const unsigned char *data;

    // The second argument picks 2.gh5 or 2.gl5; the third: the screen is
    // RGB555 (0x18C39024 == 1); the game's CGfxManager picks its palettes
    // (.p25/.pa5) by it.
    if (gReload == NULL ||
        (data = (const unsigned char *)gReload(1, !gHardware || gHighTextures, S4DDrawIsRGB555() != 0)) == NULL)
        return false;
    for (int guard = 0; guard < 16; ++guard) {
        unsigned int flags = S4ReadLE16(data), pages = data[3], size = S4ReadLE32(data + 4);

        if (gHardware && !(flags & 2))
            return pages >= kPages && HardwareTextures(data + 8);
        if (!gHardware && (flags & 2)) {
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

// Port: whether a triangle reaches into the areas to draw (gClip).
bool InClip(const SVertex *v0, const SVertex *v1, const SVertex *v2)
{
    float top = v0->y < v1->y ? (v0->y < v2->y ? v0->y : v2->y) : (v1->y < v2->y ? v1->y : v2->y);
    float bottom = v0->y > v1->y ? (v0->y > v2->y ? v0->y : v2->y) : (v1->y > v2->y ? v1->y : v2->y);
    float left = v0->x < v1->x ? (v0->x < v2->x ? v0->x : v2->x) : (v1->x < v2->x ? v1->x : v2->x);
    float right = v0->x > v1->x ? (v0->x > v2->x ? v0->x : v2->x) : (v1->x > v2->x ? v1->x : v2->x);

    for (int c = 0; c < gClipCount; ++c)
        if (CeilToInt(top) < gClip[c].bottom && CeilToInt(bottom) > gClip[c].top && left < (float)gClip[c].right &&
            right >= (float)gClip[c].left - 1.0f)
            return true;
    return false;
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
    if (gClipCount > 0 && !InClip(top, mid, bottom))
        return;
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

// The vertex buffer's DrawPrimitive (0x18C230F0: D3DPT_TRIANGLELIST,
// D3DFVF_TLVERTEX, after SetTexture of the batch's page).
void FlushBatch()
{
    if (gBatchCount > 0) {
        QASetPtr(gContext, kQATag_Texture, gTexture[gBatchPage]);
        QASubmitVerticesTexture(gContext, (unsigned long)gBatchCount, gBatch);
        QADrawTriMeshTexture(gContext, (unsigned long)(gBatchCount / 3), gMesh);
    }
    gBatchCount = 0;
}

inline void HardwareVertex(TQAVTexture &out, const SVertex *v)
{
    const float scale = 1.0f / 255.0f;

    out.x = v->x;
    out.y = v->y;
    out.uOverW = v->u;
    out.vOverW = v->v;
    out.kd_r = (float)(v->diffuse >> 16 & 0xFF) * scale;
    out.kd_g = (float)(v->diffuse >> 8 & 0xFF) * scale;
    out.kd_b = (float)(v->diffuse & 0xFF) * scale;
    out.ks_r = (float)(v->specular >> 16 & 0xFF) * scale;
    out.ks_g = (float)(v->specular >> 8 & 0xFF) * scale;
    out.ks_b = (float)(v->specular & 0xFF) * scale;
}

// A triangle of the walker: rasterized, or (hardware) into the vertex
// buffer, which is drawn first when the page changes.
void Draw(const SVertex *v0, const SVertex *v1, const SVertex *v2, int page)
{
    if (!gHardware) {
        Rasterize(v0, v1, v2, page);
        return;
    }
    if (page < 0 || page >= kPages || gTexture[page] == NULL || (gClipCount > 0 && !InClip(v0, v1, v2)))
        return;
    if (page != gBatchPage || gBatchCount > kBatch - 3 * 7) {
        FlushBatch();
        gBatchPage = page;
    }
    TQAVTexture *out = &gBatch[gBatchCount];
    HardwareVertex(out[0], v0);
    HardwareVertex(out[1], v1);
    HardwareVertex(out[2], v2);
    // u, v at the pixel centres as D3D has them at the integer positions
    float ex1 = v1->x - v0->x, ey1 = v1->y - v0->y, ex2 = v2->x - v0->x, ey2 = v2->y - v0->y;
    float det = ex1 * ey2 - ex2 * ey1;
    if (det != 0.0f) {
        float du1 = v1->u - v0->u, du2 = v2->u - v0->u, dv1 = v1->v - v0->v, dv2 = v2->v - v0->v;
        float k = kSampleShift / det;
        float shiftU = k * ((du1 * ey2 - du2 * ey1) + (du2 * ex1 - du1 * ex2));
        float shiftV = k * ((dv1 * ey2 - dv2 * ey1) + (dv2 * ex1 - dv1 * ex2));
        for (int i = 0; i < 3; ++i) {
            out[i].uOverW -= shiftU;
            out[i].vOverW -= shiftV;
        }
    }
    const float right = (float)gWidth - 0.001f, bottom = (float)gHeight - 0.001f;
    if (out[0].x >= 0.0f && out[1].x >= 0.0f && out[2].x >= 0.0f && out[0].y >= 0.0f && out[1].y >= 0.0f &&
        out[2].y >= 0.0f && out[0].x < right && out[1].x < right && out[2].x < right && out[0].y < bottom &&
        out[1].y < bottom && out[2].y < bottom) {
        gBatchCount += 3;
        return;
    }
    // Port: RAVE wants every vertex in the draw context (D3D clips): the
    // triangles on the edges are cut there (all attributes are linear).
    TQAVTexture polygon[2][9];
    int count = 3;
    polygon[0][0] = out[0];
    polygon[0][1] = out[1];
    polygon[0][2] = out[2];
    for (int edge = 0; edge < 4 && count >= 3; ++edge) {
        const TQAVTexture *in = polygon[edge & 1];
        TQAVTexture *cut = polygon[(edge & 1) ^ 1];
        int kept = 0;

        for (int i = 0; i < count; ++i) {
            const TQAVTexture &a = in[i], &b = in[(i + 1) % count];
            float da, db;

            switch (edge) {
            case 0: da = a.x, db = b.x; break;
            case 1: da = right - a.x, db = right - b.x; break;
            case 2: da = a.y, db = b.y; break;
            default: da = bottom - a.y, db = bottom - b.y; break;
            }
            if (da >= 0.0f)
                cut[kept++] = a;
            if ((da >= 0.0f) != (db >= 0.0f)) {
                float t = da / (da - db);
                const float *fa = &a.x, *fb = &b.x;
                float *fc = &cut[kept].x;

                for (unsigned int f = 0; f < sizeof(TQAVTexture) / sizeof(float); ++f)
                    fc[f] = fa[f] + (fb[f] - fa[f]) * t;
                // exactly on the edge, whatever the rounding
                switch (edge) {
                case 0: cut[kept].x = 0.0f; break;
                case 1: cut[kept].x = right; break;
                case 2: cut[kept].y = 0.0f; break;
                default: cut[kept].y = bottom; break;
                }
                ++kept;
            }
        }
        count = kept;
    }
    // the fan (count <= 7 after four edges)
    const TQAVTexture *result = polygon[0];
    for (int i = 1; i + 1 < count; ++i) {
        out[0] = result[0];
        out[1] = result[i];
        out[2] = result[i + 1];
        out += 3;
        gBatchCount += 3;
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
        float v = (float)modRow * kUvStep + gUvBias; // 0x18C76784
        float u = (float)modColumn * kUvStep;        // 0x18C76788
        if (odd)
            u = u + kUvHalf;
        if (u < kUvZero)
            u = u + kUvOne;
        u = u + gUvBias;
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
                    Draw(&vx[0], &vx[1], &vx[2], page);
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
                        Draw(&vx[0], &vx[1], &vx[2], page);
                    } else {
                        // The page ends between B and C: split there.
                        SVertex m = vx[0];
                        m.u = kUvOne;
                        m.x = (float)(x >> 16);
                        m.y = (float)((y - (B.height + C.height) / 2 + half) >> 16);
                        m.diffuse = Average(C.diffuse, B.diffuse);
                        m.specular = Average(C.specular, B.specular);
                        Draw(&m, &vx[1], &vx[2], page);
                        vx[0].u = kUvHalf;
                        vx[2].u = kUvZero;
                        m.u = kUvZero;
                        Draw(&vx[0], &m, &vx[2], page);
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
                    Draw(&vx[0], &vx[1], &vx[2], page);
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
                        Draw(&vx[0], &vx[1], &vx[2], page);
                    } else {
                        // The page ends between A and D: split there.
                        SVertex m = vx[0];
                        m.x = (float)((x + halfTri) >> 16);
                        m.y = (float)((y - (A.height + D.height) / 2) >> 16);
                        m.diffuse = Average(D.diffuse, A.diffuse);
                        m.specular = Average(D.specular, A.specular);
                        Draw(&m, &vx[1], &vx[2], page);
                        vx[0].u = kUvHalf;
                        vx[1].u = kUvZero;
                        m.u = kUvZero;
                        Draw(&vx[0], &vx[1], &m, page);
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

// 0x18C0F520 (hardware): the file's pages into the texture surfaces
// (CreateLandscapeTextureSurface, 0x18C0DEA0: 44 surfaces of 256x256 or
// 128x128 in the screen's 16-bit format; Lock, copy, Unlock). RAVE copies
// a new texture into its own memory at QATextureDetach. RAVE's texture
// origin is the bottom left, D3D's the top left: the pages are passed as
// bottom-up images (kQATexture_FlipOrigin), so v keeps its meaning.
bool HardwareTextures(const unsigned char *data)
{
    const int side = gHighTextures ? 256 : 128;
    const bool rgb555 = S4DDrawIsRGB555() != 0;
    unsigned short *pixels = new unsigned short[side * side];
    long memory = 0;

    QAEngineGestalt(gEngine, kQAGestalt_TextureMemory, &memory);
    BBSupportTracePrintF(1, "GFX ENGINE: RAVE texture memory %ld, %d pages of %dx%d", memory, kPages, side, side);
    for (int page = 0; page < kPages; ++page) {
        const unsigned char *from = data + page * side * side * 2;
        TQAImage image = {side, side, side * 2, pixels};

        for (int i = 0; i < side * side; ++i)
            pixels[i] = S4ReadLE16(from + i * 2);
        if (QATextureNew(gEngine, kQATexture_NoCompression | kQATexture_FlipOrigin,
                         rgb555 ? kQAPixel_RGB16 : kQAPixel_RGB16_565, &image, &gTexture[page]) != kQANoErr ||
            QATextureDetach(gEngine, gTexture[page]) != kQANoErr) {
            BBSupportTracePrintF(1, "GFX ENGINE: RAVE texture page %d failed", page);
            delete[] pixels;
            return false;
        }
    }
    delete[] pixels;
    return true;
}

void HardwareShutdown()
{
    for (int page = 0; page < kPages; ++page) {
        if (gTexture[page] != NULL)
            QATextureDelete(gEngine, gTexture[page]);
        gTexture[page] = NULL;
    }
    if (gContext != NULL)
        QADrawContextDelete(gContext);
    gContext = NULL;
    gEngine = NULL;
}

// 0x18C0DEA0 (hardware init: QueryD3DInterface, CreateLandscapeRenderDevice
// and the render states) and IsHardwareRenderingAvailable: a RAVE engine
// that maps textures in hardware, modulates and highlights them, and lets
// the program read its draw buffer; Apple's software engine does not
// count (slower than the software renderer).
bool HardwareInit()
{
    TQADevice device;

    if (!S4RaveDevice(&device, gWidth, gHeight)) {
        BBSupportTracePrintF(1, "GFX ENGINE: no RAVE (QuickDraw 3D)");
        return false;
    }
    for (TQAEngine *engine = QADeviceGetFirstEngine(&device); engine != NULL;
         engine = QADeviceGetNextEngine(&device, engine)) {
        long vendor = -1, id = -1, length = 0;
        unsigned long optional = 0, fast = 0;
        char name[256] = "";

        QAEngineGestalt(engine, kQAGestalt_VendorID, &vendor);
        QAEngineGestalt(engine, kQAGestalt_EngineID, &id);
        QAEngineGestalt(engine, kQAGestalt_OptionalFeatures, &optional);
        QAEngineGestalt(engine, kQAGestalt_FastFeatures, &fast);
        if (QAEngineGestalt(engine, kQAGestalt_ASCIINameLength, &length) == kQANoErr && length > 0 &&
            length < (long)sizeof(name))
            QAEngineGestalt(engine, kQAGestalt_ASCIIName, name);
        BBSupportTracePrintF(1, "GFX ENGINE: RAVE engine \"%s\" vendor %ld id %ld optional 0x%08lX fast 0x%08lX", name,
                             vendor, id, optional, fast);
        if (gEngine == NULL && !(vendor == kQAVendor_Apple && id == kQAEngine_AppleSW) &&
            (optional & (kQAOptional_Texture | kQAOptional_TextureColor | kQAOptional_AccessDrawBuffer)) ==
                (unsigned long)(kQAOptional_Texture | kQAOptional_TextureColor | kQAOptional_AccessDrawBuffer) &&
            (fast & kQAFast_Texture))
            gEngine = engine;
    }
    if (gEngine == NULL) {
        BBSupportTracePrintF(1, "GFX ENGINE: Check setup: Hardware-rendering is not possible.");
        return false;
    }
    TQARect rect = {0, gWidth, 0, gHeight};
    // D3DRENDERSTATE_DITHERENABLE stays 0: no dithering either.
    if (QADrawContextNew(&device, &rect, NULL, gEngine,
                         kQAContext_NoZBuffer | kQAContext_DoubleBuffer | kQAContext_NoDither, &gContext) != kQANoErr ||
        gContext == NULL || gContext->version < kQAVersion_1_6) {
        BBSupportTracePrintF(1, "GFX ENGINE: RAVE draw context failed");
        gContext = NULL;
        HardwareShutdown();
        return false;
    }
    // D3DRENDERSTATE_ZENABLE 0, TEXTUREPERSPECTIVE 0, SHADEMODE GOURAUD,
    // SPECULARENABLE 1, stage 0 MODULATE, point sampling, CULLMODE NONE
    // (RAVE does not cull); the picture stays in the back buffer.
    QASetInt(gContext, kQATag_ZFunction, kQAZFunction_None);
    QASetInt(gContext, kQATag_PerspectiveZ, kQAPerspectiveZ_Off);
    QASetInt(gContext, kQATag_TextureFilter, kQATextureFilter_Fast);
    QASetInt(gContext, kQATag_TextureOp, kQATextureOp_Modulate | kQATextureOp_Highlight);
    QASetInt(gContext, kQATag_DontSwap, 1);
    QASetFloat(gContext, kQATag_ColorBG_a, 1.0f);
    QASetFloat(gContext, kQATag_ColorBG_r, 0.0f);
    QASetFloat(gContext, kQATag_ColorBG_g, 0.0f);
    QASetFloat(gContext, kQATag_ColorBG_b, 0.0f);
    for (int i = 0; i < kBatch; ++i) {
        TQAVTexture &v = gBatch[i];

        v.z = 0.0f;
        v.invW = 1.0f;
        v.r = v.g = v.b = v.a = 1.0f;
    }
    for (int t = 0; t < kBatch / 3; ++t) {
        gMesh[t].triangleFlags = kQATriFlags_None;
        for (int i = 0; i < 3; ++i)
            gMesh[t].vertices[i] = (unsigned long)(t * 3 + i);
    }
    gBatchCount = 0;
    gBatchPage = -1;
    gReadAfterEnd = false;
    BBSupportTracePrintF(1, "GFX ENGINE: Check setup: Hardware-rendering is possible.");
    return true;
}

// One row out of the engine's draw buffer (video memory): 8-byte FPU
// loads, the widest the G3 has across the bus; 16-bit moves at the ends.
// Both rows share their alignment (same x, 8-byte aligned row starts).
void ReadRow(unsigned char *to, const unsigned char *from, long bytes)
{
    while (bytes > 0 && ((unsigned long)from & 7) != 0) {
        *(unsigned short *)to = *(const unsigned short *)from;
        to += 2, from += 2, bytes -= 2;
    }
    if (((unsigned long)to & 7) == 0) {
        for (; bytes >= 32; to += 32, from += 32, bytes -= 32) {
            double a = ((const double *)from)[0], b = ((const double *)from)[1];
            double c = ((const double *)from)[2], d = ((const double *)from)[3];
            ((double *)to)[0] = a;
            ((double *)to)[1] = b;
            ((double *)to)[2] = c;
            ((double *)to)[3] = d;
        }
        for (; bytes >= 8; to += 8, from += 8, bytes -= 8)
            *(double *)to = *(const double *)from;
    }
    for (; bytes > 0; to += 2, from += 2, bytes -= 2)
        *(unsigned short *)to = *(const unsigned short *)from;
}

// The landscape surface's Lock (port: from the engine's draw buffer into
// the system memory surface), the areas drawn or everything.
bool ReadBack(unsigned short *pixels, int pitch)
{
    TQAPixelBuffer buffer;

    if (QAAccessDrawBuffer(gContext, &buffer) != kQANoErr)
        return false;
    SClip all = {0, 0, gWidth, gHeight};
    const SClip *areas = gClipCount > 0 ? gClip : &all;
    int count = gClipCount > 0 ? gClipCount : 1;
    // Port: the GUI panel covers the landscape left of its last columns
    // (host check: only x 210-211 of 212 show through), so those pixels
    // are not read across the bus (a quarter of the picture).
    const int hidden = gGuiWidth > 8 ? gGuiWidth - 8 : 0;
    for (int c = 0; c < count; ++c) {
        SClip area = areas[c];

        if (area.left < hidden)
            area.left = hidden;
        if (area.right <= area.left)
            continue;
        for (int y = area.top; y < area.bottom && y < buffer.height; ++y)
            ReadRow((unsigned char *)pixels + y * pitch + area.left * 2,
                    (const unsigned char *)buffer.baseAddr + y * buffer.rowBytes + area.left * 2,
                    (long)(area.right - area.left) * 2);
    }
    QAAccessDrawBufferEnd(gContext, NULL);
    return true;
}

// FUN_18C230F0's scene: BeginScene, the walker's batches, EndScene; then
// the picture into the landscape surface.
void HardwareScene(unsigned short *pixels, int pitch)
{
    S4_PROF_BEGIN(S4_PROF_LANDSCAPE_HW);
    QARenderStart(gContext, NULL, NULL);
    RenderLandscape(gScrollX, gScrollY);
    FlushBatch();
    gBatchPage = -1;
    if (!gReadAfterEnd)
        QASync(gContext);
    S4_PROF_END(S4_PROF_LANDSCAPE_HW);
    S4_PROF_BEGIN(S4_PROF_READBACK);
    bool read = !gReadAfterEnd && ReadBack(pixels, pitch);
    QARenderEnd(gContext, NULL);
    if (!read) {
        gReadAfterEnd = true;
        if (!ReadBack(pixels, pitch))
            BBSupportTracePrintF(0, "GFX ENGINE: RAVE draw buffer not readable");
    }
    S4_PROF_END(S4_PROF_READBACK);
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
    gFogStep = -1;
    gFogFirst = gFogDirtyFirst = 2000;
    gFogLast = gFogDirtyLast = -1;
    gFogDirty = false;
    MiniMapSetMap(size);
}

namespace {

// 0x18C02240: type may border neighbour (-1: off the map).
bool MayBorder(int type, int neighbour)
{
    unsigned int size;
    const unsigned char *table = GetExeTable("gfx.ground", &size);

    if (type == neighbour || neighbour == -1)
        return true;
    if (table == NULL || (unsigned int)type * 0x20 + 0x20 > size)
        return false;
    for (int i = 0; i < 16; ++i) {
        int entry = (short)S4ReadLE16(table + type * 0x20 + i * 2);

        if (entry == -1)
            return false;
        if (entry == neighbour)
            return true;
    }
    return false;
}

// 0x18C02590 for one tile: the low nibble of byte 2 from the heights
// above and below.
void Shade(int tile)
{
    int up = gMap[tile].height, down = gMap[tile].height;

    if (tile >= gMapSize)
        up = gMap[tile - gMapSize].height;
    if (tile < gMapSize * gMapSize - gMapSize)
        down = gMap[tile + gMapSize].height;
    int difference = up - down;
    int shade = difference != 0 ? (difference >> 1) + 8 : 8;

    gMap[tile].flags = (unsigned char)((gMap[tile].flags & 0xF0) | (shade & 0xF));
}

}  // namespace

// The original also marks the neighbours (byte 3 bit 0x40) for its
// partial redraw; the port draws everything again.
bool IGfxEngine::CanChangeGround(int x, int y, int type)
{
    if (gMap == NULL)
        return false;
    const int size = gMapSize, tile = y * size + x;
    int neighbours[6] = {-1, -1, -1, -1, -1, -1};

    if (y - 1 >= 0 && y - 1 < size) {
        if (x - 1 >= 0 && x - 1 < size)
            neighbours[0] = gMap[tile - size - 1].type;
        if (x >= 0 && x < size)
            neighbours[1] = gMap[tile - size].type;
    }
    if (y + 1 >= 0 && y + 1 < size) {
        if (x >= 0 && x < size)
            neighbours[4] = gMap[tile + size].type;
        if (x + 1 >= 0 && x + 1 < size)
            neighbours[5] = gMap[tile + size + 1].type;
    }
    if (y >= 0 && y < size) {
        if (x - 1 >= 0 && x - 1 < size)
            neighbours[2] = gMap[tile - 1].type;
        if (x + 1 >= 0 && x + 1 < size)
            neighbours[3] = gMap[tile + 1].type;
    }
    // up-left, up, left, right, down, down-right
    for (int i = 0; i < 6; ++i) {
        if (!MayBorder(type, neighbours[i]))
            return false;
    }
    return true;
}

void IGfxEngine::UpdateWorldPosition(int x, int y)
{
    if (gMap == NULL || (x | y) < 0 || x >= gMapSize || y >= gMapSize)
        return;
    int tile = y * gMapSize + x;

    Shade(tile);
    if (tile >= gMapSize)
        Shade(tile - gMapSize);
    if (tile < gMapSize * gMapSize - gMapSize)
        Shade(tile + gMapSize);
    if (gRowHeight != NULL && gRowHeight[y] < gMap[tile].height)
        gRowHeight[y] = gMap[tile].height;
    gRedraw = gFullRedraw = true;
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

bool IGfxEngine::GetClosestMapPoint(int screenX, int screenY, unsigned int &result)
{
    if (gMap == NULL || gMapSize <= 0 || gRow <= 0 || gTriangle <= 0)
        return false;
    // the row without height (GetScreenOffsetsByMapIndices backwards), then
    // the rows below it whose heights can lift a tile to the point
    int row = gScrollY + 1 + (int)(((long long)(screenY + gFracY) << 16) / gRow);
    int best = -1, bestX = 0, bestY = 0;
    for (int y = row - 1; y <= row + 12; ++y) {
        if (y < 0 || y >= gMapSize)
            continue;
        bool even = (y & 1) == 0;
        long long base = (long long)((((gGuiWidth - (gTriangle * 0x1E >> 16)) - (gTriangle >> 16)) - gFracX)) << 16;
        if (even)
            base -= gTriangle / 2;
        int column = (int)((((long long)screenX << 16) - base) / gTriangle) - 0x1E + gScrollX + y / 2 + (even ? 0 : 1);
        for (int x = column - 1; x <= column + 1; ++x) {
            int sx, sy;
            if (x < 0 || x >= gMapSize)
                continue;
            GetScreenOffsetsByMapIndices(x, y, sx, sy);
            int distance = (sx - screenX) * (sx - screenX) + (sy - screenY) * (sy - screenY);
            if (best < 0 || distance < best) {
                best = distance;
                bestX = x;
                bestY = y;
            }
        }
    }
    if (best < 0)
        return false;
    result = (unsigned int)(bestY << 16 | bestX);
    return true;
}

bool IGfxEngine::InitLandscape(int guiWidth, bool hardware, bool highTextures)
{
    gGuiWidth = guiWidth;
    gWidth = GetOutputWidth();
    gHeight = GetOutputHeight();
    BBSupportTracePrintF(1, "GFX ENGINE: Hardware(Lsc): %d", hardware ? 1 : 0);
    BBSupportTracePrintF(1, "GFX ENGINE: HQTextQuality: %d", highTextures ? 1 : 0);
    if (!BuildTables()) {
        S4LogAlways("GfxEngine: landscape tables missing (S4ExeData.dat, tools/make_exedata.py)");
        return false;
    }
    // 0x18C05CD0: a configuration that is not available falls back to
    // software.
    gHardware = hardware && HardwareInit();
    if (hardware && !gHardware)
        BBSupportTracePrintF(1, "GFX ENGINE: The requested render configuration is not available!");
    gHighTextures = highTextures;
    gUvBias = !gHardware ? 0.0f : highTextures ? 0.001953125f : 0.00390625f;
    BuildUv(gHardware ? 0.001953125f : 0.0f);
    if (!LoadPages() && gHardware) {
        // no hardware pages: software
        HardwareShutdown();
        gHardware = false;
        gUvBias = 0.0f;
        BuildUv(0.0f);
        if (gReload)
            gReload(0, true, S4DDrawIsRGB555() != 0);
        if (!LoadPages())
            gPagePixels[0] = NULL;
    }
    if (!gHardware && gPagePixels[0] == NULL) {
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
        gReload(0, !gHardware || gHighTextures, S4DDrawIsRGB555() != 0);
    for (int page = 0; page < kPages; ++page)
        gPagePixels[page] = gPalette[page] = NULL;
    HardwareShutdown();
    gHardware = false;
}

bool LandscapeChanged()
{
    return gOn && gMap != NULL && (gRedraw || gFogDirty);
}

// 0x18C07C40: the fog's fading step (0 the tiles' old levels, 15 the new
// ones) for all rows; the rows that changed are drawn again.
void IGfxEngine::SetFoggingFadingStep(int step)
{
    gFog = step;
    gFogRow = -50000;
    if (step != gFogStep) {
        if (gFogFirst < gFogDirtyFirst)
            gFogDirtyFirst = gFogFirst;
        if (gFogDirtyLast < gFogLast)
            gFogDirtyLast = gFogLast;
        gFogStep = step;
        gFogDirty = true;
    }
}

// 0x18C07CA0: while the game computes new levels row by row, the rows
// above row show the old ones, the others the new ones (no change on the
// screen).
void IGfxEngine::SetFoggingUpdateMode(int row)
{
    gFog = 15;
    gFogRow = row;
}

// 0x18C07CC0: the rows whose levels changed (last < 0: none).
void IGfxEngine::SetFoggingRange(int first, int last)
{
    gFogFirst = first;
    gFogLast = last;
    if (last < 0) {
        gFogFirst = 2000;
        gFogLast = -1;
        return;
    }
    if (first < gFogDirtyFirst)
        gFogDirtyFirst = first;
    if (gFogDirtyLast < last)
        gFogDirtyLast = last;
}

namespace {

// Port: the screen rows the fog's dirty map rows cover (the original
// draws the rows again, FUN_18C230F0 with 0x18C3906C); false when none
// is on the screen. A row's tiles rise by their height, at most its
// highest tile's (gRowHeight).
bool FogBand(int height, SClip &band)
{
    int first = gFogDirtyFirst - 1, last = gFogDirtyLast + 1;

    if (gFogDirtyLast < 0 || first > last)
        return false;
    if (first < 0)
        first = 0;
    if (last > gMapSize - 1)
        last = gMapSize - 1;
    int base = -(gFracY * 0x10000 + gRow);
    int top = 0x7FFFFFFF;
    for (int row = first; row <= last; ++row) {
        int lift = (int)((double)gRowHeight[row] * gTriangleF * kHeightScale * kHeightUnit);
        int y = base + (row - gScrollY) * gRow - lift;
        if (y < top)
            top = y;
    }
    int bottom = base + (last + 1 - gScrollY) * gRow;
    top = (top >> 16) - 2;
    bottom = (bottom >> 16) + 2;
    if (top < 0)
        top = 0;
    if (bottom > height)
        bottom = height;
    if (top >= bottom)
        return false;
    band.left = gGuiWidth;
    band.top = top;
    band.right = gWidth;
    band.bottom = bottom;
    return true;
}

}  // namespace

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

    SClip fogBand;
    bool fog = gFogDirty && delta && FogBand(height, fogBand);

    gFogDirty = false;
    gFogDirtyFirst = 2000;
    gFogDirtyLast = -1;
    if (!delta) {
        gClipCount = 0;
        if (gHardware) {
            HardwareScene(pixels, pitch);
        } else {
            for (int y = 0; y < height; ++y)
                memset((unsigned char *)pixels + y * pitch, 0, width * 2);
            RenderLandscape(gScrollX, gScrollY);
        }
        gBaseScrollX = gScrollX;
        gBaseScrollY = gScrollY;
        gBaseFracX = gFracX;
        gBaseFracY = gFracY;
        movedX = movedY = 0;
    } else if (dx != 0 || dy != 0 || fog) {
        int keepTop = dy > 0 ? dy : 0, keepBottom = dy < 0 ? height + dy : height;

        // the old picture moved (rows in the order that keeps the source)
        for (int i = keepTop; (dx != 0 || dy != 0) && i < keepBottom; ++i) {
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
        // Port: the rows the fog changed.
        if (fog)
            gClip[gClipCount++] = fogBand;
        if (gHardware) {
            HardwareScene(pixels, pitch);
        } else {
            for (int c = 0; c < gClipCount; ++c)
                for (int y = gClip[c].top; y < gClip[c].bottom; ++y)
                    memset((unsigned char *)pixels + y * pitch + gClip[c].left * 2, 0,
                           (size_t)(gClip[c].right - gClip[c].left) * 2);
            RenderLandscape(gScrollX, gScrollY);
        }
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
