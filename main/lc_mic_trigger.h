#pragma once

#include <stdbool.h>
#include <stdint.h>

// One frame is 15 ms at 16 kHz. Tune these starting values on the device.
enum { LC_MIC_FRAME_SAMPLES = 240, LC_MIC_BASELINE_FRAMES = 16, LC_MIC_TRIGGER_FRAMES = 32 };

typedef struct {
    uint32_t baseline_sum;
    unsigned baseline_frames;
    unsigned loud_frames;
} lc_mic_trigger_t;

static inline bool lc_mic_trigger_feed(lc_mic_trigger_t *s, const int16_t pcm[LC_MIC_FRAME_SAMPLES])
{
    int32_t sum = 0;
    for (int i = 0; i < LC_MIC_FRAME_SAMPLES; i++) sum += pcm[i];
    int32_t mean = sum / LC_MIC_FRAME_SAMPLES;
    uint32_t total = 0;
    for (int i = 0; i < LC_MIC_FRAME_SAMPLES; i++) {
        int32_t delta = pcm[i] - mean;
        total += delta < 0 ? -delta : delta;
    }
    uint32_t level = total / LC_MIC_FRAME_SAMPLES;
    if (s->baseline_frames < LC_MIC_BASELINE_FRAMES) {
        s->baseline_sum += level;
        s->baseline_frames++;
        return false;
    }
    uint32_t baseline = s->baseline_sum / LC_MIC_BASELINE_FRAMES;
    uint32_t threshold = 2 * baseline + 200;
    if (threshold < 350) threshold = 350;
    if (level < threshold) s->loud_frames = 0;
    else s->loud_frames++;
    return s->loud_frames >= LC_MIC_TRIGGER_FRAMES;
}
