// The Blue Byte decompressor, reconstructed (see Unpacker.h). S4_Main.exe
// and MapAccess.dll carry the same code: S4_Main 0x00589230/0x00589250/
// 0x00589270 (create/step/destroy) over 0x005A0C10, 0x005A0B40,
// 0x005A0CE0; MapAccess 0x19C030D0/0x19C030F0/0x19C03110 over 0x19C052D0,
// 0x19C05200, 0x19C053A0, 0x19C04790, 0x19C046D0. Verified byte for byte
// against MapAccess's copy in the x86 oracle (tools/x86oracle/
// test_unpacker.py).
//
// The stream: an MSB-first bit reader; 4 bits select one of 16 code
// groups, the group's length gives the slot of a symbol in a table kept
// sorted by frequency. Symbols 0-0xFF are literals, 0x100-0x10F match
// lengths, 0x110 re-sorts the table and reads new group lengths, 0x111
// ends the stream. Matches copy from a 64 KB ring of the output.

#include <string.h>

#include "Unpacker.h"

namespace {

const int kSymbols = 0x112;

// Match lengths of the symbols 0x108-0x10F: extra bits and base.
const struct { int bits, base; } kLength[8] = {
    {1, 8}, {2, 10}, {3, 14}, {4, 22}, {5, 38}, {6, 70}, {7, 134}, {8, 262}};
// Distance classes (3 bits): extra bits and base in units of 0x200.
const struct { int bits, base; } kDistance[8] = {
    {0, 0}, {0, 1}, {1, 2}, {2, 4}, {3, 8}, {4, 16}, {5, 32}, {6, 64}};
// Code lengths of the 16 groups before the first 0x110.
const int kInitialGroupBits[16] = {2, 3, 3, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 5, 5, 5};

// x86 shifts use the count modulo 32; so do these.
inline unsigned int Shl(unsigned int value, int count) { return value << (count & 31); }
inline unsigned int Shr(unsigned int value, int count) { return value >> (count & 31); }

inline void Feed(CUnpacker *u, unsigned char byte)
{
    u->bitBuffer |= Shl(byte, 24 - u->bitCount);
    u->bitCount += 8;
}

inline unsigned int Take(CUnpacker *u, int count)
{
    unsigned int value = Shr(u->bitBuffer, 32 - count);

    u->bitBuffer = Shl(u->bitBuffer, count);
    u->bitCount -= count;
    return value;
}

// 0x19C046D0: shell sort (gaps 40, 13, 4, 1) of (symbol, count) pairs,
// most frequent first, equal counts by higher symbol first. item is
// 1-based like the original's.
struct Pair {
    short symbol, count;
};

void SortPairs(Pair *item, int n)
{
    int gap = 40, i = 40;

    for (;;) {
        while (++i > n) {
            i = gap / 3;
            gap = i;
            if (i < 1)
                return;
        }
        Pair key = item[i];
        int j = i;

        if (gap < i) {
            do {
                int order = item[j - gap].count - key.count;

                if (order == 0)
                    order = item[j - gap].symbol - key.symbol;
                if (order >= 0)
                    break;
                item[j] = item[j - gap];
                j -= gap;
            } while (gap < j);
        }
        item[j] = key;
    }
}

// 0x19C04790: the symbols sorted by their counts, which are halved.
void SortSymbols(CUnpacker *u)
{
    Pair pair[kSymbols + 1];
    int i;

    for (i = 0; i < kSymbols; ++i) {
        pair[i + 1].symbol = (short)i;
        pair[i + 1].count = u->frequency[i];
        u->frequency[i] = (short)(u->frequency[i] >> 1);
    }
    SortPairs(pair, kSymbols);
    for (i = 0; i < kSymbols; ++i)
        u->symbols[i] = pair[i + 1].symbol;
}

void CopyFromRing(const CUnpacker *u, unsigned char *out, unsigned int from, unsigned int count)
{
    from &= 0xFFFF;
    if ((int)(from + count) < 0x10001) {
        memcpy(out, u->history + from, count);
    } else {
        unsigned int first = 0x10000 - from;

        memcpy(out, u->history + from, first);
        memcpy(out + first, u->history, count - first);
    }
}

}  // namespace

