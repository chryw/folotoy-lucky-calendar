// Host tests for the Lucky Calendar pure logic: date math, almanac data,
// navigation, localized formatting, fortunes and sound effects. Run from the
// repository root.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lc_almanac.h"
#include "lc_battery.h"
#include "lc_calendar.h"
#include "lc_format.h"
#include "lc_fortune.h"
#include "lc_mic_trigger.h"
#include "lc_nav.h"
#include "lc_sfx.h"
#include "lc_text.h"

static uint8_t *read_file(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    assert(f);
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *buf = malloc((size_t)len);
    assert(buf && fread(buf, 1, (size_t)len, f) == (size_t)len);
    fclose(f);
    *size = (size_t)len;
    return buf;
}

static lc_date_t D(int y, int m, int d)
{
    lc_date_t date = { (int16_t)y, (int8_t)m, (int8_t)d };
    return date;
}

static void test_calendar(void)
{
    assert(lc_weekday(D(2027, 2, 6)) == 6);     // Saturday
    assert(lc_weekday(D(2027, 1, 1)) == 5);     // Friday
    assert(lc_weekday(D(2028, 2, 29)) == 2);    // Tuesday
    assert(lc_date_equal(lc_date_add(D(2027, 12, 31), 1), D(2028, 1, 1)));
    assert(lc_date_equal(lc_date_add(D(2028, 3, 1), -1), D(2028, 2, 29)));
    assert(lc_date_diff(D(2027, 1, 1), D(2028, 1, 1)) == 365);
    assert(lc_day_of_year(D(2028, 12, 31)) == 365);
    assert(!lc_date_valid(D(2027, 2, 29)));
    assert(lc_month_first_column(2027, 2) == 1);
    assert(lc_month_rows(2027, 2) == 5);
    assert(lc_month_rows(2027, 10) == 6);       // Friday start, 31 days
    int y = 2027, m = 1;
    lc_month_add(&y, &m, -1);
    assert(y == 2026 && m == 12);
    lc_month_add(&y, &m, 14);
    assert(y == 2028 && m == 2);
}

static void test_us_federal_holidays(void)
{
    // OPM's 2027 schedule, plus actual dates of the holidays observed on weekdays.
    const lc_date_t holidays[] = {
        {2027, 1, 1}, {2027, 1, 18}, {2027, 2, 15}, {2027, 5, 31},
        {2027, 6, 18}, {2027, 6, 19}, {2027, 7, 4}, {2027, 7, 5},
        {2027, 9, 6}, {2027, 10, 11}, {2027, 11, 11}, {2027, 11, 25},
        {2027, 12, 24}, {2027, 12, 25}, {2027, 12, 31},
    };
    int next = 0;
    for (lc_date_t date = D(2027, 1, 1); date.year == 2027; date = lc_date_add(date, 1)) {
        bool expected = next < (int)(sizeof(holidays) / sizeof(holidays[0])) &&
                        lc_date_equal(date, holidays[next]);
        assert(lc_is_us_federal_holiday(date) == expected);
        if (expected) next++;
    }
    assert(!lc_is_us_federal_holiday(D(2020, 6, 19)));
}

