// BaseLib ConfigManager (ConfigManager.cpp/ConfigFile.cpp in the original),
// reconstructed in part (see ConfigManager.h). S4_Main.exe: 0x005A2D50
// CConfigFile (the whole file read through CFileEx), 0x00596A70 sections,
// 0x005970A0 variables, 0x00596C20/0x00596E70 line reader, 0x00597600 the
// value's type. The original keeps sections and variables in STL maps of
// typed variable objects; the port keeps simple lists with the same
// lookups (case-insensitive names). Symbolic "<NAME>" values (0x00597DC0) go
// through the game's defines (CConfigManager::SetDefineLookup).

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "ConfigManager.h"
#include "BaseLib/FileEx.h"
#include "BB_Support/BBSupport.h"

struct CConfigManager::SVariable {
    char *key;
    int type;                      // 1 int, 2 int array, 3 float, 4 string
    int value;
    float floatValue;
    char *text;
    int *array;
    int arrayCount;
    SVariable *next;
};

struct CConfigManager::SSection {
    char *name;
    SVariable *variables;
    SSection *next;
};

namespace {

int (*gDefineLookup)(const char *name, size_t length);

char *Copy(const char *text, size_t length)
{
    char *copy = new char[length + 1];

    memcpy(copy, text, length);
    copy[length] = 0;
    return copy;
}

// One line without its comment and surrounding white space.
struct SLine {
    const char *start;
    size_t length;
};

bool NextLine(const char *&at, const char *end, SLine &line)
{
    const char *stop, *comment;

    if (at >= end)
        return false;
    stop = at;
    while (stop < end && *stop != '\n' && *stop != '\r')
        stop++;
    line.start = at;
    at = stop;
    while (at < end && (*at == '\n' || *at == '\r'))
        at++;
    // Comments (outside strings).
    bool quoted = false;
    for (comment = line.start; comment < stop; ++comment) {
        if (*comment == '"')
            quoted = !quoted;
        if (!quoted && (*comment == ';' || (*comment == '/' && comment + 1 < stop && comment[1] == '/')))
            break;
    }
    stop = comment;
    while (line.start < stop && isspace((unsigned char)*line.start))
        line.start++;
    while (stop > line.start && isspace((unsigned char)stop[-1]))
        stop--;
    line.length = (size_t)(stop - line.start);
    return true;
}

bool Is(const SLine &line, const char *text)
{
    return line.length == strlen(text) && memcmp(line.start, text, line.length) == 0;
}

}  // namespace

CConfigManager::CConfigManager()
    : m_pSections(NULL)
{
}

void CConfigManager::SetDefineLookup(int (*lookup)(const char *name, size_t length))
{
    gDefineLookup = lookup;
}

CConfigManager *CConfigManager::Instance()
{
    static CConfigManager *instance;

    if (instance == NULL)
        instance = new CConfigManager;
    return instance;
}

CConfigManager::SSection *CConfigManager::FindSection(const char *name, bool create)
{
    SSection *section;

    for (section = m_pSections; section; section = section->next)
        if (_stricmp(section->name, name) == 0)
            return section;
    if (!create)
        return NULL;
    section = new SSection;
    section->name = Copy(name, strlen(name));
    section->variables = NULL;
    section->next = m_pSections;
    m_pSections = section;
    return section;
}

CConfigManager::SVariable *CConfigManager::FindVariable(SSection *section, const char *key, bool create)
{
    SVariable *variable;

    for (variable = section->variables; variable; variable = variable->next)
        if (_stricmp(variable->key, key) == 0)
            return variable;
    if (!create)
        return NULL;
    variable = new SVariable;
    memset(variable, 0, sizeof(*variable));
    variable->key = Copy(key, strlen(key));
    variable->type = 1;
    variable->next = section->variables;
    section->variables = variable;
    return variable;
}

