// GfxEngine.dll: the minimap, reconstructed (software renderer). A 240 x
// 160 surface (0x18C664F4 +0x108) holds the map as a parallelogram of 160
// x 160 samples, each row half a pixel left of the one above; a second one
// (+0x10C) holds the white frame of the visible part. RenderFrame copies
// both through the colour key 0 onto the screen at the place
// EnableMiniMap gave (on top of the GUI). The colours: per terrain type
// {r, g, b} (the minimap object's constructor 0x18C11320, from the user's
// GfxEngine.dll through S4ExeData.dat), lit by the tile's light class,
// greyed by flag 0x40 and darkened by the fog bits. Over the map the
// game's callbacks draw what stands on a visible tile (settlers, the
// territory) and the territories' borders (light bit 7) in the owner's
// colour; such a sample holds its colour until every tile it covers was
// asked again (0x18C6D150 counting down from 0x18C66AC8) and the landscape
// pass leaves it alone meanwhile.

#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "ExeData.h"
#include "GfxEngine/GfxEngine.h"
#include "GfxEngine/Landscape.h"
#include "X87.h"

// 0x18C76768, also read by the object pass's border stones (Objects.cpp).
GfxOwnerIdCallback gOwnerCallback;

namespace {

enum { kSide = 160, kWidth = 240, kHeight = 160 };

// .rdata
const float kStep = 0.00625f;          // 0x18C337B0: 1 / 160
const float kEight = 8.0f;             // 0x18C337AC
const float kSideF = 160.0f;           // 0x18C337A8
const float kHalf = 0.5f;              // 0x18C331B8
const float kFive = 0.12156863f;       // 0x18C331A4: 31 / 255
const float kSix = 0.24705882f;        // 0x18C337A0: 63 / 255

bool gOn;                              // 0x18C3906D
int gX, gY;                            // 0x18C40940 / 0x18C40944
bool gForce;                           // 0x18C39078
bool gFrameDirty;                      // port: SetScrollOffsets draws it there
const unsigned char *gColours;         // 0x18C667C8: [256] {r, g, b}
float gTileStep;                       // 0x18C39F9C: map tiles per sample
float gTileStep8;                      // 0x18C39FA0
float gSampleStep;                     // 0x18C39F98: samples per map tile
int gFrameWidth, gFrameHeight;         // 0x18C39FA4 / 0x18C39FA8
int gPhaseX, gPhaseY;                  // 0x18C737D4 / 0x18C737D8: 0..7
GfxMiniMapColorCallback gColourCallback;  // 0x18C737DC
// Per sample [column * 162 + row]: the visits its colour still holds
// (0xFF: drawn by the full pass) and the tiles it covers.
unsigned char gHold[162 * 162];        // 0x18C6D150
unsigned char gReload[162 * 162];      // 0x18C66AC8

// fistp as the game runs the x87 (S4Main/X87.h: rounding toward zero; the
// minimap functions switch to 64-bit precision, _controlfp(0x300, 0x300),
// where int times float is exact).
int Fistp(double value)
{
    return (int)value;
}

// 0x18C11990 (24-bit precision)
void Scale(int size)
{
    gTileStep = X87Chop((double)size * kStep);
    gTileStep8 = gTileStep * kEight;
    gSampleStep = X87Chop((double)kSideF / (double)size);
}

// The colour of one tile (0x18C10EC0 / 0x18C10920).
unsigned short Colour(const T_GFX_MAP_ELEMENT &tile, bool rgb555)
{
    const unsigned char *rgb = gColours + tile.type * 3;
    int light = (tile.flags & 0x0F) * 8 - 0x40;
    int r = rgb[0] + light, g = rgb[1] + light, b = rgb[2] + light;

    if (tile.flags & 0x40) {
        int grey = g + b * 2 + r;
        r = g = b = grey / 4;
    }
    int fog = (tile.light & 0x38) >> 3;
    if (fog == 7) {
        r = g = b = 9;
    } else {
        if (fog != 0) {
            r /= 2;
            g /= 2;
            b /= 2;
        }
        r = r < 9 ? 9 : r > 0xFF ? 0xFF : r;
        g = g < 9 ? 9 : g > 0xFF ? 0xFF : g;
        b = b < 9 ? 9 : b > 0xFF ? 0xFF : b;
    }
    int red = Fistp((double)r * kFive), blue = Fistp((double)b * kFive);
    if (rgb555)
        return (unsigned short)(red << 10 | Fistp((double)g * kFive) << 5 | blue);
    return (unsigned short)(red << 11 | Fistp((double)g * kSix) << 5 | blue);
}

int SampleIndex(int tileX, int tileY)
{
    return Fistp((double)tileX * gSampleStep + kHalf) * 162 + Fistp((double)tileY * gSampleStep + kHalf);
}

unsigned short *SamplePixel(unsigned short *pixels, int pitch, int tileX, int tileY)
{
    int row = Fistp((double)tileY * gSampleStep + kHalf), column = Fistp((double)tileX * gSampleStep + kHalf);

    return (unsigned short *)((unsigned char *)pixels + row * pitch) + kSide / 2 - row / 2 + column;
}

// The colour of owner index (0x18C739E0 + index * 12: the player colours
// one entry before GetPlayerColor's table, entry 0 black).
unsigned short OwnerColour(int index)
{
    unsigned int size;
    const unsigned char *colours = GetExeTable("gfx.players", &size);

    if (index <= 0 || index > 8 || colours == NULL || size < (unsigned int)index * 12)
        return IGfxEngine::ConvertRgbToHicol(0, 0, 0);
    colours += (index - 1) * 12;
    return IGfxEngine::ConvertRgbToHicol((int)S4ReadLE32(colours), (int)S4ReadLE32(colours + 4),
                                         (int)S4ReadLE32(colours + 8));
}

// 0x18C11A40: per sample the tiles it covers.
void CountTiles(int size)
{
    memset(gReload, 0, sizeof(gReload));
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x)
            ++gReload[SampleIndex(x, y)];
    }
}