static void test_almanac(lc_almanac_t *almanac, uint8_t **files)
{
    size_t size;
    uint8_t *data = read_file("data/almanac/2027.bin", &size);
    files[0] = data;
    lc_year_t year;
    assert(lc_almanac_parse(data, size, &year) == LC_ALMANAC_OK);
    assert(year.year == 2027 && year.days == 365 && year.revision >= 1);

    // Any corruption or truncation is rejected.
    data[100] ^= 1;
    assert(lc_almanac_parse(data, size, NULL) == LC_ALMANAC_ERR_CRC);
    data[100] ^= 1;
    assert(lc_almanac_parse(data, size - 1, NULL) == LC_ALMANAC_ERR_SIZE);
    assert(lc_almanac_parse(data + 1, size - 1, NULL) != LC_ALMANAC_OK);

    lc_almanac_init(almanac);
    assert(lc_almanac_install(almanac, &year) == NULL);
    // An equal revision does not replace the installed copy.
    assert(lc_almanac_install(almanac, &year) == year.data);

    lc_day_t day;
    assert(lc_almanac_lookup(almanac, D(2027, 2, 6), &day));
    assert(day.lunar_month == 1 && day.lunar_day == 1 && !day.leap_month);
    assert(day.festival == LC_FEST_SPRING);
    // laohuangli.org, 2027-02-06: 宜 嫁娶 … 祭祀 祈福 开光 修造 …; 忌 入宅 作灶 治病 安葬 移徙.
    assert(day.yi & (1u << LC_CAT_WEDDING));
    assert(day.ji & (1u << LC_CAT_MOVE));
    assert(!(day.yi & day.ji));
    assert(lc_almanac_lookup(almanac, D(2027, 9, 15), &day));
    assert(day.festival == LC_FEST_MID_AUTUMN);
    assert(!lc_almanac_lookup(almanac, D(2028, 1, 1), &day));

    int haircut_days = 0;
    for (int i = 0; i < year.days; i++) {
        assert(lc_year_day(&year, i, &day));
        assert(!(day.yi & day.ji));
        bool haircut = (day.flags & LC_DAY_FLAG_HAIRCUT) != 0;
        assert(haircut == ((day.yi & (1u << LC_CAT_HAIRCUT)) != 0));
        haircut_days += haircut;
    }
    assert(haircut_days > 12);

    uint32_t mask;
    assert(lc_almanac_haircut_month(almanac, 2027, 2, &mask));
    lc_date_t next;
    assert(lc_almanac_next_haircut(almanac, D(2027, 2, 1), 60, &next));
    assert(next.month == 2 ? (mask & (1u << (next.day - 1))) != 0 : mask == 0);
    assert(!lc_almanac_haircut_month(almanac, 2030, 1, &mask) && mask == 0);

    uint8_t *data28 = read_file("data/almanac/2028.bin", &size);
    files[1] = data28;
    lc_year_t year28;
    assert(lc_almanac_parse(data28, size, &year28) == LC_ALMANAC_OK);
    assert(year28.days == 366);
    assert(lc_almanac_install(almanac, &year28) == NULL);
    assert(lc_almanac_lookup(almanac, D(2028, 2, 29), &day));
    // Search continues across the year boundary.
    assert(lc_almanac_next_haircut(almanac, D(2027, 12, 31), 60, &next));

    uint8_t cats[LC_CAT_COUNT];
    assert(lc_categories_list((1u << LC_CAT_HAIRCUT) | 1u, cats, LC_CAT_COUNT) == 2);
    assert(cats[0] == LC_CAT_WEDDING && cats[1] == LC_CAT_HAIRCUT);
}

static void test_bundled_years(void)
{
    lc_almanac_t almanac;
    lc_almanac_init(&almanac);
    uint8_t *files[LC_ALMANAC_BUNDLED_YEARS];
    for (int y = 2023; y <= 2031; y++) {
        char path[32];
        snprintf(path, sizeof(path), "data/almanac/%d.bin", y);
        size_t size;
        uint8_t *file = read_file(path, &size);
        files[y - 2023] = file;
        lc_year_t year;
        assert(lc_almanac_parse(file, size, &year) == LC_ALMANAC_OK && year.year == y);
        assert(lc_almanac_add_bundled(&almanac, &year));
    }
    for (int y = 2023; y <= 2031; y++) {
        for (int i = 0; i < lc_days_in_year(y); i++) {
            lc_day_t day;
            assert(lc_almanac_lookup(&almanac, lc_date_add(D(y, 1, 1), i), &day));
            assert(!(day.yi & day.ji));
            assert(((day.flags & LC_DAY_FLAG_HAIRCUT) != 0) ==
                   ((day.yi & (1u << LC_CAT_HAIRCUT)) != 0));
            for (int ji = 0; ji < 2; ji++) {
                lc_detail_t cjk;
                lc_detail_build(LC_LANG_ZH_HANS, &day, ji, &cjk);
                // The approved CJK grid never scrolls.
                assert(cjk.rows <= cjk.visible_rows);
            }
        }
    }
    lc_day_t day;
    assert(lc_almanac_lookup(&almanac, D(2026, 12, 29), &day));
    // The Hong Kong Observatory's 2031 conversion table places New Year on Jan 23.
    assert(lc_almanac_lookup(&almanac, D(2031, 1, 23), &day));
    assert(day.lunar_month == 1 && day.lunar_day == 1 && day.festival == LC_FEST_SPRING);

    const lc_year_t bundled = *lc_almanac_find_year(&almanac, 2026);
    uint8_t cached[3];
    lc_year_t update = bundled;
    update.data = &cached[0];
    assert(lc_almanac_install(&almanac, &update) == update.data);
    update.revision++;
    assert(lc_almanac_install(&almanac, &update) == NULL);
    assert(lc_almanac_find_year(&almanac, 2026)->data == update.data);
    for (int y = 2032; y <= 2033; y++) {
        lc_year_t future = { .year = (uint16_t)y, .data = &cached[y - 2031] };
        assert(lc_almanac_install(&almanac, &future) == (y == 2032 ? NULL : update.data));
    }
    assert(lc_almanac_find_year(&almanac, 2026)->data == bundled.data);
    assert(lc_almanac_lookup(&almanac, D(2023, 1, 1), &day));
    assert(lc_almanac_lookup(&almanac, D(2031, 12, 31), &day));
    assert(!lc_almanac_lookup(&almanac, D(2022, 12, 31), &day));

    for (int i = 0; i < LC_ALMANAC_BUNDLED_YEARS; i++) free(files[i]);
}

