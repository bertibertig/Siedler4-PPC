// S4_Main.exe: opening the manual and the tips (file name inferred from the
// trace "ShowHtml"): the document named by MiscData1.cfg ManualURL/TipsURL
// opens in its own application through ShellExecuteA.

#include <string>

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "BaseLib/ConfigManager/ConfigManager.h"
#include "BB_Support/BBSupport.h"

std::string g_manualURL;               // 0x007B8E10
std::string g_tipsURL;                 // 0x007B8E50

// 0x004E8D09 (part of the settings loader 0x004E8xxx): the two documents.
void LoadWebSettings()
{
    g_manualURL = CConfigManager::Instance()->GetString("MISCDATA1", "ManualURL");
    g_tipsURL = CConfigManager::Instance()->GetString("MISCDATA1", "TipsURL");
    if (g_tipsURL.empty())
        BBSupportTracePrintF(1, "GameSettings.cpp: No 'TipsURL' given! Check 'Web.cfg'!");
}

// 0x004ED430: true when the shell opened the document (a result above 32).
bool ShowHtml(const std::string &url, const std::string &parameters)
{
    HINSTANCE result;

    if (!parameters.empty()) {
        result = ShellExecuteA(g_hMainWindow, "open", url.c_str(), parameters.c_str(), NULL, SW_SHOW);
        BBSupportTracePrintF(1, "ShowHtml: <%s, %u>, <%s, %u> : Shellexecute returned %u!", url.c_str(),
                             (unsigned int)url.length(), parameters.c_str(),
                             (unsigned int)parameters.length(), (unsigned int)(unsigned long)result);
    } else {
        result = ShellExecuteA(g_hMainWindow, "open", url.c_str(), NULL, NULL, SW_SHOW);
        BBSupportTracePrintF(1, "ShowHtml: <%s, %u> : Shellexecute returned %u!", url.c_str(),
                             (unsigned int)url.length(), (unsigned int)(unsigned long)result);
    }
    return (unsigned long)result > 32;
}
