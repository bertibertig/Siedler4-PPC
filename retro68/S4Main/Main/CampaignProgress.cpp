// S4_Main.exe: the campaigns' progress (Main\CampaignProgress.cpp,
// inferred; the traces name CGameSettings.cpp), kept in the [MISCDATA2]
// section of Config\MiscData2.cfg. The four main campaigns (1-4) are
// stored enciphered in Data01-Data04 (16 bytes, the ints' little-endian
// bytes: campaign n in byte 4(n-1), a CRC in bytes 3, 6, 9 and 14; cipher
// 0x004E98C0, CRC 0x004E99D0); without progress all four are 0, which is
// what a fresh installation has. Data05-Data07 hold the add-on campaigns
// as plain 4-bit fields.

#include <string.h>

#include "S4Main.h"
#include "s4_platform.h"
#include "ExeData.h"
#include "BB_Support/BBSupport.h"
#include "BaseLib/ConfigManager/ConfigManager.h"

namespace {

int gData05;                           // 0x007B8CB8
int gData06;                           // 0x007B8CCC
int gData07;                           // 0x007B8CB4
unsigned char gData01[16];             // 0x007B8D10: Data01-Data04

const char kSection[] = "MISCDATA2";
const char *const kMainKeys[4] = {"Data01", "Data02", "Data03", "Data04"};

int ReadData(const char *key)
{
    return CConfigManager::Instance()->GetInt(kSection, key, 0);
}

void WriteData(const char *key, int value)
{
    CConfigManager::Instance()->SetInt(kSection, key, value);
}

void SaveData()
{
    CConfigManager::Instance()->Save(kSection, "Config\\MiscData2.cfg");
}

// The stream cipher of BaseLib (0x00589290 constructor, 0x00589340 key,
// 0x00589600 one byte): three LFSRs as in Schneier's "Applied
// Cryptography"; each key byte is the XOR of the clocked registers' bits.
class CCrypt {
public:
    CCrypt()
        : m_a(0x13579BDF), m_b(0x2468ACE0), m_c(0xFDB97531)
    {
    }

    // 0x00589340: the key repeated to 12 characters ("Default Seed" when
    // empty), four characters per register, sign-extended as chars.
    void SetKey(const char *key, unsigned int length)
    {
        char padded[12];

        if (length == 0) {
            key = "Default Seed";
            length = 12;
        }
        for (unsigned int i = 0; i < 12; ++i)
            padded[i] = key[i < length ? i : i % length];
        for (int i = 0; i < 4; ++i) {
            m_a = (m_a << 8) | (unsigned int)(int)(signed char)padded[i];
            m_b = (m_b << 8) | (unsigned int)(int)(signed char)padded[i + 4];
            m_c = (m_c << 8) | (unsigned int)(int)(signed char)padded[i + 8];
        }
        if (m_a == 0)
            m_a = 0x13579BDF;
        if (m_b == 0)
            m_b = 0x2468ACE0;
        if (m_c == 0)
            m_c = 0xFDB97531;
    }

    // 0x00589600
    void Apply(unsigned char &byte)
    {
        unsigned int outB = m_b & 1, outC = m_c & 1;
        unsigned char key = 0;

        for (int i = 0; i < 8; ++i) {
            if (m_a & 1) {
                m_a = ((0x80000062u ^ m_a) >> 1) | 0x80000000u;
                if (m_b & 1) {
                    m_b = ((0x40000020u ^ m_b) >> 1) | 0xC0000000u;
                    outB = 1;
                } else {
                    m_b = (m_b >> 1) & 0x3FFFFFFFu;
                    outB = 0;
                }
            } else {
                m_a = (m_a >> 1) & 0x7FFFFFFFu;
                if (m_c & 1) {
                    m_c = ((0x10000002u ^ m_c) >> 1) | 0xF0000000u;
                    outC = 1;
                } else {
                    m_c = (m_c >> 1) & 0x0FFFFFFFu;
                    outC = 0;
                }
            }
            key = (unsigned char)((key << 1) | (outB ^ outC));
        }
        byte ^= key;
    }

private:
    unsigned int m_a, m_b, m_c;
};

// 0x004E98C0: enciphers or deciphers in place with the key at 0x00655598.
void Crypt(unsigned char *data, unsigned int size)
{
    unsigned int keySize = 0;
    const unsigned char *key = GetExeTable("progresskey", &keySize);
    CCrypt crypt;

    if (key == NULL)
        S4Log("CampaignProgress: S4ExeData.dat has no progresskey");
    unsigned int length = 0;

    while (key != NULL && length < keySize && key[length] != 0)
        length++;
    crypt.SetKey((const char *)key, length);
    for (unsigned int i = 0; i < size; ++i)
        crypt.Apply(data[i]);
}

// 0x004E99D0: CRC-16/ARC (the table 0x00A34120 is built at start-up by
// 0x004E9A40 from the polynomial 0x8005, reflected), its two bytes
// swapped.
unsigned int Crc(const unsigned char *data, int size)
{
    static unsigned short table[256];
    static bool built;
    unsigned int crc = 0;

    if (!built) {
        for (unsigned int i = 0; i < 256; ++i) {
            unsigned int value = i;

            for (int bit = 0; bit < 8; ++bit)
                value = (value & 1) ? (value >> 1) ^ 0xA001 : value >> 1;
            table[i] = (unsigned short)value;
        }
        built = true;
    }
    for (int i = 0; i < size; ++i)
        crc = (crc >> 8) ^ table[(crc ^ data[i]) & 0xFF];
    return ((crc & 0xFF) << 8) | ((crc >> 8) & 0xFF);
}

void ToBytes(unsigned char *bytes, int value)
{
    bytes[0] = (unsigned char)value;
    bytes[1] = (unsigned char)(value >> 8);
    bytes[2] = (unsigned char)(value >> 16);
    bytes[3] = (unsigned char)(value >> 24);
}

int FromBytes(const unsigned char *bytes)
{
    return (int)((unsigned int)bytes[0] | (unsigned int)bytes[1] << 8 |
                 (unsigned int)bytes[2] << 16 | (unsigned int)bytes[3] << 24);
}

}  // namespace