static lc_nav_ctx_t ctx_for(lc_date_t today)
{
    lc_nav_ctx_t ctx = { today, 9, 30, true, 0 };
    return ctx;
}

static void test_nav(void)
{
    lc_nav_t nav;
    lc_nav_init(&nav);
    lc_nav_ctx_t ctx = ctx_for(D(2027, 2, 6));

    // The month calendar is the top level; UP/DOWN move the selected day.
    assert(nav.page == LC_PAGE_MONTH && !nav.haircut);
    assert(lc_nav_handle(&nav, LC_KEY_DOWN, &ctx).type == LC_EFFECT_RENDER);
    assert(nav.day_offset == 1);
    lc_nav_handle(&nav, LC_KEY_UP, &ctx);
    lc_nav_handle(&nav, LC_KEY_UP, &ctx);
    assert(nav.day_offset == -1);

    // Long UP/DOWN change month and clamp the day: Jan 31 -> Feb 28 -> Jan 28.
    ctx.today = D(2027, 1, 31);
    nav.day_offset = 0;
    lc_nav_handle(&nav, LC_KEY_DOWN_LONG, &ctx);
    assert(lc_date_equal(lc_date_add(ctx.today, nav.day_offset), D(2027, 2, 28)));
    lc_nav_handle(&nav, LC_KEY_UP_LONG, &ctx);
    lc_nav_handle(&nav, LC_KEY_UP_LONG, &ctx);
    assert(lc_date_equal(lc_date_add(ctx.today, nav.day_offset), D(2026, 12, 28)));
    ctx.today = D(2027, 2, 6);
    nav.day_offset = -1;

    // DOWN x2 opens haircut mode in place; HOLD leaves it first.
    lc_nav_handle(&nav, LC_KEY_DOWN_DOUBLE, &ctx);
    assert(nav.page == LC_PAGE_MONTH && nav.haircut && nav.day_offset == -1);
    lc_nav_handle(&nav, LC_KEY_DOWN_DOUBLE, &ctx);
    assert(nav.haircut);
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    assert(nav.page == LC_PAGE_MONTH && !nav.haircut);
    // UP x2 returns the month to today.
    nav.day_offset = 40;
    lc_nav_handle(&nav, LC_KEY_UP_DOUBLE, &ctx);
    assert(nav.page == LC_PAGE_MONTH && nav.day_offset == 0);
    nav.day_offset = -1;

    // OK opens the selected day; HOLD returns to the month.
    lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    assert(nav.page == LC_PAGE_DAY && nav.day_offset == -1);
    lc_nav_handle(&nav, LC_KEY_DOWN, &ctx);
    assert(nav.day_offset == 0);
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    assert(nav.page == LC_PAGE_MONTH && nav.day_offset == 0);
    lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    nav.day_offset = -1;

    // No data: the day page cannot open details.
    ctx.view_has_data = false;
    assert(lc_nav_handle(&nav, LC_KEY_OK, &ctx).type == LC_EFFECT_NONE);
    ctx.view_has_data = true;

    // 宜 with 9 English rows, 6 visible: scroll 3 times, then switch to 忌.
    assert(lc_nav_handle(&nav, LC_KEY_OK, &ctx).type == LC_EFFECT_RENDER);
    assert(nav.page == LC_PAGE_YI && nav.scroll == 0);
    lc_nav_set_detail_rows(&nav, 9, 2, 6);
    lc_detail_keys_t keys = lc_nav_detail_keys(&nav);
    assert(!keys.scroll_up && keys.scroll_down && !keys.down_to_ji);
    assert(lc_nav_handle(&nav, LC_KEY_UP, &ctx).type == LC_EFFECT_NONE);
    for (int i = 0; i < 3; i++) lc_nav_handle(&nav, LC_KEY_DOWN, &ctx);
    assert(nav.page == LC_PAGE_YI && nav.scroll == 3);
    keys = lc_nav_detail_keys(&nav);
    assert(keys.down_to_ji && !keys.scroll_down);
    lc_nav_handle(&nav, LC_KEY_DOWN, &ctx);
    assert(nav.page == LC_PAGE_JI && nav.scroll == 0);
    assert(lc_nav_handle(&nav, LC_KEY_DOWN, &ctx).type == LC_EFFECT_NONE);
    // UP at the top of 忌 returns to the bottom of 宜.
    lc_nav_handle(&nav, LC_KEY_UP, &ctx);
    assert(nav.page == LC_PAGE_YI && nav.scroll == 3);
    // Only UP/DOWN switch 宜/忌; HOLD goes back to the same day.
    assert(lc_nav_handle(&nav, LC_KEY_OK, &ctx).type == LC_EFFECT_NONE);
    assert(nav.page == LC_PAGE_YI);
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    assert(nav.page == LC_PAGE_DAY && nav.day_offset == -1);
    // DOWN x2 opens the haircut month from the day page; UP x2 opens today.
    lc_nav_handle(&nav, LC_KEY_DOWN_DOUBLE, &ctx);
    assert(nav.page == LC_PAGE_MONTH && nav.haircut && nav.day_offset == -1);
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    nav.page = LC_PAGE_JI;
    lc_nav_handle(&nav, LC_KEY_UP_DOUBLE, &ctx);
    assert(nav.page == LC_PAGE_DAY && nav.day_offset == 0 && nav.scroll == 0);
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    assert(nav.page == LC_PAGE_MONTH);

    // HOLD on the month opens the menu; Back to today shows today's page.
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    assert(nav.page == LC_PAGE_MENU && nav.menu_sel == LC_MENU_TODAY);
    lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    assert(nav.page == LC_PAGE_DAY && nav.day_offset == 0);
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    assert(nav.page == LC_PAGE_MENU);
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    assert(nav.page == LC_PAGE_MONTH);
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);

    // The menu wraps; a double click in a list is two steps.
    lc_nav_handle(&nav, LC_KEY_UP, &ctx);
    assert(nav.menu_sel == LC_MENU_SETTINGS);
    lc_nav_handle(&nav, LC_KEY_DOWN_DOUBLE, &ctx);
    assert(nav.page == LC_PAGE_MENU && nav.menu_sel == LC_MENU_HAIRCUT);
    lc_nav_handle(&nav, LC_KEY_UP, &ctx);
    lc_nav_handle(&nav, LC_KEY_UP, &ctx);
    assert(nav.menu_sel == LC_MENU_SETTINGS);
    lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    assert(nav.page == LC_PAGE_SETTINGS && nav.settings_sel == LC_SET_LANGUAGE);
    // How to use opens from the last setting and returns to it.
    lc_nav_handle(&nav, LC_KEY_UP, &ctx);
    assert(nav.settings_sel == LC_SET_HELP);
    assert(lc_nav_handle(&nav, LC_KEY_OK, &ctx).type == LC_EFFECT_RENDER);
    assert(nav.page == LC_PAGE_HELP);
    assert(lc_nav_handle(&nav, LC_KEY_UP_DOUBLE, &ctx).type == LC_EFFECT_NONE);
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    assert(nav.page == LC_PAGE_SETTINGS && nav.settings_sel == LC_SET_HELP);
    lc_nav_handle(&nav, LC_KEY_DOWN, &ctx);
    lc_effect_t e = lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    assert(e.type == LC_EFFECT_SETTING && e.arg == LC_SET_LANGUAGE);
    lc_nav_handle(&nav, LC_KEY_DOWN, &ctx);
    e = lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    assert(e.type == LC_EFFECT_SETTING && e.arg == LC_SET_LAYOUT);

    // The Date and Wi-Fi rows open pages.
    // Date editor: Jan 31 -> Feb clamps to the 28th; long press steps by 10.
    ctx.today = D(2027, 1, 31);
    lc_nav_handle(&nav, LC_KEY_DOWN, &ctx);
    lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    assert(nav.page == LC_PAGE_DATE && nav.date_field == LC_DATE_FIELD_YEAR);
    lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    lc_nav_handle(&nav, LC_KEY_UP, &ctx);
    assert(nav.edit.date.month == 2 && nav.edit.date.day == 28);
    lc_nav_handle(&nav, LC_KEY_DOWN, &ctx);
    lc_nav_handle(&nav, LC_KEY_DOWN, &ctx);
    assert(nav.edit.date.month == 12);
    lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    lc_nav_handle(&nav, LC_KEY_UP_LONG, &ctx);
    assert(nav.edit.date.day == 7);   // 28 + 10 wraps in a 31-day month
    lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    lc_nav_handle(&nav, LC_KEY_DOWN_LONG, &ctx);
    assert(nav.edit.hour == 23);      // 9 - 10 wraps
    lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    e = lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    assert(e.type == LC_EFFECT_DATE_SAVE && nav.page == LC_PAGE_SETTINGS);
    assert(lc_date_equal(nav.edit.date, D(2027, 12, 7)) && nav.edit.minute == 30);

    // Wi-Fi page and Bluetooth provisioning.
    nav.settings_sel = LC_SET_WIFI;
    lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    assert(nav.page == LC_PAGE_WIFI);
    lc_nav_handle(&nav, LC_KEY_DOWN, &ctx);
    e = lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    assert(e.type == LC_EFFECT_PROVISION_START && nav.page == LC_PAGE_PROVISION);
    assert(lc_nav_handle(&nav, LC_KEY_OK, &ctx).type == LC_EFFECT_NONE);
    e = lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    assert(e.type == LC_EFFECT_PROVISION_STOP && nav.page == LC_PAGE_WIFI);
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    assert(nav.page == LC_PAGE_MENU && nav.menu_sel == LC_MENU_SETTINGS);
}

