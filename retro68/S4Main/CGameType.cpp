// S4_Main.exe CGameType.cpp: CGameSettings (see CGameType.h), reconstructed as far
// as the map selection reads it.

#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "CGameType.h"
#include "S4Main.h"
#include "StringEngineEx.h"
#include "MapAccess/MapAccess.h"
#include "Main/RandomMap.h"
#include "BB_Support/BBSupport.h"

CGameSettings::CGameSettings() : m_pPreview(NULL)
{
    Reset();
}

CGameSettings::~CGameSettings()
{
    free(m_pPreview);
}

void CGameSettings::Reset()
{
    m_gameName.erase();
    m_nSize = m_nEditable = m_nResources = 0;
    m_nHostAddress = 0;
    m_nPlayerSlots = 0;
    m_nGameKind = 1;
    m_bLobby = false;
    m_nTeams = 0;
    memset(m_nTeamPlayers, 0, sizeof(m_nTeamPlayers));
    for (int i = 0; i < kSettingsPlayers; ++i) {
        m_nSlotKind[i] = 0;
        m_name[i].erase();
        m_nTeam[i] = 0;
        m_nAddress[i] = 0;
        m_nPlayerId[i] = 0;
        m_nStartX[i] = m_nStartY[i] = 0;
        m_nTribe[i] = 5;
        m_nColour[i] = 0;
        m_nLogo[i] = i;
        m_nPing[i] = 0;
        m_n1D0[i] = 0;
        m_bFree[i] = true;
        m_nReady[i] = 0;
        m_prefix[i].erase();
        m_nSwap[i] = -1;
    }
    m_nGameFlags = 0;
    m_nHumans = 0;
    memset(m_bClosed, 0, sizeof(m_bClosed));
    memset(m_bHuman, 0, sizeof(m_bHuman));
    memset(m_bRandomTribe, 0, sizeof(m_bRandomTribe));
    m_mapPath.erase();
    m_setupName.erase();
    m_description.erase();
    m_tips.erase();
    m_title.erase();
    m_goal.erase();
    m_bSingle = true;
    m_n2B4 = 0;
    m_b2BC = false;
    m_n2C0 = -1;
    m_nPlayers = 0;
    m_bMultiplayer = m_bSinglePlayer = false;
    m_nMode = 0;
    m_bFreeTeams = m_bFlag5 = m_bAlone = m_bConflict = m_bCooperation = false;
    m_bPreview = m_bFlag0 = m_bFlag1 = m_bNoFlag2 = false;
    m_nSetups = 0;
    m_bEditor = m_bCampaign = false;
    free(m_pPreview);
    m_pPreview = NULL;
    m_nPreviewWidth = m_nPreviewHeight = 0;
    m_nLocalSlot = -1;
    m_bHostOfGame = m_bGameCenter = m_bPrefixes = false;
    m_b4A4 = m_b4AD = false;
    m_bProduct1 = m_bProduct2 = m_bProduct3 = m_bProduct4 = false;
    m_nChecksum1 = m_nChecksum2 = 0;
}

// 0x004F00C0
std::string CGameSettings::GetSlotName(int slot) const
{
    if (!m_bPrefixes)
        return m_name[slot];
    return m_prefix[slot] + " " + m_name[slot];
}

// 0x00578140
std::string CGameSettings::GetSlotPrefix(int slot) const
{
    return m_bPrefixes ? m_prefix[slot] : std::string();
}

// 0x004EFF60
void CGameSettings::SetSlotPrefix(int slot, const std::string &prefix)
{
    if (m_bPrefixes)
        m_prefix[slot] = prefix;
}

// 0x004EFDD0
int CGameSettings::CountHumanSlots() const
{
    int count = 0;

    for (int i = 0; i < m_nPlayers; ++i)
        if (m_nSlotKind[i] == 1)
            ++count;
    return count;
}

