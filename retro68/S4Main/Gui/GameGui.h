// S4_Main.exe: the game GUI's dialog callbacks (file name inferred; the
// GUI manager 0x0055F7A0 and most callbacks follow with the game logic).
#ifndef S4MAIN_GAMEGUI_H
#define S4MAIN_GAMEGUI_H

bool GameMainCallback(int event, int control, int value);    // 0x00563590, dialog 0
bool BuildMenuCallback(int event, int control, int value);   // 0x00554B10, dialog 9
bool BuildPagesCallback(int event, int control, int value);  // 0x0056DB80, dialog 3
bool TextWindowCallback(int event, int control, int value);  // 0x0056D630, dialog 0x42

// The build menu's basic page at the start (the GUI manager's event 0x27).
void ShowBasicBuildPage();

class CEvn_Event;
// The GUI manager's events (so far 0x263, the tutorial window's texts,
// and the build menu's 0x259, 0x25A, 0x25C).
bool GameGuiOnEvent(CEvn_Event &event);

// The tutorial's control lock (Tutorial.DisableExcept).
void GuiLockInit();                    // 0x004BBE30
void GuiLockReset();                   // 0x004BC6D0: nothing locked
void GuiLockExcept();                  // 0x004BC700: all locked but a few
void GuiLockAllow(int id);             // 0x004BC800
void GuiLockRefresh();                 // 0x004BC020
void GuiLockShutdown();                // port: unregisters 0x007B3F98

#endif