// The callbacks for tile (x, y): true when they gave the sample a colour.
bool AskTile(unsigned short *pixels, int pitch, const SLandscapeView &view, int x, int y, unsigned char held)
{
    int tile = y * view.size + x, index = SampleIndex(x, y);
    unsigned char light = view.map[tile].light;
    SGfxColor *colour = gColourCallback(tile);

    if (colour == NULL) {
        if ((light & 0x80) == 0 || (light & 0x38) >= 0x18)
            return false;
        gHold[index] = gReload[index];
        *SamplePixel(pixels, pitch, x, y) = OwnerColour(gOwnerCallback(tile));
        return true;
    }
    if ((light & 0x38) >= 0x18)
        return false;
    gHold[index] = held != 0 ? held : gReload[index];
    *SamplePixel(pixels, pitch, x, y) = IGfxEngine::ConvertRgbToHicol(colour->red, colour->green, colour->blue);
    return true;
}

// 0x18C10EC0's second half: every tile asked; objects hold the sample
// until their first visit (0xFF), borders for a whole round.
void AskAll(unsigned short *pixels, int pitch, const SLandscapeView &view)
{
    memset(gHold, 0, sizeof(gHold));
    if (gColourCallback == NULL || gOwnerCallback == NULL)
        return;
    for (int y = 0; y < view.size; ++y) {
        for (int x = 0; x < view.size; ++x)
            AskTile(pixels, pitch, view, x, y, 0xFF);
    }
}

// 0x18C10C90: the tiles of the phase (every 8th from it in both
// directions); a sample whose hold runs out (or that the full pass drew)
// asks again.
bool AskPart(unsigned short *pixels, int pitch, const SLandscapeView &view)
{
    bool changed = false;

    if (gColourCallback == NULL || gOwnerCallback == NULL)
        return false;
    for (int y = gPhaseY; y < view.size; y += 8) {
        for (int x = gPhaseX; x < view.size; x += 8) {
            unsigned char &hold = gHold[SampleIndex(x, y)];
            bool ask = hold == 0;

            if (!ask) {
                --hold;
                ask = hold == 0 || hold == 0xFE;
            }
            if (ask && AskTile(pixels, pitch, view, x, y, 0))
                changed = true;
        }
    }
    return changed;
}

// 0x18C10EC0, the map part: every sample.
void DrawAll(unsigned short *pixels, int pitch, const SLandscapeView &view, bool rgb555)
{
    unsigned short *line = pixels + kSide / 2;

    for (int row = 0; row < kSide; ++row) {
        double tile = (double)(Fistp((double)row * gTileStep + kHalf) * view.size);

        for (int column = 0; column < kSide; ++column) {
            line[column] = Colour(view.map[Fistp(tile + kHalf)], rgb555);
            tile += gTileStep;
        }
        line = (unsigned short *)((unsigned char *)line + pitch) - (row & 1);
    }
}

// 0x18C10920: every 8th sample in both directions from the phase, one
// frame's share of a redraw (the fog changes), but the samples a callback
// colour holds; true when one changed.
bool DrawPart(unsigned short *pixels, int pitch, const SLandscapeView &view, bool rgb555)
{
    bool changed = false;

    for (int row = gPhaseY; row < kSide; row += 8) {
        unsigned short *line = (unsigned short *)((unsigned char *)pixels + row * pitch) + kSide / 2 - row / 2;
        double tile = (double)gPhaseX * gTileStep +
                      (double)(Fistp((double)row * gTileStep + kHalf) * view.size);

        for (int column = gPhaseX; column < kSide; column += 8, tile += gTileStep8) {
            if (gHold[column * 162 + row] != 0)
                continue;
            unsigned short colour = Colour(view.map[Fistp(tile + kHalf)], rgb555);

            if (line[column] != colour) {
                line[column] = colour;
                changed = true;
            }
        }
    }
    return changed;
}

