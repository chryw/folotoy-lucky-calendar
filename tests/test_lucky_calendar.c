// Host tests for the Lucky Calendar pure logic: date math, almanac data,
// navigation, and localized formatting. Run from the repository root.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lc_almanac.h"
#include "lc_calendar.h"
#include "lc_format.h"
#include "lc_nav.h"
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

static void test_detail_capacity(const lc_almanac_t *almanac)
{
    for (int y = 2027; y <= 2028; y++) {
        for (int i = 0; i < lc_days_in_year(y); i++) {
            lc_day_t day;
            assert(lc_almanac_lookup(almanac, lc_date_add(D(y, 1, 1), i), &day));
            for (int ji = 0; ji < 2; ji++) {
                lc_detail_t cjk;
                lc_detail_build(LC_LANG_ZH_HANS, &day, ji, &cjk);
                // The approved CJK grid never scrolls.
                assert(cjk.rows <= cjk.visible_rows);
            }
        }
    }
}

static lc_nav_ctx_t ctx_for(lc_date_t today)
{
    lc_nav_ctx_t ctx = { today, 9, 30, true };
    return ctx;
}

static void test_nav(void)
{
    lc_nav_t nav;
    lc_nav_init(&nav);
    lc_nav_ctx_t ctx = ctx_for(D(2027, 2, 6));

    assert(lc_nav_handle(&nav, LC_KEY_DOWN, &ctx).type == LC_EFFECT_RENDER);
    assert(nav.day_offset == 1);
    assert(lc_nav_handle(&nav, LC_KEY_UP, &ctx).type == LC_EFFECT_RENDER);
    assert(lc_nav_handle(&nav, LC_KEY_UP, &ctx).type == LC_EFFECT_RENDER);
    assert(nav.day_offset == -1);

    // No data: OK does nothing.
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

    // OK opens haircut days for the viewed month; HOLD returns to the page.
    lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    assert(nav.page == LC_PAGE_HAIRCUT && nav.haircut_year == 2027 && nav.haircut_month == 2);
    lc_nav_handle(&nav, LC_KEY_UP, &ctx);
    lc_nav_handle(&nav, LC_KEY_UP, &ctx);
    assert(nav.haircut_year == 2026 && nav.haircut_month == 12);
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    assert(nav.page == LC_PAGE_YI);
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    assert(nav.page == LC_PAGE_HOME && nav.day_offset == -1);

    // Menu: back to today.
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    assert(nav.page == LC_PAGE_MENU && nav.menu_sel == LC_MENU_TODAY);
    lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    assert(nav.page == LC_PAGE_HOME && nav.day_offset == 0);

    // Menu wraps; haircut from the menu returns to the menu.
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    lc_nav_handle(&nav, LC_KEY_UP, &ctx);
    assert(nav.menu_sel == LC_MENU_SETTINGS);
    lc_nav_handle(&nav, LC_KEY_UP, &ctx);
    lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    assert(nav.page == LC_PAGE_HAIRCUT);
    lc_nav_handle(&nav, LC_KEY_HOLD, &ctx);
    assert(nav.page == LC_PAGE_MENU);

    // Settings rows emit effects; Date and Wi-Fi open pages.
    lc_nav_handle(&nav, LC_KEY_DOWN, &ctx);
    lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    assert(nav.page == LC_PAGE_SETTINGS && nav.settings_sel == LC_SET_LANGUAGE);
    lc_effect_t e = lc_nav_handle(&nav, LC_KEY_OK, &ctx);
    assert(e.type == LC_EFFECT_SETTING && e.arg == LC_SET_LANGUAGE);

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
        expect_conversions(t->str[LC_STR_DAYS_LATER_FMT], "d");
        expect_conversions(t->str[LC_STR_DAYS_AGO_FMT], "d");
        expect_conversions(t->str[LC_STR_GREG_LINE_FMT], cjk ? "dds" : "sds");
        expect_conversions(t->str[LC_STR_DETAIL_STATUS_FMT], cjk ? "dds" : "sds");
        expect_conversions(t->str[LC_STR_MONTH_TITLE_FMT], cjk ? "dd" : "sd");
        expect_conversions(t->str[LC_STR_NEXT_GOOD_FMT], cjk ? "dds" : "sds");
        expect_conversions(t->str[LC_STR_NO_DATA_FMT], "d");
        expect_conversions(t->str[LC_STR_COUNT_FMT], "d");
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
    lc_fmt_relative(LC_LANG_EN, 5, buf, sizeof(buf));
    assert(strcmp(buf, "In 5 days") == 0);
    lc_fmt_relative(LC_LANG_ZH_HANT, -3, buf, sizeof(buf));
    assert(strcmp(buf, "3天前") == 0);
    lc_fmt_next_good(LC_LANG_ZH_HANT, D(2027, 2, 9), buf, sizeof(buf));
    assert(strcmp(buf, "下個吉日：2月9日 週二") == 0);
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

int main(void)
{
    lc_almanac_t almanac;
    uint8_t *files[2] = { 0 };
    test_calendar();
    test_almanac(&almanac, files);
    test_detail_capacity(&almanac);
    test_nav();
    test_text_tables();
    test_format();
    free(files[0]);
    free(files[1]);
    puts("test_lucky_calendar: PASS");
    return 0;
}
