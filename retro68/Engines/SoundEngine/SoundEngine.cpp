// SoundEngine.dll, reconstructed in part (see SoundEngine.h).

#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "win32.h"
#include "s4_platform.h"
#include "SoundEngine/SoundEngine.h"

ISoundEngine::ISoundEngine()
{
    m_nStreams = m_nSamples = m_nFormat = m_nRate = 0;
    m_nNextId = 0;
    m_hDriver = NULL;
    m_pSlots = NULL;
    m_hMusic = NULL;
    m_hFile = NULL;
    memset(m_playlists, 0, sizeof(m_playlists));
    m_nPlaylists = 0;
    m_nPlaylist = -1;
    m_nMusicVolume = 0;
    // 0x1900165A: srand(time(NULL)) of MSVCRT.dll, whose rand() only the
    // engine uses (S4_Main links its own runtime).
    m_nRandom = (unsigned long)time(NULL);
}

ISoundEngine::~ISoundEngine()
{
    StopStreams();
    CreatePlaylists(0);
    for (int i = 0; i < m_nSamples && m_pSlots != NULL; ++i)
        AIL_release_sample_handle(m_pSlots[i].sample);
    delete[] m_pSlots;
}

// The output format flags (1 16-bit, 2 stereo), the mixer channels, Miles
// and the wave output device, then one sample handle per sound slot
// (0x190017FB). Not yet: the stream slots and the voice chat.
bool ISoundEngine::Init(const char *redistDirectory, int rate, bool stereo, int bits, int samples, int streams)
{
    m_nRate = rate;
    m_nFormat = (stereo ? 2 : 0) | (bits == 16 ? 1 : 0);
    m_nSamples = samples;
    m_nStreams = streams;
    AIL_set_preference(1, samples + streams + 8);
    AIL_set_redist_directory(redistDirectory);
    AIL_startup();
    if (AIL_waveOutOpen(&m_hDriver, NULL, -1, NULL) != 0)
        return false;
    m_pSlots = new SSlot[samples];
    for (int i = 0; i < samples; ++i) {
        m_pSlots[i].sample = AIL_allocate_sample_handle(m_hDriver);
        m_pSlots[i].memory = NULL;
        m_pSlots[i].id = 0xFFFFFFFF;
        m_pSlots[i].volume = m_pSlots[i].pan = 0;
    }
    return true;
}

// The first slot whose sample is free, done or stopped.
int ISoundEngine::FindFreeSlot()
{
    for (int i = 0; i < m_nSamples; ++i) {
        U32 status = AIL_sample_status(m_pSlots[i].sample);

        if (status == SMP_DONE || status == SMP_STOPPED || status == SMP_FREE) {
            // The original frees a locked buffer kept here (AIL_mem_free_lock).
            m_pSlots[i].memory = NULL;
            return i;
        }
    }
    return -1;
}

unsigned int ISoundEngine::PlaySoundFromMemory(const void *image, const char *suffix, unsigned int size,
                                               int volume, int pan, int ratePercent, bool notifyEnd)
{
    int slot;
    SSlot *entry;

    if (m_hDriver == NULL || (slot = FindFreeSlot()) < 0)
        return 0;
    entry = &m_pSlots[slot];
    AIL_init_sample(entry->sample);
    if (!AIL_set_named_sample_file(entry->sample, suffix, image, (S32)size, 0))
        return 0;
    entry->id = m_nNextId++;
    entry->volume = (unsigned short)volume;
    AIL_set_sample_volume(entry->sample, volume);
    entry->pan = (unsigned short)pan;
    AIL_set_sample_pan(entry->sample, pan);
    AIL_set_sample_playback_rate(entry->sample, AIL_sample_playback_rate(entry->sample) * ratePercent / 100);
    if (notifyEnd)
        S4Log("unported: SoundEngine end-of-sound event (0x1900236F)");
    AIL_start_sample(entry->sample);
    return entry->id;
}

void ISoundEngine::StopPlayback()
{
    for (int i = 0; i < m_nSamples && m_pSlots != NULL; ++i)
        AIL_end_sample(m_pSlots[i].sample);
    if (m_hFile != NULL)
        AIL_close_stream(m_hFile);
    m_hFile = NULL;
    StopStreams();
}

