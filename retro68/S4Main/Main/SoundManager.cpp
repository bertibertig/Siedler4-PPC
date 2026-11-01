// S4_Main.exe: CSoundManager (Main\SoundManager.cpp, from its assert
// strings; global 0x00A32A20), reconstructed in part: the sound bank
// Snd\0.snd with its index 0.sil, sound effects by id, and the music by
// tribe and kind from Config\SoundTracks.cfg. The engine below it
// (ISoundEngine, global 0x00A32A14) is partly reconstructed.
//
// Port note: the original maps all of 0.snd (11 MB); the port reads a
// sound's entry from the file the first time it plays and keeps it.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "win32.h"
#include "s4_platform.h"
#include "S4Main.h"
#include "SoundEngine/SoundEngine.h"
#include "BaseLib/ConfigManager/ConfigManager.h"

namespace {

// The groups and kinds of SoundTracks.cfg sections ("<GROUP>SOUNDTRACKS_
// <KIND>", 0x004F3C80; names at 0x0065D774-0x0065D964, 0x0065D7A0).
const char *const kMusicGroup[6] = {"ROMAN", "VIKING", "MAYA", "DARK", "TROJAN", "MENU"};
const char *const kMusicKind[6] = {"SETTLE", "FIGHT", "SEA", "DARK", "STARTMENU", "CREDITS"};

// The sound effects' variants (0x005F47A0: first bank entry, count) for
// the ids the front end plays so far (the GUI sounds); the rest of the
// 109-entry table comes with the game screens.
struct SSoundVariants {
    int id, first, count;
};
const SSoundVariants kSoundVariants[] = {
    {6, 54, 1}, {7, 55, 1}, {10, 58, 1}, {11, 59, 1}, {76, 255, 1}, {78, 257, 1},
};

// 0x00661980: the GUI sounds 0-5 (0 release, 1 press, 2 click, ...).
const int kGuiSound[6] = {6, 7, 11, 10, 76, 78};

class CSoundManager {
public:
    CSoundManager();                   // 0x004F3380
    bool LoadSoundBank();
    unsigned int PlaySoundFX(int id);  // 0x004F3640
    unsigned int Play(int id, int volumePercent, int pan, int ratePercent, bool notifyEnd);  // 0x004F3680
    bool PlayMusic(int group, int kind);  // 0x004F43D0 (stand-in for the playlists)
    void StopMusic();                  // 0x004F4450

private:
    int Volume(int a, int b, int c);   // 0x004F35B0
    const unsigned char *Entry(int index, unsigned int *size);

