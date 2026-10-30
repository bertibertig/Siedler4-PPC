// GuiEngine2.dll, reconstructed in part (see GuiEngine.h). The engine is a
// set of globals behind an empty IGuiEngine object; their original
// addresses are in the comments.
//
// Port note: the image palettes come from the files as they are
// (little-endian); the background path converts the 256 colours to the
// Mac's byte order before the blit instead of reading them swapped per
// pixel.

#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "GuiEngine2/GuiEngine.h"
#include "GfxEngine/GfxEngine.h"
#include "GfxManager.h"
#include "BB_Support/BBSupport.h"

namespace {

enum { kLayers = 14 };

const unsigned char *gGuiSet;          // 0x18811B08
IGfxEngine *gGfx;                      // 0x18811BC8
CGfxManager *gGfxManager;              // 0x18811BCC
int gOpenDialog[kLayers];              // 0x18811AC4: dialog + 1 per layer, 0 = free
GuiDialogCallback gCallback[kLayers];  // 0x18811588
bool gRedrawAll;                       // 0x18811BC4
bool gInInit;                          // 0x18811B28

// Dialog header fields (u16 each).
enum { kLayer, kX, kY, kWidth, kHeight, kBackground, kControls, kFlags };

unsigned int Field(const unsigned char *dialog, int index)
{
    return S4ReadLE16(dialog + index * 2);
}

const unsigned char *DialogData(int dialog)
{
    return gGuiSet + S4ReadLE32(gGuiSet + 0x10 + dialog * 4);
}

// 0x18803C70 for one layer: the black surface, the background image,
// then the controls (m2.2). layer -1 (RenderGui) redraws changed controls
// only, of which there are none yet.
void DrawDialogs(int layer)
{
    static bool controlsLogged;

    if ((layer == -1 && !gRedrawAll) || gGuiSet == NULL || gGfx == NULL || gGfxManager == NULL)
        return;
    for (int slot = 0; slot < kLayers; ++slot) {
        if (gOpenDialog[slot] == 0 || slot != layer)
            continue;
        const unsigned char *dialog = DialogData(gOpenDialog[slot] - 1);
        unsigned int surfaceLayer = Field(dialog, kLayer);
        unsigned int pitch = 0;
        unsigned short *pixels;

        gGfx->SolidColorFillGuiSurface((int)surfaceLayer, 0, 0, 0);
        if (Field(dialog, kFlags) & 2) {
            S4Log("unported: GuiEngine2 0x188023D0 (dialog without background image)");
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
            pixels = gGfx->BeginWriteToSurface((int)surfaceLayer, pitch);
            if (pixels == NULL)
                return;
            for (int i = 0; i < 256; ++i)
                palette[i] = S4ReadLE16(image.palette + i * 2);
            // Flag 1: the first two colours become 0x001F.
            if (Field(dialog, kFlags) & 1)
                palette[0] = palette[1] = 0x1F;
            GuiBlitPalettized(image.image + 12, (int)width, 0, 0, (int)width, (int)height, pixels,
                              (int)pitch, 0, 0, palette);
            if (!controlsLogged) {
                S4Log("unported: GuiEngine2 0x188040E0 (dialog controls, m2.2)");
                controlsLogged = true;
            }
            gGfx->EndWriteToSurface((int)surfaceLayer);
        }
    }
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

// 0x188075D0. Not yet: the 38 Arial fonts (GDI, by language charset) and
// the shade tables (0x188072D0), with the controls in m2.2.
bool IGuiEngine::Init(IGfxEngine *gfx, CGfxManager *gfxManager, void *guiSet, int dialog,
                      GuiDialogCallback callback, int language)
{
    if (gfxManager == NULL || callback == NULL || guiSet == NULL)
        return false;
    gInInit = true;
    gGfx = gfx;
    S4Log("unported: GuiEngine2 fonts and shade tables (language %d)", language);
    gGfxManager = gfxManager;
    memset(gOpenDialog, 0, sizeof(gOpenDialog));
    gGuiSet = (const unsigned char *)guiSet;
    gRedrawAll = true;
    OpenDialog(dialog, callback);
    gInInit = false;
    return true;
}

// 0x188039F0. Not yet: the controls' texts and the game's status callback
// per control (m2.2).
bool IGuiEngine::OpenDialog(int dialog, GuiDialogCallback callback)
{
    GFX_ENGINE_GUI_SURFACE_DESCRIPTION rect;
    const unsigned char *data;
    int layer;

    if (gGuiSet == NULL || gGfx == NULL || gGfxManager == NULL || callback == NULL ||
        dialog >= (int)S4ReadLE32(gGuiSet + 4) || dialog < 0)
        return false;
    data = DialogData(dialog);
    layer = (int)Field(data, kLayer);
    if (layer >= kLayers || gOpenDialog[layer] != 0)
        return false;
    rect.left = (int)Field(data, kX);
    rect.top = (int)Field(data, kY);
    rect.right = rect.left + (int)Field(data, kWidth);
    rect.bottom = rect.top + (int)Field(data, kHeight);
    gGfx->CreateGuiSurface(layer, &rect);
    gGfx->SetVisibilityOfGuiSurface(layer, true);
    gOpenDialog[layer] = dialog + 1;
    gCallback[layer] = callback;
    callback(0, 0, 0);
    DrawDialogs(layer);
    return true;
}

// 0x18807850
bool IGuiEngine::RenderGui()
{
    DrawDialogs(-1);
    return true;
}
