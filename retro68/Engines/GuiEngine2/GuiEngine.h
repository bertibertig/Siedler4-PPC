// GuiEngine2.dll (interface version 0x78): the front end's dialogs, read
// from a GUI set (game.lib Menu\GUISet*.DAT) and drawn into GfxEngine GUI
// surfaces. Reconstructed so far: Init, OpenDialog, RenderGui, the dialog
// background, image buttons and static images (RLE), texts through GDI,
// the control APIs the main menu uses, the mouse input and the tooltip.
// Sliders, edit fields, list boxes and the extended tooltip follow with
// the screens that need them.
//
// GUI set (little-endian): u32 ?, u32 dialog count, u32 ?, u32 size, then
// one u32 offset per dialog from +0x10. A dialog: u16 layer, x, y, width,
// height, background image, control count, flags; then 0x24 bytes per
// control.
#ifndef GUIENGINE_H
#define GUIENGINE_H

#include "win32.h"
#include "EventEngine/EventEngine.h"

class IGfxEngine;
class CGfxManager;

bool GuiEngine2_EventProc(SEventStruct &event);

// The game's callback per dialog (control id, event, value).
typedef bool (*GuiDialogCallback)(int, int, int);

// The game's say on a control (dialog, control id, control type, enabled
// as the GUI has it, reason); false greys it out (SetCtrlStatusCallback).
typedef bool (*GuiCtrlStatusCallback)(int, int, int, bool, int);

struct SGuiRect {
    int left, top, right, bottom;
};

class IGuiEngine {
public:
    // 0x188075D0: guiSet stays the caller's (the engine writes control
    // state into it); dialog is opened at once.
    bool Init(IGfxEngine *gfx, CGfxManager *gfxManager, void *guiSet, int dialog,
              GuiDialogCallback callback, int language);
    bool OpenDialog(int dialog, GuiDialogCallback callback);  // 0x188039F0
    bool CloseDialog(int dialog);                              // 0x18807860
    // 0x188035B0: the dialog's rectangle (right and bottom inclusive).
    bool GetDialogRect(int dialog, SGuiRect &rect);
    // 0x188036B0: the dialog's place (in the GUI set) and its layer's.
    bool MoveDialog(int dialog, int x, int y);
    // 0x18803710: how many characters of the control's text fit into its
    // width less 4 pixels; -1 when all fit (or the control has no text).
    int GetWrapPosition(int dialog, int id);
    bool RenderGui();                                          // 0x18807850
    bool SetText(int dialog, int id, const char *text);        // 0x188026C0
    const char *GetText(int dialog, int id);                   // 0x188028E0
    bool SetControlVisibility(int dialog, int id, bool visible);  // 0x18802C80
    bool SetImages(int dialog, int id, int image, int pressedImage);  // 0x18802D80
    // 0x188031E0: a slider's or bar's position 0-100 (+0x1E).
    bool SetSliderPosition(int dialog, int id, int position);
    bool SetTooltipID(int dialog, int id, int tooltip, int tooltip2);  // 0x18802B30
    bool SetUserLogoImage(int dialog, int id, int image);     // 0x18802D00
    bool EnableControl(int dialog, int id, bool enable);       // 0x18802BC0
    void SetCtrlStatusCallback(GuiCtrlStatusCallback callback);  // 0x18807460
    void SetDlgToIgnore(int dialog, bool ignore);              // 0x18803920
    // 0x18807450: -1 keeps a size; asks the status callback again.
    void Resize(int width, int height, int bits, int flags);
    bool SelectControl(int dialog, int id, bool select);       // 0x188033A0
    bool ResetRadioGroup(int dialog, int id);                  // 0x188034F0
    bool SetTooltip(const char *text);                         // 0x18802970
    bool SetTooltipExt(const char *text);                      // 0x18802A40
    bool SetFontTemplate(int dialog, int id, int font);        // 0x188029B0
    // 0x18803870: an edit field's maximum length (at most 0x73) and flags
    // (0x80: shown as asterisks).
    bool SetEditProperties(int dialog, int id, unsigned char maxLength, unsigned char flags);
    // 0x188079D0: while disabled only the timer event reaches the engine.
    void EnableEventInput(bool enable);
    // An owner-drawn control (type 9): Lock restores the dialog background
    // under it and returns its top left pixel in the dialog's surface (one
    // at a time); Unlock ends the write; Erase restores the background.
    bool LockOwnerImage(int dialog, int id, RECT &rect, unsigned short *&pixels,
                        unsigned int &pitch);                  // 0x18802E20
    bool UnlockOwnerImage(int dialog, int id);                 // 0x18802FD0
    bool EraseOwnerImage(int dialog, int id);                  // 0x18803070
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