// Not yet: the argument after the difficulty (8 forces conflict as flag
// bit 7 does); the front end passes -1. Ghidra's stack frame of
// 0x004EE590 is unreliable: which argument is the difficulty follows from
// the call sites (0x004D29AD passes 0x007B8DF8) and the "-1, else 2 or
// 3" conversion at its start.
// 0x004EEE55-0x004EF2D6 (in LoadMap): the briefing texts. Text 0 of the
// map may name a text of the game ("$NAME$", capitals, digits and "_"):
// then NAME_DESC and NAME_TIPS are taken (a NAME ending in "_DESC" loses
// it); otherwise the map's own texts 0 and 1 (German) or 2 and 3. The
// description is "title@goal@text" (the parts are optional).
void CGameSettings::LoadDescription()
{
    std::string description, tips;
    const char *text = NULL;
    bool named = false;

    MA_GetDescriptionText(0, &text);
    if (text != NULL) {
        std::string first = text;
        size_t start = first.find_first_not_of(" \t\r\n"), end = first.find_last_not_of(" \t\r\n");

        if (start != std::string::npos) {
            std::string key = first.substr(start, end - start + 1);

            named = key.length() > 1 && key.length() < 0x80 && key[0] == '$' && key[key.length() - 1] == '$';
            if (named) {
                key = key.substr(1, key.length() - 2);
                for (size_t i = 0; i < key.length() && named; ++i) {
                    char c = key[i];

                    named = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
                }
            }
            if (named) {
                if (key.length() > 5 && key.compare(key.length() - 5, 5, "_DESC") == 0 &&
                    FindTextId(key.c_str()) >= 0)
                    key.erase(key.length() - 5);
                int descId = FindTextId((key + "_DESC").c_str()), tipsId = FindTextId((key + "_TIPS").c_str());

                if (descId >= 0 && g_pStringEngine->GetString(descId)[0] != 0)
                    description = g_pStringEngine->GetString(descId);
                if (tipsId >= 0 && g_pStringEngine->GetString(tipsId)[0] != 0)
                    tips = g_pStringEngine->GetString(tipsId);
            }
        }
    }
    if (!named) {
        int index = g_nLanguage != 1 ? 2 : 0;

        MA_GetDescriptionText(index, &text);
        description = text != NULL ? text : "";
        MA_GetDescriptionText(index + 1, &text);
        tips = text != NULL ? text : "";
    }
    if (!description.empty()) {
        size_t at = description.find('@'), rest = 0;

        if (at != std::string::npos) {
            m_title = description.substr(0, at);
            rest = at + 1;
            size_t second = description.find('@', rest);

            if (second != std::string::npos) {
                m_goal = description.substr(rest, second - rest);
                rest = second + 1;
            }
        }
        m_description = description.substr(rest);
    }
    if (!tips.empty())
        m_tips = tips;
}

// 0x004EE590's random map part: the holder generates the map of the code
// (its map file then serves the game), with the starts of its 0xDC chunk;
// every slot a player of its own team with a tribe of choice, the first
// one local, the others AIs alone (else humans). Mode conflict and
// cooperation, start goods from the resource level.
bool CGameSettings::LoadRandomMap(const std::string &code, bool single, int aiKind)
{
    SRandomMapParams params;

    if (!CRandomMap::Decode(code, params))
        return false;
    g_randomMap.Init(params);
    if (!g_randomMap.Generate() || !g_randomMap.HasMapFile())
        return false;
    m_bCampaign = false;
    m_bEditor = false;
    unsigned int size;
    unsigned char *starts = g_randomMap.LoadChunk(0xDC, &size);

    if (starts == NULL || size < 0x5C) {
        delete[] starts;
        return false;
    }
    m_nSize = (int)S4ReadLE32(starts + 0x0C);
    m_nResources = 1;
    m_nEditable = 1;
    m_nMode = 1;
    m_bCooperation = true;
    m_bConflict = true;
    m_goal.erase();
    m_description.erase();
    m_tips.erase();
    m_title.erase();
    m_nSetups = 1;
    m_nPlayers = (int)S4ReadLE32(starts + 0x10);
    m_bFlag0 = m_bFlag1 = m_bNoFlag2 = m_bPreview = true;
    for (int i = 0; i < m_nPlayers && i < kSettingsPlayers; ++i) {
        m_bClosed[i] = false;
        m_nTribe[i] = 5;
        m_nStartX[i] = (int)S4ReadLE32(starts + 0x18 + i * 4);
        m_nStartY[i] = (int)S4ReadLE32(starts + 0x3C + i * 4);
        m_nTeam[i] = i;
        m_bHuman[i] = true;
        m_bRandomTribe[i] = true;
        m_nSlotKind[i] = i == 0 || !single ? 1 : aiKind;
        if (m_nSlotKind[i] != 1)
            m_name[i] = GetAIName(i);
    }
    delete[] starts;
    m_bSinglePlayer = true;
    m_nTeams = m_nPlayers;
    m_bMultiplayer = true;
    // 0x004EFC12
    for (int i = 0; i < m_nPlayers && i < kSettingsPlayers; ++i)
        m_nColour[i] = i;
    if (m_nTeams == 1 || (m_bNoFlag2 && m_bFlag1 && !m_bCampaign && m_bSingle))
        m_bAlone = true;
    m_bFlag5 = false;
    m_b4A4 = true;
    return true;
}


