#include "lc_fonts.h"

#define DECLARE_LANG(lang)                         \
    LV_FONT_DECLARE(lc_font_##lang##_r12)          \
    LV_FONT_DECLARE(lc_font_##lang##_m12)          \
    LV_FONT_DECLARE(lc_font_##lang##_m10)          \
    LV_FONT_DECLARE(lc_font_##lang##_m13)          \
    LV_FONT_DECLARE(lc_font_##lang##_r13)          \
    LV_FONT_DECLARE(lc_font_##lang##_r15)          \
    LV_FONT_DECLARE(lc_font_##lang##_m16)          \
    LV_FONT_DECLARE(lc_font_##lang##_m26)          \
    LV_FONT_DECLARE(lc_font_##lang##_m76)

DECLARE_LANG(en)
DECLARE_LANG(hans)
DECLARE_LANG(hant)
LV_FONT_DECLARE(lc_font_en_r16)
LV_FONT_DECLARE(lc_font_hans_r17)
LV_FONT_DECLARE(lc_font_hans_m17)
LV_FONT_DECLARE(lc_font_hans_m24)
LV_FONT_DECLARE(lc_font_hant_r17)
LV_FONT_DECLARE(lc_font_hant_m17)
LV_FONT_DECLARE(lc_font_hant_m24)

static const lc_fonts_t FONTS_EN = {
    .caption = &lc_font_en_r12, .chip = &lc_font_en_m12, .key = &lc_font_en_m10,
    .title = &lc_font_en_m13, .value = &lc_font_en_r13, .body = &lc_font_en_r15,
    .head = &lc_font_en_m16, .item = &lc_font_en_r16, .item_strong = &lc_font_en_m16,
    .lunar = &lc_font_en_m16, .digits = &lc_font_en_m26, .seal = NULL,
    .numeral = &lc_font_en_m76,
};

#define CJK_FONTS(lang)                                                                     \
    {                                                                                       \
        .caption = &lc_font_##lang##_r12, .chip = &lc_font_##lang##_m12,                    \
        .key = &lc_font_##lang##_m10, .title = &lc_font_##lang##_m13,                       \
        .value = &lc_font_##lang##_r13, .body = &lc_font_##lang##_r15,                      \
        .head = &lc_font_##lang##_m16, .item = &lc_font_##lang##_r17,                       \
        .item_strong = &lc_font_##lang##_m17, .lunar = &lc_font_##lang##_m26,               \
        .digits = &lc_font_##lang##_m26, .seal = &lc_font_##lang##_m24,                     \
        .numeral = &lc_font_##lang##_m76,                                                   \
    }

static const lc_fonts_t FONTS_HANS = CJK_FONTS(hans);
static const lc_fonts_t FONTS_HANT = CJK_FONTS(hant);

const lc_fonts_t *lc_fonts(lc_lang_t lang)
{
    switch (lang) {
    case LC_LANG_ZH_HANS: return &FONTS_HANS;
    case LC_LANG_ZH_HANT: return &FONTS_HANT;
    default: return &FONTS_EN;
    }
}
