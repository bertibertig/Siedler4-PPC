// MapAccess.dll, reconstructed (see MapAccess.h). The DLL's globals are
// the file-scope variables below (addresses in the comments).

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "MapAccess/MapAccess.h"
#include "BaseLib/Unpacker.h"

namespace {

enum { kPlayers = 8, kSetups = 10, kTextSize = 0x2001, kChunkHeader = 0x18 };

// The players and team setups (object 0x19C09CF8, 0x360 bytes).
struct SPlayer {                       // 0x2D bytes from +0x14A
    int tribe, x, y;
    char name[0x21];
};
struct SSetups {
    char setupName[kSetups][0x21];     // +0x000
    SPlayer player[kPlayers];          // +0x14A
    unsigned char slot[kSetups][kPlayers][2];  // +0x2B2
    int players;                       // +0x354
    int setups;                        // +0x358
};

SSetups gSetups;                       // 0x19C09CF8
bool gOpen;                            // 0x19C0A088
int gPreviewEdge = 0x100;              // 0x19C09030
unsigned short *gPreview;              // 0x19C0A08C
char *gText[4];                        // 0x19C0A090 (0xB), 0x19C0A094 (0xC), 0x19C0A098 (0xE), 0x19C0A09C (0xF)
int gEditor;                           // 0x19C0A0A0: chunk 0x40
int gVersion28;                        // 0x19C0A0A4: file version 0x28
int gCampaign;                         // 0x19C0A0A8: chunk 0x41
int gChunk7, gChunk8, gChunk9;         // 0x19C0A0AC, 0x19C0A0B0, 0x19C0A0B4
unsigned int gInfo[6];                 // 0x19C0A070: chunk 1
unsigned char gChecksums[20];          // 0x19C0A058: chunk 0x42
const char kEmpty[] = "";              // 0x19C0A0B8

// The header cipher (0x19C03130, key 0x19C031E0, a byte 0x19C034A0): three
// LFSRs, A choosing which of B and C steps, the output bit B xor C, eight
// steps per byte, most significant bit first.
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

// 0x19C02630: a chunk header, decrypted with a fresh cipher each time.
void DecryptHeader(unsigned char *header, int size)
{
    SCipher cipher;

    CipherInit(&cipher, "01234567890123456789");
    for (int i = 0; i < size; ++i)
        header[i] ^= CipherByte(&cipher);
}

// 0x19C027C0: the table of a reflected CRC-16 (polynomial 0x8005).
unsigned int gCrcTable[256];           // 0x19C0A100

void BuildCrcTable()
{
    for (unsigned int i = 0; i < 256; ++i) {
        unsigned int reflected = 0, value, result = 0;

        for (int bit = 0; bit < 8; ++bit)
            if (i & (1u << bit))
                reflected |= 1u << (7 - bit);
        value = reflected << 8;
        for (int step = 0; step < 8; ++step)
            value = (value & 0x8000) ? (value << 1) ^ 0x8005 : value << 1;
        for (int bit = 0; bit < 16; ++bit)
            if (value & (1u << bit))
                result |= 1u << (15 - bit);
        gCrcTable[i] = result & 0xFFFF;
    }
}

// 0x19C025C0: the files' checksum (the CRC, then its two bytes swapped).
unsigned int Checksum(const unsigned char *data, unsigned int size)
{
    unsigned int crc = 0, result = 0;

    if (gCrcTable[1] == 0)
        BuildCrcTable();
    for (unsigned int i = 0; i < size; ++i)
        crc = (crc >> 8) ^ gCrcTable[(crc ^ data[i]) & 0xFF];
    crc &= 0xFFFF;
    for (int shift = 8; shift <= 0x20; shift += 8) {
        result |= (crc & 0xFF) << (0x20 - shift);
        crc >>= 8;
    }
    return result >> 16;
}

// 0x19C02190: the checksum over the whole file from offset 8.
unsigned int FileChecksum(FILE *file, int *error)
{
    long size;
    unsigned char *data;
    unsigned int sum;

    *error = 0;
    fseek(file, 0, SEEK_END);
    size = ftell(file);
    fseek(file, 0, SEEK_SET);
    if ((data = (unsigned char *)malloc((size_t)size)) == NULL) {
        *error = 1;
        return 0;
    }
    fread(data, 1, (size_t)size, file);
    sum = size > 8 ? Checksum(data + 8, (unsigned int)(size - 8)) : 0;
    free(data);
    return sum;
}

// 0x19C023D0: the payload read into buffer (which must hold the larger of
// the two sizes) and unpacked in place.
bool ReadPayload(FILE *file, unsigned char *buffer, unsigned int packed, unsigned int unpacked)
{
    if (fread(buffer, 1, packed, file) != packed)
        return false;
    if (unpacked == 0xFFFFFFFF)
        return true;
    return UnpackBuffer(buffer, packed, unpacked) != 0;
}

// 0x19C01020
void Reset()
{
    gPreviewEdge = 0x100;
    gOpen = false;
    gPreview = NULL;
    memset(gText, 0, sizeof(gText));
    gEditor = gVersion28 = gCampaign = 0;
    gChunk9 = gChunk8 = gChunk7 = 0;
    memset(gChecksums, 0, sizeof(gChecksums));
}

// 0x19C01090
void Release()
{
    gEditor = gCampaign = 0;
    gOpen = false;
    free(gPreview);
    gPreview = NULL;
    for (int i = 0; i < 4; ++i) {
        free(gText[i]);
        gText[i] = NULL;
    }
}

// 0x19C028B0: no players, one setup, every slot open (team 0, 1).
void ResetSetups()
{
    for (int p = 0; p < kPlayers; ++p) {
        gSetups.player[p].x = gSetups.player[p].y = 0x80;
        gSetups.player[p].tribe = 0;
        gSetups.player[p].name[0] = 0;
        for (int s = 0; s < kSetups; ++s) {
            gSetups.slot[s][p][0] = 0;
            gSetups.slot[s][p][1] = 1;
        }
    }
    memset(gSetups.setupName, 0, sizeof(gSetups.setupName));
    gSetups.players = gSetups.setups = 1;
}

}  // namespace

