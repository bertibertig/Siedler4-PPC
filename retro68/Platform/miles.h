/* S4 PPC: the subset of the Miles Sound System (mss32.dll 6.x) that
 * SoundEngine.dll imports (re/symbols/imports.txt), for Mac OS 9 and the
 * host build. Streams (music, MP3 speech) are complete: MP3 through
 * minimp3 (the mp3dec.asi provider) and RIFF PCM, played on a Sound
 * Manager channel each. Samples (sound effects) are logged stand-ins until
 * SoundEngine is reconstructed (docs/plan.md Phase 2/6).
 *
 * Names and argument order follow Miles; on Windows they are __stdcall,
 * which has no meaning on PowerPC. */
#ifndef S4_MILES_H
#define S4_MILES_H

#ifdef __cplusplus
extern "C" {
#endif

typedef long S32;
typedef unsigned long U32;
typedef struct S4MilesDriver *HDIGDRIVER;
typedef struct S4MilesStream *HSTREAM;
typedef struct S4MilesSample *HSAMPLE;
typedef void (*AILSTREAMCB)(HSTREAM stream);
typedef void (*AILSAMPLECB)(HSAMPLE sample);

/* AIL_sample_status / AIL_stream_status */
#define SMP_FREE 0x0001
#define SMP_DONE 0x0002
#define SMP_PLAYING 0x0004
#define SMP_STOPPED 0x0008

S32 AIL_startup(void);
void AIL_shutdown(void);
S32 AIL_set_preference(U32 number, S32 value);
char *AIL_set_redist_directory(const char *directory);
/* format is a WAVEFORMATEX * or NULL (default 22 kHz 16-bit stereo). */
S32 AIL_waveOutOpen(HDIGDRIVER *driver, void *waveOut, S32 deviceId, const void *format);
S32 AIL_digital_handle_release(HDIGDRIVER driver);
S32 AIL_digital_handle_reacquire(HDIGDRIVER driver);
S32 AIL_digital_CPU_percent(HDIGDRIVER driver);

HSTREAM AIL_open_stream(HDIGDRIVER driver, const char *fileName, S32 streamMemory);
void AIL_close_stream(HSTREAM stream);
void AIL_start_stream(HSTREAM stream);
void AIL_pause_stream(HSTREAM stream, S32 onOff);
S32 AIL_stream_status(HSTREAM stream);
void AIL_set_stream_volume(HSTREAM stream, S32 volume);   /* 0..127 */
void AIL_set_stream_pan(HSTREAM stream, S32 pan);         /* 0..127, 64 centre */
S32 AIL_stream_position(HSTREAM stream);                  /* bytes of the file */
void AIL_set_stream_position(HSTREAM stream, S32 offset);
void AIL_stream_info(HSTREAM stream, S32 *dataRate, S32 *soundType, S32 *length, S32 *memory);
AILSTREAMCB AIL_register_stream_callback(HSTREAM stream, AILSTREAMCB callback);

HSAMPLE AIL_allocate_sample_handle(HDIGDRIVER driver);
void AIL_release_sample_handle(HSAMPLE sample);
void AIL_init_sample(HSAMPLE sample);
S32 AIL_set_named_sample_file(HSAMPLE sample, const char *fileTypeSuffix, const void *fileImage,
                              S32 fileSize, S32 block);
void AIL_set_sample_type(HSAMPLE sample, S32 format, U32 flags);
void AIL_start_sample(HSAMPLE sample);
void AIL_stop_sample(HSAMPLE sample);
void AIL_resume_sample(HSAMPLE sample);
void AIL_end_sample(HSAMPLE sample);
U32 AIL_sample_status(HSAMPLE sample);
void AIL_set_sample_volume(HSAMPLE sample, S32 volume);
void AIL_set_sample_pan(HSAMPLE sample, S32 pan);
S32 AIL_sample_playback_rate(HSAMPLE sample);
void AIL_set_sample_playback_rate(HSAMPLE sample, S32 rate);
AILSAMPLECB AIL_register_EOS_callback(HSAMPLE sample, AILSAMPLECB callback);
S32 AIL_minimum_sample_buffer_size(HDIGDRIVER driver, S32 rate, S32 format);
S32 AIL_sample_buffer_ready(HSAMPLE sample);
void AIL_load_sample_buffer(HSAMPLE sample, U32 number, const void *buffer, U32 length);

/* Platform: called from the message pump (win32_msg.c) to keep stream
   buffers filled and fire end-of-stream callbacks outside interrupt time. */
void S4MilesService(void);

#ifdef __cplusplus
}
#endif

#endif
