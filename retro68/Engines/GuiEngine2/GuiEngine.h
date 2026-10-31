// GuiEngine2.dll (interface version 0x78): the front end's dialogs, read
// from a GUI set (game.lib Menu\GUISet*.DAT) and drawn into GfxEngine GUI
// surfaces. Reconstructed so far: Init, OpenDialog, RenderGui, the dialog
// background, image buttons and static images (RLE), texts through GDI,
// and the control APIs the main menu uses. Input, sliders, edit fields,
// list boxes and tooltips follow with the screens that need them.
//
// GUI set (little-endian): u32 ?, u32 dialog count, u32 ?, u32 size, then
// one u32 offset per dialog from +0x10. A dialog: u16 layer, x, y, width,
// height, background image, control count, flags; then 0x24 bytes per
// control.
#ifndef GUIENGINE_H
#define GUIENGINE_H

class IGfxEngine;
class CGfxManager;

// EventEngine's event (the part GuiEngine2 reads): type (5 mouse move,
// 7/8 left button down/up, ...), key flags (4 shift, 8 control), the
// mouse position x | y << 16 in screen coordinates.
struct SEventStruct {
    int type;
    int flags;
    unsigned int position;
};

bool GuiEngine2_EventProc(SEventStruct &event);

// The game's callback per dialog (control id, event, value).
typedef bool (*GuiDialogCallback)(int, int, int);

class IGuiEngine {
public:
    // 0x188075D0: guiSet stays the caller's (the engine writes control
    // state into it); dialog is opened at once.
    bool Init(IGfxEngine *gfx, CGfxManager *gfxManager, void *guiSet, int dialog,
              GuiDialogCallback callback, int language);
    bool OpenDialog(int dialog, GuiDialogCallback callback);  // 0x188039F0
    bool RenderGui();                                          // 0x18807850
    bool SetText(int dialog, int id, const char *text);        // 0x188026C0
    const char *GetText(int dialog, int id);                   // 0x188028E0
    bool SetControlVisibility(int dialog, int id, bool visible);  // 0x18802C80
    bool SetImages(int dialog, int id, int image, int pressedImage);  // 0x18802D80
};

unsigned int GetGuiInterfaceVersion();                         // 0x78

// 0x18802150: copies a width x height block of 8-bit pixels through a
// 16-bit palette; pitches in bytes.
void GuiBlitPalettized(const unsigned char *source, int sourcePitch, int sourceX, int sourceY,
                       int width, int height, unsigned short *target, int targetPitch,
                       int targetX, int targetY, const unsigned short *palette);

// 0x18801670: a run-length coded 8-bit image (width pixels per row)
// through a 16-bit palette.
void GuiBlitRle(const unsigned short *palette, const unsigned char *source, unsigned short *target,
                int targetPitch, int width);

#endif