bool ISoundEngine::PlaySoundFile(const char *path, int volume, int flags)
{
    (void)flags;
    if (m_hFile != NULL)
        AIL_close_stream(m_hFile);
    m_hFile = NULL;
    if (m_hDriver == NULL || (m_hFile = AIL_open_stream(m_hDriver, path, 0)) == NULL)
        return false;
    AIL_set_stream_volume(m_hFile, volume);
    AIL_start_stream(m_hFile);
    return true;
}

int ISoundEngine::Random()
{
    m_nRandom = m_nRandom * 214013UL + 2531011UL;
    return (int)((m_nRandom >> 16) & 0x7FFF);
}

// 0x19002459: the old playlists go, count empty ones take their place.
void ISoundEngine::CreatePlaylists(int count)
{
    StopStreams();
    for (int i = 0; i < kPlaylists; ++i)
        InitPlaylist(i);
    m_nPlaylists = count < kPlaylists ? count : kPlaylists;
}

// 0x190020D4 -> 0x19002A84: the playlist emptied.
void ISoundEngine::InitPlaylist(int playlist)
{
    if (playlist < 0 || playlist >= kPlaylists)
        return;
    for (int i = 0; i < m_playlists[playlist].count; ++i)
        delete[] m_playlists[playlist].titles[i];
    memset(&m_playlists[playlist], 0, sizeof(m_playlists[playlist]));
}

// 0x190020EF -> 0x19002A9F: the title appended (the original keeps a
// fade time with it, which only Fade uses).
bool ISoundEngine::AddTitleToPlaylist(int playlist, const char *path)
{
    SPlaylist *list;

    if (playlist < 0 || playlist >= m_nPlaylists || path == NULL)
        return false;
    list = &m_playlists[playlist];
    if (list->count >= kTitles)
        return false;
    list->titles[list->count] = new char[strlen(path) + 1];
    strcpy(list->titles[list->count], path);
    ++list->count;
    return true;
}

// 0x19002B60: with one title the next is past the end (it starts again);
// with more a random one of the others.
void ISoundEngine::NextTitle(SPlaylist &list)
{
    if (list.count < 2)
        ++list.current;
    else
        list.current += Random() % (list.count - 1) + 1;
    if (list.current >= list.count)
        list.current -= list.count;
}

// 0x190019C6 for the music: the playlist's current title as the stream.
bool ISoundEngine::OpenTitle()
{
    SPlaylist &list = m_playlists[m_nPlaylist];

    if (m_hMusic != NULL)
        AIL_close_stream(m_hMusic);
    m_hMusic = NULL;
    if (m_hDriver == NULL || list.count == 0)
        return false;
    if ((m_hMusic = AIL_open_stream(m_hDriver, list.titles[list.current], 0)) == NULL)
        return false;
    AIL_set_stream_volume(m_hMusic, m_nMusicVolume);
    AIL_set_stream_pan(m_hMusic, 0x40);
    AIL_set_stream_position(m_hMusic, 0);
    if (m_nMusicVolume != 0)
        AIL_start_stream(m_hMusic);
    S4Log("sound: music title %s", list.titles[list.current]);
    return true;
}

// 0x1900250E: the playlist from its first title.
unsigned int ISoundEngine::StartPlaylist(int playlist, int volume)
{
    if (playlist < 0 || playlist >= m_nPlaylists)
        return 0;
    m_nPlaylist = playlist;
    m_playlists[playlist].current = 0;
    m_nMusicVolume = volume;
    return OpenTitle() ? 1 : 0;
}

void ISoundEngine::ChangeStreamVolume(int volume)
{
    if (m_hMusic != NULL) {
        if (volume == 0)
            AIL_pause_stream(m_hMusic, 1);
        else if (m_nMusicVolume == 0)
            AIL_pause_stream(m_hMusic, 0);
        AIL_set_stream_volume(m_hMusic, volume);
    }
    m_nMusicVolume = volume;
}

void ISoundEngine::StopStreams()
{
    if (m_hMusic != NULL)
        AIL_close_stream(m_hMusic);
    m_hMusic = NULL;
    m_nPlaylist = -1;
}

// The end of a title (the original's stream callback 0x19001611 ->
// 0x19002709): the playlist's next one.
void ISoundEngine::Perform()
{
    if (m_hMusic != NULL && m_nPlaylist >= 0 && AIL_stream_status(m_hMusic) == SMP_DONE) {
        NextTitle(m_playlists[m_nPlaylist]);
        OpenTitle();
    }
}
