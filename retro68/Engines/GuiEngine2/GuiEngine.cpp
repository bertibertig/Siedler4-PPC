// GuiEngine2.dll, reconstructed in part (see GuiEngine.h). The engine is a
// set of globals behind an empty IGuiEngine object; their original
// addresses are in the comments. The engine writes the controls' state
// (flags, text slot, redraw mark) into the GUI set itself.
//
// Port note: the image palettes come from the files as they are
// (little-endian); each blit converts the 256 colours to the Mac's byte
// order first instead of reading them swapped per pixel.

#include <stdio.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "GuiEngine2/GuiEngine.h"
#include "GfxEngine/GfxEngine.h"
#include "GfxManager.h"
#include "BB_Support/BBSupport.h"
#include "ddraw.h"

namespace {

enum { kLayers = 14, kTextSlots = 0x50, kTextSize = 300, kFontTemplates = 19 };

unsigned char *gGuiSet;                // 0x18811B08
IGfxEngine *gGfx;                      // 0x18811BC8
CGfxManager *gGfxManager;              // 0x18811BCC
int gOpenDialog[kLayers];              // 0x18811AC4: dialog + 1 per layer, 0 = free
GuiDialogCallback gCallback[kLayers];  // 0x18811588
bool gRedraw;                          // 0x18811BC4: some control needs drawing
unsigned char *gHover;                 // 0x18811B0C: control under the mouse
unsigned char *gCaptured;              // 0x18811B10: button held down
char gText[kTextSlots][kTextSize];     // 0x1880B7C4
bool gTextUsed[kTextSlots];            // 0x18811A74
HFONT gFont[kFontTemplates];           // 0x18811B2C
int gRightToLeft;                      // 0x18811BD4: Hebrew
unsigned char *gRepeat;                // 0x18811B18: repeat button held down
DWORD gRepeatTime;                     // 0x18811B1C: when it starts repeating
bool gInputDisabled;                   // 0x18811B28: EnableEventInput(false)
unsigned char *gEditFocus;             // 0x18811B14: the edit field being typed in
int gBlinkTicks = 3;                   // 0x1880B0D4: timer ticks to the cursor's next change
int gCharWidth[kTextSize];             // 0x188115C4: the focused field's characters
int gLockedLayer = -1;                 // 0x1880B040: LockOwnerImage's surface
GuiCtrlStatusCallback gStatus;         // 0x18811BD0: SetCtrlStatusCallback
int gIgnoredDialog = -1;               // 0x1880B3BC: SetDlgToIgnore

// A tooltip box (0x150 bytes, constructor 0x18807B50): the normal one at
// the mouse (0x18811D30, GUI layer 10) and the extended one shown in the
// GUI set's tooltip dialog (0x18811BD8, layer 7, constructor 0x18807B90;
// only the in-game GUI sets have that dialog).
struct STooltip {
    int layer;                         // +0x000
    int dialog;                        // +0x004: the extended box's control dialog, -1
    char text[kTextSize];              // +0x008: at most 299 characters
    GFX_ENGINE_GUI_SURFACE_DESCRIPTION rect;  // +0x134, keyed +0x144
    bool shown;                        // +0x148
    bool suppressed;                   // +0x149: clicked away or timed out until the mouse leaves
    bool enabled;                      // +0x14A
    int tooltipDialog;                 // +0x14C: the GUI set's tooltip dialog, -1 not found yet
};

STooltip gTooltip = {10, -1, "", {0, 0, 0, 0, true}, false, false, true, 0};       // 0x18811D30
STooltip gTooltipExt = {7, -1, "", {0, 0, 0, 0, true}, false, false, true, -1};    // 0x18811BD8
DWORD gLastInput;                      // 0x188115C0: the last mouse input over the GUI
DWORD gTooltipLeft = 0xFFFFFFFF;       // 0x1880B0D8: the mouse left a control with its box shown
DWORD gTooltipTime;                    // 0x1880B7C0: the box was shown

bool MeasureText(unsigned int font, const char *text, SIZE &size, int skip, int count);

// Dialog header fields (u16 each).
enum { kLayer, kX, kY, kWidth, kHeight, kBackground, kControls, kFlags };

// A control, 0x24 bytes (re/formats/guiset.md).
enum {
    kCtrlX = 0x00, kCtrlY = 0x02, kCtrlWidth = 0x04, kCtrlHeight = 0x06, kCtrlImage = 0x08,
    kCtrlId = 0x0A, kCtrlImage2 = 0x0E, kCtrlType = 0x18, kCtrlTextSlot = 0x19,
    kCtrlFont = 0x1A, kCtrlFlags = 0x1B, kCtrlGroup = 0x1C, kCtrlTextY = 0x1E, kCtrlDialog = 0x1F,
    kCtrlEditMax = 0x0C, kCtrlEditFlags = 0x0D, kCtrlTextPointer = 0x10, kCtrlAlign = 0x20, kCtrlEditCursor = 0x21,
    kCtrlEditScroll = 0x22,
    kCtrlRedraw = 0x23, kControlSize = 0x24,
};
// Control flags (+0x1B).
// 2: the mouse is over it; 0x40: an edit field has the focus, 0x80: its
// cursor is on.
enum { kPressed = 1, kHighlight = 2, kDisabled = 4, kHidden = 8, kFocus = 0x40, kCursorOn = 0x80 };

// The font templates (GuiEngine2 0x188092F0, 0x54 bytes each): cell
// height, width, weight, text colour (COLORREF), shadow offset, offset
// when pressed, antialiased, shadow.
struct SFontTemplate {
    int height, width, weight;
    COLORREF color;
    int shadowX, shadowY, pressedX, pressedY;
    bool antialiased, shadow;
};

const SFontTemplate kFontTemplate[kFontTemplates] = {
    {23, 0, 700, 0xDBC175, 2, 2, 1, 1, true, true},  {20, 0, 700, 0xFEFEFE, 2, 2, 1, 1, true, true},
    {20, 0, 700, 0x0000FE, 2, 2, 1, 1, true, true},  {18, 0, 700, 0xFEFEFE, 2, 2, 1, 1, true, true},
    {18, 0, 500, 0xFEFEFE, 2, 2, 1, 1, true, true},  {16, 0, 300, 0xFEFE00, 2, 2, 1, 1, true, true},
    {15, 0, 800, 0xFEFEFE, 2, 2, 1, 1, true, false}, {15, 0, 700, 0xFEFEFE, 2, 2, 1, 1, true, true},
    {15, 0, 400, 0x000000, 0, 0, 1, 1, true, false}, {15, 0, 100, 0xFEFEFE, 2, 2, 1, 1, true, true},
    {15, 0, 100, 0x0000FE, 2, 2, 1, 1, true, true},  {14, 0, 700, 0xFEFEFE, 2, 2, 1, 1, true, true},
    {12, 0, 700, 0x00FEFE, 2, 2, 1, 1, true, true},  {14, 0, 700, 0x0000FE, 2, 2, 1, 1, true, true},
    {14, 0, 700, 0xDBC175, 2, 2, 1, 1, true, true},  {25, 0, 700, 0x404080, 2, 2, 1, 1, true, false},
    {20, 0, 700, 0x404080, 2, 2, 1, 1, true, false}, {29, 0, 700, 0xDBC175, 2, 2, 1, 1, true, true},
    {18, 0, 700, 0x0000FE, 2, 2, 1, 1, true, true},
};

// DrawText formats by alignment (+0x20), left-to-right and right-to-left
// (0x188092B0).
const UINT kTextFormat[8][2] = {
    {0x00, 0x20002}, {0x01, 0x20001}, {0x02, 0x20000}, {0x24, 0x20026},
    {0x25, 0x20025}, {0x26, 0x20026}, {0x10, 0x20012}, {0x11, 0x20011},
};

// 0x18801000: the hover highlight, each colour channel raised by 40 %
// (5-bit and 6-bit channels).
unsigned char gBright5[32];            // 0x1880B780
unsigned char gBright6[64];            // 0x1880B740

void InitBrightTables()
{
    for (int i = 0, step = 0; step < 0x80; ++i, step += 4)
        gBright5[i] = (unsigned char)(step / 10 + i < 0x20 ? i + step / 10 : 0x1F);
    for (int i = 0, step = 0; step < 0x100; ++i, step += 4)
        gBright6[i] = (unsigned char)(step / 10 + i < 0x40 ? i + step / 10 : 0x3F);
}

// The palette as GuiEngine2's highlighting blitters write it: 0x18801810
// (RGB555) and 0x188019F0 (RGB565) brighten each pixel through the tables.
void BrightPalette(unsigned short *palette)
{
    bool rgb555 = S4DDrawIsRGB555() != 0;

    for (int i = 0; i < 256; ++i) {
        unsigned short c = palette[i];

        if (rgb555)
            palette[i] = (unsigned short)(gBright5[c & 0x1F] + gBright5[(c & 0x7C00) >> 10] * 0x400 +
                                          gBright5[(c & 0x3E0) >> 5] * 0x20);
        else
            palette[i] = (unsigned short)(gBright5[c & 0x1F] + gBright6[(c & 0x7E0) >> 5] * 0x20 +
                                          gBright5[c >> 11] * 0x800);
    }
}

// 0x18801BD0 (RGB555) and 0x18801DA0 (RGB565): the disabled form, the
// same run-length decoder with every colour grey; the grey level is the
// sum of the 5-bit channels (green's top 5 bits on 565) divided by 3
// (table 0x1880B648, built in 0x18801000).
void GreyPalette(unsigned short *palette)
{
    bool rgb555 = S4DDrawIsRGB555() != 0;

    for (int i = 0; i < 256; ++i) {
        unsigned int c = palette[i], grey;

        if (rgb555) {
            grey = (((c & 0x7C00) >> 10) + ((c & 0x3E0) >> 5) + (c & 0x1F)) / 3;
            palette[i] = (unsigned short)(grey + (grey << 10) + (grey << 5));
        } else {
            grey = (((c & 0xF800) >> 11) + ((c & 0x7E0) >> 6) + (c & 0x1F)) / 3;
            palette[i] = (unsigned short)(grey + (grey << 11) + (grey << 6));
        }
    }
}

unsigned int Field(const unsigned char *dialog, int index)
{
    return S4ReadLE16(dialog + index * 2);
}

unsigned char *DialogData(int dialog)
{
    return gGuiSet + S4ReadLE32(gGuiSet + 0x10 + dialog * 4);
}

unsigned int CtrlField(const unsigned char *control, int offset)
{
    return S4ReadLE16(control + offset);
}

unsigned char *Control(unsigned char *dialog, int index)
{
    return dialog + 0x10 + index * kControlSize;
}

bool Ready()
{
    return gGuiSet != NULL && gGfx != NULL && gGfxManager != NULL;
}

// The control with the given id in a dialog (the loop each API repeats).
unsigned char *FindControl(int dialog, int id)
{
    if (!Ready() || dialog >= (int)S4ReadLE32(gGuiSet + 4) || dialog < 0)
        return NULL;
    unsigned char *data = DialogData(dialog);

    for (unsigned int i = 0; i < Field(data, kControls); ++i)
        if ((int)CtrlField(Control(data, (int)i), kCtrlId) == id)
            return Control(data, (int)i);
    return NULL;
}

void NativePalette(const unsigned char *file, unsigned short *palette)
{
    for (int i = 0; i < 256; ++i)
        palette[i] = S4ReadLE16(file + i * 2);
}

// 0x188023D0: every second pixel of the rectangle in one colour, the
// first one where the memory address is even, alternating by row (the
// see-through dialogs: flag 2).
void Stipple(unsigned short *pixels, unsigned int pitch, int x, int y, int width, int height,
             unsigned short colour)
{
    unsigned short *line = (unsigned short *)((unsigned char *)pixels + (pitch / 2) * y * 2) + x;
    bool odd = ((unsigned long)line & 2) != 0;

    for (int row = 0; row < height; ++row) {
        unsigned short *out = line;
        int count = width;

        if (odd) {
            ++out;
            --count;
        }
        for (int i = 0; i < count; i += 2)
            out[i] = colour;
        odd = !odd;
        line = (unsigned short *)((unsigned char *)line + pitch);
    }
}

// 0x18802510: a control's background on a see-through dialog: the two
// colours alternating from its own corner (width - 1 pixels per row, as
// there).
void Checker(unsigned short *pixels, unsigned int pitch, int x, int y, int width, int height,
             unsigned short first, unsigned short second)
{
    unsigned short *line = (unsigned short *)((unsigned char *)pixels + (pitch / 2) * y * 2) + x;
    unsigned short even = second, odd = first;

    for (int row = 0; row < height; ++row) {
        for (int i = 0; i < width - 1; ++i)
            line[i] = (i & 1) ? odd : even;
        unsigned short swap = even;
        even = odd;
        odd = swap;
        line = (unsigned short *)((unsigned char *)line + pitch);
    }
}

// 0x18806380: sets or clears a flag; a change marks the control for
// drawing and tells the dialog's callback.
bool SetControlFlag(unsigned char *control, unsigned int flag, bool on)
{
    unsigned char flags = control[kCtrlFlags];

    if (((flags & flag) != 0) == on)
        return false;
    if (flag == kHighlight) {
        switch (control[kCtrlType]) {
        case 0: case 1: case 2: case 3: case 5: case 7: case 8: case 9: case 10:
        case 0xB: case 0xC: case 0xD: case 0x11: case 0x12: case 0x13:
            break;
        default:
            return false;
        }
    }
    control[kCtrlFlags] = on ? (unsigned char)(flags | flag) : (unsigned char)(flags & ~flag);
    gRedraw = true;
    control[kCtrlRedraw] = 1;
    if (flag == kCursorOn || flag == kDisabled)
        return true;
    if (flag == kFocus)
        control[kCtrlEditScroll] = 0;
    GuiDialogCallback callback = gCallback[Field(DialogData(control[kCtrlDialog]), kLayer)];
    int value = (int)CtrlField(control, kCtrlId) + control[kCtrlFlags] * 0x10000;

    if (callback == NULL)
        return true;
    if (flag == kHighlight)
        callback(on ? 5 : 6, value, 0);
    else
        callback(1, value, 0);
    return true;
}

// The game's verdict on a control (reason 1: dialog opened, 3: about to
// open, 4: Resize, 8: EnableControl); false disables it.
void AskStatus(int dialog, unsigned char *control, bool enabled, int reason)
{
    bool on = gStatus(dialog, (int)CtrlField(control, kCtrlId), control[kCtrlType], enabled, reason);

    SetControlFlag(control, kDisabled, !on);
}

// The end of 0x188040E0: the edit cursor, a white line over the field's
// height after the shown characters before it.
void DrawEditCursor(unsigned short *pixels, unsigned int pitch, const unsigned char *control)
{
    if ((control[kCtrlFlags] & (kFocus | kCursorOn)) != (kFocus | kCursorOn))
        return;
    int x = (int)CtrlField(control, kCtrlX) + 2, y = (int)CtrlField(control, kCtrlY);
    int h = (int)CtrlField(control, kCtrlHeight);

    for (int i = control[kCtrlEditScroll]; i < control[kCtrlEditCursor]; ++i)
        x += gCharWidth[i];
    for (int i = 0; i < h; ++i)
        *(unsigned short *)((unsigned char *)pixels + (y + i) * pitch + x * 2) = 0xFFFF;
}

// 0x188072D0: a bar's 16 shades of its empty part (0x18811B80, from dark
// red) and its filled part (0x18811BA0, from green), each step 8 % lighter,
// and the frame's dark (0x18811B24) and light (0x18811BC0) lines.
unsigned short gBarEmpty[16], gBarFull[16], gBarDark, gBarLight, gBarGrey;

void BarShades(unsigned short *shades, int red, int green, int blue, float stepFactor, float r, float g, float b)
{
    for (int i = 0; i < 16; ++i) {
        shades[i] = IGfxEngine::ConvertRgbToHicol(red, green, blue);
        float factor = (float)i * stepFactor + 1.0f;
        red = (int)(factor * r);
        green = (int)(factor * g);
        blue = (int)(factor * b);
        if (red > 0xFF)
            red = 0xFF;
        if (green > 0xFF)
            green = 0xFF;
        if (blue > 0xFF)
            blue = 0xFF;
    }
}

void InitBarShades()
{
    BarShades(gBarEmpty, 0x96, 4, 0xC, 0.08f, 150.0f, 4.0f, 12.0f);
    BarShades(gBarFull, 0xA, 0x96, 3, 0.08f, 10.0f, 150.0f, 3.0f);
    gBarLight = IGfxEngine::ConvertRgbToHicol(0xC7, 0xB2, 0x6F);
    gBarDark = IGfxEngine::ConvertRgbToHicol(0x32, 0x29, 0x2D);
    gBarGrey = IGfxEngine::ConvertRgbToHicol(0x32, 0x32, 0x32);  // 0x18811B78
}

// 0x188020C0: a column from y0 down to before y1 (at least one pixel).
void VLine(unsigned short *pixels, unsigned int pitch, int x, int y0, int y1, unsigned short colour)
{
    int count = y1 - y0;
    unsigned char *row = (unsigned char *)pixels + y0 * pitch;

    do {
        ((unsigned short *)row)[x] = colour;
        row += pitch;
    } while (--count > 0);
}

// 0x18802030: a row from x0 to x1.
void HLine(unsigned short *pixels, unsigned int pitch, int x0, int y, int x1, unsigned short colour)
{
    unsigned short *row = (unsigned short *)((unsigned char *)pixels + y * pitch);

    for (int x = x0; x <= x1; ++x)
        row[x] = colour;
}

// 0x188040E0's bar (type 10): from the bottom filled to the position (+0x1E,
// 0-100) in the full shades, above it the empty ones, the shade growing to
// the right; a frame dark at the left and top, light at the right and
// bottom.
void DrawBar(unsigned short *pixels, unsigned int pitch, unsigned char *control)
{
    int x = (int)CtrlField(control, kCtrlX), y = (int)CtrlField(control, kCtrlY);
    int w = (int)CtrlField(control, kCtrlWidth), h = (int)CtrlField(control, kCtrlHeight);
    int position = (signed char)control[kCtrlTextY];
    int bottom = y + h - 1;
    int top = bottom - (int)((float)(h - 2) * 0.01f * (float)position + 0.5f);
    float step = 16.0f / (float)(w - 2), shade = 0.0f;

    if (position > 0)
        for (int column = x + 1; column < x + w - 1; ++column, shade += step)
            VLine(pixels, pitch, column, top, bottom, gBarFull[(int)shade]);
    shade = 0.0f;
    if (position < 100)
        for (int column = x + 1; column < x + w - 1; ++column, shade += step)
            VLine(pixels, pitch, column, y + 1, top, gBarEmpty[(int)shade]);
    VLine(pixels, pitch, x, y, bottom, gBarDark);
    VLine(pixels, pitch, x + w - 1, y, bottom, gBarLight);
    HLine(pixels, pitch, x, y, x + w - 1, gBarDark);
    HLine(pixels, pitch, x, bottom, x + w - 1, gBarLight);
}

// 0x188040E0: the background under the control, then its image (in its
// pressed/shaded/disabled form), a bar (type 10) or a user logo. The
// shaded and disabled image forms follow with the screens that use them.
bool DrawControl(unsigned short *pixels, unsigned int pitch, int width, int height,
                 unsigned char *control)
{
    int type = control[kCtrlType];
    unsigned char flags = control[kCtrlFlags];
    int x = (int)CtrlField(control, kCtrlX), y = (int)CtrlField(control, kCtrlY);
    int w = (int)CtrlField(control, kCtrlWidth), h = (int)CtrlField(control, kCtrlHeight);
    unsigned char *dialog = DialogData(control[kCtrlDialog]);
    unsigned short palette[256];
    SGfxGuiImage image;

    if (type == 9)
        return false;
    gGfxManager->GetGuiImage(&image, Field(dialog, kBackground));
    if (image.image == NULL || image.palette == NULL) {
        BBSupportTracePrintF(0, "GUI ENGINE: Background gfx not accessible!");
        return false;
    }
    if (type != 7 && type != 8) {
        if (Field(dialog, kFlags) & 1) {
            if (Field(dialog, kFlags) & 2) {
                Checker(pixels, pitch, x, y, w, h, 0, 0x1F);
            } else {
                NativePalette(image.palette, palette);
                palette[0] = palette[1] = 0x1F;
                GuiBlitPalettized(image.image + 12, (int)Field(dialog, kWidth), x, y, w, h, pixels,
                                  (int)pitch, x, y, palette);
            }
        } else {
            NativePalette(image.palette, palette);
            GuiBlitPalettized(image.image + 12, (int)Field(dialog, kWidth), x, y, w, h, pixels,
                              (int)pitch, x, y, palette);
        }
    }
    switch (type) {
    case 0: case 1: case 2: case 3: case 5: case 6: case 7: case 8: case 9: case 0xA: case 0xB:
    case 0xC: case 0xD: case 0x10: case 0x11: case 0x12:
        break;
    default:
        DrawEditCursor(pixels, pitch, control);
        return true;                   // texts (type 4) and the rest: no image
    }
    if (flags & kHidden)
        return true;
    if (type == 0xA) {
        DrawBar(pixels, pitch, control);
        return true;
    }
    // A user logo (+0x1E = 0xF6, SetUserLogoImage): logo image + 1 of
    // GfxManager vtable +4 (only 8 logos), then drawn as any image.
    if ((signed char)control[kCtrlTextY] == -10) {
        if (CtrlField(control, kCtrlImage) < 8) {
            gGfxManager->GetUserLogoImage(&image, (int)CtrlField(control, kCtrlImage) + 1);
        } else {
            image.image = NULL;
            BBSupportTracePrintF(0, "GUI ENGINE: Wrong gfx index for user logo!");
        }
    } else {
        gGfxManager->GetGuiImage(&image, CtrlField(control, (flags & kPressed) ? kCtrlImage2 : kCtrlImage));
    }
    if (image.image == NULL) {
        BBSupportTracePrintF(0, "GUI ENGINE: No gfx for gui control %d!", CtrlField(control, kCtrlId));
        return false;
    }
    if (y + h > height || x + w > width) {
        BBSupportTracePrintF(0, "GUI ENGINE: Control exceeds container!");
        return false;
    }
    if ((S4ReadLE16(image.image + 8) & 0x20) == 0) {
        if (image.palette == NULL) {
            BBSupportTracePrintF(0, "GUI ENGINE: No palette for gui control!");
            return false;
        }
        if ((int)S4ReadLE16(image.image) != w || (int)S4ReadLE16(image.image + 2) != h) {
            BBSupportTracePrintF(0, "GUI ENGINE: Control size mismatch, ID %d!",
                                 CtrlField(control, kCtrlId));
            return false;
        }
        NativePalette(image.palette, palette);
        // Highlighted (the mouse is over it): 0x18801810/0x188019F0, the same
        // run-length decoder with every colour brightened; disabled: grey.
        if (flags & kHighlight)
            BrightPalette(palette);
        else if (flags & kDisabled)
            GreyPalette(palette);
        GuiBlitRle(palette, image.image + 12,
                   (unsigned short *)((unsigned char *)pixels + y * pitch + x * 2), (int)pitch, w);
    }
    DrawEditCursor(pixels, pitch, control);
    return true;
}

// 0x18804820: the control's text through GDI, in black at the template's
// shadow offset first, then in its colour.
bool DrawControlText(HDC dc, unsigned char *control)
{
    int type = control[kCtrlType];
    int slot = (signed char)control[kCtrlTextSlot];
    unsigned int font = control[kCtrlFont];
    const char *text;
    const SFontTemplate *style;
    HGDIOBJ previous;
    RECT box;
    UINT format;

    if (control[kCtrlFlags] & kHidden)
        return false;
    // 0xE and 0xF: the tooltip boxes' stand-in controls.
    if (type == 0xE) {
        text = gTooltip.text;
    } else if (type == 0xF) {
        text = gTooltipExt.text;
    } else if (type == 0x15) {
        memcpy(&text, control + kCtrlTextPointer, sizeof(text));
        if (text == NULL)
            return false;
    } else {
        if (slot < 0 || gText[slot][0] == 0 || !gTextUsed[slot])
            return false;
        text = gText[slot];
    }
    // Edit fields: from the first character shown (+0x22), as asterisks
    // with flag 0x80 (_mbsninc, _mbsnset; single-byte texts here).
    char hidden[kTextSize];

    if (type == 5 || type == 0x14) {
        size_t skip = control[kCtrlEditScroll];

        text += strlen(text) < skip ? strlen(text) : skip;
        if (control[kCtrlEditFlags] & 0x80) {
            size_t length = strlen(text);

            memset(hidden, '*', length);
            hidden[length] = 0;
            text = hidden;
        }
    }
    if (font > 0x12)
        font = 0;
    style = &kFontTemplate[font];
    previous = SelectObject(dc, gFont[font]);
    box.left = (LONG)CtrlField(control, kCtrlX);
    box.top = (LONG)CtrlField(control, kCtrlY) + (signed char)control[kCtrlTextY];
    box.right = box.left + (LONG)CtrlField(control, kCtrlWidth);
    box.bottom = (LONG)CtrlField(control, kCtrlHeight) + (LONG)CtrlField(control, kCtrlY) +
                 (signed char)control[kCtrlTextY];
    if (type != 0xE) {
        box.left += 2;
        box.right -= 2;
    }
    if (control[kCtrlFlags] & kPressed)
        OffsetRect(&box, style->pressedX, style->pressedY);
    format = kTextFormat[control[kCtrlAlign] & 7][gRightToLeft];
    if (style->shadow) {
        OffsetRect(&box, style->shadowX, style->shadowY);
        SetTextColor(dc, 0);
        DrawTextA(dc, text, (int)strlen(text), &box, format);
        OffsetRect(&box, -style->shadowX, -style->shadowY);
    }
    // Disabled: each channel of the colour at 60 % (x87: the integer times
    // the float 0.6f in extended precision, truncated).
    if (control[kCtrlFlags] & kDisabled)
        SetTextColor(dc, (COLORREF)(((int)((double)((style->color >> 16) & 0xFF) * (double)0.6f) << 16) +
                                    ((int)((double)((style->color >> 8) & 0xFF) * (double)0.6f) << 8) +
                                    (int)((double)(style->color & 0xFF) * (double)0.6f)));
    else
        SetTextColor(dc, style->color);
    DrawTextA(dc, text, (int)strlen(text), &box, format);
    SelectObject(dc, previous);
    return true;
}

bool HasText(int type)
{
    switch (type) {
    case 4: case 5: case 0xD: case 0x12: case 0x13: case 0x14: case 0x15:
        return true;
    }
    return false;
}

// 0x18803C70: layer >= 0 redraws that layer's dialog completely (the
// colour key, background or see-through stipple, every control); -1 (RenderGui) draws the controls marked
// for drawing. Images go through the surface's pixels, texts through its
// DC afterwards.
void DrawDialogs(int layer)
{
    if ((layer == -1 && !gRedraw) || !Ready())
        return;
    for (int slot = 0; slot < kLayers; ++slot) {
        if (gOpenDialog[slot] == 0)
            continue;
        unsigned char *dialog = DialogData(gOpenDialog[slot] - 1);
        int surfaceLayer = (int)Field(dialog, kLayer);
        int count = (int)Field(dialog, kControls);
        unsigned short *pixels = NULL;
        unsigned int pitch = 0;
        int i;

        if (slot == layer) {
            gGfx->SolidColorFillGuiSurface(surfaceLayer, 0, 0, 0xFF);
            if (Field(dialog, kFlags) & 2) {
                pixels = gGfx->BeginWriteToSurface(surfaceLayer, pitch);
                if (pixels == NULL)
                    return;
                Stipple(pixels, pitch, 0, 0, (int)Field(dialog, kWidth), (int)Field(dialog, kHeight), 0);
            } else {
                SGfxGuiImage image;
                unsigned short palette[256];

                gGfxManager->GetGuiImage(&image, Field(dialog, kBackground));
                if (image.image == NULL) {
                    BBSupportTracePrintF(0, "GUI ENGINE: Can't get source data for background!");
                    return;
                }
                unsigned int width = S4ReadLE16(image.image), height = S4ReadLE16(image.image + 2);

                if (width < Field(dialog, kWidth) || height < Field(dialog, kHeight)) {
                    BBSupportTracePrintF(0, "GUI ENGINE: Background gfx is greater than the dialog!");
                    return;
                }
                if ((S4ReadLE16(image.image + 8) & 0x20) == 0) {
                    BBSupportTracePrintF(0, "GUI ENGINE: Dialog is packed. Illegal!");
                    return;
                }
                pixels = gGfx->BeginWriteToSurface(surfaceLayer, pitch);
                if (pixels == NULL)
                    return;
                NativePalette(image.palette, palette);
                // Flag 1: the first two colours become 0x001F.
                if (Field(dialog, kFlags) & 1)
                    palette[0] = palette[1] = 0x1F;
                GuiBlitPalettized(image.image + 12, (int)width, 0, 0, (int)width, (int)height, pixels,
                                  (int)pitch, 0, 0, palette);
            }
        }
        for (i = 0; i < count; ++i) {
            unsigned char *control = Control(dialog, i);

            if (slot == layer) {
                control[kCtrlRedraw] = 1;
                control[kCtrlFlags] &= ~kHighlight & 0xFF;
            }
            if (!control[kCtrlRedraw])
                continue;
            if (pixels == NULL) {
                pixels = gGfx->BeginWriteToSurface(surfaceLayer, pitch);
                if (pixels == NULL)
                    return;
            }
            DrawControl(pixels, pitch, (int)Field(dialog, kWidth), (int)Field(dialog, kHeight),
                        control);
            if (!HasText(control[kCtrlType]))
                control[kCtrlRedraw] = 0;
        }
        if (pixels != NULL)
            gGfx->EndWriteToSurface(surfaceLayer);
        HDC dc = NULL;

        for (i = 0; i < count; ++i) {
            unsigned char *control = Control(dialog, i);

            if (!control[kCtrlRedraw] || !HasText(control[kCtrlType]))
                continue;
            if (dc == NULL) {
                if (!gGfx->GetGuiSurfaceDC(surfaceLayer, &dc)) {
                    BBSupportTracePrintF(0, "GUI ENGINE: Can't get text DC!");
                    break;
                }
                SetBkMode(dc, TRANSPARENT);
            }
            DrawControlText(dc, control);
            control[kCtrlRedraw] = 0;
        }
        if (dc != NULL)
            gGfx->ReleaseGuiSurfaceDC(surfaceLayer, dc);
    }
    gRedraw = false;
}

// 0x18801F70: a rectangle's outline, corners included.
void Frame(unsigned short *pixels, unsigned int pitch, int left, int top, int right, int bottom,
           unsigned short colour)
{
    unsigned short *row = (unsigned short *)((unsigned char *)pixels + top * pitch) + left;
    int x;

    for (x = 0; x <= right - left; ++x)
        row[x] = colour;
    if (bottom == top)
        return;
    for (int y = top + 1; y <= bottom; ++y) {
        row = (unsigned short *)((unsigned char *)row + pitch);
        row[0] = colour;
        row[right - left] = colour;
    }
    for (x = 1; x <= right - left; ++x)
        row[x] = colour;
}

// 0x18807B10
void SetTooltipText(STooltip &tip, const char *text)
{
    size_t length = strlen(text);

    if (length > kTextSize - 1)
        length = kTextSize - 1;
    strncpy(tip.text, text, length);
    tip.text[length] = 0;
}

// 0x18807F20
bool HideTooltip(STooltip &tip)
{
    if (!tip.shown || gGfx == NULL)
        return false;
    gGfx->SetVisibilityOfGuiSurface(tip.layer, false);
    if (!gGfx->DestroyGuiSurface(tip.layer)) {
        BBSupportTracePrintF(0, "GUI ENGINE: Cannot delete tooltip surface!");
        return false;
    }
    tip.shown = false;
    return true;
}

// 0x18807BD0: the box 18 pixels below the mouse, the text in font
// template 8 centred on light yellow in a black frame; pushed back onto
// the screen, above the mouse when there is no room below.
bool ShowTooltip(STooltip &tip, int x, int y)
{
    SIZE size;

    if (!tip.enabled)
        return true;
    if (tip.shown)
        HideTooltip(tip);
    if (gGfx == NULL || tip.text[0] == 0)
        return false;
    MeasureText(8, tip.text, size, 0, -1);
    tip.rect.left = x;
    tip.rect.top = y + 0x12;
    tip.rect.right = x + size.cx + 4;
    tip.rect.bottom = y + size.cy + 0x16;
    int width = gGfx->GetOutputWidth(), height = gGfx->GetOutputHeight();

    if (tip.rect.right > width) {
        int over = tip.rect.right - width;

        tip.rect.right -= over;
        tip.rect.left -= over;
    }
    if (tip.rect.left < 0) {
        tip.rect.right -= tip.rect.left;
        tip.rect.left = 0;
    }
    if (tip.rect.bottom > height) {
        tip.rect.top -= size.cy + 0x16;
        tip.rect.bottom -= size.cy + 0x16;
    }
    // The original tests for 0; its layers 7 and 10 are never 0.
    if (gGfx->CreateGuiSurface(tip.layer, &tip.rect) < 0) {
        BBSupportTracePrintF(0, "GUI ENGINE: Cannot create tooltip surface!");
        return false;
    }
    if (!gGfx->SolidColorFillGuiSurface(tip.layer, 0, 0, 0xFF)) {
        BBSupportTracePrintF(0, "GUI ENGINE: Cannot clear tooltip surface!");
        return false;
    }
    RECT inside = {0, 0, size.cx + 3, size.cy + 3};

    if (!gGfx->SolidColorFillGuiSurface(tip.layer, 0xFF, 0xFF, 0xB4, inside)) {
        BBSupportTracePrintF(0, "GUI ENGINE: Cannot set tooltip surface!");
        return false;
    }
    // The text goes through a control made up on the stack (type 0xE,
    // centred, at 2,2 in the text's size); the port clears its other fields.
    unsigned char control[kControlSize];

    memset(control, 0, sizeof(control));
    S4WriteLE16(control + kCtrlX, 2);
    S4WriteLE16(control + kCtrlY, 2);
    S4WriteLE16(control + kCtrlWidth, (unsigned short)size.cx);
    S4WriteLE16(control + kCtrlHeight, (unsigned short)size.cy);
    control[kCtrlType] = 0xE;
    control[kCtrlFont] = 8;
    control[kCtrlAlign] = 4;
    control[kCtrlRedraw] = 1;
    unsigned int pitch;
    unsigned short *pixels = gGfx->BeginWriteToSurface(tip.layer, pitch);

    if (pixels == NULL) {
        BBSupportTracePrintF(0, "GUI ENGINE: Cannot lock tooltip surface!");
        return false;
    }
    Frame(pixels, pitch, 0, 0, size.cx + 3, size.cy + 3, 0);
    gGfx->EndWriteToSurface(tip.layer);
    HDC dc;

    if (!gGfx->GetGuiSurfaceDC(tip.layer, &dc)) {
        BBSupportTracePrintF(0, "GUI ENGINE: Cannot render text into tooltip surface!");
        return false;
    }
    SetBkMode(dc, TRANSPARENT);
    DrawControlText(dc, control);
    gGfx->ReleaseGuiSurfaceDC(tip.layer, dc);
    if (!gGfx->SetVisibilityOfGuiSurface(tip.layer, true)) {
        BBSupportTracePrintF(0, "GUI ENGINE: Error while set tooltip visible!");
        return false;
    }
    tip.shown = true;
    return true;
}

}  // namespace

