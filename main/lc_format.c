#include "lc_format.h"

#include <stdio.h>
#include <string.h>

// Format strings come from the language tables, whose argument order is
// documented in lc_text.h and checked by tests/test_lucky_calendar.c.
#if defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wformat-nonliteral"
#endif

static const char *S(lc_lang_t lang, lc_str_t id)
{
    return lc_text(lang)->str[id];
}

void lc_detail_build(lc_lang_t lang, const lc_day_t *day, bool ji, lc_detail_t *out)
{
    uint32_t mask = ji ? day->ji : day->yi;
    out->cat_count = lc_categories_list(mask, out->cats, LC_CAT_COUNT);
    out->ji_all = ji && (day->flags & LC_DAY_FLAG_JI_ALL);
    out->items = out->cat_count + (out->ji_all ? 1 : 0);
    out->empty = out->items == 0;
    if (out->empty) out->items = 1;
    if (lc_lang_is_cjk(lang)) {
        out->rows = (out->items + 1) / 2;
        out->visible_rows = LC_DETAIL_CJK_ROWS;
    } else {
        out->rows = out->items;
        out->visible_rows = LC_DETAIL_EN_ROWS;
    }
}

void lc_fmt_greg_line(lc_lang_t lang, lc_date_t date, char *buf, size_t size)
{
    const lc_text_t *t = lc_text(lang);
    const char *weekday = t->weekday[lc_weekday(date)];
    if (lc_lang_is_cjk(lang)) {
        snprintf(buf, size, t->str[LC_STR_GREG_LINE_FMT], date.year, date.month, weekday);
    } else {
        snprintf(buf, size, t->str[LC_STR_GREG_LINE_FMT], t->month_abbr[date.month - 1],
                 date.year, weekday);
    }
}

void lc_fmt_full_date(lc_lang_t lang, lc_date_t date, char *buf, size_t size)
{
    const lc_text_t *t = lc_text(lang);
    if (lc_lang_is_cjk(lang)) {
        snprintf(buf, size, t->str[LC_STR_FULL_DATE_FMT], date.year, date.month, date.day,
                 t->weekday[lc_weekday(date)]);
    } else {
        snprintf(buf, size, t->str[LC_STR_FULL_DATE_FMT], t->weekday_abbr[lc_weekday(date)],
                 t->month_abbr[date.month - 1], date.day, date.year);
    }
}

static void cjk_lunar(lc_lang_t lang, const lc_day_t *day, char *buf, size_t size)
{
    const lc_text_t *t = lc_text(lang);
    snprintf(buf, size, "%s%s%s", day->leap_month ? t->str[LC_STR_LEAP_PREFIX] : "",
             t->lunar_month[day->lunar_month - 1], t->lunar_day[day->lunar_day - 1]);
}

void lc_fmt_lunar(lc_lang_t lang, const lc_day_t *day, char *buf, size_t size)
{
    if (lc_lang_is_cjk(lang)) {
        cjk_lunar(lang, day, buf, size);
        return;
    }
    snprintf(buf, size, S(lang, day->leap_month ? LC_STR_LUNAR_LEAP_FMT : LC_STR_LUNAR_FMT),
             day->lunar_month, day->lunar_day);
}

void lc_fmt_lunar_short(lc_lang_t lang, const lc_day_t *day, char *buf, size_t size)
{
    if (lc_lang_is_cjk(lang)) {
        cjk_lunar(lang, day, buf, size);
        return;
    }
    snprintf(buf, size,
             S(lang, day->leap_month ? LC_STR_LUNAR_SHORT_LEAP_FMT : LC_STR_LUNAR_SHORT_FMT),
             day->lunar_month, day->lunar_day);
}

void lc_fmt_detail_status(lc_lang_t lang, lc_date_t date, const lc_day_t *day, char *buf,
                          size_t size)
{
    char lunar[32];
    lc_fmt_lunar_short(lang, day, lunar, sizeof(lunar));
    const lc_text_t *t = lc_text(lang);
    if (lc_lang_is_cjk(lang)) {
        snprintf(buf, size, t->str[LC_STR_DETAIL_STATUS_FMT], date.month, date.day, lunar);
    } else {
        snprintf(buf, size, t->str[LC_STR_DETAIL_STATUS_FMT], t->month_abbr[date.month - 1],
                 date.day, lunar);
    }
}

void lc_fmt_month_count(lc_lang_t lang, int count, char *buf, size_t size)
{
    snprintf(buf, size, S(lang, LC_STR_MONTH_COUNT_FMT), count);
}

void lc_fmt_month_title(lc_lang_t lang, int year, int month, char *buf, size_t size)
{
    const lc_text_t *t = lc_text(lang);
    if (lc_lang_is_cjk(lang)) {
        snprintf(buf, size, t->str[LC_STR_MONTH_TITLE_FMT], year, month);
    } else {
        snprintf(buf, size, t->str[LC_STR_MONTH_TITLE_FMT], t->month_long[month - 1], year);
    }
}

void lc_fmt_next_good(lc_lang_t lang, lc_date_t date, char *buf, size_t size)
{
    const lc_text_t *t = lc_text(lang);
    const char *weekday = t->weekday_abbr[lc_weekday(date)];
    if (lc_lang_is_cjk(lang)) {
        snprintf(buf, size, t->str[LC_STR_NEXT_GOOD_FMT], date.month, date.day, weekday);
    } else {
        snprintf(buf, size, t->str[LC_STR_NEXT_GOOD_FMT], t->month_abbr[date.month - 1],
                 date.day, weekday);
    }
}

void lc_fmt_no_data(lc_lang_t lang, int year, char *buf, size_t size)
{
    snprintf(buf, size, S(lang, LC_STR_NO_DATA_FMT), year);
}

void lc_fmt_sleep(lc_lang_t lang, int index, char *buf, size_t size)
{
    if (index < 0 || index >= LC_SLEEP_COUNT || LC_SLEEP_SECONDS[index] == LC_SLEEP_ALWAYS_ON) {
        snprintf(buf, size, "%s", S(lang, LC_STR_ALWAYS_ON));
        return;
    }
    snprintf(buf, size, S(lang, LC_STR_SLEEP_MIN_FMT), LC_SLEEP_SECONDS[index] / 60);
}

void lc_fmt_date_iso(lc_date_t date, char *buf, size_t size)
{
    snprintf(buf, size, "%04d-%02d-%02d", date.year, date.month, date.day);
}

static bool cjk_closing(const char *p)
{
    // Only marks the UI text uses, so every one has a glyph.
    static const char *const MARKS[] = { "，", "。", "、", "；", "：", "…" };
    for (size_t i = 0; i < sizeof(MARKS) / sizeof(MARKS[0]); i++) {
        if (strncmp(p, MARKS[i], strlen(MARKS[i])) == 0) return true;
    }
    return false;
}

static int utf8_len(unsigned char c)
{
    return c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
}

void lc_fmt_cjk_wrap(const char *text, int per_line, char *buf, size_t size)
{
    size_t n = 0;
    int col = 0;
    if (!size) return;
    for (const char *p = text; *p;) {
        int len = utf8_len((unsigned char)*p);
        if (col == per_line && !cjk_closing(p)) {
            if (n + 1 >= size) break;
            buf[n++] = '\n';
            col = 0;
        }
        if (n + (size_t)len >= size) break;
        memcpy(buf + n, p, (size_t)len);
        n += (size_t)len;
        p += len;
        if (col < per_line) col++;
    }
    buf[n] = '\0';
}
