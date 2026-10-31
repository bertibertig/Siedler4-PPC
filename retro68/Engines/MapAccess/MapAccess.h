// MapAccess.dll (interface version 0x69): reads the header chunks of a
// map or save game file (re/formats/map.md) for the map lists: size,
// players and their start data, team setups, texts, flags and the preview
// picture. One file is open at a time (the DLL keeps globals).
// Reconstructed; port differences: paths are 8-bit (the DLL takes a
// BSTR and converts it), texts are returned as 8-bit strings owned by
// the DLL instead of new BSTRs.
#ifndef MAPACCESS_H
#define MAPACCESS_H

// MA_OpenMapFile's error codes.
enum {
    kMaOk = 0, kMaChecksum = 1, kMaMemory = 2, kMaChunk = 3, kMaVersion = 4, kMaOpen = 5,
    kMaAlreadyOpen = 7,
};

int GetMapAccessInterfaceVersion();                                    // 0x19C01120
// checksum gets the file's stored checksum; full checks it over the
// file and reads the preview picture.
void MA_OpenMapFile(const char *path, int *checksum, int *error, int full);  // 0x19C01130
void MA_CloseMapFile();                                                // 0x19C01E70
void MA_GetNumberOfPlayers(int *players);                              // 0x19C01E80
void MA_GetNumberOfSetups(int *setups);                                // 0x19C01EA0
// Player 1-8 of a setup: tribe, start x, start y, name, the setup's
// name, and the setup's two bytes for the player: kind the second byte,
// team the first (open: the first is 0xFF).
void MA_GetPlayerData(int player, int setup, int *tribe, int *x, int *y, const char **name,
                      const char **setupName, int *kind, int *open, int *team);  // 0x19C01ED0
void MA_GetMapData(int *size, int *kind, int *flags, int *value, int *empty);  // 0x19C02090
// The preview: edge x edge 16-bit pixels.
void MA_GetPreviewMapRawData(int *width, int *height, const unsigned short **pixels);  // 0x19C02130
void MA_IsEditorMap(int *editor);                                      // 0x19C02210
void MA_IsCampaignMap(int *campaign);                                  // 0x19C02220
void MA_GetDescriptionText(int index, const char **text);              // 0x19C02230
void MA_GetDataChecksums(int *first, int *second);                     // 0x19C022E0
void MA_GetMapProperty(int property, int *value);                      // 0x19C02330

#endif