// 0x00589230 -> 0x005A0C10 (MapAccess 0x19C052D0), 0x005A0B40.
CUnpacker *UnpackerCreate()
{
    CUnpacker *u = new CUnpacker;
    int i, n, base;

    u->history = new unsigned char[0x10000];
    memset(u->history + 0xFF00, 0, 0x100);
    u->position = 0;
    u->frequency = new short[kSymbols];
    memset(u->frequency, 0, kSymbols * sizeof(short));
    // The initial order (0x00667BE0): match lengths, then 0, ' ', '0',
    // 0xFF, the other bytes in order, the two control symbols.
    u->symbols = new short[kSymbols];
    n = 0;
    for (i = 0x100; i < 0x110; ++i)
        u->symbols[n++] = (short)i;
    u->symbols[n++] = 0;
    u->symbols[n++] = 32;
    u->symbols[n++] = 48;
    u->symbols[n++] = 255;
    for (i = 1; i < 255; ++i)
        if (i != 32 && i != 48)
            u->symbols[n++] = (short)i;
    u->symbols[n++] = 0x110;
    u->symbols[n++] = 0x111;
    // The groups (0x00667B60).
    for (i = 0, base = 0; i < 16; ++i) {
        u->group[i].bits = kInitialGroupBits[i];
        u->group[i].base = base;
        base += 1 << kInitialGroupBits[i];
    }
    u->bitBuffer = 0;
    u->bitCount = 0;
    return u;
}

// 0x00589270
void UnpackerDestroy(CUnpacker *u)
{
    if (u == NULL)
        return;
    delete[] u->symbols;
    delete[] u->frequency;
    delete[] u->history;
    delete u;
}

