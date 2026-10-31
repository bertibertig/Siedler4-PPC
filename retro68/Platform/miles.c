/* S4 PPC: Miles Sound System subset (see miles.h).
 *
 * A stream reads its file through the Windows path layer (S4FOpen),
 * decodes MP3 with minimp3 or reads RIFF PCM, and always produces 16-bit
 * stereo frames at the file's rate in host byte order (big-endian on the
 * Mac, which the Sound Manager wants). On the Mac each stream owns a Sound
 * Manager channel fed with STREAM_BUFFERS extended sound headers through
 * bufferCmd/callBackCmd (the scheme of Mana PPC's mci_cdaudio.c); on the
 * host the stream advances in real time and the first stream's audio can
 * be written to S4_MILES_DUMP (raw s16le stereo) for checking. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef macintosh
#include <Memory.h>
#include <Sound.h>
#endif

#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#include "../third_party/minimp3/minimp3.h"

#include "win32.h"
#include "miles.h"
#include "s4_platform.h"

#define MAX_STREAMS 4
#define STREAM_BUFFERS 4
#define STREAM_FRAMES 4096          /* stereo frames per buffer (~93 ms at 44.1 kHz) */
#define INPUT_BYTES (16 * 1024)
#define MILES_CALLBACK_TAG 0x53344D53 /* 'S4MS' */
#define SAMPLE_CALLBACK_TAG 0x53345300 /* 'S4S\0' + sample number */
#define MAX_SAMPLES 32

struct S4MilesDriver {
    int open;
};

struct S4MilesStream {
    int used;
    FILE *file;
    long fileSize;
    long dataStart, dataEnd;        /* PCM: the data chunk; MP3: whole file */
    int isMp3;
    int rate, channels;             /* of the source */
    mp3dec_t decoder;
    unsigned char input[INPUT_BYTES];
    long inputLength;               /* valid bytes in input */
    long inputOffset;               /* file offset of input[0] */
    short pcm[MINIMP3_MAX_SAMPLES_PER_FRAME]; /* decoded, not yet delivered */
    int pcmFrames, pcmUsed;
    int sourceDone;                 /* no more frames in the file */
    int started, paused, finished, callbackDue;
    S32 volume, pan;
    AILSTREAMCB callback;
    unsigned long startTick, playedFrames; /* host pacing */
#ifdef macintosh
    SndChannelPtr channel;
    ExtSoundHeader header[STREAM_BUFFERS];
    short *buffer[STREAM_BUFFERS];
    volatile int busy[STREAM_BUFFERS];
    int next;
#endif
};

/* A sample plays a whole decoded sound from memory (16-bit, the file's
   channels and rate); on the Mac through its own Sound Manager channel,
   created when it first plays. */
struct S4MilesSample {
    int used;
    S32 volume, pan, rate;
    U32 status;
    AILSAMPLECB callback;
    short *pcm;                     /* host byte order */
    long frames;
    int channels, fileRate;
    unsigned long endTick;          /* host: when it has been heard */
#ifdef macintosh
    SndChannelPtr channel;
    ExtSoundHeader header;
    volatile int playing;
#endif
};

static struct S4MilesDriver gDriver;
static struct S4MilesStream gStreams[MAX_STREAMS];
static struct S4MilesSample gSamples[MAX_SAMPLES];
#ifndef macintosh
static FILE *gDump;
#endif

/* ------------------------------------------------------------------ */
/* Source decoding                                                     */

static unsigned long LE32(const unsigned char *b) { return S4ReadLE32(b); }