// 0x004E9470: the number of missions won in campaign 1-24 (1 Romans,
// 2 Vikings, 3 Mayans, 4 Dark Tribe; 5-20 the Mission CDs and add-ons,
// four bits each; 21-24 always complete).
int GetCampaignProgress(int campaign)
{
    unsigned char any = 0;
    unsigned int stored;

    if (campaign >= 5 && campaign < 11) {
        gData05 = ReadData("Data05");
        if (campaign == 10)
            return (int)((unsigned int)gData05 >> 31);
        return (gData05 >> ((campaign - 5) * 4)) & 0xF;
    }
    if (campaign >= 11 && campaign < 17) {
        gData06 = ReadData("Data06");
        return (gData06 >> ((campaign - 11) * 4)) & 0xF;
    }
    if (campaign >= 17 && campaign < 21) {
        gData07 = ReadData("Data07");
        return (gData07 >> ((campaign - 17) * 4)) & 0xF;
    }
    if (campaign >= 21 && campaign < 25)
        return 0xF;
    for (int i = 0; i < 4; ++i)
        ToBytes(gData01 + 4 * i, ReadData(kMainKeys[i]));
    for (int i = 0; i < 16; ++i)
        any |= gData01[i];
    if (any == 0)
        return 0;
    Crypt(gData01, 16);
    stored = (unsigned int)gData01[3] | (unsigned int)gData01[6] << 8 |
             (unsigned int)gData01[9] << 16 | (unsigned int)gData01[14] << 24;
    gData01[3] = gData01[6] = gData01[9] = gData01[14] = 0;
    if (stored != Crc(gData01, 16)) {
        BBSupportTracePrintF(2, "CGameSettings.cpp: CRC of campaign data is wrong!");
        return 0;
    }
    return gData01[4 * (campaign - 1)];
}

// 0x004E9640: campaign's progress becomes missions (after a won mission);
// the add-ons' fields are plain, the main campaigns' bytes get a new CRC
// and are enciphered. Every Mission CD campaign (5-9) complete (0x33555)
// marks campaign 10 as well.
void SetCampaignProgress(int campaign, int missions)
{
    for (;;) {
        int current = GetCampaignProgress(campaign);

        if (missions < current)
            BBSupportTracePrintF(2, "CGameSettings.cpp: Campaign state is lowered from %d to %d (campaign %d)",
                                 current, missions, campaign);
        if (campaign < 5)
            break;
        if (campaign > 20) {
            // The original writes byte 4(n-1) past the 16 bytes here.
            S4Log("CampaignProgress: campaign %d cannot be set", campaign);
            return;
        }
        if (campaign == 10) {
            if (missions == 0)
                return;
            gData05 |= (int)0x80000000;
            WriteData("Data05", gData05);
            SaveData();
            return;
        }
        if (campaign >= 11) {
            int shift = campaign < 17 ? (campaign - 11) * 4 : (campaign - 17) * 4;
            int &data = campaign < 17 ? gData06 : gData07;

            data = (int)(((unsigned int)data & ~(0xFu << shift)) | ((unsigned int)missions << shift));
            WriteData(campaign < 17 ? "Data06" : "Data07", data);
            SaveData();
            return;
        }
        gData05 = (int)(((unsigned int)gData05 & ~(0xFu << ((campaign - 5) * 4))) |
                        ((unsigned int)missions << ((campaign - 5) * 4)));
        WriteData("Data05", gData05);
        SaveData();
        if ((gData05 & 0x7FFFFFFF) != 0x33555)
            return;
        campaign = 10;
        missions = 1;
    }
    unsigned int crc;

    if (campaign < 1)
        return;
    gData01[4 * (campaign - 1)] = (unsigned char)missions;
    crc = Crc(gData01, 16);
    gData01[3] = (unsigned char)crc;
    gData01[6] = (unsigned char)(crc >> 8);
    gData01[9] = (unsigned char)(crc >> 16);
    gData01[14] = (unsigned char)(crc >> 24);
    Crypt(gData01, 16);
    for (int i = 0; i < 4; ++i)
        WriteData(kMainKeys[i], FromBytes(gData01 + 4 * i));
    SaveData();
}
