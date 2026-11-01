// GfxEngine.dll: the minimap, reconstructed (software renderer). A 240 x
// 160 surface (0x18C664F4 +0x108) holds the map as a parallelogram of 160
// x 160 samples, each row half a pixel left of the one above; a second one
// (+0x10C) holds the white frame of the visible part. RenderFrame copies
// both through the colour key 0 onto the screen at the place
// EnableMiniMap gave (on top of the GUI). The colours: per terrain type
// {r, g, b} (the minimap object's constructor 0x18C11320, from the user's
// GfxEngine.dll through S4ExeData.dat), lit by the tile's light class,
// greyed by flag 0x40 and darkened by the fog bits.
//
// Not yet: the game's colour and owner callbacks (objects, settlers and
// territories drawn over the map, 0x18C10C90 and the second half of
// 0x18C10EC0; SetMiniMapColorCallback / SetOwnerIDCallback).

#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "ExeData.h"
#include "GfxEngine/GfxEngine.h"
#include "GfxEngine/Landscape.h"
#include "X87.h"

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
// frame's share of a redraw (the fog changes); true when one changed.
bool DrawPart(unsigned short *pixels, int pitch, const SLandscapeView &view, bool rgb555)
{
    bool changed = false;

    for (int row = gPhaseY; row < kSide; row += 8) {
        unsigned short *line = (unsigned short *)((unsigned char *)pixels + row * pitch) + kSide / 2 - row / 2;
        double tile = (double)gPhaseX * gTileStep +
                      (double)(Fistp((double)row * gTileStep + kHalf) * view.size);

        for (int column = gPhaseX; column < kSide; column += 8) {
            unsigned short colour = Colour(view.map[Fistp(tile + kHalf)], rgb555);

            if (line[column] != colour) {
                line[column] = colour;
                changed = true;
            }
            tile += gTileStep8;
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
    if (size > 0)
        Scale(size);
    gForce = true;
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
        gFrameDirty = true;
        changed = true;
    }
    if (gFrameDirty) {
        gFrameDirty = false;
        FrameSize(view);
        DrawFrame(frame, framePitch, view);
        changed = true;
    }
    if (DrawPart(map, mapPitch, view, rgb555))
        changed = true;
    NextPhase();
    return changed;
}
