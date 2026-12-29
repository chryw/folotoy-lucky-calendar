#include "lc_text.h"

#include <stddef.h>

const lc_text_t *lc_text(lc_lang_t lang)
{
    switch (lang) {
    case LC_LANG_ZH_HANS: return &LC_TEXT_ZH_HANS;
    case LC_LANG_ZH_HANT: return &LC_TEXT_ZH_HANT;
    default: return &LC_TEXT_EN;
    }
}
