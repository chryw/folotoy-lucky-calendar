// main/lc_fortune.h — fortune draw: an American restaurant fortune cookie in
// English, a feng shui 签 (fortune stick) in Chinese. Pure C, host-tested.
// Every language table has LC_FORTUNE_COUNT entries; the same index is the same
// 签 in Simplified and Traditional Chinese.
#pragma once

#include "lc_text.h"

#include <stdint.h>

#define LC_FORTUNE_COUNT 32
#define LC_FORTUNE_FAIR_START 24
#define LC_LUCKY_NUMBERS 6

typedef struct {
    const char *verse;  // EN: the cookie message; CJK: 签诗, two lines split by '\n'
    const char *note;   // CJK: 解签 reading; EN: NULL
} lc_fortune_t;

typedef enum {
    LC_FORTUNE_TOP = 0,  // 上上签
    LC_FORTUNE_GOOD,     // 上吉签
    LC_FORTUNE_FAIR,     // 中吉签: a small hurdle, always with a way forward
} lc_fortune_grade_t;

extern const lc_fortune_t LC_FORTUNE_EN[LC_FORTUNE_COUNT];
extern const lc_fortune_t LC_FORTUNE_ZH_HANS[LC_FORTUNE_COUNT];
extern const lc_fortune_t LC_FORTUNE_ZH_HANT[LC_FORTUNE_COUNT];
extern const char *const LC_FORTUNE_STEPS_ZH_HANS[LC_FORTUNE_COUNT - LC_FORTUNE_FAIR_START];
extern const char *const LC_FORTUNE_STEPS_ZH_HANT[LC_FORTUNE_COUNT - LC_FORTUNE_FAIR_START];

const lc_fortune_t *lc_fortune_get(lc_lang_t lang, int index);
lc_fortune_grade_t lc_fortune_grade(int index);
const char *lc_fortune_step(lc_lang_t lang, int index);
// A random index that differs from `previous` (pass -1 for the first draw).
int lc_fortune_draw(int previous, uint32_t random);
// Six distinct ascending numbers in 1..49, derived from `seed`.
void lc_fortune_lucky_numbers(uint32_t seed, uint8_t out[LC_LUCKY_NUMBERS]);