static int ParseWave(struct S4MilesStream *s)
{
    unsigned char head[12], chunk[8], fmt[16];
    long position = 12;

    fseek(s->file, 0, SEEK_SET);
    if (fread(head, 1, 12, s->file) != 12 || memcmp(head, "RIFF", 4) || memcmp(head + 8, "WAVE", 4))
        return 0;
    while (fseek(s->file, position, SEEK_SET) == 0 && fread(chunk, 1, 8, s->file) == 8) {
        unsigned long size = LE32(chunk + 4);

        if (!memcmp(chunk, "fmt ", 4) && size >= 16 && fread(fmt, 1, 16, s->file) == 16) {
            if (S4ReadLE16(fmt) != 1 || S4ReadLE16(fmt + 14) != 16)
                return 0; /* only 16-bit PCM so far (ADPCM: Phase 6) */
            s->channels = S4ReadLE16(fmt + 2);
            s->rate = (int)LE32(fmt + 4);
        } else if (!memcmp(chunk, "data", 4)) {
            s->dataStart = position + 8;
            s->dataEnd = s->dataStart + (long)size;
            return s->channels > 0;
        }
        position += 8 + (long)((size + 1) & ~1UL);
    }
    return 0;
}

static void FillInput(struct S4MilesStream *s, long consumed)
{
    if (consumed > 0) {
        memmove(s->input, s->input + consumed, (size_t)(s->inputLength - consumed));
        s->inputLength -= consumed;
        s->inputOffset += consumed;
    }
    if (s->inputLength < INPUT_BYTES) {
        size_t got;

        fseek(s->file, s->inputOffset + s->inputLength, SEEK_SET);
        got = fread(s->input + s->inputLength, 1, (size_t)(INPUT_BYTES - s->inputLength), s->file);
        s->inputLength += (long)got;
    }
}

/* Next decoded MP3 frame into s->pcm; 0 at the end of the file. */
static int DecodeMp3Frame(struct S4MilesStream *s)
{
    for (;;) {
        mp3dec_frame_info_t info;
        int samples;

        FillInput(s, 0);
        if (s->inputLength == 0)
            return 0;
        samples = mp3dec_decode_frame(&s->decoder, s->input, (int)s->inputLength, s->pcm, &info);
        if (info.frame_bytes == 0)
            return 0;
        FillInput(s, info.frame_bytes);
        if (samples > 0) {
            s->rate = info.hz;
            s->channels = info.channels;
            s->pcmFrames = samples;
            s->pcmUsed = 0;
            return 1;
        }
    }
}

/* Up to `frames` stereo frames into out (host byte order); returns the
   number delivered, 0 at the end. */
static long ReadFrames(struct S4MilesStream *s, short *out, long frames)
{
    long done = 0;

    while (done < frames && !s->sourceDone) {
        if (s->isMp3) {
            if (s->pcmUsed >= s->pcmFrames && !DecodeMp3Frame(s)) {
                s->sourceDone = 1;
                break;
            }
            while (done < frames && s->pcmUsed < s->pcmFrames) {
                const short *frame = s->pcm + s->pcmUsed * s->channels;

                out[2 * done] = frame[0];
                out[2 * done + 1] = s->channels > 1 ? frame[1] : frame[0];
                ++done;
                ++s->pcmUsed;
            }
        } else {
            unsigned char raw[4];
            long position = ftell(s->file);
            int bytes = 2 * s->channels;

            if (position < s->dataStart)
                fseek(s->file, position = s->dataStart, SEEK_SET);
            if (position + bytes > s->dataEnd || fread(raw, 1, (size_t)bytes, s->file) != (size_t)bytes) {
                s->sourceDone = 1;
                break;
            }
            out[2 * done] = (short)S4ReadLE16(raw);
            out[2 * done + 1] = s->channels > 1 ? (short)S4ReadLE16(raw + 2) : out[2 * done];
            ++done;
        }
    }
    return done;
}

/* ------------------------------------------------------------------ */
/* Output                                                              */

#ifdef macintosh

static SndCallBackUPP gCallbackUPP;

/* Interrupt time: a buffer has been played (param1 = stream, param2 low
   byte = buffer). */
static pascal void ChannelCallback(SndChannelPtr channel, SndCommand *command)
{
    (void)channel;
    if ((command->param2 & ~0xFFL) == SAMPLE_CALLBACK_TAG && (command->param2 & 0xFF) < MAX_SAMPLES) {
        gSamples[command->param2 & 0xFF].playing = 0;
        return;
    }
    if ((command->param2 & ~0xFFL) == (MILES_CALLBACK_TAG & ~0xFFL) && command->param1 >= 0 &&
        command->param1 < MAX_STREAMS && (command->param2 & 0xFF) < STREAM_BUFFERS)
        gStreams[command->param1].busy[command->param2 & 0xFF] = 0;
}

