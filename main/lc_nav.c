#include "lc_nav.h"

#include <string.h>

static lc_effect_t effect(lc_effect_type_t type, int arg)
{
    lc_effect_t e = { type, arg };
    return e;
}

static const lc_effect_t NONE = { LC_EFFECT_NONE, 0 };
static const lc_effect_t RENDER = { LC_EFFECT_RENDER, 0 };

void lc_nav_init(lc_nav_t *nav)
{
    memset(nav, 0, sizeof(*nav));
    nav->page = LC_PAGE_HOME;
    nav->visible_rows = 1;
    nav->haircut_year = 2027;
    nav->haircut_month = 1;
}

void lc_nav_set_detail_rows(lc_nav_t *nav, int yi_rows, int ji_rows, int visible_rows)
{
    nav->rows[0] = (int16_t)(yi_rows > 0 ? yi_rows : 1);
    nav->rows[1] = (int16_t)(ji_rows > 0 ? ji_rows : 1);
    nav->visible_rows = (int16_t)(visible_rows > 0 ? visible_rows : 1);
    int max = lc_nav_max_scroll(nav);
    if (nav->scroll > max) nav->scroll = (int16_t)max;
    if (nav->scroll < 0) nav->scroll = 0;
}

int lc_nav_max_scroll(const lc_nav_t *nav)
{
    int rows = nav->page == LC_PAGE_JI ? nav->rows[1] : nav->rows[0];
    int max = rows - nav->visible_rows;
    return max > 0 ? max : 0;
}

lc_detail_keys_t lc_nav_detail_keys(const lc_nav_t *nav)
{
    lc_detail_keys_t keys = { 0 };
    if (nav->page != LC_PAGE_YI && nav->page != LC_PAGE_JI) return keys;
    int max = lc_nav_max_scroll(nav);
    keys.scroll_up = nav->scroll > 0;
    keys.scroll_down = nav->scroll < max;
    keys.down_to_ji = nav->page == LC_PAGE_YI && !keys.scroll_down;
    keys.up_to_yi = nav->page == LC_PAGE_JI && !keys.scroll_up;
    return keys;
}

static int wrap(int value, int count)
{
    value %= count;
    return value < 0 ? value + count : value;
}

static void open_haircut(lc_nav_t *nav, lc_date_t month_of, lc_page_t back)
{
    nav->haircut_year = month_of.year;
    nav->haircut_month = month_of.month;
    nav->haircut_return = back;
    nav->page = LC_PAGE_HAIRCUT;
}

static int clamp_day(lc_edit_t *edit)
{
    int dim = lc_days_in_month(edit->date.year, edit->date.month);
    if (edit->date.day > dim) edit->date.day = (int8_t)dim;
    return dim;
}

static void edit_field(lc_edit_t *edit, int field, int delta)
{
    switch (field) {
    case LC_DATE_FIELD_YEAR: {
        int span = LC_EDIT_YEAR_MAX - LC_EDIT_YEAR_MIN + 1;
        edit->date.year = (int16_t)(LC_EDIT_YEAR_MIN +
                                    wrap(edit->date.year - LC_EDIT_YEAR_MIN + delta, span));
        clamp_day(edit);
        break;
    }
    case LC_DATE_FIELD_MONTH:
        edit->date.month = (int8_t)(1 + wrap(edit->date.month - 1 + delta, 12));
        clamp_day(edit);
        break;
    case LC_DATE_FIELD_DAY: {
        int dim = lc_days_in_month(edit->date.year, edit->date.month);
        edit->date.day = (int8_t)(1 + wrap(edit->date.day - 1 + delta, dim));
        break;
    }
    case LC_DATE_FIELD_HOUR:
        edit->hour = (int8_t)wrap(edit->hour + delta, 24);
        break;
    default:
        edit->minute = (int8_t)wrap(edit->minute + delta, 60);
        break;
    }
}