// 0x005A0CE0 (MapAccess 0x19C053A0). The bit buffer carries over between
// calls, its count does not (as in the original).
int UnpackerStep(CUnpacker *u, unsigned char *out, int *outputLeft, const unsigned char *in,
                 int *inputLeft)
{
    unsigned char *const outEnd = out + *outputLeft;
    const unsigned char *const inEnd = in + *inputLeft;

    u->bitCount = 0;
    for (;;) {
        int symbol, index;

        if (u->bitCount < 4) {
            if (in >= inEnd)
                goto starved;
            Feed(u, *in++);
        }
        index = (int)Take(u, 4);
        if (u->group[index].bits == 0) {
            symbol = u->symbols[u->group[index].base];
        } else {
            unsigned int value;
            int slot;

            if (u->bitCount < u->group[index].bits) {
                if (in >= inEnd)
                    goto starved;
                Feed(u, *in++);
            }
            value = Take(u, u->group[index].bits);
            if ((int)value < 0)
                return 0;
            slot = u->group[index].base + (int)value;
            if (slot > 0x111)
                return 0;
            symbol = u->symbols[slot];
        }
        u->frequency[symbol] = (short)(u->frequency[symbol] + 1);

        if (symbol < 0x100) {
            if (out >= outEnd)
                return 0;
            *out++ = (unsigned char)symbol;
            u->history[u->position & 0xFFFF] = (unsigned char)symbol;
            u->position++;
            continue;
        }
        if (symbol == 0x110) {
            // New order, then 16 group lengths, each the previous one plus
            // a unary count of 0 bits ended by a 1 bit.
            int bits = 0, base = 0;

            SortSymbols(u);
            for (index = 0; index < 16; ++index) {
                int zeros = 0;

                for (;;) {
                    unsigned int top;

                    if (u->bitCount <= 0) {
                        if (in >= inEnd) {
                            u->bitCount = 0;
                            break;
                        }
                        Feed(u, *in++);
                    }
                    top = u->bitBuffer;
                    u->bitBuffer <<= 1;
                    u->bitCount--;
                    if ((int)top < 0)
                        break;
                    zeros++;
                }
                bits += zeros;
                u->group[index].bits = bits;
                u->group[index].base = base;
                base += (int)Shl(1, bits);
            }
            continue;
        }
        if (symbol == 0x111) {
            *outputLeft = (int)(outEnd - out);
            *inputLeft = (int)(inEnd - in);
            return 1;
        }

        // A match: its length, a 3-bit distance class, then 8 high and
        // class+1 low distance bits.
        int length, extra, distanceClass;
        unsigned int value, high, distance, count;

        if (symbol < 0x108) {
            length = symbol - 0x100;
        } else {
            extra = kLength[symbol - 0x108].bits;
            if (u->bitCount < extra) {
                if (in >= inEnd)
                    goto starved;
                Feed(u, *in++);
            }
            value = Take(u, extra);
            if ((int)value < 0)
                return 0;
            length = kLength[symbol - 0x108].base + (int)value;
        }
        if (u->bitCount < 3) {
            if (in >= inEnd)
                goto starved;
            Feed(u, *in++);
        }
        distanceClass = (int)Take(u, 3);
        high = 0;
        extra = kDistance[distanceClass].bits + 9;
        if (extra > 8) {
            extra = kDistance[distanceClass].bits + 1;
            if (u->bitCount < 8 && in >= inEnd) {
                u->bitCount = 0;
                high = 0xFFFFFFFF;
            } else {
                if (u->bitCount < 8)
                    Feed(u, *in++);
                high = Take(u, 8);
            }
            high = Shl(high, extra);
        }
        if (u->bitCount < extra) {
            if (in >= inEnd)
                goto starved;
            Feed(u, *in++);
        }
        value = Take(u, extra);
        if ((int)value < 0)
            return 0;
        distance = (value | high) + (unsigned int)kDistance[distanceClass].base * 0x200;
        count = (unsigned int)length + 4;
        if (outEnd < out + count)
            return 0;
        if ((int)count < (int)distance) {
            CopyFromRing(u, out, u->position - distance, count);
        } else {
            // Overlapping: the distance's worth from the ring, the rest
            // repeats the output byte by byte. (Corrupt data with a
            // distance beyond the ring crashed the original.)
            if (distance > 0x10000)
                return 0;
            CopyFromRing(u, out, u->position - distance, distance);
            for (int i = 0; i < (int)(count - distance); ++i)
                out[i + distance] = out[i];
        }
        // The copied bytes go into the ring as well.
        unsigned int at = u->position & 0xFFFF;

        if ((int)(at + count) < 0x10001) {
            memcpy(u->history + at, out, count);
        } else {
            unsigned int first = 0x10000 - at;

            memcpy(u->history + at, out, first);
            memcpy(u->history, out + first, count - first);
        }
        u->position += count;
        out += count;
    }

starved:
    u->bitCount = 0;
    return 0;
}

// MapAccess.dll 0x19C023D0: unpacks in place through a copy of the packed
// bytes, stream after stream while input is left.
int UnpackBuffer(unsigned char *buffer, unsigned int packed, unsigned int unpacked)
{
    unsigned int size;
    unsigned char *copy;
    CUnpacker *u;
    int outputLeft, inputLeft, ok;

    if (unpacked == 0xFFFFFFFF)
        return 1;                  // the original returns 0xFFFFFF01 here
    size = (int)unpacked < (int)packed ? packed : unpacked;
    copy = new unsigned char[size];
    memcpy(copy, buffer, size);
    u = UnpackerCreate();
    outputLeft = (int)unpacked;
    inputLeft = (int)packed;
    ok = UnpackerStep(u, buffer, &outputLeft, copy, &inputLeft);
    while (inputLeft != 0 && ok)
        ok = UnpackerStep(u, buffer + (unpacked - outputLeft), &outputLeft,
                          copy + (packed - inputLeft), &inputLeft);
    UnpackerDestroy(u);
    delete[] copy;
    return ok != 0;
}
