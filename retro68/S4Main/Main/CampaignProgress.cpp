// S4_Main.exe: the campaigns' progress (Main\CampaignProgress.cpp,
// inferred), kept in the [MISCDATA2] section of Config\MiscData2.cfg.
// Reconstructed in part: reading. The four main campaigns (1-4) are
// stored enciphered in Data01-Data04 (16 bytes, cipher 0x004E98C0 with a
// CRC check 0x004E99D0); without progress all four are 0, which is what
// a fresh installation has.

#include "S4Main.h"
#include "s4_platform.h"
#include "BaseLib/ConfigManager/ConfigManager.h"

namespace {

int gData05;                           // 0x007B8CB8
int gData06;                           // 0x007B8CCC
int gData07;                           // 0x007B8CB4
int gData01[4];                        // 0x007B8D10: Data01-Data04

int ReadData(const char *key)
{
    return CConfigManager::Instance()->GetInt("MISCDATA2", key, 0);
}

}  // namespace

// 0x004E9470: the number of missions won in campaign 1-24 (1 Romans,
// 2 Vikings, 3 Mayans, 4 Dark Tribe; 5-20 the Mission CDs and add-ons,
// four bits each; 21-24 always complete).
int GetCampaignProgress(int campaign)
{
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
    gData01[0] = ReadData("Data01");
    gData01[1] = ReadData("Data02");
    gData01[2] = ReadData("Data03");
    gData01[3] = ReadData("Data04");
    if ((gData01[0] | gData01[1] | gData01[2] | gData01[3]) == 0)
        return 0;
    S4Log("unported: campaign progress cipher 0x004E98C0 (Data01-Data04 set); taken as 0");
    return 0;
}