// Each language's format strings must use the conversions the code passes.
static void expect_conversions(const char *fmt, const char *expected)
{
    char got[16] = { 0 };
    size_t n = 0;
    for (const char *p = fmt; *p; p++) {
        if (*p != '%') continue;
        p++;
        if (*p == '%') continue;
        while (*p == '0' || (*p >= '1' && *p <= '9')) p++;
        assert(n + 1 < sizeof(got));
        got[n++] = *p;
    }
    if (strcmp(got, expected) != 0) {
        fprintf(stderr, "format \"%s\": conversions \"%s\", expected \"%s\"\n", fmt, got, expected);
        assert(0);
    }
}

static void test_text_tables(void)
{
    for (int lang = 0; lang < LC_LANG_COUNT; lang++) {
        const lc_text_t *t = lc_text((lc_lang_t)lang);
        bool cjk = lc_lang_is_cjk((lc_lang_t)lang);
        for (int i = 0; i < LC_STR_COUNT; i++) assert(t->str[i]);
        for (int i = 0; i < LC_CAT_COUNT; i++) assert(t->category[i] && t->category[i][0]);
        for (int i = 1; i < LC_FEST_COUNT; i++) assert(t->festival[i] && t->festival[i][0]);
        for (int i = 0; i < 7; i++) assert(t->weekday[i] && t->weekday_abbr[i] && t->weekday_initial[i]);
        for (int i = 0; i < LC_TZ_COUNT; i++) assert(t->timezone[i]);
        for (int i = 0; i < LC_LANG_COUNT; i++) assert(t->language[i]);
        if (cjk) {
            for (int i = 0; i < 12; i++) assert(t->lunar_month[i]);
            for (int i = 0; i < 30; i++) assert(t->lunar_day[i]);
        } else {
            for (int i = 0; i < 12; i++) assert(t->month_abbr[i] && t->month_long[i]);
        }
        expect_conversions(t->str[LC_STR_GREG_LINE_FMT], cjk ? "dds" : "sds");
        expect_conversions(t->str[LC_STR_FULL_DATE_FMT], cjk ? "ddds" : "ssdd");
        expect_conversions(t->str[LC_STR_DETAIL_STATUS_FMT], cjk ? "dds" : "sds");
        expect_conversions(t->str[LC_STR_MONTH_TITLE_FMT], cjk ? "dd" : "sd");
        expect_conversions(t->str[LC_STR_NEXT_GOOD_FMT], cjk ? "dds" : "sds");
        expect_conversions(t->str[LC_STR_NO_DATA_FMT], "d");
        expect_conversions(t->str[LC_STR_MONTH_COUNT_FMT], "d");
        expect_conversions(t->str[LC_STR_SLEEP_MIN_FMT], "d");
        if (!cjk) {
            expect_conversions(t->str[LC_STR_LUNAR_FMT], "dd");
            expect_conversions(t->str[LC_STR_LUNAR_LEAP_FMT], "dd");
            expect_conversions(t->str[LC_STR_LUNAR_SHORT_FMT], "dd");
            expect_conversions(t->str[LC_STR_LUNAR_SHORT_LEAP_FMT], "dd");
        }
    }
}