bool CGameSettings::LoadMap(const std::string &path, bool single, unsigned int hostAddress,
                            bool preview, int setup, int difficulty)
{
    int aiKind = difficulty == -1 ? 2 : (difficulty != 0) + 2;
    int checksum = 0, error = 0, value = 0, kind = 0, flags = 0;
    int humans = 0, maxTeam = 0;
    bool otherPlayer = false;

    Reset();
    m_bSingle = single;
    m_nHostAddress = hostAddress;
    m_mapPath = path;
    std::string code;

    if (CRandomMap::IsRandom(path, &code))
        return LoadRandomMap(code, single, aiKind);
    MA_OpenMapFile(path.c_str(), &checksum, &error, preview);
    if (error != kMaOk) {
        // 0x004F69B0: the game's trace.
        BBSupportTracePrintF(0, "CGameType.cpp: Unable to open Map via Mapreader. Reported error %d", error);
        return false;
    }
    MA_GetDataChecksums(&m_nChecksum1, &m_nChecksum2);
    if (!preview)
        m_nChecksum1 = m_nChecksum2 = 0;
    MA_IsCampaignMap(&value);
    m_bCampaign = value != 0;
    MA_IsEditorMap(&value);
    m_bEditor = value != 0;
    MA_GetMapProperty(1, &value);
    m_bProduct1 = value != 0;
    MA_GetMapProperty(2, &value);
    m_bProduct2 = value != 0;
    MA_GetMapData(&m_nSize, &kind, &flags, &m_nResources, &m_nEditable);
    m_nMode = (kind & 2) ? 2 : 1;
    if (m_nMode == 2)
        m_bCooperation = true;
    else
        m_bConflict = true;
    LoadDescription();
    MA_GetNumberOfSetups(&m_nSetups);
    MA_GetNumberOfPlayers(&m_nPlayers);
    m_bFlag0 = (flags & 1) && m_nEditable == 1;
    m_bFlag1 = (flags & 2) != 0;
    m_bNoFlag2 = !(flags & 4) && m_nEditable == 1;
    m_bPreview = !(flags & 8);
    m_bProduct2 = (flags >> 6) & 1;
    m_bProduct3 = (flags & 0x100) != 0;
    m_bProduct4 = (flags & 0x200) != 0;
    for (int i = 0; i < m_nPlayers && i < kSettingsPlayers; ++i) {
        const char *name = NULL, *setupName = NULL;
        int slot = 0, open = 0, team = 0;

        MA_GetPlayerData(i + 1, setup, &m_nTribe[i], &m_nStartX[i], &m_nStartY[i], &name, &setupName,
                         &slot, &open, &team);
        if (team < 0 || team > 8)
            team = 0;
        m_nTeam[i] = team;
        m_setupName = setupName != NULL ? setupName : "";
        // Kinds other than 2 count as players; a player after the first
        // whose kind is neither 0 nor 2 makes the map unplayable alone.
        m_bClosed[i] = slot == 2;
        if (slot == 0) {
            ++humans;
            m_bHuman[i] = true;
            m_nSlotKind[i] = single ? aiKind : 1;
        } else {
            if (slot != 2) {
                if (i != 0)
                    otherPlayer = true;
                ++humans;
            }
            m_bHuman[i] = false;
            m_nSlotKind[i] = slot == 2 ? aiKind : 1;
        }
        // The map's player name, if any; an AI slot without name gets the
        // AI's (0x004CEDA0).
        if (name != NULL && name[0] != 0)
            m_name[i] = name;
        if ((m_nSlotKind[i] == 2 || m_nSlotKind[i] == 3) && m_name[i].empty())
            m_name[i] = GetAIName(i);
        if (m_nTeam[i] > maxTeam)
            maxTeam = m_nTeam[i];
        if (m_nTribe[i] == 0xFF) {
            m_bRandomTribe[i] = true;
            m_nTribe[i] = 5;
        } else {
            m_bRandomTribe[i] = false;
        }
        if (m_bCampaign)
            m_bFree[i] = false;
    }
    if (m_nPlayers == 1 || (m_bFlag1 && m_bNoFlag2) || !otherPlayer)
        m_bSinglePlayer = true;
    if (humans >= 2)
        m_bMultiplayer = true;
    m_nTeams = maxTeam + 1;
    for (int i = 0; i < m_nPlayers && i < kSettingsPlayers; ++i)
        if (m_nTeam[i] < kSettingsTeams)
            ++m_nTeamPlayers[m_nTeam[i]];
    if (m_nTeams != 1) {
        m_bFreeTeams = (flags & 0x10) != 0;
        m_bFlag5 = (flags & 0x20) != 0;
    } else {
        m_bConflict = false;
    }
    // 0x004EFC34: one team (or adjustable players in a single player game
    // of a non-campaign map) allows playing alone, mode 5, unless the map
    // has conflict or cooperation already; flag bit 7 makes it conflict.
    if (m_nTeams == 1 || (m_bNoFlag2 && m_bFlag1 && !m_bCampaign && m_bSingle))
        m_bAlone = true;
    if (!m_bConflict && m_bAlone && !m_bCooperation) {
        if (flags & 0x80) {
            m_nMode = 1;
            m_bConflict = true;
            m_bAlone = false;
        } else {
            m_nMode = 5;
            m_bAlone = true;
        }
    }
    // 0x004EFC12
    for (int i = 0; i < m_nPlayers && i < kSettingsPlayers; ++i)
        m_nColour[i] = i;
    if (m_bPreview && preview) {
        const unsigned short *pixels = NULL;

        MA_GetPreviewMapRawData(&m_nPreviewWidth, &m_nPreviewHeight, &pixels);
        if (pixels != NULL) {
            size_t size = (size_t)m_nPreviewWidth * m_nPreviewHeight * 2;

            m_pPreview = (unsigned short *)malloc(size);
            if (m_pPreview != NULL)
                memcpy(m_pPreview, pixels, size);
        }
    }
    MA_CloseMapFile();
    return true;
}
