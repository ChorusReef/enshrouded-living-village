#ifndef SOF_AUDIO_SETTINGS_H
#define SOF_AUDIO_SETTINGS_H
#include <wchar.h>
#include "../../content/content.h"

/* Read-only preference cache. Force rechecks at Play; active playback polls at
 * most once per second. File content is reparsed only after a metadata change.
 * Failure zeroes the levels. These functions never edit game preferences. */
bool sof_audio_settings_path(const wchar_t *steam_root,uint32_t account,wchar_t *out,size_t capacity);
bool sof_audio_settings_from_path(const wchar_t *path,uint64_t now_ms,bool force,SofAudioLevels *out);
bool sof_audio_settings_current(uint64_t now_ms,bool force,SofAudioLevels *out);
void sof_audio_settings_reset(void);
#endif
