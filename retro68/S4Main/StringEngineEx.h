// CStringEngineEx (StringEngineEx.cpp, name inferred from RTTI): the game's
// texts from game.lib Txt\S4_Texts.datN, one file per language index
// (re/formats/texts.md).
#ifndef S4MAIN_STRINGENGINEEX_H
#define S4MAIN_STRINGENGINEEX_H

class CStringEngineEx {
public:
    explicit CStringEngineEx(int language);  // 0x004F4ED0
    virtual ~CStringEngineEx();              // vtable +0x00 (0x004F5010)
    // vtable +0x04 (0x004F5620): text id, "" for an unknown or missing one.
    virtual const char *GetString(int id);

private:
    enum { kStrings = 0xEFC, kVersion = 0x15 };

    bool LoadFile(const char *path, bool fill);                    // 0x004F5250
    bool Extract(const unsigned char *data, int size, bool fill);  // 0x004F5090

    char **m_ppStrings;                      // +0x04
};

extern CStringEngineEx *g_pStringEngine;     // 0x00A32A3C
CStringEngineEx *CreateStringEngine(int language);  // 0x004F5650
// 0x004F3230: the id of a text by its name (the exe's name table, read
// from S4ExeData.dat "textnames"), -1 when unknown.
int FindTextId(const char *name);

#endif
