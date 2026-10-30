// S4_Main.exe: CGameStateHandler (Main\GameStateHandler.cpp), reconstructed
// in part. The rest of the class is still in S4Main/Unported.cpp.

#include "S4Main.h"
#include "BaseLib/LibManager.h"

// 0x004EC100: the archives overlay the data tree, game.lib first.
bool OpenGameLibs()
{
    LibOpen("game.lib", 0);
    LibOpen("gfx.lib", 0);
    return true;
}
