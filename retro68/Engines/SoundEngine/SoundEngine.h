// SoundEngine.dll's exported interface ISoundEngine (names and signatures
// from the export table), reconstructed in part on the Miles layer
// (Platform/miles.c): start-up and sounds played from memory. The music
// playlists (CreatePlaylists, StartPlaylist, Fade, ...) are a stand-in
// that loops one MP3 stream.
#ifndef SOUNDENGINE_H
#define SOUNDENGINE_H

#include "miles.h"

class ISoundEngine {
public:
    ISoundEngine();
    ~ISoundEngine();

    // 0x19001778: rate, stereo and bits of the output; the number of
    // sample handles (sounds playing at once) and streams.
    bool Init(const char *redistDirectory, int rate, bool stereo, int bits, int samples, int streams);
    // 0x19001B9E: a sound file image (".wav") played once; returns the
    // sound's id, 0 when no sample handle is free or the image is not
    // understood.
    unsigned int PlaySoundFromMemory(const void *image, const char *suffix, unsigned int size, int volume,
                                     int pan, int ratePercent, bool notifyEnd);
    void StopPlayback();               // 0x19001C7D (samples; streams: stand-in)
    void Perform();

    // Stand-in for the playlists: one title, looped.
    bool PlayMusic(const char *path, int volume);
    void StopStreams();
    // 0x190010F6 (stand-in): a sound file (the campaign briefings' speech)
    // as a stream played once; StopPlayback ends it.
    bool PlaySoundFile(const char *path, int volume, int flags);

private:
    struct SSlot {
        unsigned int id;               // +0x00, -1 = unused
        unsigned short volume, pan;    // +0x04, +0x06
        HSAMPLE sample;                // +0x08
        void *memory;                  // +0x0C
    };

    int FindFreeSlot();                // 0x190018D6

    int m_nStreams;                    // +0x04
    int m_nSamples;                    // +0x08
    int m_nFormat;                     // +0x0C: 1 16-bit, 2 stereo
    int m_nRate;                       // +0x10
    unsigned int m_nNextId;            // +0x20
    HDIGDRIVER m_hDriver;              // +0x24
    SSlot *m_pSlots;                   // +0x28
    HSTREAM m_hMusic;
    HSTREAM m_hFile;
};


#endif