    int m_nPan;                        // +0x00: 64, the centre
    int m_nMusic;                      // +0x0C: the music playing (group * 6 + kind), -2 none
    int m_nSoundVolume;                // +0x14
    int m_nMasterVolume;               // +0x18
    int m_nEntries;                    // +0x24
    unsigned int *m_pOffsets;          // 0.sil: an entry's offset in 0.snd
    unsigned char **m_pLoaded;         // the entries read so far
    FILE *m_pBank;
};

CSoundManager *gSoundManager;          // 0x00A32A20
ISoundEngine *gSoundEngine;            // 0x00A32A14

CSoundManager::CSoundManager()
{
    m_nPan = 0x40;
    m_nMusic = -2;
    m_nSoundVolume = m_nMasterVolume = 100;
    m_nEntries = 0;
    m_pOffsets = NULL;
    m_pLoaded = NULL;
    m_pBank = NULL;
}

// Snd\0.sil: the Blue Byte header (re/formats/container.md), then one
// u32 offset into 0.snd per entry from 0x14 (0 = no sound).
bool CSoundManager::LoadSoundBank()
{
    FILE *index = S4FOpen("Snd\\0.sil", "rb");
    long size;
    unsigned char *data;

    if (index == NULL) {
        S4LogAlways("sound: Snd\\0.sil missing");
        return false;
    }
    fseek(index, 0, SEEK_END);
    size = ftell(index);
    fseek(index, 0, SEEK_SET);
    data = (unsigned char *)malloc((size_t)size);
    if (data == NULL || size < 0x14 || fread(data, 1, (size_t)size, index) != (size_t)size) {
        free(data);
        fclose(index);
        return false;
    }
    fclose(index);
    m_nEntries = (int)((size - 0x14) / 4);
    m_pOffsets = new unsigned int[m_nEntries];
    m_pLoaded = new unsigned char *[m_nEntries];
    for (int i = 0; i < m_nEntries; ++i) {
        m_pOffsets[i] = S4ReadLE32(data + 0x14 + i * 4);
        m_pLoaded[i] = NULL;
    }
    free(data);
    m_pBank = S4FOpen("Snd\\0.snd", "rb");
    S4Log("sound: %d bank entries", m_nEntries);
    return m_pBank != NULL;
}

// An entry of 0.snd: u32 type (1 = a .wav image), u32 size, the image.
const unsigned char *CSoundManager::Entry(int index, unsigned int *size)
{
    unsigned char head[8];

    if (index < 0 || index >= m_nEntries || m_pOffsets[index] == 0 || m_pBank == NULL)
        return NULL;
    if (m_pLoaded[index] == NULL) {
        unsigned int length;

        if (fseek(m_pBank, (long)m_pOffsets[index], SEEK_SET) != 0 || fread(head, 1, 8, m_pBank) != 8 ||
            S4ReadLE32(head) != 1)
            return NULL;
        length = S4ReadLE32(head + 4);
        m_pLoaded[index] = (unsigned char *)malloc(length + 4);
        if (m_pLoaded[index] == NULL || fread(m_pLoaded[index] + 4, 1, length, m_pBank) != length) {
            free(m_pLoaded[index]);
            m_pLoaded[index] = NULL;
            return NULL;
        }
        S4WriteLE32(m_pLoaded[index], length);
    }
    *size = S4ReadLE32(m_pLoaded[index]);
    return m_pLoaded[index] + 4;
}

// master * a * b * c / 1,000,000 (x87: the product times 1e-6f,
// truncated), 0..127.
int CSoundManager::Volume(int a, int b, int c)
{
    int volume = (int)((double)(m_nMasterVolume * a * b * c) * (double)1e-6f);

    if (volume > 0x7F)
        return 0x7F;
    return volume < 0 ? 0 : volume;
}

unsigned int CSoundManager::PlaySoundFX(int id)
{
    if (id == 0)
        return 0;
    return Play(id, 100, m_nPan, 100, false);
}

// One of the sound's variants at random (MSVC rand(), state of the
// game), at the volume of the sound settings. Not yet: the per-sound
// volumes of [SOUND_VOLUMES] (0x004F4908, by the sound's name; the
// listed ones are all landscape sounds, the rest are 100).
unsigned int CSoundManager::Play(int id, int volumePercent, int pan, int ratePercent, bool notifyEnd)
{
    const SSoundVariants *variants = NULL;
    const unsigned char *image;
    unsigned int size;
    int index;

    if (id == 0)
        return 0;
    if (id >= 0x6D) {
        S4Log("CSoundManager::PlaySoundFX(): Invalid sound id %i!", id);
        return 0;
    }
    if (gSoundEngine == NULL)
        return 0;
    for (unsigned int i = 0; i < sizeof(kSoundVariants) / sizeof(kSoundVariants[0]); ++i)
        if (kSoundVariants[i].id == id)
            variants = &kSoundVariants[i];
    if (variants == NULL) {
        S4Log("unported: sound %d (variant table 0x005F47A0)", id);
        return 0;
    }
    index = rand() % variants->count + variants->first;
    if (index > m_nEntries)
        return 0;
    if ((image = Entry(index, &size)) == NULL) {
        S4Log("sound: no sound data for sound %d", id);
        return 0;
    }
    S4Log("sound: %d (bank entry %d)", id, index);
    return gSoundEngine->PlaySoundFromMemory(image, ".wav", size, Volume(m_nSoundVolume, 100, volumePercent),
                                             pan, ratePercent, notifyEnd);
}

// The music of a group (tribe or menu) and kind: the original loads every
// kind of the group into the engine's playlists and starts one; the
// stand-in plays the section's first title in a loop.
bool CSoundManager::PlayMusic(int group, int kind)
{
    char section[64], key[32], path[260];
    const char *title;

    if (gSoundEngine == NULL || group < 0 || group > 5 || kind < 0 || kind > 5)
        return false;
    if (m_nMusic == group * 6 + kind)
        return true;
    _snprintf(section, sizeof(section), "%sSOUNDTRACKS_%s", kMusicGroup[group], kMusicKind[kind]);
    section[sizeof(section) - 1] = 0;
    _snprintf(key, sizeof(key), "%s0", kMusicGroup[group]);
    key[sizeof(key) - 1] = 0;
    title = CConfigManager::Instance()->GetString(section, key);
    if (title == NULL || title[0] == 0) {
        S4Log("sound: no title %s in [%s]", key, section);
        return false;
    }
    strncpy(path, title, sizeof(path) - 1);
    path[sizeof(path) - 1] = 0;
    for (char *c = path; *c; ++c)
        if (*c == '/')
            *c = '\\';
    S4Log("sound: music [%s] %s (playlist stand-in: looped)", section, path);
    if (!gSoundEngine->PlayMusic(path, 100))
        return false;
    m_nMusic = group * 6 + kind;
    return true;
}

void CSoundManager::StopMusic()
{
    if (gSoundEngine != NULL)
        gSoundEngine->StopStreams();
    m_nMusic = -2;
}

}  // namespace

