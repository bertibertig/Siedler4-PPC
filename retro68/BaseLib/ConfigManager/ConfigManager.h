// CConfigManager (BaseLib\Source\ConfigManager, singleton S4_Main
// 0x005994E0, vtable 0x00604EF0): named sections of typed variables read
// from the game's .cfg files (game.lib Config\*.cfg, Config\GameSettings.cfg,
// Config\MiscData1.cfg). Reconstructed as far as the game uses it so far:
// loading, reading and setting int and string variables, saving a section.
//
// File format (ConfigFile.cpp; the files' own header comments describe it):
// lines; ";" and "//" start comments; "[NAME]" starts a section whose
// variables stand between "{" and "}" lines; "Key = Value" with an integer,
// a float (with "."), a quoted string, a symbolic "<NAME>" or an array
// "Key = n" followed by n values separated by "," over the next lines.
#ifndef BASELIB_CONFIGMANAGER_H
#define BASELIB_CONFIGMANAGER_H

#include <stddef.h>

class CConfigManager {
public:
    static CConfigManager *Instance();            // 0x005994E0
    // The values "<NAME>" of the config files (0x00597DC0). A variable has
    // its value from the file's load on.
    static void SetDefineLookup(int (*lookup)(const char *name, size_t length));

    // vtable +0x40 (0x005966F0): reads a file; section (if not NULL) keeps
    // only that section of it.
    bool Load(const char *path, const char *section);
    // vtable +0x0C (0x00598270): an int variable; a missing one is created
    // with the default.
    int GetInt(const char *section, const char *key, int defaultValue);
    // Entry index of an int array ("Key[n]= a, b, ..." or "Key = n" and
    // the values on the next lines); defaultValue if there is none.
    int GetArrayInt(const char *section, const char *key, int index, int defaultValue);
    // A string variable ("" if missing).
    const char *GetString(const char *section, const char *key);
    // vtable +0x28 (0x00598E50): the number of variables in a section
    // (0 if there is none).
    int CountVariables(const char *section);
    // Through the variable vtable +0x18 (0x00596790) returns: its int
    // (type 1) or string (type 4) value is replaced.
    void SetInt(const char *section, const char *key, int value);
    void SetString(const char *section, const char *key, const char *text);
    // vtable +0x24 (0x00598D60 -> 0x00595CF0): writes one section to path
    // as the original does ("Automatically generated file", keys sorted).
    bool Save(const char *section, const char *path);

private:
    CConfigManager();
    struct SVariable;
    struct SSection;

    SSection *FindSection(const char *name, bool create);  // 0x00598180
    SVariable *FindVariable(SSection *section, const char *key, bool create);

    SSection *m_pSections;
};

#endif
