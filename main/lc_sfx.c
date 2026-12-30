#include "lc_sfx.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

enum { V_SINE = 0, V_WOOD, V_BELL, V_NOISE };

#define N(kind, at, dur, f0, f1, amp, tau, att) { kind, at, dur, f0, f1, amp, tau, att }

static const lc_sfx_note_t TICK[] = {
    N(V_NOISE, 0, 30, 7000, 1800, 55, 6, 1),
    N(V_WOOD, 0, 25, 2200, 2000, 16, 5, 0),
};
static const lc_sfx_note_t PAGE[] = {
    N(V_NOISE, 0, 170, 5000, 700, 42, 60, 70),
    N(V_NOISE, 150, 30, 7000, 1800, 45, 6, 1),
};
static const lc_sfx_note_t ENTER[] = {
    N(V_WOOD, 0, 90, 1047, 1047, 45, 22, 1),
};
static const lc_sfx_note_t BACK[] = {
    N(V_WOOD, 0, 100, 880, 620, 40, 25, 1),
};
static const lc_sfx_note_t TODAY[] = {
    N(V_BELL, 0, 420, 1047, 1047, 30, 140, 2),
    N(V_BELL, 90, 420, 1319, 1319, 30, 140, 2),
    N(V_BELL, 180, 520, 1568, 1568, 32, 180, 2),
};
static const lc_sfx_note_t SNIP[] = {
    N(V_NOISE, 0, 22, 8000, 3500, 70, 5, 0),
    N(V_SINE, 0, 18, 3800, 3000, 20, 4, 0),
    N(V_NOISE, 120, 22, 8000, 3500, 70, 5, 0),
    N(V_SINE, 120, 18, 3800, 3000, 20, 4, 0),
};
// Bamboo sticks rattling in the cup, one stick falling out, then a temple bell.
static const lc_sfx_note_t SHAKE[] = {
    N(V_NOISE, 0, 560, 3000, 600, 14, 200, 40),
    N(V_WOOD, 0, 35, 760, 760, 34, 9, 0),
    N(V_WOOD, 70, 35, 900, 900, 30, 9, 0),
    N(V_WOOD, 130, 35, 680, 680, 34, 9, 0),
    N(V_WOOD, 210, 35, 820, 820, 30, 9, 0),
    N(V_WOOD, 260, 35, 720, 720, 34, 9, 0),
    N(V_WOOD, 340, 35, 880, 880, 30, 9, 0),
    N(V_WOOD, 400, 35, 640, 640, 34, 9, 0),
    N(V_WOOD, 470, 35, 840, 840, 30, 9, 0),
    N(V_WOOD, 520, 35, 700, 700, 32, 9, 0),
    N(V_WOOD, 640, 60, 520, 520, 50, 14, 0),
    N(V_WOOD, 700, 50, 480, 480, 30, 12, 0),
    N(V_BELL, 820, 620, 1568, 1568, 30, 200, 2),
    N(V_BELL, 820, 620, 2093, 2093, 14, 160, 2),
};
// Cookie crunch, the slip's paper rustle, then a two-note chime.
static const lc_sfx_note_t CRACK[] = {
    N(V_NOISE, 0, 40, 6500, 900, 75, 12, 0),
    N(V_NOISE, 45, 35, 7500, 1200, 65, 10, 0),
    N(V_NOISE, 95, 50, 6000, 800, 70, 14, 0),
    N(V_NOISE, 170, 260, 4500, 1500, 18, 120, 30),
    N(V_BELL, 560, 600, 1319, 1319, 28, 200, 2),
    N(V_BELL, 660, 700, 1760, 1760, 28, 220, 2),
};

#define LEN(a) (int)(sizeof(a) / sizeof((a)[0]))

static const struct {
    const lc_sfx_note_t *notes;
    int count;
    uint16_t cue_ms;
} EFFECTS[LC_SFX_COUNT] = {
    [LC_SFX_TICK] = { TICK, LEN(TICK), 0 },
    [LC_SFX_PAGE] = { PAGE, LEN(PAGE), 0 },
    [LC_SFX_ENTER] = { ENTER, LEN(ENTER), 0 },
    [LC_SFX_BACK] = { BACK, LEN(BACK), 0 },
    [LC_SFX_TODAY] = { TODAY, LEN(TODAY), 0 },
    [LC_SFX_SNIP] = { SNIP, LEN(SNIP), 0 },
    [LC_SFX_SHAKE] = { SHAKE, LEN(SHAKE), 820 },
    [LC_SFX_CRACK] = { CRACK, LEN(CRACK), 560 },
};

// One sine period in Q15.
static int16_t s_sine[256];

static void init_sine(void)
{
    if (s_sine[64]) return;
    for (int i = 0; i < 256; i++) s_sine[i] = (int16_t)lrintf(32767.0f * sinf(6.2831853f * i / 256));
}

static uint32_t ms_to_samples(uint32_t ms)
{
    return ms * (LC_SFX_RATE / 1000);
}

static uint32_t hz_step(float hz)
{
    return (uint32_t)(hz * 4294967296.0f / LC_SFX_RATE);
}