unsigned int GetGuiInterfaceVersion()
{
    return 0x78;
}

// 0x18802150
void GuiBlitPalettized(const unsigned char *source, int sourcePitch, int sourceX, int sourceY,
                       int width, int height, unsigned short *target, int targetPitch,
                       int targetX, int targetY, const unsigned short *palette)
{
    const unsigned char *from = source + sourceY * sourcePitch + sourceX;
    unsigned char *to = (unsigned char *)target + targetY * targetPitch + targetX * 2;
    int rows;

    // One row at least, as in the original's do-while.
    do {
        unsigned short *pixel = (unsigned short *)to;

        for (int x = 0; x < width; ++x)
            pixel[x] = palette[from[x]];
        from += sourcePitch;
        to += targetPitch;
        rows = height--;
    } while (height != 0 && rows > 0);
}

// 0x18801670: run-length coded 8-bit image. A byte > 1 is a colour; 0 n
// skips n pixels (transparent; a skip past the row's end continues in the
// next row); 1 n writes n black pixels, 1 0 ends the image.
void GuiBlitRle(const unsigned short *palette, const unsigned char *source, unsigned short *target,
                int targetPitch, int width)
{
    unsigned char *row = (unsigned char *)target;
    int left = width, at = -1;

    for (;;) {
        unsigned char code = *source;

        if (code > 1) {
            at++;
            left--;
            ((unsigned short *)row)[at] = palette[code];
            source++;
            if (left == 0) {
                row += targetPitch;
                at = -1;
                left = width;
            }
            continue;
        }
        int count = source[1];

        if (code == 1) {
            if (count == 0)
                return;
            left -= count;
            for (int i = 0; i < count; ++i)
                ((unsigned short *)row)[++at] = 0;
        } else {
            if (left < count) {
                count -= left;
                at = -1;
                row += targetPitch;
                left = width;
            }
            at += count;
            left -= count;
        }
        source += 2;
        if (left <= 0) {
            row += targetPitch;
            at = -1;
            left = width;
        }
    }
}