static void Immediate(struct S4MilesStream *s, short cmd, long param2)
{
    SndCommand command;

    command.cmd = cmd;
    command.param1 = 0;
    command.param2 = param2;
    SndDoImmediate(s->channel, &command);
}

static void ApplyVolume(struct S4MilesStream *s)
{
    /* Miles: volume 0..127, pan 0 (left) .. 127 (right), 64 centre;
       Sound Manager: 0..0x100 per side. */
    long left = s->volume * 0x100L / 127, right = left;

    if (s->pan > 64)
        left = left * (127 - s->pan) / 63;
    else if (s->pan < 64)
        right = right * s->pan / 64;
    if (s->channel)
        Immediate(s, volumeCmd, (right << 16) | left);
}

static int OutputOpen(struct S4MilesStream *s)
{
    int index;

    for (index = 0; index < STREAM_BUFFERS; ++index) {
        if (s->buffer[index] == NULL &&
            (s->buffer[index] = (short *)NewPtr(STREAM_FRAMES * 4)) == NULL)
            return 0;
        s->busy[index] = 0;
    }
    s->next = 0;
    if (!gCallbackUPP)
        gCallbackUPP = NewSndCallBackUPP(ChannelCallback);
    if (SndNewChannel(&s->channel, sampledSynth, initStereo, gCallbackUPP) != noErr) {
        S4LogAlways("miles: SndNewChannel failed");
        s->channel = NULL;
        return 0;
    }
    ApplyVolume(s);
    return 1;
}

static void OutputClose(struct S4MilesStream *s)
{
    int index;

    if (s->channel)
        SndDisposeChannel(s->channel, true);
    s->channel = NULL;
    for (index = 0; index < STREAM_BUFFERS; ++index) {
        if (s->buffer[index])
            DisposePtr((Ptr)s->buffer[index]);
        s->buffer[index] = NULL;
    }
}

static void OutputPause(struct S4MilesStream *s, int pause)
{
    if (s->channel)
        Immediate(s, pause ? pauseCmd : resumeCmd, 0);
}

/* Queues every free buffer; returns 1 while sound is queued or playing. */
static int OutputService(struct S4MilesStream *s)
{
    int index, busy = 0;
    long number = (long)(s - gStreams);

    while (!s->busy[s->next]) {
        int slot = s->next;
        long frames = ReadFrames(s, s->buffer[slot], STREAM_FRAMES);
        SndCommand command;

        if (frames <= 0)
            break;
        memset(&s->header[slot], 0, sizeof(s->header[slot]));
        s->header[slot].samplePtr = (Ptr)s->buffer[slot];
        s->header[slot].numChannels = 2;
        s->header[slot].sampleRate = (UnsignedFixed)((unsigned long)s->rate << 16);
        s->header[slot].encode = extSH;
        s->header[slot].baseFrequency = kMiddleC;
        s->header[slot].numFrames = frames;
        s->header[slot].sampleSize = 16;
        s->busy[slot] = 1;
        command.cmd = bufferCmd;
        command.param1 = 0;
        command.param2 = (long)&s->header[slot];
        SndDoCommand(s->channel, &command, true);
        command.cmd = callBackCmd;
        command.param1 = (short)number;
        command.param2 = (MILES_CALLBACK_TAG & ~0xFFL) | slot;
        SndDoCommand(s->channel, &command, true);
        s->next = (slot + 1) % STREAM_BUFFERS;
    }
    for (index = 0; index < STREAM_BUFFERS; ++index)
        busy |= s->busy[index];
    return busy;
}

#else

static void ApplyVolume(struct S4MilesStream *s) { (void)s; }

static int OutputOpen(struct S4MilesStream *s)
{
    const char *path = getenv("S4_MILES_DUMP");

    if (path && *path && gDump == NULL) {
        gDump = fopen(path, "wb");
        S4Log("miles: dumping stream audio to %s", path);
    }
    s->startTick = GetTickCount();
    s->playedFrames = 0;
    return 1;
}

