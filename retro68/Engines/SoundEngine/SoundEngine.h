// SoundEngine.dll's exported interface ISoundEngine (names and signatures
// from the export table), reconstructed in part on the Miles layer
// (Platform/miles.c): start-up, sounds played from memory and the music
// playlists (one stream at a time; not yet: Fade, ChangePlaylist's
// cross-fade, the stream slots' table).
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

    // The music playlists (CreatePlaylists 0x1900125A, InitPlaylist
    // 0x190011B5, AddTitleToPlaylist 0x190011CB, StartPlaylist 0x19001270):
    // titles per playlist; StartPlaylist plays the first, the end of a
    // title moves on at random (0x19002B60).
    void CreatePlaylists(int count);
    void InitPlaylist(int playlist);
    bool AddTitleToPlaylist(int playlist, const char *path);
    unsigned int StartPlaylist(int playlist, int volume);
    // 0x190012AC: the streams' volume; 0 pauses them, the first volume
    // above 0 resumes them.
    void ChangeStreamVolume(int volume);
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

    enum { kPlaylists = 6, kTitles = 16 };
    struct SPlaylist {
        char *titles[kTitles];         // +0x08
        int count;                     // +0x14
        int current;                   // +0x18
    };

    int FindFreeSlot();                // 0x190018D6
    bool OpenTitle();                  // 0x190019C6, the music's part
    void NextTitle(SPlaylist &list);   // 0x19002B60
    int Random();                      // MSVCRT.dll rand(), the engine's own state

    int m_nStreams;                    // +0x04
    int m_nSamples;                    // +0x08
    int m_nFormat;                     // +0x0C: 1 16-bit, 2 stereo
    int m_nRate;                       // +0x10
    unsigned int m_nNextId;            // +0x20
    HDIGDRIVER m_hDriver;              // +0x24
    SSlot *m_pSlots;                   // +0x28
    HSTREAM m_hMusic;
    HSTREAM m_hFile;
    SPlaylist m_playlists[kPlaylists]; // +0x38
    int m_nPlaylists;                  // +0x3C
    int m_nPlaylist;                   // +0x40: the playlist playing, -1 none
    int m_nMusicVolume;                // the stream slot's +0x04
    unsigned long m_nRandom;
};


#endif
