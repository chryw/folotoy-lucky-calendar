// main/lc_format.h — localized display strings and 宜/忌 page layout. Pure C.
#pragma once

#include "lc_almanac.h"
#include "lc_text.h"

#include <stdbool.h>
#include <stddef.h>

// 宜/忌 content area: 168 px tall. CJK uses a 2-column grid of 24 px rows,
// English a single column of 28 px rows that scrolls.
#define LC_DETAIL_CJK_ROWS 8
#define LC_DETAIL_EN_ROWS 7

typedef struct {
    uint8_t cats[LC_CAT_COUNT];
    int cat_count;
    bool ji_all;        // leading "诸事不宜" item
    bool empty;         // single "nothing listed" item
    int items;          // total cells/rows shown
    int rows;
    int visible_rows;
} lc_detail_t;

void lc_detail_build(lc_lang_t lang, const lc_day_t *day, bool ji, lc_detail_t *out);

void lc_fmt_greg_line(lc_lang_t lang, lc_date_t date, char *buf, size_t size);
void lc_fmt_full_date(lc_lang_t lang, lc_date_t date, char *buf, size_t size);
void lc_fmt_lunar(lc_lang_t lang, const lc_day_t *day, char *buf, size_t size);
void lc_fmt_lunar_short(lc_lang_t lang, const lc_day_t *day, char *buf, size_t size);
void lc_fmt_detail_status(lc_lang_t lang, lc_date_t date, const lc_day_t *day, char *buf,
                          size_t size);
void lc_fmt_month_count(lc_lang_t lang, int count, char *buf, size_t size);
void lc_fmt_month_title(lc_lang_t lang, int year, int month, char *buf, size_t size);
void lc_fmt_next_good(lc_lang_t lang, lc_date_t date, char *buf, size_t size);
void lc_fmt_no_data(lc_lang_t lang, int year, char *buf, size_t size);
void lc_fmt_sleep(lc_lang_t lang, int index, char *buf, size_t size);
void lc_fmt_date_iso(lc_date_t date, char *buf, size_t size);
// Hard-wraps full-width CJK text every `per_line` glyphs. Closing punctuation
// never starts a line: it hangs at the end of the previous one (悬挂标点).
void lc_fmt_cjk_wrap(const char *text, int per_line, char *buf, size_t size);
