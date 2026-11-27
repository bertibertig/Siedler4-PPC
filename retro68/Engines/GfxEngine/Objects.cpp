// GfxEngine.dll: the objects of the software renderer, reconstructed in
// part. The game hands the engine two layers of entity ids, one u16 per
// tile (SetObjectLayerAccess: the moving entities and the fixed ones) and
// a callback that returns an entity's picture. The object pass
// FUN_18C11BB0 walks the visible rows of the map after the landscape and
// draws, tile by tile, the fixed object and then the moving one through
// the renderer's drawers (0x18C7673C-0x18C76754; software: 0x18C160A0 the
// settlers, 0x18C1D060 the objects, 0x18C17350 the buildings).
//
// After the objects the engine draws the object of SetGfxObject (the
// building under the pointer while placing) and the icon layer (the
// placement markers).
//
// Not yet: building sites (0x18C17350's other half), the settlers' icons and second
// images, the vehicles' (kind 2/4) per-column queue (the original draws
// them after the row's later tiles; port: at once) and second part, animals (0x18C1291D), the waves on water (terrain types 1-7),
// the particle list (0x18C7676C) and
// the hardware renderer's drawers. The effects (IGfxEffects): only
// their place at a tile, not the world position of a moving effect.

#include <math.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "ExeData.h"
#include "GfxEngine/GfxEngine.h"
#include "GfxEngine/Landscape.h"
#include "X87.h"
#include "BB_Support/BBSupport.h"

extern GfxOwnerIdCallback gOwnerCallback;  // 0x18C76768 (MiniMap.cpp)

