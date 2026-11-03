// S4_Main.exe: CExtraCD and its products, reconstructed in part (see
// ExtraCD.h). A product counts when all its files are there and the
// installer's registry key SOFTWARE\BlueByte\Settlers4\ExtraN exists. The
// GOG copy writes no such keys (s4ref shows the plain main menu), and the
// port's registry is empty, so no product counts on the Mac either.
//
// Open: the file test 0x004E3F60 (assumed: the file exists on disk or in
// an archive) and the registry object behind 0x0065D728 (assumed: the key
// opens).

#include <stdio.h>

#include "win32.h"
#include "S4Main.h"
#include "ExtraCD.h"
#include "GfxManager.h"
#include "BaseLib/FileEx.h"
#include "BaseLib/LibManager.h"
#include "GfxEngine/GfxEngine.h"

CExtraCD *g_pMissionCD, *g_pAddOn, *g_pMissionCD2, *g_pMissionCD3;

namespace {

// 0x00654650, 0x00654668, 0x006546AC, 0x006546D4
const char *const kMissionCDFiles[] = {
    "Gfx\\18.gfx", "Gfx\\18.gil", "Gfx\\18.pa5", "Gfx\\18.pa6", "Gfx\\18.pil", NULL};
const char *const kAddOnFiles[] = {
    "Gfx\\18.gfx", "Gfx\\18.gil", "Gfx\\18.pa5", "Gfx\\18.pa6", "Gfx\\18.pil", "Gfx\\28.gfx",
    "Gfx\\28.gil", "Gfx\\28.pa5", "Gfx\\28.pa6", "Gfx\\28.pil", "Gfx\\14.gfx", "Gfx\\24.gfx",
    "Gfx\\34.gfx", "Gfx\\39.gfx", "Gfx\\36.gfx", "Gfx\\37.gfx", NULL};
const char *const kMissionCD2Files[] = {
    "Gfx\\40.gfx", "Gfx\\40.gil", "Gfx\\40.pa5", "Gfx\\40.pa6", "Gfx\\40.pil", "Gfx\\41.gh5",
    "Gfx\\41.gh6", "Gfx\\41.gl5", "Gfx\\41.gl6", NULL};

// 0x004E3F60 (assumed, see above)
bool FileThere(const char *path)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);

    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
        return true;
    }
    return LibFind(path) != NULL;
}

// 0x004E4150
bool AllFilesThere(const char *const *files)
{
    if (files == NULL)
        return false;
    for (; *files; ++files)
        if (!FileThere(*files))
            return false;
    return true;
}

int gGuiSet = -1;                      // 0x00A30E54's set (-1 until a switch)

// 0x00572550: a new GUI engine on another GUI set; its Gfx file (the set
// number) replaces the old set's.
bool SwitchGuiSet(int set, unsigned char *data, int dialog, GuiDialogCallback callback)
{
    if (g_pGfxManager == NULL || g_pGfxEngine == NULL)
        return false;
    if (g_pGuiEngine != NULL) {
        delete g_pGuiEngine;
        g_pGuiEngine = NULL;
        if (gGuiSet >= 0)
            g_pGfxManager->DisableGfxFile(gGuiSet);
    }
    g_pGfxManager->EnableGfxFile(set, 9, true);
    g_pGuiEngine = new IGuiEngine;
    if (!g_pGuiEngine->Init(g_pGfxEngine, g_pGfxManager, data, dialog, callback, g_nLanguage))
        return false;
    g_pGuiEngine->CloseDialog(dialog);
    gGuiSet = set;
    return true;
}

}  // namespace

void CExtraCD::OpenStartScreens(int dialog, GuiDialogCallback callback)
{
    if (m_pGuiSet == NULL) {
        unsigned int size;

        m_pGuiSet = FileExLoad("Menu\\GuiSetMDStartscreens.dat", &size);
    }
    if (gGuiSet != 0x12)
        SwitchGuiSet(0x12, m_pGuiSet, dialog, callback);
}

void CExtraCD::CloseStartScreens(int dialog, GuiDialogCallback callback)
{
    if (gGuiSet != 0)
        SwitchGuiSet(0, g_pStartScreensGuiSet, dialog, callback);
}

CExtraCD::CExtraCD(const char *const *files, const char *registryName)
    : m_pGuiSet(NULL), m_pFiles(files), m_pRegistryName(registryName), m_bChecked(false), m_bAvailable(false)
{
}

bool CExtraCD::IsAvailable()
{
    if (!m_bChecked) {
        m_bChecked = true;
        m_bAvailable = Check();
    }
    return m_bAvailable;
}

bool CExtraCD::Check()
{
    char key[1024];
    HKEY handle;

    if (!AllFilesThere(m_pFiles))
        return false;
    _snprintf(key, sizeof(key), "%s%s", "SOFTWARE\\BlueByte\\Settlers4\\", m_pRegistryName);
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, key, 0, KEY_READ, &handle) != ERROR_SUCCESS)
        return false;
    RegCloseKey(handle);
    return true;
}

void CreateExtraCDs()
{
    g_pMissionCD = new CExtraCD(kMissionCDFiles, "Extra1");
    g_pAddOn = new CExtraCD(kAddOnFiles, "Extra2");
    g_pMissionCD2 = new CExtraCD(kMissionCD2Files, "Extra3");
    g_pMissionCD3 = new CExtraCD(kMissionCD2Files, "Extra4");
}