int GetMapAccessInterfaceVersion()
{
    return 0x69;
}

// 0x19C01130: the chunks after the 8-byte file header until type 0 or 5.
// Types: 1 general data, 2 players, 3 a team setup, 4 the preview (only
// when full), 7/8/9/0x40/0x41 flags, 0xB/0xC/0xE/0xF texts, 0x42 data
// checksums; others are skipped.
void MA_OpenMapFile(const char *path, int *checksum, int *error, int full)
{
    unsigned char *buffer, head[kChunkHeader], word[4];
    FILE *file;

    Release();
    Reset();
    gChunk8 = gChunk9 = gChunk7 = 0;
    if (gOpen) {
        *error = kMaAlreadyOpen;
        return;
    }
    gVersion28 = gEditor = gCampaign = 0;
    *checksum = 0;
    if ((buffer = (unsigned char *)malloc(0x40018)) == NULL) {
        *error = kMaMemory;
        return;
    }
    for (int i = 0; i < 4; ++i)
        if ((gText[i] = (char *)calloc(1, kTextSize)) == NULL) {
            free(buffer);
            Release();
            *error = kMaMemory;
            return;
        }
    if ((file = S4FOpen(path, "rb")) == NULL) {
        free(buffer);
        Release();
        *error = kMaOpen;
        return;
    }
    fread(word, 1, 4, file);
    *checksum = (int)S4ReadLE32(word);
    if (full) {
        int failed;
        unsigned int sum = FileChecksum(file, &failed);

        if (failed || sum != (unsigned int)*checksum) {
            fclose(file);
            free(buffer);
            Release();
            *error = failed ? kMaMemory : kMaChecksum;
            return;
        }
    }
    fseek(file, 4, SEEK_SET);
    fread(word, 1, 4, file);
    ResetSetups();
    if (S4ReadLE32(word) == 0x28)
        gVersion28 = 1;
    else if (S4ReadLE32(word) != 0x1F) {
        fclose(file);
        free(buffer);
        Release();
        *error = kMaVersion;
        return;
    }
    if (fread(head, 1, kChunkHeader, file) != kChunkHeader) {
        fclose(file);
        free(buffer);
        Release();
        *error = kMaChunk;
        return;
    }
    DecryptHeader(head, kChunkHeader);
    for (;;) {
        unsigned int type = S4ReadLE32(head) & 0xFFFF, packed = S4ReadLE32(head + 4);
        unsigned int unpacked = S4ReadLE32(head + 8), extra = S4ReadLE32(head + 0x14);
        bool ok = true, skip = false;
        int failure = kMaChunk;

        // Port guard: the original reads any chunk into its 0x40018-byte
        // buffer; one that would not fit is skipped here.
        if (type != 4 && (packed > 0x40000 || (unpacked != 0xFFFFFFFF && unpacked > 0x40000)))
            skip = true;
        if (skip && type != 4)
            type = 0x10000;            // read nothing below
        switch (type) {
        case 0:
            break;
        case 5:
            fclose(file);
            free(buffer);
            gOpen = true;
            *error = kMaOk;
            return;
        case 0x42:
            if ((ok = ReadPayload(file, buffer, packed, unpacked)))
                memcpy(gChecksums, buffer, sizeof(gChecksums));
            break;
        case 1:
            if ((ok = ReadPayload(file, buffer, packed, unpacked)))
                for (int i = 0; i < 6; ++i)
                    gInfo[i] = S4ReadLE32(buffer + i * 4);
            break;
        case 2:
            // 0x19C02DD0: header +0x14 = the number of players, then 0x2D
            // bytes per player.
            gSetups.players = (int)extra;
            if ((ok = ReadPayload(file, buffer, packed, unpacked))) {
                if (gSetups.players > kPlayers)
                    gSetups.players = kPlayers;
                for (int p = 0; p < gSetups.players; ++p) {
                    const unsigned char *at = buffer + p * 0x2D;

                    gSetups.player[p].tribe = (int)S4ReadLE32(at);
                    gSetups.player[p].x = (int)S4ReadLE32(at + 4);
                    gSetups.player[p].y = (int)S4ReadLE32(at + 8);
                    memcpy(gSetups.player[p].name, at + 0xC, 0x21);
                }
            }
            break;
        case 3: {
            // 0x19C02EA0: the setup number in the header's last word, then
            // its name (0x21 bytes) and two bytes per player.
            unsigned int setup = extra >> 16;

            if (setup >= kSetups) {
                ok = false;
                break;
            }
            if ((ok = ReadPayload(file, buffer, packed, unpacked))) {
                memcpy(gSetups.setupName[setup], buffer, 0x21);
                if ((int)setup + 1 > gSetups.setups)
                    gSetups.setups = (int)setup + 1;
                memcpy(gSetups.slot[setup], buffer + 0x21, (size_t)gSetups.players * 2);
            }
            break;
        }
        case 4:
            if (!full) {
                skip = true;
                break;
            }
            gPreviewEdge = (int)extra;
            if (gPreviewEdge < 0x80 || gPreviewEdge > 0x400) {
                ok = false;
                break;
            }
            free(gPreview);
            gPreview = (unsigned short *)malloc((size_t)gPreviewEdge * gPreviewEdge * 2 + packed);
            if (gPreview == NULL) {
                fclose(file);
                free(buffer);
                Release();
                *error = kMaMemory;
                return;
            }
            if ((ok = ReadPayload(file, (unsigned char *)gPreview, packed, unpacked)))
                for (int i = 0; i < gPreviewEdge * gPreviewEdge; ++i)
                    gPreview[i] = S4ReadLE16((unsigned char *)&gPreview[i]);
            break;
        case 7:
            gChunk7 = 1;
            skip = true;
            break;
        case 8:
            gChunk8 = 1;
            skip = true;
            break;
        case 9:
            gChunk9 = 1;
            skip = true;
            break;
        case 0x40:
            gEditor = 1;
            skip = true;
            break;
        case 0x41:
            gCampaign = 1;
            skip = true;
            break;
        case 0xB: case 0xC: case 0xE: case 0xF: {
            char *text = gText[type == 0xB ? 0 : type == 0xC ? 1 : type == 0xE ? 2 : 3];

            failure = kMaVersion;
            if ((ok = ReadPayload(file, buffer, packed, unpacked))) {
                unsigned int length = unpacked < kTextSize - 1 ? unpacked : kTextSize - 1;

                memcpy(text, buffer, length);
                text[length] = 0;
            }
            break;
        }
        case 0x10000:
            break;
        default:
            skip = true;
            break;
        }
        if (skip && fseek(file, (long)packed, SEEK_CUR) != 0) {
            ok = false;
            failure = kMaVersion;
        }
        if (type == 0) {
            fclose(file);
            free(buffer);
            gOpen = true;
            *error = kMaOk;
            return;
        }
        if (!ok || fread(head, 1, kChunkHeader, file) != kChunkHeader) {
            fclose(file);
            free(buffer);
            Release();
            *error = ok ? kMaChunk : failure;
            return;
        }
        DecryptHeader(head, kChunkHeader);
    }
}