namespace {

enum { kPlayers = 9 };

// .rdata
const float kRed = -0.12156863f;       // 0x18C337A4: -31 / 255
const float kGreen = -0.24705882f;     // 0x18C337A0: -63 / 255
const float kBlue = 0.12156863f;       // 0x18C331A4: 31 / 255
const float kHeightScale = 1.65f;      // 0x18C337B8
const float kHeightUnit = 0.03125f;    // 0x18C3345C

GfxObjectCallback gObject;             // 0x18C7675C
GfxIconRowCallback gIconRow;           // 0x18C76760
GfxIconCallback gIcon;                 // 0x18C76764
bool gIconLayer;                       // 0x18C39079
const unsigned char *gIcons[256];      // 0x18C7631C
const unsigned char *gIconPalette;     // 0x18C76758
SGfxObject gGfxObject = {-1};         // 0x18C3A038
const unsigned short *gMoving;         // 0x18C39054
const unsigned short *gFixed;          // 0x18C39058
IGfxEffects *gEffects;                 // 0x18C7676C

// The effects drawn after all objects (FUN_18C11BB0's local list, at
// most 0x200): picture, place, light.
struct SLateEffect {
    const unsigned char *image, *palette;
    int x, y, light;
};
enum { kLateEffects = 0x200 };
SLateEffect gLate[kLateEffects];
int gLateCount;

unsigned short gPlayer[kPlayers][32];  // 0x18C737E0: per player a ramp to its colour
int gPlayerMode = -1;

// The border stones (PutLandscapeObject): the images by owner 1-8
// (0x18C66470; owner 0 takes the last one put, 0x18C6646C), their
// palette (0x18C66540), the ids (SetIndexBorderstone: 0x18C665A4 the
// first, 0x18C665A0 the count).
enum { kBorderStones = 8 };
const unsigned char *gBorderStone[kBorderStones + 1];
const unsigned char *gBorderPalette;
int gBorderFirst = -1, gBorderCount;
float gZoom;                           // 0x18C39060: the triangle size * 0x18C33458
unsigned short gShaded[256];           // 0x18C7591C
unsigned short gSettler[256];          // 0x18C74A40

unsigned short *gTarget;
int gPitch, gWidth, gHeight;           // pitch in pixels
bool g555;
bool gBuildingSiteReported;

// Port: the lit palettes of this frame (the same tree or settler is lit
// alike on many tiles); a palette is only built again for a new pointer,
// player colour or light. Cleared every frame, as the images' palettes
// live in the gfx cache.
enum { kPaletteCache = 64 };
struct SPaletteCache {
    const void *source;
    int light;                         // -1: free
    unsigned int colour;               // settlers: the player; objects: ~0
    unsigned short colours[256];
};
SPaletteCache gPaletteCache[kPaletteCache];

// 0x18C22D10: player's colour table, 32 entries from 8 steps darker
// per entry to the colour itself (entry 31). Mode 0 RGB565, 1 RGB555;
// fistp cuts toward zero (X87.h).
void BuildPlayerColours(int player, int red, int green, int blue, int mode)
{
    for (int i = 31; i >= 0; --i) {
        int r = (int)X87Chop((double)red * kRed);
        int g = (int)X87Chop((double)green * (mode == 0 ? kGreen : kRed));
        int b = (int)X87Chop((double)blue * kBlue);

        if (mode == 0)
            gPlayer[player][i] = (unsigned short)(b - (r * 0x40 + g) * 0x20);
        else
            gPlayer[player][i] = (unsigned short)(b - (r * 0x20 + g) * 0x20);
        red -= 8;
        green -= 8;
        blue -= 8;
        if (red < 0)
            red = 0;
        if (green < 0)
            green = 0;
        if (blue < 0)
            blue = 0;
    }
}

// The defaults of the static constructor 0x18C11B90 (GfxEngine.dll's
// 0x18C337C0, 9 {r, g, b}; S4ExeData.dat "gfx.players").
void BuildPlayers(bool rgb555)
{
    unsigned int size;
    const unsigned char *colours = GetExeTable("gfx.players", &size);
    int mode = rgb555 ? 1 : 0;

    if (mode == gPlayerMode)
        return;
    gPlayerMode = mode;
    for (int player = 0; player < kPlayers; ++player) {
        if (colours == NULL || size < (unsigned int)(player + 1) * 12) {
            BuildPlayerColours(player, 0xFF, 0xFF, 0xFF, mode);
            continue;
        }
        BuildPlayerColours(player, (int)S4ReadLE32(colours + player * 12),
                           (int)S4ReadLE32(colours + player * 12 + 4),
                           (int)S4ReadLE32(colours + player * 12 + 8), mode);
    }
}

// 0x18C22F30 per colour: each channel times light / 256.
inline unsigned short ShadeColour(unsigned int colour, unsigned int light)
{
    if (!g555)
        return (unsigned short)(((((colour >> 11) * light) << 3) & 0xF800) |
                                ((((colour >> 5) & 0x3F) * light >> 3) & 0x7E0) |
                                ((colour & 0x1F) * light >> 8));
    return (unsigned short)(((((colour >> 10) & 0x1F) * light << 2) & 0x7C00) |
                            ((((colour >> 5) & 0x1F) * light >> 3) & 0x3E0) |
                            ((colour & 0x1F) * light >> 8));
}

// 0x18C22F30: the palette lit (light 0xE7 and more: as it is, 0 or less:
// all 0xFFFF). The objects' palettes are the files' little-endian ones.
const unsigned short *ShadeFileUncached(const unsigned char *palette, int light)
{
    if (light <= 0) {
        memset(gShaded, 0xFF, sizeof(gShaded));
    } else if (light >= 0xE7) {
        for (int i = 0; i < 256; ++i)
            gShaded[i] = S4ReadLE16(palette + i * 2);
    } else {
        for (int i = 0; i < 256; ++i)
            gShaded[i] = ShadeColour(S4ReadLE16(palette + i * 2), (unsigned int)light);
    }
    return gShaded;
}

// Port: the cache entry for (source, colour, light); *hit tells whether it
// holds that palette already.
SPaletteCache &CachedPalette(const void *source, unsigned int colour, int light, bool &hit)
{
    if (light >= 0xE7)
        light = 0xE7;
    else if (light < 0)
        light = 0;
    unsigned int hash = ((unsigned int)(size_t)source >> 4) ^ (unsigned int)light * 0x9E5 ^ colour * 0x3B;
    SPaletteCache &entry = gPaletteCache[(hash ^ hash >> 6) & (kPaletteCache - 1)];

    hit = entry.light == light && entry.source == source && entry.colour == colour;
    entry.source = source;
    entry.light = light;
    entry.colour = colour;
    return entry;
}

const unsigned short *ShadeFile(const unsigned char *palette, int light)
{
    bool hit;
    SPaletteCache &entry = CachedPalette(palette, ~0u, light, hit);

    if (!hit)
        memcpy(entry.colours, ShadeFileUncached(palette, light), sizeof(entry.colours));
    return entry.colours;
}

const unsigned short *ShadeNative(const unsigned short *palette, int light)
{
    if (light >= 0xE7)
        return palette;
    if (light <= 0) {
        memset(gShaded, 0xFF, sizeof(gShaded));
        return gShaded;
    }
    for (int i = 0; i < 256; ++i)
        gShaded[i] = ShadeColour(palette[i], (unsigned int)light);
    return gShaded;
}

// The run-length images of the Gfx files (the inner loops of 0x18C1D060
// and 0x18C160A0): runs go on over the row ends; a byte 2-255 is a
// colour, (0, n) n transparent pixels, (1, n) n shadow pixels (black on
// every second pixel, by the screen's x + y), (0 or 1, 0) the end.
// Half: the image is drawn at half its size (header flag 0x10: every
// second pixel of every second row, by the engine's zoom steps).
// Port: DrawRuns for a full size image, one pixel per colour byte, clipped
// to the screen's columns with one comparison.
void DrawRunsFull(const unsigned char *data, int width, int height, int left, int top,
                       const unsigned short *palette)
{
    int x = 0, y = 0, screenY = top;
    bool inside = left >= 0 && left + width <= gWidth;
    unsigned short *row = screenY >= 0 && screenY < gHeight ? gTarget + screenY * gPitch + left : NULL;

    for (;;) {
        unsigned int code = *data++;

        if (code >= 2) {
            // the colour bytes up to the next code or the row's end
            --data;
            if (row == NULL) {
                while (x < width && *data >= 2)
                    ++x, ++data;
            } else if (inside) {
                while (x < width && (code = *data) >= 2) {
                    row[x++] = palette[code];
                    ++data;
                }
            } else {
                while (x < width && (code = *data) >= 2) {
                    if ((unsigned int)(left + x) < (unsigned int)gWidth)
                        row[x] = palette[code];
                    ++x, ++data;
                }
            }
            if (x < width)
                continue;
            x = 0;
            if (++y >= height)
                return;
            ++screenY;
            row = screenY >= 0 && screenY < gHeight ? gTarget + screenY * gPitch + left : NULL;
            continue;
        }
        unsigned int count = *data++;
        if (count == 0)
            return;
        while (count > 0) {
            unsigned int run = (unsigned int)(width - x);

            if (run > count)
                run = count;
            if (code == 1 && row != NULL) {
                // black where the screen's x + y is even
                int from = x > -left ? x : -left, to = x + (int)run;
                if (to > gWidth - left)
                    to = gWidth - left;
                for (int sx = from + ((left + from + screenY) & 1); sx < to; sx += 2)
                    row[sx] = 0;
            }
            x += (int)run;
            count -= run;
            if (x >= width) {
                x = 0;
                if (++y >= height)
                    return;
                ++screenY;
                row = screenY >= 0 && screenY < gHeight ? gTarget + screenY * gPitch + left : NULL;
            }
        }
    }
}

void DrawRuns(const unsigned char *data, int width, int height, int left, int top,
              const unsigned short *palette, bool half)
{
    int x = 0, y = 0;
    int screenY = top;
    bool rowOn = !half && screenY >= 0 && screenY < gHeight;
    unsigned short *row = rowOn ? gTarget + screenY * gPitch : NULL;

    if (width <= 0 || height <= 0)
        return;
    if (!half) {
        DrawRunsFull(data, width, height, left, top, palette);
        return;
    }
    for (;;) {
        unsigned int code = *data++;
        unsigned int count = 1;
        if (code < 2) {
            count = *data++;
            if (count == 0)
                return;
        }
        while (count > 0) {
            unsigned int run = (unsigned int)(width - x);

            if (run > count)
                run = count;
            if (rowOn && code != 0) {
                for (unsigned int i = 0; i < run; ++i) {
                    int sx = x + (int)i;
                    if (half && !(sx & 1))
                        continue;
                    int screenX = half ? left + (sx >> 1) : left + sx;
                    if (screenX < 0 || screenX >= gWidth)
                        continue;
                    if (code >= 2)
                        row[screenX] = palette[code];
                    else if (((screenX + screenY) & 1) == 0)
                        row[screenX] = 0;
                }
            }
            x += (int)run;
            count -= run;
            if (x >= width) {
                x = 0;
                if (++y >= height)
                    return;
                // the screen row of source row y
                screenY = half ? top + (y >> 1) : top + y;
                rowOn = (!half || (y & 1)) && screenY >= 0 && screenY < gHeight;
                row = rowOn ? gTarget + screenY * gPitch : NULL;
            }
        }
    }
}

// An image of the objects' files (u16 width, height, x and y offset,
// flags; the runs from +12) with its offset at (x, y), 16.16 pixels.
void DrawImage(const unsigned char *image, int x, int y, const unsigned short *palette)
{
    int width = S4ReadLE16(image), height = S4ReadLE16(image + 2);
    int dx = (short)S4ReadLE16(image + 4), dy = (short)S4ReadLE16(image + 6);
    bool half = (S4ReadLE16(image + 8) & 0x10) != 0;
    int left, top;

    if (!half) {
        left = (x - (dx << 16)) >> 16;
        top = (y - (dy << 16)) >> 16;
    } else {
        left = (x - (int)X87Chop((double)(dx << 16) * 0.5)) >> 16;
        top = (y - (int)X87Chop((double)(dy << 16) * 0.5)) >> 16;
    }
    int shownWidth = half ? width >> 1 : width, shownHeight = half ? height >> 1 : height;
    if (left > gWidth || top > gHeight || left + shownWidth < 0 || top + shownHeight < 0)
        return;
    DrawRuns(image + 12, width, height, left, top, palette, half);
}

// 0x18C1D060: an object at (x, y), 16.16 pixels, lit.
void DrawObject(int light, int x, int y, SGfxObjectInfo *info)
{
    const unsigned char *image = info->image;

    if (info->palette == NULL)
        return;
    const unsigned short *palette = ShadeFile(info->palette, light);
    info->image = NULL;
    if (image == NULL)
        return;
    DrawImage(image, x, y, palette);
}

// The settlers' palette: entries 0-191 the image's own, 192-223 the
// player's ramp, 224-255 the image palette's block of the player
// (colour + 8) * 32; lit.
const unsigned short *SettlerPaletteUncached(const unsigned char *own, unsigned int colour, int light)
{
    for (int i = 0; i < 192; ++i)
        gSettler[i] = S4ReadLE16(own + i * 2);
    memcpy(gSettler + 192, gPlayer[colour], 32 * 2);
    for (int i = 0; i < 32; ++i)
        gSettler[224 + i] = S4ReadLE16(own + ((colour + 8) * 32 + i) * 2);
    return ShadeNative(gSettler, light);
}

const unsigned short *SettlerPalette(const unsigned char *own, unsigned int colour, int light)
{
    bool hit;

    if (colour >= kPlayers)
        colour = 0;
    SPaletteCache &entry = CachedPalette(own, colour, light, hit);
    if (!hit)
        memcpy(entry.colours, SettlerPaletteUncached(own, colour, light), sizeof(entry.colours));
    return entry.colours;
}

// A settler image (byte width, height, x and y offset; the runs from +8)
// with its offset at (x, y), 16.16 pixels.
void DrawSettlerImage(const unsigned char *image, int x, int y, const unsigned short *palette)
{
    int width = image[0], height = image[1];
    int left = (x - ((int)image[2] << 16)) >> 16, top = (y - ((int)image[3] << 16)) >> 16;

    if (left > gWidth || top > gHeight || left + width < 0 || top + height < 0)
        return;
    DrawRuns(image + 8, width, height, left, top, palette, false);
}

// 0x18C160A0: a settler with the player's colours.
void DrawSettler(int light, int x, int y, SGfxObjectInfo *info)
{
    const unsigned char *image = info->image;

    if (info->palette == NULL)
        return;
    info->image = NULL;
    if (image == NULL)
        return;
    DrawSettlerImage(image, x, y, SettlerPalette(info->palette, info->colour, light));
}

// 0x18C1EF70 (the renderer's 0x18C76744): a vehicle, an image of the
// objects' format with the settlers' palette of the player's colours
// (0x18C22F30 lights it). Not yet: its second part (+0x0C, a cart under
// construction: the build mask +0x5C).
void DrawVehicle(int light, int x, int y, SGfxObjectInfo *info)
{
    const unsigned char *image = info->image;

    if (info->palette == NULL)
        return;
    info->image = NULL;
    if (image == NULL)
        return;
    DrawImage(image, x, y, SettlerPalette(info->palette, info->colour, light));
}

// A part at its offset from (x, y): the offset minus the image's own
// (the engine's zoom factor 0x18C39060 is 1).
inline int PartX(int x, int offset)
{
    return x + (offset << 16);
}

// 0x18C17350, the finished buildings: the image under the building
// (+0x58), the building, the patches 0-4, the extra parts, the settlers
// inside, the patches 5-9 in front of them, the flag with the player's
// banner and the soldiers' heads. Every part is cleared when drawn (the
// info buffer is shared by all entities). Port: the parts the original
// puts on its list for later (patch 4 and settler 0x14: drawn after all
// objects) are drawn at once; building sites (+0x5C) are not drawn yet.
void DrawBuilding(int light, int x, int y, SGfxObjectInfo *info)
{
    static unsigned short palette[256];
    const unsigned char *image = info->image, *image2 = info->image2;

    info->image = info->image2 = NULL;
    if (info->palette == NULL)
        return;
    memcpy(palette, ShadeFile(info->palette, light), sizeof(palette));
    if (image2 != NULL && image != NULL)
        DrawImage(image2, x, y, palette);
    if (image != NULL && info->building != 0) {
        if (!gBuildingSiteReported) {
            gBuildingSiteReported = true;
            S4Log("unported: GfxEngine building site (0x18C17350)");
        }
    } else if (image != NULL) {
        DrawImage(image, x, y, palette);
        for (int i = 0; i < 5; ++i) {
            if (info->parts[i] != NULL)
                DrawImage(info->parts[i], x, y, palette);
            info->parts[i] = NULL;
        }
        for (int i = 0; i < 10; ++i) {
            SGfxObjectPart &part = info->extras[i];
            if (part.image != NULL && part.palette != NULL)
                DrawImage(part.image, PartX(x, part.x), PartX(y, part.y), ShadeFile(part.palette, light));
            part.image = NULL;
        }
        for (int i = 0; i < 0x15; ++i) {
            SGfxObjectPart &part = info->settlers[i];
            if (part.image != NULL && part.palette != NULL)
                DrawSettlerImage(part.image, PartX(x, part.x), PartX(y, part.y),
                                 SettlerPalette(part.palette, info->colour, light));
            part.image = NULL;
        }
        for (int i = 5; i < 10; ++i) {
            if (info->parts[i] != NULL)
                DrawImage(info->parts[i], x, y, palette);
            info->parts[i] = NULL;
        }
        if (info->flag != NULL && info->flagPalette != NULL) {
            int poleX = x + ((info->flagX - (short)S4ReadLE16(info->flag + 4)) << 16);
            int poleY = y + ((info->flagY - (short)S4ReadLE16(info->flag + 6)) << 16);

            DrawImage(info->flag, x + (info->flagX << 16), y + (info->flagY << 16),
                      ShadeFile(info->flagPalette, light));
            if (info->banner != NULL && info->bannerPalette != NULL)
                DrawImage(info->banner, poleX, poleY, ShadeFile(info->bannerPalette, light));
        }
        info->flag = info->banner = NULL;
        for (int i = 0; i < 6; ++i) {
            SGfxObjectPart &part = info->heads[i];
            if (part.image != NULL && part.palette != NULL)
                DrawImage(part.image, PartX(x, part.x), PartX(y, part.y), ShadeFile(part.palette, light));
            part.image = part.palette = NULL;
        }
    }
}

// The height of a tile on the screen, 16.16 (the x87 in chop mode).
inline int TileHeight(unsigned char height, float triangle)
{
    return (int)((double)X87Chop((double)X87Chop((double)height * triangle) * kHeightScale) *
                 kHeightUnit);
}

// Port: TileHeight of every height for this frame's triangle size.
int gTileHeight[256];
float gTileHeightTriangle = -1.0f;

void BuildTileHeights(float triangle)
{
    if (triangle == gTileHeightTriangle)
        return;
    gTileHeightTriangle = triangle;
    for (int h = 0; h < 256; ++h)
        gTileHeight[h] = TileHeight((unsigned char)h, triangle);
}

}  // namespace

