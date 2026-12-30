#include "lc_fortune.h"

#include <stddef.h>

const lc_fortune_t *lc_fortune_get(lc_lang_t lang, int index)
{
    if (index < 0 || index >= LC_FORTUNE_COUNT) index = 0;
    switch (lang) {
    case LC_LANG_ZH_HANS: return &LC_FORTUNE_ZH_HANS[index];
    case LC_LANG_ZH_HANT: return &LC_FORTUNE_ZH_HANT[index];
    default: return &LC_FORTUNE_EN[index];
    }
}

// Tables are ordered by grade: 8 上上, 16 上吉, then 8 中吉.
lc_fortune_grade_t lc_fortune_grade(int index)
{
    if (index < 8) return LC_FORTUNE_TOP;
    if (index < LC_FORTUNE_FAIR_START) return LC_FORTUNE_GOOD;
    return LC_FORTUNE_FAIR;
}

const char *lc_fortune_step(lc_lang_t lang, int index)
{
    if (index < LC_FORTUNE_FAIR_START || index >= LC_FORTUNE_COUNT) return NULL;
    int step = index - LC_FORTUNE_FAIR_START;
    if (lang == LC_LANG_ZH_HANS) return LC_FORTUNE_STEPS_ZH_HANS[step];
    if (lang == LC_LANG_ZH_HANT) return LC_FORTUNE_STEPS_ZH_HANT[step];
    return NULL;
}

int lc_fortune_draw(int previous, uint32_t random)
{
    if (previous < 0 || previous >= LC_FORTUNE_COUNT) return (int)(random % LC_FORTUNE_COUNT);
    return (previous + 1 + (int)(random % (LC_FORTUNE_COUNT - 1))) % LC_FORTUNE_COUNT;
}

void lc_fortune_lucky_numbers(uint32_t seed, uint8_t out[LC_LUCKY_NUMBERS])
{
    uint64_t used = 0;
    uint32_t x = seed ? seed : 0x9E3779B9u;
    for (int n = 0; n < LC_LUCKY_NUMBERS;) {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        int v = 1 + (int)(x % 49);
        if (used & (1ull << v)) continue;
        used |= 1ull << v;
        n++;
    }
    int n = 0;
    for (int v = 1; v <= 49; v++) {
        if (used & (1ull << v)) out[n++] = (uint8_t)v;
    }
}