static void test_format(void)
{
    char buf[64];
    lc_day_t day = { .lunar_month = 1, .lunar_day = 1 };
    lc_fmt_lunar(LC_LANG_ZH_HANS, &day, buf, sizeof(buf));
    assert(strcmp(buf, "正月初一") == 0);
    lc_fmt_lunar(LC_LANG_EN, &day, buf, sizeof(buf));
    assert(strcmp(buf, "Lunar month 1, day 1") == 0);
    day.lunar_month = 6;
    day.lunar_day = 30;
    day.leap_month = true;
    lc_fmt_lunar(LC_LANG_ZH_HANT, &day, buf, sizeof(buf));
    assert(strcmp(buf, "閏六月三十") == 0);
    lc_fmt_detail_status(LC_LANG_EN, D(2027, 2, 6), &day, buf, sizeof(buf));
    assert(strcmp(buf, "Feb 6 \xC2\xB7 Leap 6/30") == 0);
    lc_fmt_greg_line(LC_LANG_EN, D(2027, 2, 6), buf, sizeof(buf));
    assert(strcmp(buf, "Feb 2027 \xC2\xB7 Saturday") == 0);
    lc_fmt_greg_line(LC_LANG_ZH_HANS, D(2027, 2, 6), buf, sizeof(buf));
    assert(strcmp(buf, "2027年2月 · 星期六") == 0);
    lc_fmt_full_date(LC_LANG_EN, D(2026, 12, 29), buf, sizeof(buf));
    assert(strcmp(buf, "Tue, Dec 29, 2026") == 0);
    lc_fmt_full_date(LC_LANG_ZH_HANT, D(2026, 12, 29), buf, sizeof(buf));
    assert(strcmp(buf, "2026年12月29日 星期二") == 0);
    lc_fmt_next_good(LC_LANG_ZH_HANT, D(2027, 2, 9), buf, sizeof(buf));
    assert(strcmp(buf, "下一個：2月9日 週二") == 0);
    lc_fmt_sleep(LC_LANG_EN, 0, buf, sizeof(buf));
    assert(strcmp(buf, "Always on") == 0);
    lc_fmt_sleep(LC_LANG_ZH_HANS, LC_DEFAULT_SLEEP, buf, sizeof(buf));
    assert(strcmp(buf, "2分钟") == 0);

    lc_day_t empty = { .lunar_month = 1, .lunar_day = 1, .flags = LC_DAY_FLAG_JI_ALL };
    lc_detail_t detail;
    lc_detail_build(LC_LANG_EN, &empty, false, &detail);
    assert(detail.empty && detail.items == 1 && detail.rows == 1);
    lc_detail_build(LC_LANG_EN, &empty, true, &detail);
    assert(!detail.empty && detail.ji_all && detail.items == 1);
    empty.yi = 0x7F;
    lc_detail_build(LC_LANG_ZH_HANS, &empty, false, &detail);
    assert(detail.items == 7 && detail.rows == 4 && detail.visible_rows == LC_DETAIL_CJK_ROWS);
}