// GfxEngine.dll 0x18C22F20
void IGfxEngine::SetEffectSystemInterfacePtr(IGfxEffects *effects)
{
    gEffects = effects;
}

// FUN_18C11BB0's effects of one row (after its tiles): drawn at once, or
// kept for the end (effectMode >= 0xC0). Port: the place is the effect's
// tile on the screen.
static void RowEffects(const SLandscapeView &v, int r, int fog)
{
    for (SGfxObjectInfo *info = gEffects->FirstInRow(r); info != NULL; info = gEffects->Next()) {
        int tx = info->effectTileX, sx, sy;

        if (tx < 0 || tx >= v.size || info->effectTileY != r)
            continue;
        int light = (int)LandscapeObjectLight(fog, v.map[r * v.size + tx].light);
        if (light <= 0x3B)
            continue;
        IGfxEngine::GetScreenOffsetsByMapIndices(tx, r, sx, sy);
        if (info->kind == 1) {
            DrawSettler(light, sx << 16, sy << 16, info);
        } else if (info->effectMode < 0xC0) {
            DrawObject(light, sx << 16, sy << 16, info);
        } else if (gLateCount < kLateEffects) {
            SLateEffect &late = gLate[gLateCount++];
            late.image = info->image;
            late.palette = info->palette;
            late.x = sx << 16;
            late.y = sy << 16;
            late.light = light;
        }
    }
}

