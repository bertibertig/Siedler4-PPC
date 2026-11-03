// Port stand-in, see MapFile.h. The header cipher is the one of
// MapAccess.dll (0x19C03130, 0x19C031E0, 0x19C034A0), which S4_Main.exe
// carries a copy of.

#include <stdio.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "MapFile.h"
#include "Main/RandomMap.h"
#include "BaseLib/Unpacker.h"

namespace {

enum { kChunkHeader = 0x18 };

struct SCipher {
    unsigned int a, b, c;
};

void CipherInit(SCipher *cipher, const char *key)
{
    unsigned int a = 0x13579BDF, b = 0x2468ACE0, c = 0xFDB97531;

    for (int i = 0; i < 4; ++i) {
        a = (a << 8) | (unsigned char)key[i];
        b = (b << 8) | (unsigned char)key[i + 4];
        c = (c << 8) | (unsigned char)key[i + 8];
    }
    cipher->a = a ? a : 0x13579BDF;
    cipher->b = b ? b : 0x2468ACE0;
    cipher->c = c ? c : 0xFDB97531;
}

unsigned char CipherByte(SCipher *cipher)
{
    unsigned int outB = cipher->b & 1, outC = cipher->c & 1;
    unsigned char key = 0;

    for (int i = 0; i < 8; ++i) {
        if ((cipher->a & 1) == 0) {
            cipher->a = (cipher->a >> 1) & 0x7FFFFFFF;
            if ((cipher->c & 1) == 0) {
                outC = 0;
                cipher->c = (cipher->c >> 1) & 0x0FFFFFFF;
            } else {
                cipher->c = ((0x10000002 ^ cipher->c) >> 1) | 0xF0000000;
                outC = 1;
            }
        } else {
            cipher->a = ((0x80000062 ^ cipher->a) >> 1) | 0x80000000;
            if ((cipher->b & 1) == 0) {
                outB = 0;
                cipher->b = (cipher->b >> 1) & 0x3FFFFFFF;
            } else {
                outB = 1;
                cipher->b = ((0x40000020 ^ cipher->b) >> 1) | 0xC0000000;
            }
        }
        key = (unsigned char)((outC ^ outB) | (key << 1));
    }
    return key;
}

void DecryptHeader(unsigned char *header)
{
    SCipher cipher;

    CipherInit(&cipher, "01234567890123456789");
    for (int i = 0; i < kChunkHeader; ++i)
        header[i] ^= CipherByte(&cipher);
}

// 0x00406DE0 (reading) with 0x00582500: a save game is a small Windows
// program (gamedata\map.dat) whose section "sivmap" holds the offset of
// the container behind it; a map starts with the container (0).
long ContainerOffset(FILE *file)
{
    unsigned char word[4], section[40];

    if (fread(word, 1, 2, file) != 2 || word[0] != 'M' || word[1] != 'Z')
        return 0;
    if (fseek(file, 0x3C, SEEK_SET) != 0 || fread(word, 1, 4, file) != 4)
        return 0;
    long pe = (long)S4ReadLE32(word);
    unsigned char header[24];

    if (fseek(file, pe, SEEK_SET) != 0 || fread(header, 1, 24, file) != 24 || memcmp(header, "PE\0\0", 4) != 0)
        return 0;
    unsigned int sections = (unsigned int)(header[6] | header[7] << 8);
    long table = pe + 24 + (long)(header[20] | header[21] << 8);

    for (unsigned int i = 0; i < sections; ++i) {
        if (fseek(file, table + (long)i * 40, SEEK_SET) != 0 || fread(section, 1, 40, file) != 40)
            return 0;
        if (memcmp(section, "sivmap\0", 7) != 0)
            continue;
        if (fseek(file, (long)S4ReadLE32(section + 0x14), SEEK_SET) != 0 || fread(word, 1, 4, file) != 4)
            return 0;
        return (long)S4ReadLE32(word);
    }
    return 0;
}

}  // namespace

unsigned char *MapFileLoadChunk(const char *path, unsigned int type, unsigned int *size)
{
    unsigned char head[kChunkHeader], word[4];

    // 0x004E6360: a random map ("<CODE>") is the holder's map file.
    if (CRandomMap::IsRandom(path, NULL))
        return g_randomMap.LoadChunk(type, size);
    FILE *file = S4FOpen(path, "rb");

    *size = 0;
    if (file == NULL)
        return NULL;
    long start = ContainerOffset(file);

    fseek(file, start + 4, SEEK_SET);
    if (fread(word, 1, 4, file) != 4 || (S4ReadLE32(word) != 0x1F && S4ReadLE32(word) != 0x28)) {
        fclose(file);
        return NULL;
    }
    while (fread(head, 1, kChunkHeader, file) == kChunkHeader) {
        DecryptHeader(head);
        unsigned int chunk = S4ReadLE32(head) & 0xFFFF, packed = S4ReadLE32(head + 4);
        unsigned int unpacked = S4ReadLE32(head + 8);

        if (chunk == 0 || chunk == 5)
            break;
        if (chunk != type) {
            if (fseek(file, (long)packed, SEEK_CUR) != 0)
                break;
            continue;
        }
        unsigned int length = unpacked == 0xFFFFFFFF ? packed : unpacked;
        unsigned char *data = new unsigned char[(packed > length ? packed : length) + 1];
        if (fread(data, 1, packed, file) != packed ||
            (unpacked != 0xFFFFFFFF && !UnpackBuffer(data, packed, unpacked))) {
            delete[] data;
            break;
        }
        fclose(file);
        *size = length;
        return data;
    }
    fclose(file);
    return NULL;
}