static void OutputClose(struct S4MilesStream *s)
{
    (void)s;
}

static void OutputPause(struct S4MilesStream *s, int pause)
{
    if (!pause)
        s->startTick = GetTickCount() - (unsigned long)((unsigned long long)s->playedFrames * 1000 / s->rate);
}

/* Real time without a device: consumes what has been "heard" so far. */
static int OutputService(struct S4MilesStream *s)
{
    static short buffer[STREAM_FRAMES * 2];
    unsigned long due;

    if (s->rate <= 0)
        return 0;
    due = (unsigned long)((unsigned long long)(GetTickCount() - s->startTick) * (unsigned)s->rate / 1000);
    while (s->playedFrames < due) {
        long wanted = (long)(due - s->playedFrames), frames;

        if (wanted > STREAM_FRAMES)
            wanted = STREAM_FRAMES;
        frames = ReadFrames(s, buffer, wanted);
        if (frames <= 0)
            return 0;
        if (gDump && s == &gStreams[0])
            fwrite(buffer, 4, (size_t)frames, gDump);
        s->playedFrames += (unsigned long)frames;
    }
    return 1;
}

#endif

/* ------------------------------------------------------------------ */
/* Driver                                                              */

S32 AIL_startup(void)
{
    S4Log("miles: AIL_startup");
    return 1;
}

void AIL_shutdown(void)
{
    S4MilesShutdown();
}

S32 AIL_set_preference(U32 number, S32 value)
{
    S4Log("miles: AIL_set_preference(%lu, %ld)", (unsigned long)number, (long)value);
    return 0;
}

char *AIL_set_redist_directory(const char *directory)
{
    static char previous[260];

    (void)directory;
    return previous;
}

S32 AIL_waveOutOpen(HDIGDRIVER *driver, void *waveOut, S32 deviceId, const void *format)
{
    (void)waveOut;
    (void)format;
    gDriver.open = 1;
    if (driver)
        *driver = &gDriver;
    S4Log("miles: AIL_waveOutOpen(device %ld)", (long)deviceId);
    return 0;
}

S32 AIL_digital_handle_release(HDIGDRIVER driver) { (void)driver; return 1; }
S32 AIL_digital_handle_reacquire(HDIGDRIVER driver) { (void)driver; return 1; }
S32 AIL_digital_CPU_percent(HDIGDRIVER driver) { (void)driver; return 0; }

/* ------------------------------------------------------------------ */
/* Streams                                                             */

HSTREAM AIL_open_stream(HDIGDRIVER driver, const char *fileName, S32 streamMemory)
{
    struct S4MilesStream *s = NULL;
    int index;
    unsigned char magic[4];

    (void)driver;
    (void)streamMemory;
    for (index = 0; index < MAX_STREAMS; ++index) {
        if (!gStreams[index].used) {
            s = &gStreams[index];
            break;
        }
    }
    if (s == NULL || fileName == NULL) {
        S4Log("miles: AIL_open_stream(%s): no free stream", fileName ? fileName : "(null)");
        return NULL;
    }
    memset(s, 0, sizeof(*s));
    if ((s->file = S4FOpen(fileName, "rb")) == NULL) {
        S4Log("miles: AIL_open_stream(%s): file not found", fileName);
        return NULL;
    }
    fseek(s->file, 0, SEEK_END);
    s->fileSize = ftell(s->file);
    fseek(s->file, 0, SEEK_SET);
    if (fread(magic, 1, 4, s->file) == 4 && !memcmp(magic, "RIFF", 4)) {
        if (!ParseWave(s)) {
            S4Log("miles: AIL_open_stream(%s): unsupported WAVE", fileName);
            fclose(s->file);
            return NULL;
        }
        fseek(s->file, s->dataStart, SEEK_SET);
    } else {
        s->isMp3 = 1;
        mp3dec_init(&s->decoder);
        s->dataEnd = s->fileSize;
        /* The first frame gives rate and channels (needed by the output). */
        if (!DecodeMp3Frame(s)) {
            S4Log("miles: AIL_open_stream(%s): no MP3 frame", fileName);
            fclose(s->file);
            return NULL;
        }
    }
    s->used = 1;
    s->volume = 127;
    s->pan = 64;
    S4Log("miles: AIL_open_stream(%s) -> %d (%s, %d Hz, %d ch, %ld bytes)", fileName, index,
          s->isMp3 ? "MP3" : "PCM", s->rate, s->channels, s->fileSize);
    return s;
}

