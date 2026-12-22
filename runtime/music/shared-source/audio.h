#ifndef SOF_MUSIC_AUDIO_H
#define SOF_MUSIC_AUDIO_H
#include <stdbool.h>
#include <wchar.h>
#include <stdint.h>
/* Solo-local, one-shot preview. No loop, native song events or NPC writes.
 * Only our generated, conventional PCM WAV (at most 60 s) is accepted. */
#define SOF_AUDIO_MAX_MS 60000u
typedef enum { SOF_PART_MISSING, SOF_PART_READY, SOF_PART_INVALID } SofAudioPartState;
SofAudioPartState sof_audio_part_state(const wchar_t *path,unsigned duration_ms);
bool sof_audio_preview_play(const wchar_t *path,float gain);
bool sof_audio_preview_set_gain(float gain);
bool sof_audio_band_gain(unsigned slot,const wchar_t *path,float gain);
uint32_t sof_audio_preview_error(void);
unsigned sof_audio_preview_duration_ms(const wchar_t *path);
void sof_audio_preview_stop(void);
#endif