void IGfxEngine::SetObjectLayerAccess(GfxObjectCallback callback, const unsigned short *moving,
                                      const unsigned short *fixed)
{
    gMoving = moving;
    gFixed = fixed;
    gObject = callback;
}

// 0x18C07080
void IGfxEngine::SetIndexBorderstone(int first, int count)
{
    gBorderFirst = first;
    gBorderCount = count < kBorderStones ? count : kBorderStones;
}

// 0x18C070A0, the border stones' part (the waves' ids are not kept yet).
bool IGfxEngine::PutLandscapeObject(int id, const void *image, const void *palette)
{
    if (gBorderFirst >= 0 && id >= gBorderFirst && id < gBorderFirst + gBorderCount) {
        gBorderStone[id - gBorderFirst + 1] = (const unsigned char *)image;
        gBorderStone[0] = (const unsigned char *)image;
        gBorderPalette = (const unsigned char *)palette;
    }
    return true;
}

// 0x18C11FAC: a tile with light bit 7 (a border) has its owner's stone,
// through 0x18C7674C (0x18C1E790 in software: the image at its offset,
// lit). Its offset is rounded from the image's times the zoom factor and
// taken from the 16.16 place as it is, so a stone sits on its tile's point;
// the scaled drawer starts one row up (its first row is y - 1). The
// header's flags are not looked at.
static inline void DrawBorderStone(int index, int light, int x, int top)
{
    if (light <= 0x3B || gOwnerCallback == NULL || gBorderPalette == NULL)
        return;
    unsigned int owner = (unsigned int)gOwnerCallback(index);
    if (owner > kBorderStones || gBorderStone[owner] == NULL)
        return;
    const unsigned char *image = gBorderStone[owner];
    int width = S4ReadLE16(image), height = S4ReadLE16(image + 2);
    int left = (x - (int)nearbyintf((float)S4ReadLE16(image + 4) * gZoom)) >> 16;
    int top2 = ((top - (int)nearbyintf((float)S4ReadLE16(image + 6) * gZoom)) >> 16) - 1;
    if (left > gWidth || top2 > gHeight || left + width < 0 || top2 + height < 0)
        return;
    DrawRuns(image + 12, width, height, left, top2, ShadeFile(gBorderPalette, light), false);
}

