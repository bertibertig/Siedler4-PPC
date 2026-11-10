// S4_Main.exe: CInputProcessor (class name from RTTI; vtable 0x004AA680
// is its handler table, file name inferred), the game's input state
// machine (0x004A99F0): the map events of the game state (0x004C75F0)
// become selections and orders. Reconstructed so far: selecting settlers
// (states 0 nothing selected, 1 settlers selected) and sending them.
//
// Building placement (state 4) from the build menu.
//
// Not yet: the state machine's other states and events (buildings,
// the GUI's orders), the selection's GUI panel
// (0x004B0320, "Militäreinheiten") and its markers, groups (0x004A9790),
// vehicles, ships.
#ifndef S4MAIN_MAIN_INPUTPROCESSOR_H
#define S4MAIN_MAIN_INPUTPROCESSOR_H

// The local player (0x007D2080). Port: the single player is player 1.
extern int g_nLocalPlayer;

// Event 0x1DD (handler 0x1C, 0x004AC6D0): select at the tile (y << 16 |
// x); add keeps the selection (event flags bit 3).
void InputSelectAt(unsigned int tile, bool add);
// Event 0x1DE (handler 0x1B, 0x004AC9C0): select in the screen
// rectangle; add keeps the selection (bit 31).
void InputSelectBox(int x0, int y0, int x1, int y1, bool add);
// Event 0x1E0 in state 1 (handler 0x22, 0x004AE010): the selected settlers
// to the tile, as the network message 0x1396 (5014).
void InputSendSelection(unsigned int tile, unsigned int eventFlags);
// 0x004B0240: nothing selected.
void InputClearSelection();
int InputSelectionCount();
// The id of the index-th selected entity (0x00794C0C).
unsigned int InputSelectionId(int index);
// 0x004CA970 (StateGame.cpp): the tile in the middle of the camera.
void CameraTile(int &x, int &y);
// 0x004AF1B0: id joins the selection (up to 100), the state machine's
// event 0x1E4 (state 0 to 1; handler 3, 0x004AAA70, does nothing).
void InputSelectAdd(unsigned int id);
// 0x004AF230: entity id out of the selection (flags 0x600 cleared); an
// emptied selection ends in state 0 (0x004AF340, 0x004AF560).
void InputDeselectEntity(unsigned int id);

// The input state machine's state (+0x50): 0 nothing, 1 settlers
// selected, 4 placing a building.
int InputState();
// 0x004AB330 (handler 4, event 0x1B5): placing a building of type.
void InputStartPlacement(int type);
// 0x004AF680, once per logic tick: the placement markers and the
// building under the pointer.
void InputUpdateMarkers();
// 0x00402F20, 0x00402F30: GfxEngine's icon callbacks (the row, then
// the row's tiles' markers).
void InputIconRow(int row);
unsigned char InputIcon(int x);
// 0x004ABBA0 (handler 5, event 0x1DD in state 4): the site at the tile, if
// possible, as network message 5025.
void InputPlaceAt(unsigned int tile);
// 0x004AF340 (handler 1): back to state 0.
void InputCancel();
// The GUI's events to the state machine (0x191, 0x192, 0x1AC, 0x1B5,
// 0x1B6); never takes the event.
class CEvn_Event;
void InputOnEvent(CEvn_Event &event);

void InputShutdown();

// INetworkEngine::SendNetMessage (0x0057C980) for a local game: the message
// goes out in the next tick's Logic::Update and CNetInputProcessor::Process
// (0x004B7BB0) runs it three ticks later (Tutorial 5: sent at 598, run at
// 601). So far message 5025 (0x13A1, a building site: wParam the type,
// lParam y << 16 | x).
void InputSendNetMessage(unsigned int message, unsigned int wParam, unsigned int lParam);
void InputRunNetMessages(unsigned int tick);

#endif
