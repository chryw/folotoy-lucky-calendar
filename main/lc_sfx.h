// main/lc_sfx.h — tiny integer synth for UI sound effects (16 kHz mono PCM).
// Pure C: effects are timelines of decaying tones and filtered noise bursts,
// rendered in chunks so no effect needs a whole-clip buffer.
#pragma once

#include <stdint.h>

#define LC_SFX_RATE 16000

typedef enum {
    LC_SFX_NONE = 0,
    LC_SFX_TICK,   // paper tick: next / previous day, list moves
    LC_SFX_PAGE,   // page swish: month change, 宜 <-> 忌
    LC_SFX_ENTER,  // wood tap: open a page, confirm
    LC_SFX_BACK,   // lower wood tap: go back
    LC_SFX_TODAY,  // rising three-note chime: jump to today
    LC_SFX_SNIP,   // scissors snip: haircut days on
    LC_SFX_SHAKE,  // 签筒: sticks rattle, one drops, a bell rings
    LC_SFX_CRACK,  // fortune cookie: crunch, paper rustle, a chime
    LC_SFX_COUNT,
} lc_sfx_id_t;

typedef struct {
    uint8_t kind;
    uint16_t at_ms;
    uint16_t dur_ms;
    uint16_t f0;      // tone: start Hz; noise: low-pass cutoff Hz
    uint16_t f1;      // tone: end Hz;   noise: high-pass cutoff Hz
    uint8_t amp;      // 0..100
    uint8_t tau_ms;   // exponential decay time constant
    uint8_t attack_ms;
} lc_sfx_note_t;

#define LC_SFX_VOICES 6

typedef struct {
    const lc_sfx_note_t *note;
    uint32_t t, len, attack;
    uint32_t phase, step, phase2, step2;
    int32_t dstep;
    int32_t env, env_mul;
    int32_t lp, lp2, lp_a, hp_a;
} lc_sfx_voice_t;

typedef struct {
    const lc_sfx_note_t *notes;
    int count;
    int next;
    uint32_t pos;
    uint32_t end;
    uint32_t rng;
    lc_sfx_voice_t voice[LC_SFX_VOICES];
} lc_sfx_t;

void lc_sfx_start(lc_sfx_t *s, lc_sfx_id_t id, uint32_t seed);
// Renders up to n samples; returns how many were written (0 once finished).
int lc_sfx_fill(lc_sfx_t *s, int16_t *out, int n);
// Length of an effect, and when its closing chime starts (the reveal moment).
uint32_t lc_sfx_length_ms(lc_sfx_id_t id);
uint32_t lc_sfx_cue_ms(lc_sfx_id_t id);