namespace {

bool IsButton(int type)
{
    return type == 0 || type == 0xD || type == 0x13;
}

GuiDialogCallback CallbackOf(unsigned char *control)
{
    return gCallback[Field(DialogData(control[kCtrlDialog]), kLayer)];
}

int EventValue(unsigned char *control)
{
    return (int)CtrlField(control, kCtrlId) + control[kCtrlFlags] * 0x10000;
}

// 0x18805FF0: the first usable control under the point in the topmost
// dialog that contains it (edges inclusive).
unsigned char *HitTest(int x, int y)
{
    for (int slot = kLayers - 1; slot >= 0; --slot) {
        if (gOpenDialog[slot] == 0)
            continue;
        unsigned char *dialog = DialogData(gOpenDialog[slot] - 1);
        int left = (int)Field(dialog, kX), top = (int)Field(dialog, kY);

        if (x < left || y < top || x > left + (int)Field(dialog, kWidth) ||
            y > top + (int)Field(dialog, kHeight))
            continue;
        for (int i = 0; i < (int)Field(dialog, kControls); ++i) {
            unsigned char *control = Control(dialog, i);
            int cx = left + (int)CtrlField(control, kCtrlX), cy = top + (int)CtrlField(control, kCtrlY);

            if ((control[kCtrlFlags] & (kDisabled | kHidden)) != 0)
                continue;
            if (x >= cx && y >= cy && x <= cx + (int)CtrlField(control, kCtrlWidth) &&
                y <= cy + (int)CtrlField(control, kCtrlHeight)) {
                if (control[kCtrlType] == 0x10)
                    S4Log("unported: GuiEngine2 container control hit test");
                return control;
            }
        }
        return NULL;
    }
    return NULL;
}

// 0x18806260: the point is on a dialog's opaque background (a pixel of
// colour 0 in the background image lets the click through).
bool OnDialog(int x, int y)
{
    for (int slot = 0; slot < kLayers; ++slot) {
        if (gOpenDialog[slot] == 0)
            continue;
        unsigned char *dialog = DialogData(gOpenDialog[slot] - 1);
        int left = (int)Field(dialog, kX), top = (int)Field(dialog, kY);
        int width = (int)Field(dialog, kWidth);

        if (x < left || y < top || x > left + width || y > top + (int)Field(dialog, kHeight))
            continue;
        if (Field(dialog, kFlags) & 2)
            return true;
        SGfxGuiImage image;

        gGfxManager->GetGuiImage(&image, Field(dialog, kBackground));
        if (image.image == NULL) {
            BBSupportTracePrintF(0, "GUI ENGINE: Can't get source data!");
            return false;
        }
        // The original's offset (y - top) * width - left + x.
        return image.image[12 + (y - top) * width - left + x] != 0;
    }
    return false;
}

// The mouse moved (event 5, and the end of event 8): highlight the control
// under it, keep a held button pressed only while the mouse is over it.
bool TrackMouse(int x, int y)
{
    unsigned char *hit = HitTest(x, y);
    bool changed = false;

    if (gCaptured != NULL && ((gCaptured != hit) || hit == NULL) && (gCaptured[kCtrlFlags] & kPressed))
        changed |= SetControlFlag(gCaptured, kPressed, false);
    if (gCaptured != NULL && gCaptured == hit && !(gCaptured[kCtrlFlags] & kPressed))
        changed |= SetControlFlag(gCaptured, kPressed, true);
    if (gHover != NULL && (gHover != hit || hit == NULL)) {
        changed |= SetControlFlag(gHover, kHighlight, false);
        gHover = NULL;
        // A repeat button the mouse leaves is released (0x18805CEB).
        if (gRepeat != NULL) {
            changed |= SetControlFlag(gRepeat, kPressed, false);
            gRepeat = NULL;
        }
        // The tooltip goes; one shown when the mouse left lets the next
        // control's box come within 400 ms (the extended box, emptied
        // here and hidden 700 ms later, is not reconstructed yet).
        if (gTooltip.shown)
            gTooltipLeft = timeGetTime();
        HideTooltip(gTooltip);
        gTooltip.suppressed = false;
    }
    if (hit != NULL && hit != gHover && (gCaptured == NULL || hit == gCaptured)) {
        changed |= SetControlFlag(hit, kHighlight, true);
        gHover = hit;
        GuiDialogCallback callback = CallbackOf(hit);

        // The extended tooltip's text; showing it (0x18808020) needs the
        // GUI set's tooltip dialog (flags & 7 == 7), which the start
        // screens do not have.
        if (callback)
            callback(9, EventValue(hit), (short)CtrlField(hit, 0x16));
    }
    return changed;
}

// 0x18806500: a radio button (types 2 and 3) is chosen: the others of its
// group (+0x1C) in the dialog are released, it is pressed and the dialog
// hears a click. Choosing a pressed one does nothing for type 2 and
// releases it for type 3.
bool SelectRadio(unsigned char *control)
{
    GuiDialogCallback callback = CallbackOf(control);

    if (control[kCtrlFlags] & kPressed) {
        if (control[kCtrlType] == 2)
            return false;
        callback(3, (int)CtrlField(control, kCtrlId) + (control[kCtrlFlags] & 0xFE) * 0x10000, 0);
        return SetControlFlag(control, kPressed, false);
    }
    unsigned char *dialog = DialogData(control[kCtrlDialog]);

    for (int i = 0; i < (int)Field(dialog, kControls); ++i) {
        unsigned char *other = Control(dialog, i);

        if ((other[kCtrlType] == 2 || other[kCtrlType] == 3) && (other[kCtrlFlags] & kPressed) &&
            other[kCtrlGroup] == control[kCtrlGroup] && other != control)
            SetControlFlag(other, kPressed, false);
    }
    bool changed = SetControlFlag(control, kPressed, true);

    callback = CallbackOf(control);
    callback(3, (int)CtrlField(control, kCtrlId) + (control[kCtrlFlags] | kPressed) * 0x10000, 0);
    return changed;
}

}  // namespace

