// CExtraCD (ExtraCD.cpp, name inferred from RTTI) and its four products
// CMissionCD, CAddOn, CMissionCD2, CMissionCD3: whether a Mission CD or
// the add-on is available, which changes the main menu's buttons. The
// game object is reconstructed as far as the front end asks it.
#ifndef S4MAIN_EXTRACD_H
#define S4MAIN_EXTRACD_H

#include "GuiEngine2/GuiEngine.h"

class CExtraCD {
public:
    CExtraCD(const char *const *files, const char *registryName);  // 0x004E3E70
    // vtable +0x08 (0x004E43D0): checked once, then cached.
    bool IsAvailable();
    // vtable +0x0C (0x004E4480, the Mission CD's): the Mission CD start
    // screens' GUI set (Menu\GuiSetMDStartscreens.dat, set 0x12, loaded
    // once) in a new GUI engine; dialog is opened and closed again.
    void OpenStartScreens(int dialog, GuiDialogCallback callback);
    // vtable +0x10 (0x004E43F0): back to the start screens (set 0).
    void CloseStartScreens(int dialog, GuiDialogCallback callback);

private:
    // vtable +0x14 (0x004E4430, 0x004E44D0, 0x004E4550, 0x004E45F0).
    bool Check();

    unsigned char *m_pGuiSet;          // +0x04 (CMissionCD)
    const char *const *m_pFiles;
    const char *m_pRegistryName;
    bool m_bChecked;               // +0x08
    bool m_bAvailable;             // +0x09
};

// 0x004E3C70, 0x004E3CF0, 0x004E3D70, 0x004E3DF0 (globals 0x007B8B4C-58).
extern CExtraCD *g_pMissionCD, *g_pAddOn, *g_pMissionCD2, *g_pMissionCD3;
void CreateExtraCDs();

#endif
