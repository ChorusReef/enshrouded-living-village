#ifndef SOF_MUSIC_AUDIO_H
#define SOF_MUSIC_AUDIO_H
#include <stdbool.h>
#include <wchar.h>
#include <stdint.h>
/* Solo-local, one-shot preview. No loop, native song events or NPC writes.
 * Only our generated, conventional PCM WAV (at most 60 s) is accepted. */
#define SOF_AUDIO_MAX_MS 60000u
bool sof_audio_preview_play(const wchar_t *path,float gain);
bool sof_audio_preview_set_gain(float gain);
uint32_t sof_audio_preview_error(void);
unsigned sof_audio_preview_duration_ms(const wchar_t *path);
void sof_audio_preview_stop(void);
#endif