char *EditText(const unsigned char *control)
{
    return gText[(signed char)control[kCtrlTextSlot]];
}

// 0x18806600: the width of every character of the field's text.
void MeasureEditText(unsigned char *control)
{
    int slot = (signed char)control[kCtrlTextSlot];

    if (slot < 0 || gText[slot][0] == 0)
        return;
    HDC dc = CreateCompatibleDC(NULL);

    if (dc == NULL) {
        BBSupportTracePrintF(0, "GUI ENGINE: No DC available!");
        return;
    }
    HGDIOBJ previous = SelectObject(dc, gFont[control[kCtrlFont]]);
    const char *text = gText[slot];

    for (int i = 0; text[i] != 0; ++i) {
        SIZE size;

        GetTextExtentPoint32A(dc, (control[kCtrlEditFlags] & 0x80) ? "*" : text + i, 1, &size);
        gCharWidth[i] = size.cx;
    }
    SelectObject(dc, previous);
    DeleteDC(dc);
}

// 0x18806910: moves the first shown character so that the cursor stays in
// the field: moved left (0: at least 30 pixels before it), moved right (1:
// at most width - 30 before it) or to the text's end (2).
void ScrollEditField(unsigned char *control, int moved)
{
    const char *text = EditText(control);
    int cursor = control[kCtrlEditCursor], scroll = control[kCtrlEditScroll];
    int room = (int)CtrlField(control, kCtrlWidth) - 30;
    int before = 0;
    HDC dc = CreateCompatibleDC(NULL);

    if (dc != NULL) {
        HGDIOBJ previous = SelectObject(dc, gFont[control[kCtrlFont]]);
        size_t length = strlen(text);
        size_t skip = (size_t)scroll < length ? (size_t)scroll : length;
        int count = (int)(length - skip);
        SIZE size;

        if (cursor - scroll >= 0 && cursor - scroll < count)
            count = cursor - scroll;
        GetTextExtentPoint32A(dc, text + skip, count, &size);
        before = size.cx;
        SelectObject(dc, previous);
        DeleteDC(dc);
    }
    if (moved == 1 && before > room) {
        int shift = 0;

        for (int i = cursor; before > 30 && i > 0; --i, ++shift)
            before -= gCharWidth[i - 1];
        control[kCtrlEditScroll] = (unsigned char)(scroll + shift);
    } else if (moved == 0 && before <= 29) {
        int shift = 0;

        while (before < room && scroll - shift > 0 && cursor - shift > 0) {
            ++shift;
            before += gCharWidth[cursor - shift];
        }
        control[kCtrlEditScroll] = (unsigned char)(scroll - shift);
    } else if (moved == 2) {
        int shift = 0;

        for (int i = cursor; room > 0 && i > 0; --i, ++shift)
            room -= gCharWidth[i - 1];
        control[kCtrlEditScroll] = (unsigned char)((int)strlen(text) - shift);
    }
}