// One-pole low-pass coefficient in Q15 for cutoff `hz`.
static int32_t pole(float hz)
{
    return (int32_t)lrintf(32768.0f * (1.0f - expf(-6.2831853f * hz / LC_SFX_RATE)));
}

uint32_t lc_sfx_length_ms(lc_sfx_id_t id)
{
    if (id <= LC_SFX_NONE || id >= LC_SFX_COUNT) return 0;
    uint32_t end = 0;
    for (int i = 0; i < EFFECTS[id].count; i++) {
        uint32_t e = (uint32_t)EFFECTS[id].notes[i].at_ms + EFFECTS[id].notes[i].dur_ms;
        if (e > end) end = e;
    }
    return end;
}

uint32_t lc_sfx_cue_ms(lc_sfx_id_t id)
{
    return id > LC_SFX_NONE && id < LC_SFX_COUNT ? EFFECTS[id].cue_ms : 0;
}

void lc_sfx_start(lc_sfx_t *s, lc_sfx_id_t id, uint32_t seed)
{
    init_sine();
    memset(s, 0, sizeof(*s));
    s->rng = seed ? seed : 0x2545F491u;
    if (id <= LC_SFX_NONE || id >= LC_SFX_COUNT) return;
    s->notes = EFFECTS[id].notes;
    s->count = EFFECTS[id].count;
    s->end = ms_to_samples(lc_sfx_length_ms(id));
}

static void voice_start(lc_sfx_voice_t *v, const lc_sfx_note_t *n)
{
    memset(v, 0, sizeof(*v));
    v->note = n;
    v->len = ms_to_samples(n->dur_ms);
    v->attack = ms_to_samples(n->attack_ms);
    v->env = 32767 * n->amp / 100;
    float tau = (float)ms_to_samples(n->tau_ms ? n->tau_ms : 1);
    v->env_mul = (int32_t)lrintf(65536.0f * expf(-1.0f / tau));
    if (n->kind == V_NOISE) {
        v->lp_a = pole(n->f0);
        v->hp_a = pole(n->f1);
    } else {
        v->step = hz_step(n->f0);
        v->dstep = v->len ? (int32_t)(((int64_t)hz_step(n->f1) - v->step) / (int64_t)v->len) : 0;
        // Wood rings an overtone at 2.4x, a bell an inharmonic partial at 2.76x.
        v->step2 = hz_step(n->f0 * (n->kind == V_BELL ? 2.76f : 2.4f));
    }
}

static uint32_t xorshift(uint32_t *x)
{
    *x ^= *x << 13;
    *x ^= *x >> 17;
    *x ^= *x << 5;
    return *x;
}

static int32_t voice_sample(lc_sfx_voice_t *v, uint32_t *rng)
{
    const lc_sfx_note_t *n = v->note;
    int32_t s;
    if (n->kind == V_NOISE) {
        int32_t x = (int32_t)(xorshift(rng) >> 16) - 32768;
        v->lp += (x - v->lp) * v->lp_a >> 15;
        v->lp2 += (v->lp - v->lp2) * v->hp_a >> 15;
        s = v->lp - v->lp2;  // band-pass: low-passed minus its lower band
    } else {
        int32_t a = s_sine[v->phase >> 24];
        if (n->kind == V_SINE) {
            s = a;
        } else {
            int32_t b = s_sine[v->phase2 >> 24];
            s = n->kind == V_BELL ? (2 * a + b) / 3 : (3 * a + b) / 4;
            v->phase2 += v->step2;
        }
        v->phase += v->step;
        v->step = (uint32_t)((int32_t)v->step + v->dstep);
    }
    int32_t gain = v->env;
    if (v->t < v->attack) {
        gain = (int32_t)((int64_t)gain * v->t / v->attack);
    } else {
        v->env = (int32_t)(((int64_t)v->env * v->env_mul) >> 16);
    }
    // 3 ms fade at the end avoids a click when a voice stops.
    uint32_t left = v->len - v->t;
    if (left < 48) gain = gain * (int32_t)left / 48;
    v->t++;
    return (int32_t)(((int64_t)s * gain) >> 15);
}

int lc_sfx_fill(lc_sfx_t *s, int16_t *out, int n)
{
    int written = 0;
    while (written < n && s->pos < s->end) {
        while (s->next < s->count && ms_to_samples(s->notes[s->next].at_ms) <= s->pos) {
            for (int i = 0; i < LC_SFX_VOICES; i++) {
                if (!s->voice[i].note) {
                    voice_start(&s->voice[i], &s->notes[s->next]);
                    break;
                }
            }
            s->next++;
        }
        int32_t mix = 0;
        for (int i = 0; i < LC_SFX_VOICES; i++) {
            lc_sfx_voice_t *v = &s->voice[i];
            if (!v->note) continue;
            mix += voice_sample(v, &s->rng);
            if (v->t >= v->len) v->note = NULL;
        }
        if (mix > 32767) mix = 32767;
        if (mix < -32768) mix = -32768;
        out[written++] = (int16_t)mix;
        s->pos++;
    }
    return written;
}