// 0x005966F0 -> 0x005A2D50, 0x00596A70, 0x005970A0
bool CConfigManager::Load(const char *path, const char *only)
{
    unsigned int size;
    unsigned char *data = FileExLoad(path, &size);
    const char *at, *end;
    SSection *section = NULL;
    bool inBlock = false, skip = false;
    SLine line;

    if (data == NULL) {
        BBSupportTracePrintF(2, "ConfigFile: cannot read %s", path);
        return false;
    }
    at = (const char *)data;
    end = at + size;
    while (NextLine(at, end, line)) {
        if (line.length == 0)
            continue;
        if (!inBlock && line.start[0] == '[') {
            const char *close = (const char *)memchr(line.start, ']', line.length);
            char *name;

            if (close == NULL)
                continue;
            name = Copy(line.start + 1, (size_t)(close - line.start - 1));
            skip = only != NULL && _stricmp(name, only) != 0;
            section = skip ? NULL : FindSection(name, true);
            delete[] name;
            continue;
        }
        if (Is(line, "{")) {
            inBlock = true;
            continue;
        }
        if (Is(line, "}")) {
            inBlock = false;
            section = NULL;
            continue;
        }
        if (!inBlock || skip || section == NULL)
            continue;
        const char *equals = (const char *)memchr(line.start, '=', line.length);

        if (equals == NULL)
            continue;
        const char *keyEnd = equals, *value = equals + 1, *valueEnd = line.start + line.length;

        while (keyEnd > line.start && isspace((unsigned char)keyEnd[-1]))
            keyEnd--;
        while (value < valueEnd && isspace((unsigned char)*value))
            value++;
        const char *bracket = (const char *)memchr(line.start, '[', (size_t)(keyEnd - line.start));
        char *key = Copy(line.start, (size_t)((bracket != NULL ? bracket : keyEnd) - line.start));
        char *text = Copy(value, (size_t)(valueEnd - value));
        SVariable *variable = FindVariable(section, key, true);

        delete[] variable->text;
        variable->text = NULL;
        if (bracket != NULL) {
            // "Key[n]= a, b, ..." (Transport.cfg): an array (type 2) of n
            // values on the line.
            int count = atoi(bracket + 1);
            const char *p = text;

            if (count > 0xFF)
                count = 0xFF;
            delete[] variable->array;
            variable->array = new int[count > 0 ? count : 1];
            variable->arrayCount = 0;
            variable->type = 2;
            while (*p != 0 && variable->arrayCount < count) {
                while (*p != 0 && (isspace((unsigned char)*p) || *p == ','))
                    p++;
                if (*p == 0)
                    break;
                variable->array[variable->arrayCount++] = *p == '<' ? 0 : atoi(p);
                while (*p != 0 && *p != ',')
                    p++;
            }
        } else if (text[0] == '"') {
            // String (type 4): between the quotes.
            char *close = strrchr(text + 1, '"');

            variable->type = 4;
            variable->text = Copy(text + 1, close ? (size_t)(close - text - 1) : strlen(text + 1));
        } else if (text[0] == '<') {
            const char *close = strchr(text, '>');

            variable->type = 1;
            variable->value = gDefineLookup != NULL && close != NULL ? gDefineLookup(text + 1, (size_t)(close - text - 1)) : 0;
        } else if (strchr(text, '.') != NULL) {
            variable->type = 3;
            variable->floatValue = (float)atof(text);
        } else {
            // An int, or the length of an array whose values follow.
            int count = atoi(text);
            const char *peek = at;
            SLine next;

            variable->type = 1;
            variable->value = count;
            if (count > 0 && NextLine(peek, end, next) && next.length > 0 &&
                memchr(next.start, '=', next.length) == NULL && !Is(next, "}") &&
                (isdigit((unsigned char)next.start[0]) || next.start[0] == '-' || next.start[0] == '<')) {
                // Array (type 2): count values, at most 255, separated by ",".
                if (count > 0xFF)
                    count = 0xFF;
                delete[] variable->array;
                variable->array = new int[count];
                variable->arrayCount = 0;
                variable->type = 2;
                while (variable->arrayCount < count && NextLine(at, end, line)) {
                    const char *p = line.start, *stop = line.start + line.length;

                    while (p < stop && variable->arrayCount < count) {
                        while (p < stop && (isspace((unsigned char)*p) || *p == ','))
                            p++;
                        if (p >= stop)
                            break;
                        variable->array[variable->arrayCount++] = *p == '<' ? 0 : atoi(p);
                        while (p < stop && *p != ',')
                            p++;
                    }
                }
            }
        }
        delete[] key;
        delete[] text;
    }
    delete[] data;
    return true;
}