void AIL_close_stream(HSTREAM s)
{
    if (s == NULL || !s->used)
        return;
    OutputClose(s);
    if (s->file)
        fclose(s->file);
    s->file = NULL;
    s->used = 0;
}

void AIL_start_stream(HSTREAM s)
{
    if (s == NULL || !s->used)
        return;
    if (!s->started) {
        if (!OutputOpen(s)) {
            s->finished = 1;
            return;
        }
        s->started = 1;
    }
    s->paused = 0;
    s->finished = 0;
}

void AIL_pause_stream(HSTREAM s, S32 onOff)
{
    if (s == NULL || !s->used || !s->started)
        return;
    s->paused = onOff != 0;
    OutputPause(s, s->paused);
}

S32 AIL_stream_status(HSTREAM s)
{
    if (s == NULL || !s->used)
        return SMP_FREE;
    if (s->finished)
        return SMP_DONE;
    if (!s->started || s->paused)
        return SMP_STOPPED;
    return SMP_PLAYING;
}

void AIL_set_stream_volume(HSTREAM s, S32 volume)
{
    if (s == NULL)
        return;
    s->volume = volume < 0 ? 0 : volume > 127 ? 127 : volume;
    ApplyVolume(s);
}

void AIL_set_stream_pan(HSTREAM s, S32 pan)
{
    if (s == NULL)
        return;
    s->pan = pan < 0 ? 0 : pan > 127 ? 127 : pan;
    ApplyVolume(s);
}

S32 AIL_stream_position(HSTREAM s)
{
    if (s == NULL)
        return 0;
    return s->isMp3 ? s->inputOffset : ftell(s->file) - s->dataStart;
}

void AIL_set_stream_position(HSTREAM s, S32 offset)
{
    if (s == NULL || !s->used)
        return;
    if (s->isMp3) {
        s->inputOffset = offset;
        s->inputLength = 0;
        s->pcmFrames = s->pcmUsed = 0;
        mp3dec_init(&s->decoder);
    } else {
        fseek(s->file, s->dataStart + offset, SEEK_SET);
    }
    s->sourceDone = 0;
}

void AIL_stream_info(HSTREAM s, S32 *dataRate, S32 *soundType, S32 *length, S32 *memory)
{
    if (dataRate)
        *dataRate = s ? s->rate : 0;
    if (soundType)
        *soundType = s && s->channels > 1 ? 3 : 1; /* DIG_F_STEREO_16 / MONO_16 */
    if (length)
        *length = s ? s->dataEnd - s->dataStart : 0;
    if (memory)
        *memory = INPUT_BYTES;
}

AILSTREAMCB AIL_register_stream_callback(HSTREAM s, AILSTREAMCB callback)
{
    AILSTREAMCB previous = s ? s->callback : NULL;

    if (s)
        s->callback = callback;
    return previous;
}

void S4MilesService(void)
{
    int index;

    for (index = 0; index < MAX_STREAMS; ++index) {
        struct S4MilesStream *s = &gStreams[index];

        if (!s->used || !s->started || s->paused || s->finished)
            continue;
        if (!OutputService(s) && s->sourceDone) {
            s->finished = 1;
            S4Log("miles: stream %d finished", index);
            if (s->callback)
                s->callback(s);
        }
    }
}

void S4MilesShutdown(void)
{
    int index;

    for (index = 0; index < MAX_STREAMS; ++index)
        AIL_close_stream(&gStreams[index]);
#ifndef macintosh
    if (gDump)
        fclose(gDump);
    gDump = NULL;
#endif
}

