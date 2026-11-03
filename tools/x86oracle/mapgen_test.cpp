// The port's MapGenerator at the DLL boundary, for comparison with
// mapgen_ref.py --raw (same files, same parameters):
//
//   g++ -O2 -I retro68/S4Main -I retro68/Engines/MapGenerator
//       tools/x86oracle/mapgen_test.cpp retro68/Engines/MapGenerator/MapGenerator.cpp \
//       -o $S/mapgen_test
//   $S/mapgen_test OUTDIR SEED SIZE PLAYERS LAND RESOURCES MIRROR NOOBJECTS
//   cmp OUTDIR/landscape.bin REF/landscape.bin  (and objects.bin,
//   places.txt, starts.txt, preview.rgb555)
//
// LAND is params +0x0C (the generator adds 9), SIZE is clamped like the
// S4_Main host does.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#include "MapGenerator.h"

class CRecordingHost : public IMapGeneratorHost {
public:
    CRecordingHost(int size, int players) : m_size(size), m_players(players) {}
    int Version() { return 2; }
    void Alloc(int)
    {
        m_landscape.assign(m_size * m_size * 4, 0);
        for (int i = 0; i < m_size * m_size; i++)
            m_landscape[i * 4 + 1] = 7;
        m_objects.assign(m_size * m_size * 4, 0);
    }
    void Finish()
    {
        m_rawLandscape = m_landscape;
        m_rawObjects = m_objects;
    }
    int GetSize() { return m_size; }
    uint8_t *GetLandscape() { return &m_landscape[0]; }
    uint8_t *GetObjects() { return &m_objects[0]; }
    bool PlaceObject(int x, int y, int type)
    {
        char line[64];
        snprintf(line, sizeof line, "%d %d %d\n", x, y, type);
        m_places += line;
        return true;
    }
    void SetStart(int player, int x, int y)
    {
        if (player > 0 && player < 9) {
            m_startX[player] = x;
            m_startY[player] = y;
            m_hasStart[player] = true;
        }
    }
    bool Flag20() { return false; }

    int m_size, m_players;
    std::vector<uint8_t> m_landscape, m_objects, m_rawLandscape, m_rawObjects;
    std::string m_places;
    int m_startX[9], m_startY[9];
    bool m_hasStart[9] = {};
};

static void Save(const std::string &path, const void *data, size_t size)
{
    FILE *f = fopen(path.c_str(), "wb");
    if (!f) {
        perror(path.c_str());
        exit(1);
    }
    fwrite(data, 1, size, f);
    fclose(f);
}

int main(int argc, char **argv)
{
    if (argc != 9) {
        fprintf(stderr, "usage: %s OUTDIR SEED SIZE PLAYERS LAND RESOURCES MIRROR NOOBJECTS\n",
                argv[0]);
        return 2;
    }
    std::string out = argv[1];
    SRandomMapParams params;
    memset(&params, 0, sizeof params);
    params.seed = (uint32_t)strtoul(argv[2], 0, 0);
    int size = atoi(argv[3]);
    int players = atoi(argv[4]);
    params.land = atoi(argv[5]);
    params.resources = (uint8_t)atoi(argv[6]);
    params.mirror = (uint32_t)strtoul(argv[7], 0, 0);
    params.noObjects = (uint8_t)atoi(argv[8]);
    size = size < 0x40 ? 0x40 : size > 0x400 ? 0x400 : size;
    size &= ~0x3F;
    players = players < 1 ? 1 : players > 9 ? 9 : players;
    params.size = size;
    params.players = (uint8_t)players;
    for (int i = 0; i < 9; i++)
        params.player[i].value = -1;

    CRecordingHost host(size, players);
    InitRandomMap(&host, &params);
    std::vector<uint16_t> preview(160 * 160);
    CreatePreview(&host, &preview[0], 160);
    std::vector<uint8_t> le(preview.size() * 2);
    for (size_t i = 0; i < preview.size(); i++) {
        le[i * 2] = (uint8_t)preview[i];
        le[i * 2 + 1] = (uint8_t)(preview[i] >> 8);
    }
    bool ok = GenerateRandomMap(&host);
    Save(out + "/preview.rgb555", &le[0], le.size());
    Save(out + "/landscape.bin", &host.m_rawLandscape[0], host.m_rawLandscape.size());
    Save(out + "/objects.bin", &host.m_rawObjects[0], host.m_rawObjects.size());
    Save(out + "/places.txt", host.m_places.data(), host.m_places.size());
    std::string starts;
    for (int p = 1; p < 9; p++)
        if (host.m_hasStart[p]) {
            char line[64];
            snprintf(line, sizeof line, "%d %d %d\n", p, host.m_startX[p], host.m_startY[p]);
            starts += line;
        }
    Save(out + "/starts.txt", starts.data(), starts.size());
    printf("generated: %d size %d\n", ok ? 1 : 0, size);
    return 0;
}
