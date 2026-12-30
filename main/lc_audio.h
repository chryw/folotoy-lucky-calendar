// One worker owns ES8311 playback and short microphone listening windows.
#pragma once

#include "lc_sfx.h"

#include <stdbool.h>
#include <stdint.h>

// codec_ok: bsp_audio_init() succeeded (and the codec was put to sleep).
void lc_audio_init(bool codec_ok, void (*heard)(uint32_t token, bool triggered));
// 0 mutes; otherwise the codec output volume in percent.
void lc_audio_set_volume(uint8_t percent);
void lc_audio_play(lc_sfx_id_t id);
bool lc_audio_listen(uint32_t token);
void lc_audio_stop_listening(void);
// Acknowledges that the worker will no longer touch audio before deep sleep.
bool lc_audio_shutdown(void);
