// S4_Main.exe CGameType.cpp: CGameSettings (see CGameType.h), reconstructed as far
// as the map selection reads it.

#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "CGameType.h"
#include "MapAccess/MapAccess.h"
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
    m_nSize = m_nEditable = m_nResources = 0;
    m_nHostAddress = 0;
    m_nTeams = 0;
    memset(m_nTeamPlayers, 0, sizeof(m_nTeamPlayers));
    memset(m_nSlotKind, 0, sizeof(m_nSlotKind));
    memset(m_nTeam, 0, sizeof(m_nTeam));
    memset(m_nStartX, 0, sizeof(m_nStartX));
    memset(m_nStartY, 0, sizeof(m_nStartY));
    memset(m_nTribe, 0, sizeof(m_nTribe));
    memset(m_bClosed, 0, sizeof(m_bClosed));
    memset(m_bHuman, 0, sizeof(m_bHuman));
    memset(m_bRandomTribe, 0, sizeof(m_bRandomTribe));
    m_setupName.erase();
    m_bSingle = false;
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
    m_bProduct1 = m_bProduct2 = m_bProduct3 = m_bProduct4 = false;
    m_nChecksum1 = m_nChecksum2 = 0;
}

// Not yet: the eighth argument (8 forces conflict as flag bit 7 does);
// the front end passes -1.
bool CGameSettings::LoadMap(const std::string &path, bool single, unsigned int hostAddress,
                            bool preview, int setup)
{
    int checksum = 0, error = 0, value = 0, kind = 0, flags = 0;
    int humans = 0, maxTeam = 0;
    bool otherPlayer = false;

    Reset();
    m_bSingle = single;
    m_nHostAddress = hostAddress;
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
            m_nSlotKind[i] = single ? 2 : 1;
        } else {
            if (slot != 2) {
                if (i != 0)
                    otherPlayer = true;
                ++humans;
            }
            m_bHuman[i] = false;
            m_nSlotKind[i] = slot == 2 ? 2 : 1;
        }
        // Not yet: the player names of slot kinds 2 and 3 (0x007B76D0).
        if (m_nTeam[i] > maxTeam)
            maxTeam = m_nTeam[i];
        if (m_nTribe[i] == 0xFF) {
            m_bRandomTribe[i] = true;
            m_nTribe[i] = 5;
        } else {
            m_bRandomTribe[i] = false;
        }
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
