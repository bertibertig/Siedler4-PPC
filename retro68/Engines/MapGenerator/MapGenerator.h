// MapGenerator.dll: the random map generator. S4_Main gives it a host
// (CMapGeneratorHost 0x004F1640, IMapGeneratorHost below) and the
// parameters of the random map screen; InitRandomMap places the players
// on a coarse land/sea plan, CreatePreview paints that plan for the
// screen, GenerateRandomMap builds the landscape (4 bytes per tile:
// height, terrain type, flags, -) and the resources (objects byte 3) and
// places trees, stones and decoration through the host.
//
// The DLL runs the x87 with 24-bit precision and rounding toward zero
// (_controlfp(0xA031F, 0x30F031F) in all three entry points); the port
// cuts every float result the same way (S4Main/X87.h). Its random numbers
// are seed = seed * 0x6C078965 + 1, value = seed >> 16. pow() is only
// ever called with exponent 2 or 3 on small integers (exact).
#ifndef MAPGENERATOR_H
#define MAPGENERATOR_H

#include <stdint.h>

// The host's vtable order (S4_Main 0x005E8DF8).
class IMapGeneratorHost {
public:
    virtual int Version() = 0;                          // +0x00 (2)
    virtual void Alloc(int size) = 0;                   // +0x04
    virtual void Finish() = 0;                          // +0x08
    virtual int GetSize() = 0;                          // +0x0C
    virtual uint8_t *GetLandscape() = 0;                // +0x10
    virtual uint8_t *GetObjects() = 0;                  // +0x14
    virtual bool PlaceObject(int x, int y, int type) = 0;  // +0x18
    virtual void SetStart(int player, int x, int y) = 0;   // +0x1C
    virtual bool Flag20() = 0;                          // +0x20 (S4_Main: false)
    virtual ~IMapGeneratorHost() {}                     // +0x24
};

// SRandomMapParams (0xB8 bytes, little-endian in the original; the port
// keeps the fields the DLL reads).
struct SRandomMapParams {
    uint32_t seed;          // +0x04
    int32_t size;           // +0x08 (the host clamps it)
    int32_t land;           // +0x0C land share in percent
    uint8_t resources;      // +0x10 5, 10, 15
    uint32_t mirror;        // +0x14 bit 0 diagonal, bit 1 point
    uint8_t players;        // +0x20
    uint8_t noObjects;      // +0x24 nonzero: no trees, stones, deco
    struct {
        int32_t value;      // +0x2C + 0x10 * i
        uint8_t flag;       // +0x30 + 0x10 * i (bit 0)
    } player[9];
};

void InitRandomMap(IMapGeneratorHost *host, const SRandomMapParams *params);  // 0x1A8031A0
void CreatePreview(IMapGeneratorHost *host, uint16_t *preview, int side);     // 0x1A8035C0
bool GenerateRandomMap(IMapGeneratorHost *host);                              // 0x1A8042B0
int GetRandomMapGeneratorInterfaceVersion();                                  // 0x1A8059E0

#endif