bool ObjectsOn()
{
    return gObject != NULL && gMoving != NULL && gFixed != NULL;
}

// FUN_18C11BB0, the software renderer's part.
void ObjectsRender(unsigned short *pixels, int pitch, int width, int height, bool rgb555)
{
    SLandscapeView v;

    LandscapeView(v);
    if (!ObjectsOn() || v.map == NULL || v.triangle <= 0 || v.row <= 0)
        return;
    gTarget = pixels;
    gPitch = pitch / 2;
    gWidth = width;
    gHeight = height;
    g555 = rgb555;
    BuildPlayers(rgb555);
    BuildTileHeights(v.triangleF);
    gZoom = (float)v.triangle * 6.35782896551973e-07f;
    for (int i = 0; i < kPaletteCache; ++i)
        gPaletteCache[i].light = -1;

    const int size = v.size, tri = v.triangle, row = v.row, halfTri = tri / 2;
    int columns = ((((v.width - v.guiWidth) << 14) + tri) * 4) / tri;
    int rowEnd = v.scrollY + ((v.height << 16) + row) / row + 2;
    if (rowEnd < size && rowEnd > 0)
        rowEnd += v.rowHeight[rowEnd] >> 3;
    rowEnd += 0xB;
    int xBase = ((v.guiWidth - (tri * 0x1E >> 16)) - (tri >> 16) - v.fracX) << 16;
    int y = -8 * row - (v.fracY << 16);

    gLateCount = 0;
    if (gEffects != NULL)
        gEffects->Begin(v.scrollX - 0x1E, v.scrollY - 7, v.scrollX + columns + size / 2 + 9, rowEnd, 0);
    for (int r = v.scrollY - 7; r < rowEnd; ++r, y += row) {
        if (r < 0 || r >= size)
            continue;
        int odd = r & 1, fog = r < v.fogRow ? 0 : v.fog;
        int first = v.scrollX + r / 2 - 0x1E, last = v.scrollX + columns + r / 2 + 9;
        int x = odd ? xBase : xBase - halfTri;

        for (int c = first; c < last; ++c, x += tri) {
            int tx = c + odd;
            if (tx < 0 || tx >= size)
                continue;
            int index = r * size + tx;
            const T_GFX_MAP_ELEMENT &tile = v.map[index];
            if ((tile.light & 0x80) != 0)
                DrawBorderStone(index, (int)LandscapeObjectLight(fog, tile.light), x,
                                y - gTileHeight[tile.height]);
            if (gFixed[index] == 0 && gMoving[index] == 0)
                continue;
            int light = (int)LandscapeObjectLight(fog, tile.light);
            int top = y - gTileHeight[tile.height];

            // the fixed object
            if (gFixed[index] != 0 && light > 0x11) {
                SGfxObjectInfo *info = gObject(gFixed[index], -1);

                if (info != NULL && info->visible) {
                    if (info->kind == 8) {
                        if (light > 0x3B)
                            DrawBuilding(light, x, top, info);
                        else
                            info->image = NULL;
                    } else if (info->kind != 0x10 || light > 0x3B) {
                        DrawObject(light, x, top, info);
                    }
                }
            }
            // the moving one
            if (gMoving[index] == 0 || light < 0x3C)
                continue;
            SGfxObjectInfo *info = gObject(gMoving[index], -1);
            if (info == NULL || !info->visible)
                continue;
            switch (info->kind) {
            case 1:
            case 2:
            case 4:
            case 0x80: {
                // on the way from the neighbour tile in its direction
                int px = x, py = top;
                if (info->progress != 0 && info->direction < 6) {
                    static const int kStep[6][2] = {{-2, 0}, {-1, -1}, {1, -1}, {2, 0}, {1, 1}, {-1, 1}};
                    int dir = info->direction;
                    int next = index + (dir == 0 ? -1 : dir == 1 ? -size - 1 : dir == 2 ? -size
                                        : dir == 3 ? 1 : dir == 4 ? size + 1 : size);
                    if (next >= 0 && next < size * size) {
                        int nx = x + kStep[dir][0] * halfTri;
                        int ny = y + kStep[dir][1] * row - gTileHeight[v.map[next].height];

                        px = x - (((x - nx) * (int)info->progress) >> 8);
                        py = top - (((top - ny) * (int)info->progress) >> 8);
                    }
                }
                if (info->kind == 1)
                    DrawSettler(light, px, py, info);
                else if (info->kind == 0x80)
                    DrawObject(light, px, py, info);
                else
                    DrawVehicle(light, px, py, info);
                break;
            }
            case 8:
                DrawBuilding(light, x, top, info);
                break;
            default:
                DrawObject(light, x, top, info);
                break;
            }
        }
        if (gEffects != NULL)
            RowEffects(v, r, fog);
    }

    // The object of SetGfxObject, unlit. Port: drawn from a copy, as the
    // drawer clears the parts it drew and the game sets the object once
    // per tick only (not checked whether the original's flickers).
    // The engine flags +0x740 and +0x768 of 0x18C664F4 (not identified)
    // are taken as clear.
    if (gGfxObject.enable >= 0 && gGfxObject.visible) {
        int sx, sy;
        static SGfxObjectInfo info;

        IGfxEngine::GetScreenOffsetsByMapIndices(gGfxObject.x, gGfxObject.y, sx, sy);
        info = gGfxObject.info;
        DrawBuilding(0xFF, sx << 16, sy << 16, &info);
    }
    // The effects kept for the end, over everything.
    for (int i = 0; i < gLateCount; ++i) {
        SGfxObjectInfo info;

        info.image = gLate[i].image;
        info.palette = gLate[i].palette;
        DrawObject(gLate[i].light, gLate[i].x, gLate[i].y, &info);
    }

    // The icon layer (FUN_18C11BB0's end, the drawer 0x18C22550): per row
    // the game's callbacks; an icon stands at its tile's point.
    if (!gIconLayer || gIconRow == NULL || gIcon == NULL)
        return;
    int iconRowEnd = v.scrollY + 0x10 + ((v.height << 16) + row) / row;
    y = -8 * row - (v.fracY << 16);
    for (int r = v.scrollY - 7; r < iconRowEnd; ++r, y += row) {
        if (r < 0 || r >= size)
            continue;
        int odd = r & 1;
        int first = v.scrollX + r / 2 - 0x1E, last = v.scrollX + columns + r / 2 + 9;
        int x = odd ? xBase : xBase - halfTri;

        gIconRow(r);
        for (int c = first; c < last; ++c, x += tri) {
            int tx = c + odd;
            if (tx < 0 || tx >= size)
                continue;
            unsigned char icon = gIcon(tx);
            if (icon == 0xFF)
                break;
            if (icon == 0 || gIcons[icon] == NULL || gIconPalette == NULL)
                continue;
            // the height as the engine's fistp (chop mode) of one product
            int height = (int)X87Chop((double)v.map[r * size + tx].height * v.triangleF * kHeightScale *
                                      kHeightUnit);
            DrawImage(gIcons[icon], x, y - height, ShadeFile(gIconPalette, 0xFF));
        }
    }
}