// 0x18806F30: the focus on an edit field, the cursor at the character
// nearest to x.
void FocusEditField(unsigned char *control, int x)
{
    int left = (int)Field(DialogData(control[kCtrlDialog]), kX) + 2 + (int)CtrlField(control, kCtrlX);
    int right = left;
    const char *text = EditText(control);
    int length = (int)strlen(text);
    int scroll = control[kCtrlEditScroll], cursor = scroll;

    MeasureEditText(control);
    length = length > scroll ? length - scroll : 0;
    for (int i = 0; i < length && x > right; ++i)
        right += gCharWidth[cursor++];
    if (cursor != 0 && x < right - gCharWidth[cursor - 1] / 2)
        --cursor;
    control[kCtrlEditCursor] = (unsigned char)cursor;
    SetControlFlag(control, kFocus, true);
    gBlinkTicks = 3;
    SetControlFlag(control, kCursorOn, true);
    control[kCtrlRedraw] = 1;
    if (x < left + 30)
        ScrollEditField(control, 0);
    if ((int)CtrlField(control, kCtrlWidth) - 32 + left < x)
        ScrollEditField(control, 1);
}

// 0x18807060: the character is one the field's flags allow.
bool EditCharAllowed(int c, unsigned int flags)
{
    if (c >= '0' && c <= '9' && (flags & 5))
        return true;
    if (((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) && (flags & 6))
        return true;
    if ((c == '+' || c == '_' || c == '-' || c == ' ') && (flags & 4))
        return true;
    if ((flags & 8) && c != 0 && strchr("!\"#()*+,-./:;=?_", c) != NULL)
        return true;
    if (c == ' ' && (flags & 0x10))
        return true;
    // Umlauts in Windows-1252.
    return (flags & 0x20) && (c == 0xC4 || c == 0xD6 || c == 0xDC || c == 0xDF || c == 0xE4 ||
                              c == 0xF6 || c == 0xFC);
}

// 0x18806720: removes the character at position.
bool EditRemoveChar(char *text, int position)
{
    int length = (int)strlen(text);

    if (position < 0 || position >= length)
        return false;
    memmove(text + position, text + position + 1, (size_t)(length - position));
    return true;
}

// 0x18806800: inserts a character at position while the text is shorter
// than the limit.
bool EditInsertChar(char *text, int limit, int position, char c)
{
    int length = (int)strlen(text);

    if (length >= limit || position < 0 || position > length)
        return false;
    memmove(text + position + 1, text + position, (size_t)(length - position + 1));
    text[position] = c;
    return true;
}

// The field's text changed: callback event 2.
void EditTextChanged(unsigned char *control)
{
    GuiDialogCallback callback = CallbackOf(control);

    if (callback)
        callback(2, EventValue(control), 0);
}

// Part of 0x18804B60, event 0xB: End, Home, the arrows and Delete move in
// the focused field; every key is taken.
bool EditKeyDown(unsigned int key)
{
    unsigned char *control = gEditFocus;
    int cursor = control[kCtrlEditCursor];
    int length = (signed char)control[kCtrlTextSlot] < 0 ? 0 : (int)strlen(EditText(control));

    switch (key) {
    case VK_END:
        if ((signed char)control[kCtrlTextSlot] < 0 || length <= cursor)
            return false;
        control[kCtrlEditCursor] = (unsigned char)length;
        ScrollEditField(control, 2);
        break;
    case VK_HOME:
        if (cursor == 0)
            return false;
        control[kCtrlEditScroll] = 0;
        control[kCtrlEditCursor] = 0;
        break;
    case VK_LEFT:
        if (cursor == 0)
            return false;
        control[kCtrlEditCursor] = (unsigned char)(cursor - 1);
        ScrollEditField(control, 0);
        break;
    case VK_RIGHT:
        if ((signed char)control[kCtrlTextSlot] < 0 || length <= cursor)
            return false;
        control[kCtrlEditCursor] = (unsigned char)(cursor + 1);
        ScrollEditField(control, 1);
        break;
    case VK_DELETE:
        if (length <= cursor || !EditRemoveChar(EditText(control), cursor))
            return false;
        MeasureEditText(control);
        EditTextChanged(control);
        break;
    default:
        return false;
    }
    gBlinkTicks = 3;
    SetControlFlag(control, kCursorOn, true);
    control[kCtrlRedraw] = 1;
    return true;
}

// Part of 0x18804B60, event 0xD: Return (event 3) and Escape (event 4)
// leave the field, Backspace and the allowed characters change its text.
bool EditChar(int c)
{
    unsigned char *control = gEditFocus;
    int cursor = control[kCtrlEditCursor];

    if (c == 0xD || c == 0x1B) {
        SetControlFlag(control, kFocus, false);
        GuiDialogCallback callback = CallbackOf(control);

        if (callback)
            callback(c == 0xD ? 3 : 4, EventValue(control), 0);
        // The callback may have given it the focus again.
        if (gEditFocus != NULL && !(gEditFocus[kCtrlFlags] & kFocus))
            gEditFocus = NULL;
        return true;
    }
    if (c == 8) {
        if (cursor == 0 || !EditRemoveChar(EditText(control), cursor - 1))
            return false;
        control[kCtrlEditCursor] = (unsigned char)(cursor - 1);
    } else {
        int limit = control[kCtrlEditMax] < 0x7D ? control[kCtrlEditMax] : 0x7D;

        if (!EditCharAllowed(c, control[kCtrlEditFlags]) ||
            !EditInsertChar(EditText(control), limit, cursor, (char)c))
            return false;
        control[kCtrlEditCursor] = (unsigned char)(cursor + 1);
    }
    gBlinkTicks = 3;
    SetControlFlag(control, kCursorOn, true);
    MeasureEditText(control);
    control[kCtrlRedraw] = 1;
    ScrollEditField(control, c == 8 ? 0 : 1);
    EditTextChanged(control);
    return true;
}

// GuiEngine2.dll 0x18804B60 GuiEngine2_EventProc, for the mouse events the
// front end's buttons need: 5 move, 7 left button down, 8 left button up
// (a release over the pressed button is a click: callback event 3), and
// the timer for repeat buttons and the tooltip, and the keys of the
// focused edit field. Sliders, double clicks and the extended tooltip
// follow.
bool GuiEngine2_EventProc(SEventStruct &event)
{
    int x = (int)(event.position & 0xFFFF), y = (int)(event.position >> 16);
    int keys = 0;
    bool used = false, changed = false;

    if (!Ready())
        return false;
    if (gInputDisabled && event.type != 0x15)
        return false;
    if (event.flags & 8)
        keys = 0x10001;
    if (event.flags & 4)
        keys |= 0x10004;
    switch (event.type) {
    case 5:
        gLastInput = timeGetTime();
        changed = TrackMouse(x, y);
        break;
    case 7:
        if (!OnDialog(x, y))
            return false;
        used = true;
        gLastInput = timeGetTime();
        // A click takes the tooltip away until the mouse leaves the control.
        if (gTooltip.shown) {
            HideTooltip(gTooltip);
            gTooltip.suppressed = true;
        }
        // Not yet: sliders (the part before this switch in the original).
        if (gHover != NULL) {
            switch (gHover[kCtrlType]) {
            case 0: case 0xD: case 0x13:   // buttons: pressed until released
                if (!(gHover[kCtrlFlags] & kPressed)) {
                    changed |= SetControlFlag(gHover, kPressed, true);
                    gCaptured = gHover;
                }
                break;
            case 1: {                      // check box: toggles at once
                GuiDialogCallback callback;

                changed |= SetControlFlag(gHover, kPressed, !(gHover[kCtrlFlags] & kPressed));
                callback = CallbackOf(gHover);
                if (callback)
                    callback(3, EventValue(gHover), keys);
                break;
            }
            case 2: case 3:                // radio buttons
                changed |= SelectRadio(gHover);
                break;
            case 0x11: {                   // repeat button: a click now, more after 300 ms
                GuiDialogCallback callback;

                if (!(gHover[kCtrlFlags] & kPressed))
                    changed |= SetControlFlag(gHover, kPressed, true);
                gRepeat = gHover;
                gRepeatTime = timeGetTime() + 300;
                callback = CallbackOf(gHover);
                if (callback)
                    callback(3, EventValue(gHover), keys);
                break;
            }
            case 7: case 8: case 0x12:
                S4Log("unported: GuiEngine2 press on control type %d", gHover[kCtrlType]);
                break;
            }
        }
        break;
    case 8: {
        if (!OnDialog(x, y) && gCaptured == NULL)
            break;
        used = true;
        gLastInput = timeGetTime();
        gCaptured = NULL;
        if (gRepeat != NULL) {
            changed |= SetControlFlag(gRepeat, kPressed, false);
            gRepeat = NULL;
        }
        if (gEditFocus != NULL && gEditFocus != gHover) {
            changed |= SetControlFlag(gEditFocus, kFocus, false);
            gEditFocus = NULL;
        }
        if (gHover != NULL && (gHover[kCtrlType] == 5 || gHover[kCtrlType] == 0x14) &&
            (signed char)gHover[kCtrlTextSlot] >= 0) {
            gEditFocus = gHover;
            FocusEditField(gHover, x);
            changed = true;
        }
        if (gHover != NULL && IsButton(gHover[kCtrlType]) && (gHover[kCtrlFlags] & kPressed)) {
            unsigned char *button = gHover;

            changed |= SetControlFlag(button, kPressed, false);
            GuiDialogCallback callback = CallbackOf(button);

            if (callback)
                callback(3, EventValue(button), keys);
        }
        changed |= TrackMouse(x, y);
        break;
    }
    // The timer (every 100 ms): a held repeat button clicks again once its
    // first 300 ms are over. The tooltip of the control under the mouse
    // comes 700 ms after the last mouse input (at once when the mouse left
    // a control with its box shown less than 400 ms ago); the dialog's
    // callback sets its text (event 8). It goes after 8 s.
    case 0x15: {
        if (gRepeat != NULL && timeGetTime() > gRepeatTime) {
            GuiDialogCallback callback = CallbackOf(gRepeat);

            if (callback)
                callback(3, EventValue(gRepeat), keys);
        }
        // The edit cursor blinks every fourth tick.
        if (--gBlinkTicks < 0) {
            gBlinkTicks = 3;
            if (gEditFocus != NULL)
                changed |= SetControlFlag(gEditFocus, kCursorOn, !(gEditFocus[kCtrlFlags] & kCursorOn));
        }
        // Not yet: the extended box's delayed hiding.
        if (gHover == NULL)
            break;
        DWORD now = timeGetTime();

        if (gLastInput + 700 < now || now < gTooltipLeft + 400) {
            if (!gTooltip.shown) {
                if (!gTooltip.suppressed) {
                    GuiDialogCallback callback = CallbackOf(gHover);

                    if (callback)
                        callback(8, EventValue(gHover), (short)CtrlField(gHover, 0x14));
                    ShowTooltip(gTooltip, x, y);
                    gTooltipTime = timeGetTime();
                }
                break;
            }
        } else if (!gTooltip.shown) {
            break;
        }
        if (timeGetTime() > gTooltipTime + 8000) {
            HideTooltip(gTooltip);
            gTooltip.suppressed = true;
        }
        break;
    }
    case 0xB:
        if (gEditFocus == NULL)
            return false;
        used = true;
        changed = EditKeyDown(event.flags);
        break;
    case 0xD:
        if (gEditFocus == NULL)
            return false;
        used = true;
        changed = EditChar((int)(event.flags & 0xFF));
        break;
    default:
        return false;
    }
    if (changed) {
        gRedraw = true;
        DrawDialogs(-1);
    }
    return used;
}

// 0x188075D0. Not yet: the shaded controls.
bool IGuiEngine::Init(IGfxEngine *gfx, CGfxManager *gfxManager, void *guiSet, int dialog,
                      GuiDialogCallback callback, int language)
{
    DWORD charset = 0;

    if (gfxManager == NULL || callback == NULL || guiSet == NULL)
        return false;
    gGfx = gfx;
    gRightToLeft = 0;
    InitBrightTables();                // a static initialiser in the DLL
    InitBarShades();
    gHover = gCaptured = NULL;
    // Charsets by language index; the CJK ones also scale the fonts by the
    // screen's DPI (not needed for German and English).
    switch (language) {
    case 5: case 0xB: case 0xD: charset = 0xEE; break;
    case 6: charset = 0x81; break;
    case 7: charset = 0x88; break;
    case 0xC: gRightToLeft = 1; charset = 0xB1; break;
    case 0x10: charset = 0xCC; break;
    case 0x12: charset = 0x80; break;
    }
    for (int i = 0; i < kFontTemplates; ++i) {
        if (gFont[i])
            DeleteObject(gFont[i]);
        gFont[i] = CreateFontA(kFontTemplate[i].height, kFontTemplate[i].width, 0, 0,
                               kFontTemplate[i].weight, 0, 0, 0, charset, 0, 0,
                               kFontTemplate[i].antialiased ? ANTIALIASED_QUALITY : 0, 0, "Arial");
        if (gFont[i] == NULL)
            BBSupportTracePrintF(0, "GUI ENGINE: Cannot create font!");
    }
    gGfxManager = gfxManager;
    memset(gOpenDialog, 0, sizeof(gOpenDialog));
    memset(gText, 0, sizeof(gText));
    memset(gTextUsed, 0, sizeof(gTextUsed));
    gGuiSet = (unsigned char *)guiSet;
    gRedraw = true;
    gIgnoredDialog = -1;
    OpenDialog(dialog, callback);
    return true;
}

// 0x188039F0: the status callback is asked about every control before
// and after the dialog callback's open event (event 0).
bool IGuiEngine::OpenDialog(int dialog, GuiDialogCallback callback)
{
    GFX_ENGINE_GUI_SURFACE_DESCRIPTION rect;
    unsigned char *data;
    int layer;

    if (!Ready() || callback == NULL || dialog >= (int)S4ReadLE32(gGuiSet + 4) || dialog < 0)
        return false;
    data = DialogData(dialog);
    layer = (int)Field(data, kLayer);
    if (layer >= kLayers || gOpenDialog[layer] != 0)
        return false;
    for (unsigned int i = 0; i < Field(data, kControls); ++i) {
        unsigned char *control = Control(data, (int)i);

        control[kCtrlFlags] &= ~kPressed & 0xFF;
        // An edit field keeps a text slot while the dialog is open.
        if ((control[kCtrlType] == 5 || control[kCtrlType] == 0x14) &&
            (signed char)control[kCtrlTextSlot] < 0) {
            if (!SetText(dialog, (int)CtrlField(control, kCtrlId), ""))
                return false;
            gText[(signed char)control[kCtrlTextSlot]][0] = 0;
        }
        if (gStatus != NULL && dialog != gIgnoredDialog)
            AskStatus(dialog, control, (control[kCtrlFlags] & kDisabled) == 0, 3);
    }
    rect.left = (int)Field(data, kX);
    rect.top = (int)Field(data, kY);
    rect.right = rect.left + (int)Field(data, kWidth);
    rect.bottom = rect.top + (int)Field(data, kHeight);
    rect.keyed = true;                 // +0x10, always set
    gGfx->CreateGuiSurface(layer, &rect);
    gGfx->SetVisibilityOfGuiSurface(layer, true);
    gOpenDialog[layer] = dialog + 1;
    gCallback[layer] = callback;
    callback(0, 0, 0);
    for (unsigned int i = 0; i < Field(data, kControls); ++i) {
        unsigned char *control = Control(data, (int)i);

        if (gStatus != NULL && dialog != gIgnoredDialog)
            AskStatus(dialog, control, (control[kCtrlFlags] & kDisabled) == 0, 1);
    }
    DrawDialogs(layer);
    return true;
}

// 0x18807850
bool IGuiEngine::RenderGui()
{
    DrawDialogs(-1);
    return true;
}

// 0x188026C0: copies text into the control's text slot (taking a free one
// of the 80 if it has none); an empty text frees the slot.
bool IGuiEngine::SetText(int dialog, int id, const char *text)
{
    unsigned char *control;
    size_t length;
    int slot;

    if (text == NULL || (control = FindControl(dialog, id)) == NULL)
        return false;
    length = strlen(text);
    // Type 0x15 keeps the caller's text itself (+0x10; no copy).
    if (control[kCtrlType] == 0x15) {
        const char *pointer = length != 0 ? text : NULL;

        memcpy(control + kCtrlTextPointer, &pointer, sizeof(pointer));
        control[kCtrlRedraw] = 1;
        gRedraw = true;
        return true;
    }
    bool editField = control[kCtrlType] == 5 || control[kCtrlType] == 0x14;

    slot = (signed char)control[kCtrlTextSlot];
    if (slot < 0) {
        for (int i = 0; i < kTextSlots; ++i)
            if (!gTextUsed[i]) {
                control[kCtrlTextSlot] = (unsigned char)i;
                gTextUsed[i] = true;
                break;
            }
        slot = (signed char)control[kCtrlTextSlot];
        if (slot < 0)
            return false;
        if (length == 0) {
            gText[slot][0] = 0;
            if (!editField) {
                gTextUsed[slot] = false;
                control[kCtrlTextSlot] = 0xFF;
            }
            return true;
        }
    }
    if (strcmp(text, gText[slot]) == 0)
        return true;
    if (length == 0) {
        gText[slot][0] = 0;
        if (!editField) {
            gTextUsed[slot] = false;
            control[kCtrlTextSlot] = 0xFF;
        }
        gRedraw = true;
        control[kCtrlRedraw] = 1;
        return true;
    }
    if (length > 299)
        length = 299;
    strncpy(gText[slot], text, length);
    gText[slot][length] = 0;
    gRedraw = true;
    control[kCtrlRedraw] = 1;
    return true;
}

// 0x188028E0
const char *IGuiEngine::GetText(int dialog, int id)
{
    unsigned char *control = FindControl(dialog, id);

    if (control == NULL || (signed char)control[kCtrlTextSlot] < 0)
        return NULL;
    return gText[(signed char)control[kCtrlTextSlot]];
}

// 0x18802C80
bool IGuiEngine::SetControlVisibility(int dialog, int id, bool visible)
{
    unsigned char *control = FindControl(dialog, id);

    if (control == NULL)
        return false;
    return SetControlFlag(control, kHidden, !visible);
}

// 0x188031E0. Not yet: the scroll bars (types 7, 8: the thumb's place
// from the control before, which must be type 0x10; and not while one is
// dragged, 0x18811B10).
bool IGuiEngine::SetSliderPosition(int dialog, int id, int position)
{
    unsigned char *control = FindControl(dialog, id);

    if (control == NULL || position < 0 || position > 100)
        return false;
    control[kCtrlFlags] &= ~kPressed;
    if ((signed char)control[kCtrlTextY] == position)
        return true;
    control[kCtrlTextY] = (unsigned char)position;
    gRedraw = true;
    control[kCtrlRedraw] = 1;
    if (control[kCtrlType] == 7 || control[kCtrlType] == 8)
        S4Log("unported: GuiEngine2 scroll bar position (0x188031E0)");
    return true;
}

// 0x18802D80: the control's normal and pressed image.
bool IGuiEngine::SetImages(int dialog, int id, int image, int pressedImage)
{
    unsigned char *control = FindControl(dialog, id);

    if (control == NULL)
        return false;
    if ((int)CtrlField(control, kCtrlImage) == image && (int)CtrlField(control, kCtrlImage2) == pressedImage)
        return true;
    S4WriteLE16(control + kCtrlImage, (unsigned short)image);
    S4WriteLE16(control + kCtrlImage2, (unsigned short)pressedImage);
    gRedraw = true;
    control[kCtrlRedraw] = 1;
    return true;
}

// 0x18802B30: the control's tooltip texts (+0x14, +0x16); a negative id
// keeps one.
bool IGuiEngine::SetTooltipID(int dialog, int id, int tooltip, int tooltip2)
{
    unsigned char *control = FindControl(dialog, id);

    if (control == NULL)
        return false;
    if (tooltip >= 0)
        S4WriteLE16(control + 0x14, (unsigned short)tooltip);
    if (tooltip2 >= 0)
        S4WriteLE16(control + 0x16, (unsigned short)tooltip2);
    return true;
}

// 0x18802D00: the control shows a user logo (marked 0xF6 at +0x1E) with
// the given image.
bool IGuiEngine::SetUserLogoImage(int dialog, int id, int image)
{
    unsigned char *control = FindControl(dialog, id);

    if (control == NULL)
        return false;
    control[kCtrlTextY] = 0xF6;
    S4WriteLE16(control + kCtrlImage, (unsigned short)image);
    gRedraw = true;
    control[kCtrlRedraw] = 1;
    return true;
}

// 0x18807860: the dialog's layer is hidden, its texts freed, and the
// engine forgets any control of that layer it was tracking.
bool IGuiEngine::CloseDialog(int dialog)
{
    unsigned char *data;
    int layer, slot;

    if (!Ready() || dialog >= (int)S4ReadLE32(gGuiSet + 4) || dialog < 0)
        return false;
    for (slot = 0; slot < kLayers; ++slot)
        if (gOpenDialog[slot] == dialog + 1)
            break;
    if (slot == kLayers)
        return false;
    data = DialogData(dialog);
    layer = (int)Field(data, kLayer);
    gGfx->SetVisibilityOfGuiSurface(layer, false);
    for (unsigned int i = 0; i < Field(data, kControls); ++i) {
        unsigned char *control = Control(data, (int)i);
        int text = (signed char)control[kCtrlTextSlot];

        if (text >= 0) {
            gText[text][0] = 0;
            gTextUsed[text] = false;
        }
        control[kCtrlTextSlot] = 0xFF;
    }
    // The tracked controls (edit focus 0x18811B14, 0x18811B18, hover,
    // captured) are dropped when they are on this layer.
    if (gHover != NULL && (int)Field(DialogData(gHover[kCtrlDialog]), kLayer) == layer)
        gHover = NULL;
    if (gCaptured != NULL && (int)Field(DialogData(gCaptured[kCtrlDialog]), kLayer) == layer)
        gCaptured = NULL;
    if (gRepeat != NULL && (int)Field(DialogData(gRepeat[kCtrlDialog]), kLayer) == layer)
        gRepeat = NULL;
    if (gEditFocus != NULL && (int)Field(DialogData(gEditFocus[kCtrlDialog]), kLayer) == layer)
        gEditFocus = NULL;
    // Not yet: the extended tooltip is hidden when it shows this layer's
    // control (0x18807F20); the normal one stays until the next click.
    gOpenDialog[layer] = 0;
    gCallback[layer] = NULL;
    return true;
}

// 0x188033A0: a control is chosen or released as if clicked (radio
// buttons, check boxes, buttons, edit fields).
bool IGuiEngine::SelectControl(int dialog, int id, bool select)
{
    unsigned char *control = FindControl(dialog, id);

    if (control == NULL)
        return false;
    bool pressed = (control[kCtrlFlags] & kPressed) != 0;

    if (pressed == select)
        return true;
    switch (control[kCtrlType]) {
    case 2:
        if (select)
            SelectRadio(control);
        break;
    case 3:
        SelectRadio(control);
        break;
    case 1:
        SetControlFlag(control, kPressed, select);
        break;
    case 0: case 0xD:
        if (select) {
            GuiDialogCallback callback = CallbackOf(control);

            if (callback)
                callback(3, EventValue(control), 0);
        }
        break;
    case 5: case 0x14:
        if (select && (signed char)control[kCtrlTextSlot] >= 0) {
            gEditFocus = control;
            FocusEditField(control, 0xF00000);
        }
        break;
    }
    return true;
}

// 0x188034F0: every pressed control of the control's group is released.
bool IGuiEngine::ResetRadioGroup(int dialog, int id)
{
    unsigned char *control = FindControl(dialog, id);

    if (control == NULL)
        return false;
    unsigned char *data = DialogData(control[kCtrlDialog]);

    for (int i = 0; i < (int)Field(data, kControls); ++i) {
        unsigned char *other = Control(data, i);

        if ((other[kCtrlFlags] & kPressed) && other[kCtrlGroup] == control[kCtrlGroup])
            SetControlFlag(other, kPressed, false);
    }
    return true;
}

// 0x18802970: the normal tooltip's text, for the dialog callbacks'
// event 8.
bool IGuiEngine::SetTooltip(const char *text)
{
    if (!Ready() || text == NULL)
        return false;
    SetTooltipText(gTooltip, text);
    return true;
}

// 0x18802A40: the extended tooltip's text (event 9).
bool IGuiEngine::SetTooltipExt(const char *text)
{
    if (!Ready() || text == NULL)
        return false;
    SetTooltipText(gTooltipExt, text);
    return true;
}

// 0x18802BC0: a disabled control is drawn grey and takes no input. Not
// yet: the game's status callback (SetCtrlStatusCallback) asked first.
bool IGuiEngine::EnableControl(int dialog, int id, bool enable)
{
    unsigned char *control = FindControl(dialog, id);

    if (control == NULL)
        return false;
    if (gStatus != NULL)
        enable = gStatus(dialog, id, control[kCtrlType], enable, 8);
    return SetControlFlag(control, kDisabled, !enable);
}

// 0x18807460
void IGuiEngine::SetCtrlStatusCallback(GuiCtrlStatusCallback callback)
{
    gStatus = callback;
}

// 0x18803920: the dialog the status callback is not asked about while
// it opens (false: none).
void IGuiEngine::SetDlgToIgnore(int dialog, bool ignore)
{
    gIgnoredDialog = ignore ? dialog : -1;
}

// 0x18807450 / 0x18807470: lays the open dialogs out again and asks the
// status callback about every control. Port: only the status part, the
// sizes stay (-1); the DLL makes the dialogs' surfaces again and tells
// each dialog's callback (event 0xB).
void IGuiEngine::Resize(int width, int height, int bits, int flags)
{
    if (!Ready())
        return;
    if (width != -1 || height != -1 || bits != -1)
        S4Log("unported: GuiEngine2 Resize to %d x %d x %d", width, height, bits);
    for (int layer = 0; layer < kLayers; ++layer) {
        if (gOpenDialog[layer] == 0)
            continue;
        int dialog = gOpenDialog[layer] - 1;
        unsigned char *data = DialogData(dialog);

        if (gStatus != NULL)
            for (unsigned int i = 0; i < Field(data, kControls); ++i) {
                unsigned char *control = Control(data, (int)i);

                AskStatus(dialog, control, (control[kCtrlFlags] & kDisabled) == 0, 4);
            }
        DrawDialogs(layer);
        if (gCallback[layer] != NULL)
            gCallback[layer](0xB, 0, 0);
    }
}

// 0x188029B0
bool IGuiEngine::SetFontTemplate(int dialog, int id, int font)
{
    unsigned char *control = FindControl(dialog, id);

    if (control == NULL || font >= kFontTemplates)
        return false;
    if (control[kCtrlFont] == font)
        return true;
    control[kCtrlFont] = (unsigned char)font;
    gRedraw = true;
    control[kCtrlRedraw] = 1;
    return true;
}

// 0x18803870
bool IGuiEngine::SetEditProperties(int dialog, int id, unsigned char maxLength, unsigned char flags)
{
    unsigned char *control = FindControl(dialog, id);

    if (control == NULL || (control[kCtrlType] != 5 && control[kCtrlType] != 0x14))
        return false;
    control[kCtrlEditMax] = maxLength < 0x73 ? maxLength : 0x73;
    control[kCtrlEditFlags] = flags;
    return true;
}

// 0x188079D0
void IGuiEngine::EnableEventInput(bool enable)
{
    gInputDisabled = !enable;
}

namespace {

// The dialog background under an owner-drawn control, written into the
// dialog's surface (LockOwnerImage, EraseOwnerImage).
bool RestoreOwnerBackground(unsigned char *dialog, unsigned char *control, unsigned short *pixels,
                            unsigned int pitch)
{
    SGfxGuiImage image;
    unsigned short palette[256];

    gGfxManager->GetGuiImage(&image, Field(dialog, kBackground));
    if (image.image == NULL || image.palette == NULL)
        return false;
    NativePalette(image.palette, palette);
    GuiBlitPalettized(image.image + 12, (int)Field(dialog, kWidth), (int)CtrlField(control, kCtrlX),
                      (int)CtrlField(control, kCtrlY), (int)CtrlField(control, kCtrlWidth),
                      (int)CtrlField(control, kCtrlHeight), pixels, (int)pitch,
                      (int)CtrlField(control, kCtrlX), (int)CtrlField(control, kCtrlY), palette);
    return true;
}

}  // namespace

// 0x18802E20
bool IGuiEngine::LockOwnerImage(int dialog, int id, RECT &rect, unsigned short *&pixels,
                                unsigned int &pitch)
{
    unsigned char *control;

    pixels = NULL;
    pitch = 0;
    rect.left = rect.top = rect.right = rect.bottom = 0;
    if ((control = FindControl(dialog, id)) == NULL || control[kCtrlType] != 9 || gLockedLayer >= 0)
        return false;
    unsigned char *data = DialogData(dialog);
    SGfxGuiImage image;

    gGfxManager->GetGuiImage(&image, Field(data, kBackground));
    if (image.image == NULL || image.palette == NULL) {
        BBSupportTracePrintF(0, "GUI ENGINE: Can't get source data!");
        return false;
    }
    if ((pixels = gGfx->BeginWriteToSurface((int)Field(data, kLayer), pitch)) == NULL)
        return false;
    gLockedLayer = (int)Field(data, kLayer);
    RestoreOwnerBackground(data, control, pixels, pitch);
    pixels += (pitch / 2) * CtrlField(control, kCtrlY) + CtrlField(control, kCtrlX);
    return true;
}

// 0x18802FD0
bool IGuiEngine::UnlockOwnerImage(int dialog, int id)
{
    unsigned char *control = FindControl(dialog, id);

    if (control == NULL || control[kCtrlType] != 9 || gLockedLayer < 0)
        return false;
    gLockedLayer = -1;
    gGfx->EndWriteToSurface((int)Field(DialogData(dialog), kLayer));
    return true;
}

// 0x18803070
bool IGuiEngine::EraseOwnerImage(int dialog, int id)
{
    unsigned char *control = FindControl(dialog, id);
    unsigned short *pixels;
    unsigned int pitch;

    if (control == NULL || control[kCtrlType] != 9 || gLockedLayer >= 0)
        return false;
    unsigned char *data = DialogData(dialog);

    if ((pixels = gGfx->BeginWriteToSurface((int)Field(data, kLayer), pitch)) == NULL)
        return false;
    bool done = RestoreOwnerBackground(data, control, pixels, pitch);

    gGfx->EndWriteToSurface((int)Field(data, kLayer));
    if (!done)
        BBSupportTracePrintF(0, "GUI ENGINE: Can't get source data!");
    return done;
}

// 0x188035B0: the dialog's rectangle in the GUI set (right and bottom
// inclusive).
bool IGuiEngine::GetDialogRect(int dialog, SGuiRect &rect)
{
    if (!Ready() || dialog >= (int)S4ReadLE32(gGuiSet + 4) || dialog < 0)
        return false;
    const unsigned char *data = DialogData(dialog);

    rect.left = (int)Field(data, kX);
    rect.top = (int)Field(data, kY);
    rect.right = (int)Field(data, kWidth) - 1 + rect.left;
    rect.bottom = (int)Field(data, kHeight) - 1 + rect.top;
    return true;
}

// 0x188036B0
bool IGuiEngine::MoveDialog(int dialog, int x, int y)
{
    if (!Ready() || dialog >= (int)S4ReadLE32(gGuiSet + 4) || dialog < 0)
        return false;
    unsigned char *data = DialogData(dialog);

    S4WriteLE16(data + kX * 2, (unsigned short)x);
    S4WriteLE16(data + kY * 2, (unsigned short)y);
    return gGfx->SetGuiSurfacePosition((int)Field(data, kLayer), x, y);
}

namespace {

// 0x18807F80: the size of count characters (all with -1) of a text from
// character skip on, in a font template.
bool MeasureText(unsigned int font, const char *text, SIZE &size, int skip, int count)
{
    HDC dc = CreateCompatibleDC(NULL);
    int length;
    HGDIOBJ previous;

    if (dc == NULL) {
        BBSupportTracePrintF(0, "GUI ENGINE: No DC available!");
        return false;
    }
    if (skip != 0)
        text += strlen(text) < (size_t)skip ? strlen(text) : (size_t)skip;
    length = (int)strlen(text);
    if (count >= 0 && count < length)
        length = count;
    previous = SelectObject(dc, gFont[font]);
    GetTextExtentPoint32A(dc, text, length, &size);
    SelectObject(dc, previous);
    DeleteDC(dc);
    return true;
}

}  // namespace

// 0x18803710: the text measured with 1, 2, ... characters until it is
// wider than the control less 4 (at most 250 tries).
int IGuiEngine::GetWrapPosition(int dialog, int id)
{
    unsigned char *control = FindControl(dialog, id);
    int slot, count = 0;
    SIZE size;

    if (control == NULL || (slot = (signed char)control[kCtrlTextSlot]) < 0 || gText[slot][0] == 0)
        return -1;
    int limit = (int)CtrlField(control, kCtrlWidth) - 4;

    if (!MeasureText(control[kCtrlFont], gText[slot], size, 0, -1) || size.cx <= limit)
        return -1;
    MeasureText(control[kCtrlFont], gText[slot], size, 0, 0);
    int tries = 0xFB;

    while (size.cx <= limit) {
        if (--tries < 0)
            return -1;
        ++count;
        MeasureText(control[kCtrlFont], gText[slot], size, 0, count);
    }
    return tries > 0 ? count - 1 : -1;
}
