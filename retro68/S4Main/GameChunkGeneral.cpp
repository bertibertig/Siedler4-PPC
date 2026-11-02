// S4_Main.exe: CGameChunkGeneral, see GameChunkGeneral.h.

#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "ExtraCD.h"
#include "MapFile.h"
#include "GameChunkGeneral.h"

namespace {

enum { kChunk = 0x82, kOpenMark = 0x2D642B9B, kCloseMark = 0x2D642B9C, kPlayers = 8 };

// The memory stream 0x00408140 the chunk is read through: raw
// little-endian fields.
class CStream {
public:
    CStream(const unsigned char *data, unsigned int size) : m_pData(data), m_nSize(size), m_nPos(0), m_bOk(true) {}

    void Read(void *target, unsigned int length)
    {
        if (!m_bOk || m_nSize - m_nPos < length) {
            m_bOk = false;
            memset(target, 0, length);
            return;
        }
        memcpy(target, m_pData + m_nPos, length);
        m_nPos += length;
    }
    unsigned int ReadInt()
    {
        unsigned char word[4];

        Read(word, 4);
        return S4ReadLE32(word);
    }
    void Skip(unsigned int length)
    {
        if (m_nSize - m_nPos < length)
            m_bOk = false;
        else
            m_nPos += length;
    }
    // vtable +0x0C: the next four bytes must be the mark.
    void Mark(unsigned int mark)
    {
        if (ReadInt() != mark)
            m_bOk = false;
    }
    bool Ok() const { return m_bOk; }

private:
    const unsigned char *m_pData;
    unsigned int m_nSize, m_nPos;
    bool m_bOk;
};

}  // namespace

// From version 3 on: the fields, the eight players (0x00407750: version
// 1 with 0x51 bytes, else only the version), the campaign byte (0x19 and
// above count as 0) and a closing mark. Versions 4 and 5 add more blocks
// the list does not need.
bool ReadGameChunkGeneral(const unsigned char *data, unsigned int size, SGameChunkGeneral &chunk)
{
    CStream stream(data, size);

    memset(&chunk, 0, sizeof(chunk));
    stream.Mark(kOpenMark);
    unsigned int version = stream.ReadInt();

    if (version > 2) {
        chunk.m_nVersion = stream.ReadInt();
        chunk.m_nKind = (int)stream.ReadInt();
        stream.Skip(4 * 4);            // +0x14 .. +0x20
        stream.Skip(0x40);             // +0x24: the player's name (UTF-16)
        stream.Read(chunk.m_mapPath, sizeof(chunk.m_mapPath));
        stream.Read(chunk.m_date, sizeof(chunk.m_date));
        stream.Skip(4 + 4);            // +0x180, +0x184
        for (int i = 0; i < kPlayers; ++i) {
            if (stream.ReadInt() == 1)
                stream.Skip(4 + 0x40 + 4 + 4 + 4 + 1);
        }
        stream.Skip(4 * 4);            // +0x428, +0x838, +0x848, +0x84C
        unsigned char campaign;

        stream.Read(&campaign, 1);
        chunk.m_nCampaign = campaign >= 0x19 ? 0 : campaign;
        stream.Skip(4);                // +0x0C
        stream.Mark(kCloseMark);
    }
    chunk.m_mapPath[sizeof(chunk.m_mapPath) - 1] = 0;
    chunk.m_date[sizeof(chunk.m_date) - 1] = 0;
    return stream.Ok();
}

bool LoadGameChunkGeneral(const char *path, SGameChunkGeneral &chunk)
{
    unsigned int size;
    unsigned char *data = MapFileLoadChunk(path, kChunk, &size);

    if (data == NULL)
        return false;
    bool read = ReadGameChunkGeneral(data, size, chunk);

    delete[] data;
    if (!read || (chunk.m_nVersion & 0xFFFF) != 8)
        return false;
    unsigned int products = chunk.m_nVersion;

    if ((products & 0xFF0000) == 0)
        return true;
    bool missionCD = g_pMissionCD != NULL && g_pMissionCD->IsAvailable();
    bool addOn = g_pAddOn != NULL && g_pAddOn->IsAvailable();
    bool missionCD2 = g_pMissionCD2 != NULL && g_pMissionCD2->IsAvailable();
    bool missionCD3 = g_pMissionCD3 != NULL && g_pMissionCD3->IsAvailable();
    bool ok = (products & 0x10000) == 0 || missionCD;

    if (products & 0xA0000)
        ok = ok && addOn;
    if (products & 0x40000)
        ok = ok && (addOn || missionCD2 || missionCD3);
    if (products & 0x500000)
        ok = ok && missionCD2;
    if (products & 0x200000)
        ok = ok && (missionCD2 || missionCD3);
    if (products & 0x800000)
        ok = ok && missionCD3;
    return ok;
}