static void test_fortune_nav(void)
{
    lc_nav_t nav;
    lc_nav_init(&nav);
    lc_nav_ctx_t ctx = ctx_for(D(2027, 2, 6));

    // The menu opens the haircut month and the fortune page.
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    lc_nav_handle(&nav, LC_KEY_DOWN, &ctx);
    assert(nav.menu_sel == LC_MENU_HAIRCUT);
    lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    assert(nav.page == LC_PAGE_MONTH && nav.haircut);
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    assert(nav.page == LC_PAGE_MENU);
    nav.menu_sel = LC_MENU_FORTUNE;
    lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    assert(nav.page == LC_PAGE_FORTUNE && nav.fortune_stage == LC_FORTUNE_CLOSED);

    // OK draws; keys wait for the reveal; OK on the note draws a different one.
    ctx.random = 12345;
    lc_nav_t before = nav;
    lc_effect_t e = lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    assert(e.type == LC_EFFECT_FORTUNE_DRAW && e.arg == nav.fortune);
    assert(nav.fortune_stage == LC_FORTUNE_DRAWING && nav.fortune_seed == 12345);
    assert(lc_nav_sound(&before, &nav, LC_KEY_OK, e) == LC_SOUND_DRAW);
    assert(lc_nav_handle(&nav, LC_KEY_OK, &ctx).type == LC_EFFECT_NONE);
    assert(lc_nav_fortune_reveal(&nav) && nav.fortune_stage == LC_FORTUNE_OPEN);
    assert(!lc_nav_fortune_reveal(&nav));
    int first = nav.fortune;
    e = lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    assert(e.type == LC_EFFECT_FORTUNE_DRAW && nav.fortune != first);
    // HOLD returns to the menu on its row; a late reveal changes nothing.
    before = nav;
    e = lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    assert(nav.page == LC_PAGE_MENU && nav.menu_sel == LC_MENU_FORTUNE);
    assert(lc_nav_sound(&before, &nav, LC_KEY_HOLD, e) == LC_SOUND_BACK);
    assert(!lc_nav_fortune_reveal(&nav));

    // Long UP on the day page opens it too, and HOLD returns to that day.
    nav.page = LC_PAGE_DAY;
    nav.day_offset = 3;
    lc_nav_handle(&nav, LC_KEY_UP_LONG, &ctx);
    assert(nav.page == LC_PAGE_FORTUNE && nav.fortune_stage == LC_FORTUNE_CLOSED);
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    assert(nav.page == LC_PAGE_DAY && nav.day_offset == 3);

    // Sounds: one day is a tick, a month jump a page turn, today a chime.
    before = nav;
    e = lc_nav_handle(&nav, LC_KEY_DOWN, &ctx);
    assert(lc_nav_sound(&before, &nav, LC_KEY_DOWN, e) == LC_SOUND_TICK);
    nav.page = LC_PAGE_MONTH;
    before = nav;
    e = lc_nav_handle(&nav, LC_KEY_DOWN_LONG, &ctx);
    assert(lc_nav_sound(&before, &nav, LC_KEY_DOWN_LONG, e) == LC_SOUND_PAGE);
    before = nav;
    e = lc_nav_handle(&nav, LC_KEY_UP_DOUBLE, &ctx);
    assert(lc_nav_sound(&before, &nav, LC_KEY_UP_DOUBLE, e) == LC_SOUND_TODAY);
    before = nav;
    e = lc_nav_handle(&nav, LC_KEY_DOWN_DOUBLE, &ctx);
    assert(lc_nav_sound(&before, &nav, LC_KEY_DOWN_DOUBLE, e) == LC_SOUND_SNIP);
}

