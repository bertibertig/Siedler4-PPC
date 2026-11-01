// SoundEngine.dll, reconstructed in part (see SoundEngine.h).

#include <string.h>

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
}

ISoundEngine::~ISoundEngine()
{
    StopStreams();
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

bool ISoundEngine::PlayMusic(const char *path, int volume)
{
    StopStreams();
    if (m_hDriver == NULL || (m_hMusic = AIL_open_stream(m_hDriver, path, 0)) == NULL)
        return false;
    AIL_set_stream_volume(m_hMusic, volume);
    AIL_start_stream(m_hMusic);
    return true;
}

void ISoundEngine::StopStreams()
{
    if (m_hMusic != NULL)
        AIL_close_stream(m_hMusic);
    m_hMusic = NULL;
}

// The playlists move on here; the stand-in repeats its one title.
void ISoundEngine::Perform()
{
    if (m_hMusic != NULL && AIL_stream_status(m_hMusic) == SMP_DONE) {
        AIL_set_stream_position(m_hMusic, 0);
        AIL_start_stream(m_hMusic);
    }
}