static lc_effect_t handle_home(lc_nav_t *nav, lc_key_t key, const lc_nav_ctx_t *ctx)
{
    switch (key) {
    case LC_KEY_UP:
        nav->day_offset--;
        return RENDER;
    case LC_KEY_DOWN:
        nav->day_offset++;
        return RENDER;
    case LC_KEY_OK:
        if (!ctx->view_has_data) return NONE;
        nav->page = LC_PAGE_YI;
        nav->scroll = 0;
        return RENDER;
    case LC_KEY_HOLD:
        nav->page = LC_PAGE_MENU;
        nav->menu_sel = 0;
        return RENDER;
    default:
        return NONE;
    }
}

static lc_effect_t handle_detail(lc_nav_t *nav, lc_key_t key, const lc_nav_ctx_t *ctx)
{
    lc_detail_keys_t keys = lc_nav_detail_keys(nav);
    switch (key) {
    case LC_KEY_UP:
        if (keys.scroll_up) {
            nav->scroll--;
            return RENDER;
        }
        if (keys.up_to_yi) {
            nav->page = LC_PAGE_YI;
            nav->scroll = (int16_t)lc_nav_max_scroll(nav);
            return RENDER;
        }
        return NONE;
    case LC_KEY_DOWN:
        if (keys.scroll_down) {
            nav->scroll++;
            return RENDER;
        }
        if (keys.down_to_ji) {
            nav->page = LC_PAGE_JI;
            nav->scroll = 0;
            return RENDER;
        }
        return NONE;
    case LC_KEY_OK:
        open_haircut(nav, lc_date_add(ctx->today, nav->day_offset), nav->page);
        return RENDER;
    case LC_KEY_HOLD:
        nav->page = LC_PAGE_HOME;
        nav->scroll = 0;
        return RENDER;
    default:
        return NONE;
    }
}

static lc_effect_t handle_haircut(lc_nav_t *nav, lc_key_t key)
{
    int year = nav->haircut_year;
    int month = nav->haircut_month;
    switch (key) {
    case LC_KEY_UP:
        lc_month_add(&year, &month, -1);
        break;
    case LC_KEY_DOWN:
        lc_month_add(&year, &month, 1);
        break;
    case LC_KEY_HOLD:
        nav->page = nav->haircut_return;
        return RENDER;
    default:
        return NONE;
    }
    if (year < LC_EDIT_YEAR_MIN || year > LC_EDIT_YEAR_MAX) return NONE;
    nav->haircut_year = (int16_t)year;
    nav->haircut_month = (int8_t)month;
    return RENDER;
}

static lc_effect_t handle_menu(lc_nav_t *nav, lc_key_t key, const lc_nav_ctx_t *ctx)
{
    switch (key) {
    case LC_KEY_UP:
        nav->menu_sel = (int8_t)wrap(nav->menu_sel - 1, LC_MENU_COUNT);
        return RENDER;
    case LC_KEY_DOWN:
        nav->menu_sel = (int8_t)wrap(nav->menu_sel + 1, LC_MENU_COUNT);
        return RENDER;
    case LC_KEY_OK:
        if (nav->menu_sel == LC_MENU_TODAY) {
            nav->day_offset = 0;
            nav->page = LC_PAGE_HOME;
        } else if (nav->menu_sel == LC_MENU_HAIRCUT) {
            open_haircut(nav, ctx->today, LC_PAGE_MENU);
        } else {
            nav->page = LC_PAGE_SETTINGS;
            nav->settings_sel = 0;
        }
        return RENDER;
    case LC_KEY_HOLD:
        nav->page = LC_PAGE_HOME;
        return RENDER;
    default:
        return NONE;
    }
}