static void test_fortunes(void)
{
    static const lc_lang_t LANGS[] = { LC_LANG_EN, LC_LANG_ZH_HANS, LC_LANG_ZH_HANT };
    for (int l = 0; l < 3; l++) {
        bool cjk = lc_lang_is_cjk(LANGS[l]);
        for (int i = 0; i < LC_FORTUNE_COUNT; i++) {
            const lc_fortune_t *f = lc_fortune_get(LANGS[l], i);
            assert(f->verse && f->verse[0]);
            // CJK: a two-line verse and a reading; English: just the message.
            assert(cjk ? (f->note && strchr(f->verse, '\n')) : !f->note);
        }
    }
    assert(lc_fortune_grade(0) == LC_FORTUNE_TOP && lc_fortune_grade(8) == LC_FORTUNE_GOOD);
    assert(lc_fortune_grade(LC_FORTUNE_COUNT - 1) == LC_FORTUNE_FAIR);

    // Draws stay in range and never repeat the previous one.
    int prev = -1;
    uint32_t r = 1;
    for (int i = 0; i < 2000; i++) {
        r = r * 1103515245u + 12345u;
        int next = lc_fortune_draw(prev, r);
        assert(next >= 0 && next < LC_FORTUNE_COUNT && next != prev);
        prev = next;
    }
    for (uint32_t seed = 0; seed < 500; seed++) {
        uint8_t n[LC_LUCKY_NUMBERS];
        lc_fortune_lucky_numbers(seed * 2654435761u, n);
        for (int i = 0; i < LC_LUCKY_NUMBERS; i++) {
            assert(n[i] >= 1 && n[i] <= 49);
            if (i) assert(n[i] > n[i - 1]);
        }
    }

    // 解签 wrapping: closing punctuation hangs instead of starting a line.
    char buf[128];
    lc_fmt_cjk_wrap("一二三，四五六。", 3, buf, sizeof(buf));
    assert(strcmp(buf, "一二三，\n四五六。") == 0);
    lc_fmt_cjk_wrap("一二三四五六七", 3, buf, sizeof(buf));
    assert(strcmp(buf, "一二三\n四五六\n七") == 0);
    lc_fmt_cjk_wrap("一二三四", 3, buf, 8);  // truncates on a whole character
    assert(strcmp(buf, "一二") == 0);
}

static void test_sfx(void)
{
    for (int id = LC_SFX_TICK; id < LC_SFX_COUNT; id++) {
        lc_sfx_t s;
        lc_sfx_start(&s, (lc_sfx_id_t)id, 7);
        int16_t chunk[240];
        uint32_t total = 0;
        int peak = 0;
        int n;
        while ((n = lc_sfx_fill(&s, chunk, 240)) > 0) {
            total += (uint32_t)n;
            for (int i = 0; i < n; i++) {
                int a = chunk[i] < 0 ? -chunk[i] : chunk[i];
                if (a > peak) peak = a;
            }
            assert(total < LC_SFX_RATE * 2);
        }
        uint32_t ms = lc_sfx_length_ms((lc_sfx_id_t)id);
        assert(ms > 0 && ms < 1500 && lc_sfx_cue_ms((lc_sfx_id_t)id) <= ms);
        assert(total + LC_SFX_RATE / 100 >= ms * LC_SFX_RATE / 1000);
        assert(peak > 1000);  // audible, not silence
    }
}