// 0x18C11B10
void NextPhase()
{
    gPhaseX += 11;
    if (gPhaseX > 7) {
        int carry = gPhaseX >> 3;

        gPhaseX -= carry * 8;
        while (carry-- != 0)
            if (++gPhaseY > 7)
                gPhaseY = 0;
    }
}

// 0x18C119D0: the visible part in samples (24-bit precision).
void FrameSize(const SLandscapeView &view)
{
    gFrameHeight = Fistp(X87Chop((double)(view.height / (view.row >> 16)) * gSampleStep));
    gFrameWidth = Fistp(X87Chop((double)(view.width / (view.triangle >> 16)) * gSampleStep));
}

// 0x18C11720: the white frame from the scroll position, kept inside the
// parallelogram and the surface.
void DrawFrame(unsigned short *pixels, int pitch, const SLandscapeView &view)
{
    int half = pitch / 2;
    int end = half * (kHeight - 1) + kSide;
    int y = Fistp((double)view.scrollY * gSampleStep);
    int column = Fistp((double)view.scrollX * gSampleStep);
    int low = -(y / 2), high = low + kSide;
    int at = y * half + column + kSide / 2;

    for (int row = 0; row < kHeight; ++row)
        memset((unsigned char *)pixels + row * pitch, 0, kWidth * 2);
    if (0 < at && at < end) {
        for (int i = 0; i < gFrameWidth; ++i, ++at, ++column)
            if (column <= high && low < column)
                pixels[at] = 0xFFFF;
    } else {
        column += gFrameWidth;
        at += gFrameWidth;
    }
    --at;
    --column;
    for (int i = 0; i < gFrameHeight; ++i) {
        if (0 < at && at < end && column <= high && low < column)
            pixels[at] = 0xFFFF;
        at += half;
        if (i & 1) {
            --high;
            --low;
        }
    }
    at -= half;
    if (0 < at && at < end) {
        for (int i = 0; i < gFrameWidth; ++i, --at, --column)
            if (column <= high && low < column)
                pixels[at] = 0xFFFF;
    } else {
        column -= gFrameWidth;
        at -= gFrameWidth;
    }
    ++at;
    for (int i = 0; i < gFrameHeight; ++i) {
        if (0 < at && at < end && column + 1 <= high && low < column + 1)
            pixels[at] = 0xFFFF;
        at -= half;
        if (i & 1) {
            ++high;
            ++low;
        }
    }
}

}  // namespace

// 0x18C06AA0 (the window is not used by the software renderer).
bool IGfxEngine::EnableMiniMap(bool on, int x, int y, HWND)
{
    gOn = on;
    gX = x;
    gY = y;
    gForce = true;
    return true;
}

// 0x18C06C00
void IGfxEngine::ForceMiniMapRefresh()
{
    gForce = true;
}

// From SetGfxLayerAccess (0x18C05020).
void MiniMapSetMap(int size)
{
    if (size > 0) {
        Scale(size);
        CountTiles(size);
    }
    gForce = true;
}

// 0x18C06B50
void IGfxEngine::SetMiniMapColorCallback(GfxMiniMapColorCallback callback)
{
    gColourCallback = callback;
}

// 0x18C06E20
void IGfxEngine::SetOwnerIDCallback(GfxOwnerIdCallback callback)
{
    gOwnerCallback = callback;
}

// From SetScrollOffsets / SetTriangleSize (0x18C119D0, 0x18C11720).
void MiniMapViewChanged()
{
    gFrameDirty = true;
}

bool MiniMapRect(RECT &rect)
{
    rect.left = gX;
    rect.top = gY;
    rect.right = gX + kWidth;
    rect.bottom = gY + kHeight;
    return gOn;
}

// RenderFrame's minimap part (0x18C05A0A-0x18C05A9E).
bool MiniMapUpdate(unsigned short *map, int mapPitch, unsigned short *frame, int framePitch, bool rgb555)
{
    SLandscapeView view;
    bool changed = false;

    LandscapeView(view);
    if (!gOn || view.map == NULL || view.size <= 0)
        return false;
    if (gColours == NULL) {
        unsigned int size;

        gColours = GetExeTable("gfx.minimap", &size);
        if (gColours == NULL || size != 0x300) {
            gColours = NULL;
            gOn = false;
            S4LogAlways("GfxEngine: minimap colours missing (S4ExeData.dat, tools/make_exedata.py)");
            return false;
        }
    }
    if (gForce) {
        gForce = false;
        for (int row = 0; row < kHeight; ++row)
            memset((unsigned char *)map + row * mapPitch, 0, kWidth * 2);
        DrawAll(map, mapPitch, view, rgb555);
        AskAll(map, mapPitch, view);
        gFrameDirty = true;
        changed = true;
    }
    if (gFrameDirty) {
        gFrameDirty = false;
        FrameSize(view);
        DrawFrame(frame, framePitch, view);
        changed = true;
    }
    if (AskPart(map, mapPitch, view))
        changed = true;
    if (DrawPart(map, mapPitch, view, rgb555))
        changed = true;
    NextPhase();
    return changed;
}