/* ------------------------------------------------------------------ */
/* Samples: whole sounds from memory (SoundEngine's PlaySoundFromMemory) */

/* IMA ADPCM (WAVE format 0x11, the game's Snd/0.snd sounds). */
static const short kImaStep[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66,
    73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408,
    449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630,
    9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
    32767};
static const signed char kImaIndex[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

static int ImaNibble(int nibble, int *predictor, int *index)
{
    int step = kImaStep[*index], diff = step >> 3;

    if (nibble & 4)
        diff += step;
    if (nibble & 2)
        diff += step >> 1;
    if (nibble & 1)
        diff += step >> 2;
    *predictor += (nibble & 8) ? -diff : diff;
    if (*predictor > 32767)
        *predictor = 32767;
    else if (*predictor < -32768)
        *predictor = -32768;
    *index += kImaIndex[nibble & 7];
    if (*index < 0)
        *index = 0;
    else if (*index > 88)
        *index = 88;
    return *predictor;
}

/* Mono or stereo IMA ADPCM blocks: per channel a 4-byte header
   (predictor, step index), then 4-byte groups per channel, low nibble
   first. */
static long DecodeIma(const unsigned char *data, long size, int channels, int align, short *out,
                      long maxFrames)
{
    long frames = 0;

    while (size >= 4L * channels && frames < maxFrames) {
        int predictor[2], index[2], channel;
        long block = size < align ? size : align, at = 4L * channels;

        for (channel = 0; channel < channels; ++channel) {
            predictor[channel] = (short)S4ReadLE16(data + 4 * channel);
            index[channel] = data[4 * channel + 2] > 88 ? 88 : data[4 * channel + 2];
            out[frames * channels + channel] = (short)predictor[channel];
        }
        ++frames;
        while (at + 4L * channels <= block) {
            for (channel = 0; channel < channels; ++channel) {
                int i;

                for (i = 0; i < 8; ++i) {
                    int nibble = (data[at + channel * 4 + i / 2] >> ((i & 1) * 4)) & 15;
                    long frame = frames + i;

                    if (frame < maxFrames)
                        out[frame * channels + channel] =
                            (short)ImaNibble(nibble, &predictor[channel], &index[channel]);
                }
            }
            frames += 8;
            at += 4L * channels;
        }
        if (frames > maxFrames)
            frames = maxFrames;
        data += block;
        size -= block;
    }
    return frames;
}

/* A RIFF WAVE image: 8/16-bit PCM or IMA ADPCM into sample->pcm. */
static int LoadWaveImage(struct S4MilesSample *sample, const unsigned char *image, long size)
{
    const unsigned char *fmt = NULL, *data = NULL;
    long position = 12, dataSize = 0, fmtSize = 0;
    int tag, channels, bits, align;
    long frames, i;

    if (size < 12 || memcmp(image, "RIFF", 4) || memcmp(image + 8, "WAVE", 4))
        return 0;
    while (position + 8 <= size) {
        long chunk = (long)LE32(image + position + 4);

        if (!memcmp(image + position, "fmt ", 4)) {
            fmt = image + position + 8;
            fmtSize = chunk;
        } else if (!memcmp(image + position, "data", 4)) {
            data = image + position + 8;
            dataSize = chunk;
            if (position + 8 + dataSize > size)
                dataSize = size - position - 8;
            break;
        }
        position += 8 + ((chunk + 1) & ~1L);
    }
    if (fmt == NULL || fmtSize < 16 || data == NULL)
        return 0;
    tag = S4ReadLE16(fmt);
    channels = S4ReadLE16(fmt + 2);
    align = S4ReadLE16(fmt + 12);
    bits = S4ReadLE16(fmt + 14);
    if (channels < 1 || channels > 2)
        return 0;
    if (tag == 0x11 && bits == 4 && align > 4 * channels) {
        long perBlock = (align - 4L * channels) * 2 / channels + 1;

        frames = (dataSize + align - 1) / align * perBlock;
    } else if (tag == 1 && (bits == 8 || bits == 16)) {
        frames = dataSize / (channels * bits / 8);
    } else {
        S4Log("miles: sample format 0x%x/%d bits not supported", tag, bits);
        return 0;
    }
    free(sample->pcm);
    sample->pcm = (short *)malloc((size_t)frames * channels * sizeof(short));
    if (sample->pcm == NULL)
        return 0;
    if (tag == 0x11) {
        frames = DecodeIma(data, dataSize, channels, align, sample->pcm, frames);
    } else if (bits == 16) {
        for (i = 0; i < frames * channels; ++i)
            sample->pcm[i] = (short)S4ReadLE16(data + 2 * i);
    } else {
        for (i = 0; i < frames * channels; ++i)
            sample->pcm[i] = (short)((data[i] - 128) << 8);
    }
    sample->frames = frames;
    sample->channels = channels;
    sample->fileRate = sample->rate = (int)LE32(fmt + 4);
    return frames > 0;
}

#ifdef macintosh
static void SampleCommand(struct S4MilesSample *sample, short cmd, long param2)
{
    SndCommand command;

    command.cmd = cmd;
    command.param1 = 0;
    command.param2 = param2;
    SndDoImmediate(sample->channel, &command);
}

static void SampleVolume(struct S4MilesSample *sample)
{
    long left = sample->volume * 0x100L / 127, right = left;

    if (sample->pan > 64)
        left = left * (127 - sample->pan) / 63;
    else if (sample->pan < 64)
        right = right * sample->pan / 64;
    if (sample->channel)
        SampleCommand(sample, volumeCmd, (right << 16) | left);
}

static void SampleSilence(struct S4MilesSample *sample)
{
    if (sample->channel && sample->playing) {
        SampleCommand(sample, flushCmd, 0);
        SampleCommand(sample, quietCmd, 0);
    }
    sample->playing = 0;
}
#endif

HSAMPLE AIL_allocate_sample_handle(HDIGDRIVER driver)
{
    int index;

    (void)driver;
    for (index = 0; index < MAX_SAMPLES; ++index) {
        if (!gSamples[index].used) {
            memset(&gSamples[index], 0, sizeof(gSamples[index]));
            gSamples[index].used = 1;
            gSamples[index].status = SMP_DONE;
            gSamples[index].volume = 127;
            gSamples[index].pan = 64;
            return &gSamples[index];
        }
    }
    return NULL;
}

void AIL_release_sample_handle(HSAMPLE sample)
{
    if (sample == NULL)
        return;
#ifdef macintosh
    SampleSilence(sample);
    if (sample->channel)
        SndDisposeChannel(sample->channel, true);
    sample->channel = NULL;
#endif
    free(sample->pcm);
    sample->pcm = NULL;
    sample->used = 0;
}

void AIL_init_sample(HSAMPLE sample)
{
    if (sample == NULL)
        return;
    AIL_end_sample(sample);
    sample->volume = 127;
    sample->pan = 64;
    sample->callback = NULL;
}

/* Only ".wav" images (the game's sounds); 0 when the format is unknown. */
S32 AIL_set_named_sample_file(HSAMPLE sample, const char *fileTypeSuffix, const void *fileImage,
                              S32 fileSize, S32 block)
{
    (void)block;
    if (sample == NULL || fileImage == NULL || fileTypeSuffix == NULL || _stricmp(fileTypeSuffix, ".wav") != 0)
        return 0;
    AIL_end_sample(sample);
    return LoadWaveImage(sample, (const unsigned char *)fileImage, fileSize);
}

void AIL_set_sample_type(HSAMPLE sample, S32 format, U32 flags) { (void)sample; (void)format; (void)flags; }

void AIL_start_sample(HSAMPLE sample)
{
    if (sample == NULL || sample->pcm == NULL || sample->frames <= 0 || sample->rate <= 0)
        return;
#ifdef macintosh
    {
        SndCommand command;

        if (sample->channel == NULL) {
            if (!gCallbackUPP)
                gCallbackUPP = NewSndCallBackUPP(ChannelCallback);
            if (SndNewChannel(&sample->channel, sampledSynth, initStereo, gCallbackUPP) != noErr) {
                S4LogAlways("miles: SndNewChannel for a sample failed");
                sample->channel = NULL;
                sample->status = SMP_DONE;
                return;
            }
        }
        SampleSilence(sample);
        SampleVolume(sample);
        memset(&sample->header, 0, sizeof(sample->header));
        sample->header.samplePtr = (Ptr)sample->pcm;
        sample->header.numChannels = (unsigned long)sample->channels;
        sample->header.sampleRate = (UnsignedFixed)((unsigned long)sample->rate << 16);
        sample->header.encode = extSH;
        sample->header.baseFrequency = kMiddleC;
        sample->header.numFrames = (unsigned long)sample->frames;
        sample->header.sampleSize = 16;
        sample->playing = 1;
        command.cmd = bufferCmd;
        command.param1 = 0;
        command.param2 = (long)&sample->header;
        SndDoCommand(sample->channel, &command, true);
        command.cmd = callBackCmd;
        command.param1 = 0;
        command.param2 = SAMPLE_CALLBACK_TAG | (long)(sample - gSamples);
        SndDoCommand(sample->channel, &command, true);
    }
#else
    sample->endTick = GetTickCount() + (unsigned long)((unsigned long long)sample->frames * 1000 / (unsigned)sample->rate);
#endif
    sample->status = SMP_PLAYING;
}

void AIL_stop_sample(HSAMPLE sample)
{
    if (sample == NULL || sample->status != SMP_PLAYING)
        return;
#ifdef macintosh
    SampleSilence(sample);
#endif
    sample->status = SMP_STOPPED;
}

void AIL_resume_sample(HSAMPLE sample)
{
    if (sample != NULL && sample->status == SMP_STOPPED)
        AIL_start_sample(sample);
}

void AIL_end_sample(HSAMPLE sample)
{
    if (sample == NULL)
        return;
#ifdef macintosh
    SampleSilence(sample);
#endif
    sample->status = SMP_DONE;
}

/* A playing sample is done once its sound has been heard (the Sound
   Manager's callBackCmd; real time on the host). Not yet: the EOS
   callback (SoundEngine registers it only for some sounds). */
U32 AIL_sample_status(HSAMPLE sample)
{
    if (sample == NULL)
        return SMP_FREE;
#ifdef macintosh
    if (sample->status == SMP_PLAYING && !sample->playing)
        sample->status = SMP_DONE;
#else
    if (sample->status == SMP_PLAYING && (long)(GetTickCount() - sample->endTick) >= 0)
        sample->status = SMP_DONE;
#endif
    return sample->status;
}

void AIL_set_sample_volume(HSAMPLE sample, S32 volume)
{
    if (sample == NULL)
        return;
    sample->volume = volume < 0 ? 0 : volume > 127 ? 127 : volume;
#ifdef macintosh
    SampleVolume(sample);
#endif
}

void AIL_set_sample_pan(HSAMPLE sample, S32 pan)
{
    if (sample == NULL)
        return;
    sample->pan = pan < 0 ? 0 : pan > 127 ? 127 : pan;
#ifdef macintosh
    SampleVolume(sample);
#endif
}

S32 AIL_sample_playback_rate(HSAMPLE sample) { return sample ? sample->rate : 0; }
void AIL_set_sample_playback_rate(HSAMPLE sample, S32 rate) { if (sample) sample->rate = rate; }
AILSAMPLECB AIL_register_EOS_callback(HSAMPLE sample, AILSAMPLECB callback)
{
    AILSAMPLECB previous = sample ? sample->callback : NULL;

    if (sample)
        sample->callback = callback;
    return previous;
}
S32 AIL_minimum_sample_buffer_size(HDIGDRIVER driver, S32 rate, S32 format)
{
    (void)driver; (void)format;
    return rate / 10 * 4;
}
S32 AIL_sample_buffer_ready(HSAMPLE sample) { (void)sample; return -1; }
void AIL_load_sample_buffer(HSAMPLE sample, U32 number, const void *buffer, U32 length)
{
    (void)sample; (void)number; (void)buffer; (void)length;
}