// 0x00598270
int CConfigManager::GetInt(const char *section, const char *key, int defaultValue)
{
    SSection *found = FindSection(section, true);
    SVariable *variable = FindVariable(found, key, false);

    if (variable == NULL) {
        variable = FindVariable(found, key, true);
        variable->value = defaultValue;
        return defaultValue;
    }
    switch (variable->type) {
    case 1:
        return variable->value;
    case 3:
        return (int)variable->floatValue;
    case 4:
        return atoi(variable->text ? variable->text : "");
    }
    return variable->arrayCount > 0 ? variable->array[0] : 0;
}

int CConfigManager::GetArrayInt(const char *section, const char *key, int index, int defaultValue)
{
    SSection *found = FindSection(section, false);
    SVariable *variable = found ? FindVariable(found, key, false) : NULL;

    if (variable == NULL || variable->type != 2 || index < 0 || index >= variable->arrayCount)
        return defaultValue;
    return variable->array[index];
}

const char *CConfigManager::GetString(const char *section, const char *key)
{
    SSection *found = FindSection(section, false);
    SVariable *variable = found ? FindVariable(found, key, false) : NULL;

    if (variable == NULL || variable->type != 4 || variable->text == NULL)
        return "";
    return variable->text;
}

int CConfigManager::CountVariables(const char *section)
{
    SSection *found = FindSection(section, false);
    int count = 0;

    for (SVariable *variable = found ? found->variables : NULL; variable != NULL; variable = variable->next)
        ++count;
    return count;
}

void CConfigManager::SetInt(const char *section, const char *key, int value)
{
    SVariable *variable = FindVariable(FindSection(section, true), key, true);

    delete[] variable->text;
    variable->text = NULL;
    variable->type = 1;
    variable->value = value;
}

void CConfigManager::SetString(const char *section, const char *key, const char *text)
{
    SVariable *variable = FindVariable(FindSection(section, true), key, true);

    delete[] variable->text;
    variable->type = 4;
    variable->text = Copy(text, strlen(text));
}

namespace {

void Write(HANDLE file, const char *text)
{
    DWORD written;

    WriteFile(file, text, (DWORD)strlen(text), &written, NULL);
}

}  // namespace

// 0x00598D60 -> 0x00595CF0. The original's variables sit in a std::map, so
// they come out sorted by name (byte order). Its array lines print
// "%d," without the value (an original bug, unused by the files the game
// writes); the port writes the values.
bool CConfigManager::Save(const char *name, const char *path)
{
    SSection *section = FindSection(name, true);
    SVariable *sorted[0x400];
    int count = 0;
    char line[0x200];
    HANDLE file;

    for (SVariable *variable = section->variables; variable && count < 0x400; variable = variable->next) {
        int at = count++;

        while (at > 0 && strcmp(sorted[at - 1]->key, variable->key) > 0) {
            sorted[at] = sorted[at - 1];
            at--;
        }
        sorted[at] = variable;
    }
    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        BBSupportTracePrintF(2, "ConfigFile: cannot write %s", path);
        return false;
    }
    Write(file, "//\r\n// Automatically generated file. Do not edit!\r\n// \r\n\r\n");
    _snprintf(line, sizeof(line) - 1, "[%s]\r\n{\r\n", section->name);
    line[sizeof(line) - 1] = 0;
    Write(file, line);
    for (int i = 0; i < count; ++i) {
        SVariable *variable = sorted[i];

        line[0] = 0;
        switch (variable->type) {
        case 1:
            sprintf(line, "    %s = %d\r\n", variable->key, variable->value);
            break;
        case 2:
            if (variable->arrayCount > 0) {
                sprintf(line, "    %s[%d] = ", variable->key, variable->arrayCount);
                Write(file, line);
                for (int j = 0; j < variable->arrayCount; ++j) {
                    sprintf(line, j + 1 < variable->arrayCount ? "%d," : "%d", variable->array[j]);
                    Write(file, line);
                }
                strcpy(line, "\r\n");
            }
            break;
        case 3:
            sprintf(line, "    %s = %f\r\n", variable->key, (double)variable->floatValue);
            break;
        case 4:
            _snprintf(line, sizeof(line) - 1, "    %s = \"%s\"\r\n", variable->key,
                      variable->text ? variable->text : "");
            line[sizeof(line) - 1] = 0;
            break;
        }
        Write(file, line);
    }
    // "}\r\n" with a length of 1: the file ends without a line end.
    Write(file, "}");
    CloseHandle(file);
    return true;
}