// 0x004EC7B0 (in part): the engine with 28 sounds and 4 streams at
// 22,050 Hz, 16-bit stereo; then the sound manager and its bank.
bool InitSound()
{
    gSoundEngine = new ISoundEngine;
    if (!gSoundEngine->Init("", 22050, true, 16, 28, 4)) {
        S4LogAlways("sound: no sound output");
        delete gSoundEngine;
        gSoundEngine = NULL;
        return false;
    }
    gSoundManager = new CSoundManager;
    gSoundManager->LoadSoundBank();
    return true;
}

void ShutdownSound()
{
    delete gSoundEngine;
    gSoundEngine = NULL;
}

// 0x005723D0: a GUI sound 0-5.
void PlayGuiSound(int sound)
{
    if (sound >= 0 && sound < 6 && gSoundManager != NULL)
        gSoundManager->PlaySoundFX(kGuiSound[sound]);
}

// CStateMainMenu's music: the menu title if the music is installed
// (Snd\Romans*.mp3 found), else none (0x004D505F).
void StartMenuMusic()
{
    WIN32_FIND_DATAA found;
    HANDLE find;

    if (gSoundManager == NULL)
        return;
    find = FindFirstFileA("Snd\\Romans*.mp3", &found);
    if (find != INVALID_HANDLE_VALUE) {
        FindClose(find);
        gSoundManager->PlayMusic(5, 4);
    } else {
        gSoundManager->StopMusic();
    }
}

// CStateCredits (0x004C3690): the menu's credits music; the state's end
// stops it (0x004C33B4).
void StartCreditsMusic()
{
    if (gSoundManager == NULL)
        return;
    gSoundManager->StopMusic();
    gSoundManager->PlayMusic(5, 5);
}

// 0x004F37A0: a sound file through the engine (the briefings' speech).
void PlaySoundFile(const char *path, int volume, int flags)
{
    if (gSoundEngine != NULL)
        gSoundEngine->PlaySoundFile(path, volume, flags);
}

// 0x004F4470: every sound (the original stops the sample handles of its
// table 0x0065D7EC, then the engine's playback).
void StopSounds()
{
    if (gSoundEngine != NULL)
        gSoundEngine->StopPlayback();
}

void StopMusic()
{
    if (gSoundManager != NULL)
        gSoundManager->StopMusic();
}

// ISoundEngine::Perform, once per pass of the state loop.
void SoundEnginePerform()
{
    if (gSoundEngine != NULL)
        gSoundEngine->Perform();
}
