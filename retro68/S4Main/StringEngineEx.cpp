// S4_Main.exe: CStringEngineEx, reconstructed (see StringEngineEx.h).

#include <stdio.h>
#include <string.h>

#include "s4_platform.h"
#include "StringEngineEx.h"
#include "ExeData.h"
#include "BaseLib/FileEx.h"
#include "BB_Support/BBSupport.h"

CStringEngineEx *g_pStringEngine;

namespace {
char gEmpty[1];                              // 0x007D20B4
}

// 0x004F5650
CStringEngineEx *CreateStringEngine(int language)
{
    return new CStringEngineEx(language);
}

// 0x004F4ED0: German fills the table alone; any other language is read
// first, then English and German fill the strings it lacks.
CStringEngineEx::CStringEngineEx(int language)
    : m_ppStrings(NULL)
{
    char path[32];

    BBSupportTracePrintF(1, "Init strings for language %i...", language);
    sprintf(path, "Txt\\S4_Texts.dat%d", language);
    if (language != 1) {
        LoadFile(path, true);
        sprintf(path, "Txt\\S4_Texts.dat%d", 0);
        LoadFile(path, true);
        sprintf(path, "Txt\\S4_Texts.dat%d", 1);
    }
    LoadFile(path, false);
}

// 0x004F5010 -> 0x004F5030
CStringEngineEx::~CStringEngineEx()
{
    if (m_ppStrings) {
        for (int i = 0; i < kStrings; ++i)
            delete[] m_ppStrings[i];
        delete[] m_ppStrings;
    }
}

// 0x004F5620
const char *CStringEngineEx::GetString(int id)
{
    if (m_ppStrings == NULL || id < 0 || id >= kStrings || m_ppStrings[id] == NULL)
        return gEmpty;
    return m_ppStrings[id];
}

// 0x004F5250
bool CStringEngineEx::LoadFile(const char *path, bool fill)
{
    unsigned int size;
    unsigned char *data;
    bool ok;

    if (m_ppStrings == NULL) {
        m_ppStrings = new char *[kStrings];
        memset(m_ppStrings, 0, sizeof(char *) * kStrings);
    }
    data = FileExLoad(path, &size);
    if (data == NULL)
        return false;
    ok = Extract(data, (int)size, fill);
    delete[] data;
    return ok;
}

// 0x004F5090: u32 version 0x15, then per text a u32 length and its bytes
// (no terminator). Only empty slots are written; in fill mode empty texts
// are left out, so a later file can still provide them.
bool CStringEngineEx::Extract(const unsigned char *data, int size, bool fill)
{
    int index = 0, at = 4;
    bool ok = true;

    BBSupportTracePrintF(1, "%i strings in file version %i expected...", kStrings, kVersion);
    if (data == NULL || size < 5) {
        BBSupportTracePrintF(3, "Invalid parameters for ExtractStrings()!");
        size = 0;
        ok = false;
    } else if ((int)S4ReadLE32(data) != kVersion) {
        BBSupportTracePrintF(3, "Wrong version of text dat file: V%i, expected V%i!",
                             (int)S4ReadLE32(data), kVersion);
        ok = false;
    }
    if (size > 4) {
        do {
            int length = (int)S4ReadLE32(data + at);

            if (length < 0)
                length = 0;
            at += 4;
            if (size - at < length) {
                BBSupportTracePrintF(3, "Not enough data in text dat file!");
                ok = false;
                length = size - at;
            }
            if (index < kStrings && m_ppStrings[index] == NULL && (length > 0 || !fill)) {
                m_ppStrings[index] = new char[length + 1];
                if (length > 0)
                    memcpy(m_ppStrings[index], data + at, (size_t)length);
                m_ppStrings[index][length] = 0;
            }
            at += length;
            index++;
        } while (at < size);
        if (index == kStrings)
            return ok;
    }
    BBSupportTracePrintF(3, "Number of strings mismatch! Got %i, expected %i!", index, kStrings);
    if (!fill) {
        for (; index < kStrings; ++index) {
            delete[] m_ppStrings[index];
            m_ppStrings[index] = new char[1];
            m_ppStrings[index][0] = 0;
        }
    }
    return false;
}

// 0x004F3230: a linear search of the table {id, name} (0x005EABD0).
int FindTextId(const char *name)
{
    unsigned int size, at = 0;
    const unsigned char *table = GetExeTable("textnames", &size);

    if (name == NULL || name[0] == 0 || table == NULL)
        return -1;
    while (at + 5 <= size) {
        const char *entry = (const char *)table + at + 4;
        size_t length = strlen(entry);

        if (strcmp(name, entry) == 0)
            return (int)S4ReadLE32(table + at);
        at += 4 + (unsigned int)length + 1;
    }
    return -1;
}