static void test_lantern(void)
{
    lc_nav_t nav;
    lc_nav_init(&nav);
    nav.page = LC_PAGE_FORTUNE;
    lc_nav_ctx_t ctx = ctx_for(D(2027, 2, 6));
    assert(lc_nav_handle(&nav, LC_KEY_DOWN, &ctx).type == LC_EFFECT_NONE);
    nav.fortune_stage = LC_FORTUNE_OPEN;
    nav.fortune = 24;
    assert(lc_nav_handle(&nav, LC_KEY_DOWN, &ctx).type == LC_EFFECT_LANTERN_LISTEN);
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    assert(nav.fortune_stage == LC_FORTUNE_OPEN && !lc_nav_lantern_activate(&nav));

    lc_nav_handle(&nav, LC_KEY_DOWN, &ctx);
    assert(lc_nav_handle(&nav, LC_KEY_OK, &ctx).type == LC_EFFECT_LANTERN_ACTIVATE);
    assert(!lc_nav_lantern_activate(&nav)); // a late mic event cannot activate twice
    assert(lc_fortune_step(LC_LANG_ZH_HANT, nav.fortune));
    assert(lc_nav_lantern_finish(&nav, true) && nav.fortune_stage == LC_FORTUNE_LANTERN_STEP);
    lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    assert(nav.fortune_stage == LC_FORTUNE_OPEN && nav.fortune == 24);

    assert(!lc_fortune_step(LC_LANG_EN, 24) && !lc_fortune_step(LC_LANG_ZH_HANS, 23));
    for (int i = LC_FORTUNE_FAIR_START; i < LC_FORTUNE_COUNT; i++) {
        const char *hans = lc_fortune_step(LC_LANG_ZH_HANS, i);
        const char *hant = lc_fortune_step(LC_LANG_ZH_HANT, i);
        assert(hans && hans[0] && hant && hant[0]);
    }
    lc_nav_handle(&nav, LC_KEY_DOWN, &ctx);
    assert(lc_nav_lantern_activate(&nav));
    assert(lc_nav_lantern_finish(&nav, false) && nav.fortune_stage == LC_FORTUNE_OPEN);
    assert(nav.fortune == 24);
}

static bool feed_level(lc_mic_trigger_t *trigger, int amplitude)
{
    int16_t pcm[LC_MIC_FRAME_SAMPLES];
    for (int i = 0; i < LC_MIC_FRAME_SAMPLES; i++) pcm[i] = 1400 + (i % 2 ? amplitude : -amplitude);
    return lc_mic_trigger_feed(trigger, pcm);
}

static void test_mic_trigger(void)
{
    lc_mic_trigger_t trigger = {0};
    for (int i = 0; i < LC_MIC_BASELINE_FRAMES; i++) assert(!feed_level(&trigger, 400));
    // Steady ambient noise and short transients must not activate the lantern.
    for (int i = 0; i < 40; i++) assert(!feed_level(&trigger, 700));
    assert(!feed_level(&trigger, 9000));
    assert(!feed_level(&trigger, 400));
    for (int i = 1; i < LC_MIC_TRIGGER_FRAMES; i++) assert(!feed_level(&trigger, 1600));
    assert(feed_level(&trigger, 1600));
}

static void test_battery_samples(void)
{
    lc_battery_t battery = { .percent = -1 };
    assert(!lc_battery_sample(&battery, -1, 0));
    assert(battery.percent == -1 && battery.next_at == LC_BATTERY_RETRY_US);
    assert(lc_battery_sample(&battery, 0, 5));
    assert(battery.percent == 0 && battery.next_at == 5 + LC_BATTERY_REFRESH_US);
    assert(!lc_battery_sample(&battery, -1, 10));
    assert(battery.percent == 0 && battery.next_at == 10 + LC_BATTERY_RETRY_US);
    assert(lc_battery_sample(&battery, 62, 20));
    assert(!lc_battery_sample(&battery, 62, 30));
}

int main(void)
{
    lc_almanac_t almanac;
    uint8_t *files[2] = { 0 };
    test_calendar();
    test_us_federal_holidays();
    test_almanac(&almanac, files);
    test_bundled_years();
    test_nav();
    test_text_tables();
    test_format();
    test_fortune_nav();
    test_lantern();
    test_mic_trigger();
    test_battery_samples();
    test_fortunes();
    test_sfx();
    free(files[0]);
    free(files[1]);
    puts("test_lucky_calendar: PASS");
    return 0;
}
