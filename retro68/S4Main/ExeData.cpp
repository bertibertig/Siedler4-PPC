// Port helper (see ExeData.h). The file: "S4EX", u32 version 1, u16 count,
// then per table a 16-byte name, a u32 size and the bytes.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "ExeData.h"

namespace {

struct STable {
    char name[17];
    unsigned int size;
    unsigned char *data;
};

STable *gTables;
unsigned int gTableCount;
bool gLoaded;

void LoadTables()
{
    unsigned char header[10], entry[20];
    FILE *file;

    gLoaded = true;
    if ((file = S4FOpen("S4ExeData.dat", "rb")) == NULL) {
        S4LogAlways("exedata: S4ExeData.dat missing (tools/make_exedata.py)");
        return;
    }
    if (fread(header, 1, sizeof(header), file) != sizeof(header) || memcmp(header, "S4EX", 4) != 0 ||
        S4ReadLE32(header + 4) != 1) {
        S4LogAlways("exedata: S4ExeData.dat has an unknown format");
        fclose(file);
        return;
    }
    gTableCount = S4ReadLE16(header + 8);
    gTables = (STable *)calloc(gTableCount ? gTableCount : 1, sizeof(STable));
    for (unsigned int i = 0; gTables != NULL && i < gTableCount; ++i) {
        STable *table = &gTables[i];

        if (fread(entry, 1, sizeof(entry), file) != sizeof(entry)) {
            gTableCount = i;
            break;
        }
        memcpy(table->name, entry, 16);
        table->size = S4ReadLE32(entry + 16);
        table->data = (unsigned char *)malloc(table->size ? table->size : 1);
        if (table->data == NULL || fread(table->data, 1, table->size, file) != table->size) {
            gTableCount = i;
            break;
        }
    }
    fclose(file);
}

}  // namespace

const unsigned char *GetExeTable(const char *name, unsigned int *size)
{
    if (!gLoaded)
        LoadTables();
    for (unsigned int i = 0; i < gTableCount; ++i)
        if (strcmp(gTables[i].name, name) == 0) {
            if (size)
                *size = gTables[i].size;
            return gTables[i].data;
        }
    S4Log("exedata: no table %s", name);
    if (size)
        *size = 0;
    return NULL;
}
