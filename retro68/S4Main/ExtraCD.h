// CExtraCD (ExtraCD.cpp, name inferred from RTTI) and its four products
// CMissionCD, CAddOn, CMissionCD2, CMissionCD3: whether a Mission CD or
// the add-on is available, which changes the main menu's buttons. The
// game object is reconstructed as far as the front end asks it.
#ifndef S4MAIN_EXTRACD_H
#define S4MAIN_EXTRACD_H

class CExtraCD {
public:
    CExtraCD(const char *const *files, const char *registryName);  // 0x004E3E70
    // vtable +0x08 (0x004E43D0): checked once, then cached.
    bool IsAvailable();

private:
    // vtable +0x14 (0x004E4430, 0x004E44D0, 0x004E4550, 0x004E45F0).
    bool Check();

    const char *const *m_pFiles;
    const char *m_pRegistryName;
    bool m_bChecked;               // +0x08
    bool m_bAvailable;             // +0x09
};

// 0x004E3C70, 0x004E3CF0, 0x004E3D70, 0x004E3DF0 (globals 0x007B8B4C-58).
extern CExtraCD *g_pMissionCD, *g_pAddOn, *g_pMissionCD2, *g_pMissionCD3;
void CreateExtraCDs();

#endif
