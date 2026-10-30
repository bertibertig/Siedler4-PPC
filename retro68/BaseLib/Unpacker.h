// The Blue Byte decompressor (LZ + adaptive Huffman) that packs game.lib
// entries, map/save chunks and the archives' data, reconstructed. The
// original source file is not named in the binary; the name is ours
// (re/symbols/functions.csv). Format: re/formats/map.md "Payload".
#ifndef BASELIB_UNPACKER_H
#define BASELIB_UNPACKER_H

// The decoder state, 0x98 bytes in the original (offsets in comments).
struct CUnpacker {
    unsigned char *history;        // +0x00 64 KB ring of the output
    unsigned int position;         // +0x04 bytes written into the ring
    short *frequency;              // +0x08 0x112 symbol counters
    struct {
        int bits;                  // code length of the group
        int base;                  // first symbol slot of the group
    } group[16];                   // +0x0C
    short *symbols;                // +0x8C symbols, most frequent first
    unsigned int bitBuffer;        // +0x90 MSB first
    int bitCount;                  // +0x94
};

CUnpacker *UnpackerCreate();       // S4_Main.exe 0x00589230
void UnpackerDestroy(CUnpacker *unpacker);  // 0x00589270
// One stream (0x00589250 -> 0x005A0CE0): decodes from input into output
// until the end symbol; on success the counts hold what is left of each.
int UnpackerStep(CUnpacker *unpacker, unsigned char *output, int *outputLeft,
                 const unsigned char *input, int *inputLeft);
// The whole-buffer form the callers use (MapAccess.dll 0x19C023D0): the
// packed bytes in buffer are replaced by the unpacked ones. buffer must
// hold max(packed, unpacked) bytes. Returns 1 on success.
int UnpackBuffer(unsigned char *buffer, unsigned int packed, unsigned int unpacked);

#endif