// GfxEngine.dll 0x18C06D00
void IGfxEngine::SetIconCallbacks(GfxIconRowCallback row, GfxIconCallback icon)
{
    gIconRow = row;
    gIcon = icon;
}

// GfxEngine.dll 0x18C06D20
void IGfxEngine::EnableIconLayer(bool on)
{
    gIconLayer = on;
}

// GfxEngine.dll 0x18C06DE0: one palette for all icons, the last one's.
bool IGfxEngine::PutAccessoryIcon(int index, const void *image, const void *palette)
{
    if (index < 0 || index >= 0x100)
        return false;
    gIcons[index] = (const unsigned char *)image;
    gIconPalette = (const unsigned char *)palette;
    return true;
}

// GfxEngine.dll 0x18C076E0
void IGfxEngine::SetGfxObject(const SGfxObject *object)
{
    if (object == NULL) {
        gGfxObject.enable = (int)0xFFFF0001;
        return;
    }
    gGfxObject = *object;
}

// GfxEngine.dll 0x18C06A60: entry player of the table 0x18C739EC, which
// the static constructor fills from 0x18C337C0 and only SetPlayerColor
// (not called by the game) changes.
bool IGfxEngine::GetPlayerColor(int player, SGfxColor &colour)
{
    unsigned int size;
    const unsigned char *colours = GetExeTable("gfx.players", &size);

    if (player >= 8 || player < 0)
        return false;
    if (colours == NULL || size < (unsigned int)(player + 1) * 12) {
        colour.red = colour.green = colour.blue = 0;
        return true;
    }
    colour.red = (int)S4ReadLE32(colours + player * 12);
    colour.green = (int)S4ReadLE32(colours + player * 12 + 4);
    colour.blue = (int)S4ReadLE32(colours + player * 12 + 8);
    return true;
}