void MA_CloseMapFile()
{
    Release();
    Reset();
}

void MA_GetNumberOfPlayers(int *players)
{
    *players = gOpen ? gSetups.players : 0;
}

void MA_GetNumberOfSetups(int *setups)
{
    *setups = gOpen ? gSetups.setups : 0;
}

void MA_GetPlayerData(int player, int setup, int *tribe, int *x, int *y, const char **name,
                      const char **setupName, int *kind, int *open, int *team)
{
    if (!gOpen || player <= 0 || player > gSetups.players || setup < 0 || setup >= gSetups.setups) {
        *team = *open = *kind = *y = *x = *tribe = 0;
        *name = *setupName = kEmpty;
        return;
    }
    *tribe = gSetups.player[player - 1].tribe;
    *x = gSetups.player[player - 1].x;
    *y = gSetups.player[player - 1].y;
    // 0x19C02D50 reads the pair's second byte, 0x19C02D70 the first.
    *kind = gSetups.slot[setup][player - 1][1];
    *open = gSetups.slot[setup][player - 1][0] == 0xFF;
    *team = gSetups.slot[setup][player - 1][0];
    *name = gSetups.player[player - 1].name;
    *setupName = gSetups.setupName[setup];
}

void MA_GetMapData(int *size, int *kind, int *flags, int *value, int *empty)
{
    if (!gOpen) {
        *value = *flags = *kind = *size = *empty = 0;
        return;
    }
    *size = (int)gInfo[3];
    *kind = (int)gInfo[0];
    *flags = (int)gInfo[5];
    *value = (int)gInfo[2];
    *empty = (gChunk7 == 0 && gChunk8 == 0) ? 1 : 0;
}

void MA_GetPreviewMapRawData(int *width, int *height, const unsigned short **pixels)
{
    if (gPreview != NULL && gPreviewEdge != 0) {
        *height = *width = gPreviewEdge;
        *pixels = gPreview;
    } else {
        *height = *width = 0;
        *pixels = NULL;
    }
}

void MA_IsEditorMap(int *editor)
{
    *editor = gEditor;
}

void MA_IsCampaignMap(int *campaign)
{
    *campaign = gCampaign;
}

void MA_GetDescriptionText(int index, const char **text)
{
    *text = (gOpen && index >= 0 && index < 4 && gText[index] != NULL) ? gText[index] : kEmpty;
}

void MA_GetDataChecksums(int *first, int *second)
{
    if (!gOpen) {
        *first = *second = 0;
        return;
    }
    *first = S4ReadLE16(gChecksums + 2);
    *second = S4ReadLE16(gChecksums + 4);
}

// Both properties come out as the version-0x28 flag (the original writes
// its answer and then overwrites it with that flag).
void MA_GetMapProperty(int property, int *value)
{
    *value = gVersion28;
}