static lc_effect_t handle_settings(lc_nav_t *nav, lc_key_t key, const lc_nav_ctx_t *ctx)
{
    switch (key) {
    case LC_KEY_UP:
        nav->settings_sel = (int8_t)wrap(nav->settings_sel - 1, LC_SET_COUNT);
        return RENDER;
    case LC_KEY_DOWN:
        nav->settings_sel = (int8_t)wrap(nav->settings_sel + 1, LC_SET_COUNT);
        return RENDER;
    case LC_KEY_OK:
        if (nav->settings_sel == LC_SET_DATE) {
            nav->page = LC_PAGE_DATE;
            nav->date_field = LC_DATE_FIELD_YEAR;
            nav->edit.date = ctx->today;
            if (nav->edit.date.year < LC_EDIT_YEAR_MIN || nav->edit.date.year > LC_EDIT_YEAR_MAX) {
                lc_date_t fallback = { 2027, 1, 1 };
                nav->edit.date = fallback;
            }
            nav->edit.hour = (int8_t)ctx->hour;
            nav->edit.minute = (int8_t)ctx->minute;
            return RENDER;
        }
        if (nav->settings_sel == LC_SET_WIFI) {
            nav->page = LC_PAGE_WIFI;
            nav->wifi_sel = 0;
            return RENDER;
        }
        return effect(LC_EFFECT_SETTING, nav->settings_sel);
    case LC_KEY_HOLD:
        nav->page = LC_PAGE_MENU;
        nav->menu_sel = LC_MENU_SETTINGS;
        return RENDER;
    default:
        return NONE;
    }
}

static lc_effect_t handle_date(lc_nav_t *nav, lc_key_t key)
{
    switch (key) {
    case LC_KEY_UP:
    case LC_KEY_DOWN:
    case LC_KEY_UP_LONG:
    case LC_KEY_DOWN_LONG: {
        int step = (key == LC_KEY_UP_LONG || key == LC_KEY_DOWN_LONG) ? 10 : 1;
        edit_field(&nav->edit, nav->date_field,
                   (key == LC_KEY_UP || key == LC_KEY_UP_LONG) ? step : -step);
        return RENDER;
    }
    case LC_KEY_OK:
        if (nav->date_field + 1 < LC_DATE_FIELD_COUNT) {
            nav->date_field++;
            return RENDER;
        }
        nav->page = LC_PAGE_SETTINGS;
        return effect(LC_EFFECT_DATE_SAVE, 0);
    case LC_KEY_HOLD:
        nav->page = LC_PAGE_SETTINGS;
        return RENDER;
    default:
        return NONE;
    }
}

static lc_effect_t handle_wifi(lc_nav_t *nav, lc_key_t key)
{
    switch (key) {
    case LC_KEY_UP:
        nav->wifi_sel = (int8_t)wrap(nav->wifi_sel - 1, LC_WIFI_COUNT);
        return RENDER;
    case LC_KEY_DOWN:
        nav->wifi_sel = (int8_t)wrap(nav->wifi_sel + 1, LC_WIFI_COUNT);
        return RENDER;
    case LC_KEY_OK:
        if (nav->wifi_sel == LC_WIFI_SYNC) return effect(LC_EFFECT_WIFI_SYNC, 0);
        if (nav->wifi_sel == LC_WIFI_FORGET) return effect(LC_EFFECT_WIFI_FORGET, 0);
        nav->page = LC_PAGE_PROVISION;
        return effect(LC_EFFECT_PROVISION_START, 0);
    case LC_KEY_HOLD:
        nav->page = LC_PAGE_SETTINGS;
        return RENDER;
    default:
        return NONE;
    }
}

lc_effect_t lc_nav_handle(lc_nav_t *nav, lc_key_t key, const lc_nav_ctx_t *ctx)
{
    switch (nav->page) {
    case LC_PAGE_HOME:
        return handle_home(nav, key, ctx);
    case LC_PAGE_YI:
    case LC_PAGE_JI:
        return handle_detail(nav, key, ctx);
    case LC_PAGE_HAIRCUT:
        return handle_haircut(nav, key);
    case LC_PAGE_MENU:
        return handle_menu(nav, key, ctx);
    case LC_PAGE_SETTINGS:
        return handle_settings(nav, key, ctx);
    case LC_PAGE_DATE:
        return handle_date(nav, key);
    case LC_PAGE_WIFI:
        return handle_wifi(nav, key);
    case LC_PAGE_PROVISION:
        if (key != LC_KEY_HOLD) return NONE;
        nav->page = LC_PAGE_WIFI;
        return effect(LC_EFFECT_PROVISION_STOP, 0);
    default:
        return NONE;
    }
}
