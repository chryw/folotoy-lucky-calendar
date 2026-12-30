#include "lc_nav.h"

#include "lc_fortune.h"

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
    nav->page = LC_PAGE_MONTH;
    nav->visible_rows = 1;
    nav->fortune = -1;
}

static lc_effect_t open_fortune(lc_nav_t *nav, lc_page_t back)
{
    nav->page = LC_PAGE_FORTUNE;
    nav->fortune_stage = LC_FORTUNE_CLOSED;
    nav->fortune_back = (uint8_t)back;
    return RENDER;
}

bool lc_nav_fortune_reveal(lc_nav_t *nav)
{
    if (nav->page != LC_PAGE_FORTUNE || nav->fortune_stage != LC_FORTUNE_DRAWING) return false;
    nav->fortune_stage = LC_FORTUNE_OPEN;
    return true;
}

bool lc_nav_lantern_activate(lc_nav_t *nav)
{
    if (nav->page != LC_PAGE_FORTUNE || nav->fortune_stage != LC_FORTUNE_LANTERN) return false;
    nav->fortune_stage = LC_FORTUNE_LANTERN_ANIMATING;
    return true;
}

bool lc_nav_lantern_finish(lc_nav_t *nav, bool show_step)
{
    if (nav->page != LC_PAGE_FORTUNE || nav->fortune_stage != LC_FORTUNE_LANTERN_ANIMATING) return false;
    nav->fortune_stage = show_step ? LC_FORTUNE_LANTERN_STEP : LC_FORTUNE_OPEN;
    return true;
}

static lc_effect_t handle_fortune(lc_nav_t *nav, lc_key_t key, const lc_nav_ctx_t *ctx)
{
    switch (key) {
    case LC_KEY_DOWN:
        if (nav->fortune_stage != LC_FORTUNE_OPEN) return NONE;
        nav->fortune_stage = LC_FORTUNE_LANTERN;
        return effect(LC_EFFECT_LANTERN_LISTEN, 0);
    case LC_KEY_OK:
        if (lc_nav_lantern_activate(nav)) return effect(LC_EFFECT_LANTERN_ACTIVATE, 0);
        if (nav->fortune_stage == LC_FORTUNE_LANTERN_STEP) {
            nav->fortune_stage = LC_FORTUNE_OPEN;
            return RENDER;
        }
        if (nav->fortune_stage == LC_FORTUNE_DRAWING ||
            nav->fortune_stage == LC_FORTUNE_LANTERN_ANIMATING) return NONE;
        // From the closed vessel or an open note alike, OK draws a new one.
        nav->fortune = (int8_t)lc_fortune_draw(nav->fortune, ctx->random);
        nav->fortune_seed = ctx->random;
        nav->fortune_stage = LC_FORTUNE_DRAWING;
        return effect(LC_EFFECT_FORTUNE_DRAW, nav->fortune);
    case LC_KEY_HOLD:
        if (nav->fortune_stage >= LC_FORTUNE_LANTERN) {
            nav->fortune_stage = LC_FORTUNE_OPEN;
            return RENDER;
        }
        nav->page = (lc_page_t)nav->fortune_back;
        nav->fortune_stage = LC_FORTUNE_CLOSED;
        if (nav->page == LC_PAGE_MENU) nav->menu_sel = LC_MENU_FORTUNE;
        return RENDER;
    default:
        return NONE;
    }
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

// Moves the selection by whole months, keeping the day where the month allows.
static lc_effect_t move_month(lc_nav_t *nav, int delta, const lc_nav_ctx_t *ctx)
{
    lc_date_t sel = lc_date_add(ctx->today, nav->day_offset);
    int year = sel.year, month = sel.month;
    lc_month_add(&year, &month, delta);
    if (year < LC_EDIT_YEAR_MIN || year > LC_EDIT_YEAR_MAX) return NONE;
    int dim = lc_days_in_month(year, month);
    lc_date_t next = { (int16_t)year, (int8_t)month, (int8_t)(sel.day > dim ? dim : sel.day) };
    nav->day_offset = lc_date_diff(ctx->today, next);
    return RENDER;
}

static lc_effect_t handle_month(lc_nav_t *nav, lc_key_t key, const lc_nav_ctx_t *ctx)
{
    switch (key) {
    case LC_KEY_UP:
        nav->day_offset--;
        return RENDER;
    case LC_KEY_DOWN:
        nav->day_offset++;
        return RENDER;
    case LC_KEY_UP_LONG:
        return move_month(nav, -1, ctx);
    case LC_KEY_DOWN_LONG:
        return move_month(nav, 1, ctx);
    case LC_KEY_OK:
        nav->page = LC_PAGE_DAY;
        return RENDER;
    case LC_KEY_HOLD:
        if (nav->haircut) {
            nav->haircut = false;
        } else {
            nav->page = LC_PAGE_MENU;
            nav->menu_sel = 0;
        }
        return RENDER;
    default:
        return NONE;
    }
}

static lc_effect_t handle_day(lc_nav_t *nav, lc_key_t key, const lc_nav_ctx_t *ctx)
{
    switch (key) {
    case LC_KEY_UP:
        nav->day_offset--;
        return RENDER;
    case LC_KEY_DOWN:
        nav->day_offset++;
        return RENDER;
    case LC_KEY_UP_LONG:
        return open_fortune(nav, LC_PAGE_DAY);
    case LC_KEY_OK:
        if (!ctx->view_has_data) return NONE;
        nav->page = LC_PAGE_YI;
        nav->scroll = 0;
        return RENDER;
    case LC_KEY_HOLD:
        nav->page = LC_PAGE_MONTH;
        return RENDER;
    default:
        return NONE;
    }
}

static lc_effect_t handle_detail(lc_nav_t *nav, lc_key_t key)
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
    case LC_KEY_HOLD:
        nav->page = LC_PAGE_DAY;
        nav->scroll = 0;
        return RENDER;
    default:
        return NONE;
    }
}

static lc_effect_t handle_menu(lc_nav_t *nav, lc_key_t key)
{
    switch (key) {
    case LC_KEY_UP:
        nav->menu_sel = (int8_t)wrap(nav->menu_sel - 1, LC_MENU_COUNT);
        return RENDER;
    case LC_KEY_DOWN:
        nav->menu_sel = (int8_t)wrap(nav->menu_sel + 1, LC_MENU_COUNT);
        return RENDER;
    case LC_KEY_OK:
        switch (nav->menu_sel) {
        case LC_MENU_TODAY:
            nav->day_offset = 0;
            nav->page = LC_PAGE_DAY;
            break;
        case LC_MENU_HAIRCUT:
            nav->page = LC_PAGE_MONTH;
            nav->haircut = true;
            break;
        case LC_MENU_FORTUNE:
            return open_fortune(nav, LC_PAGE_MENU);
        default:
            nav->page = LC_PAGE_SETTINGS;
            nav->settings_sel = 0;
            break;
        }
        return RENDER;
    case LC_KEY_HOLD:
        nav->page = LC_PAGE_MONTH;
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
        if (nav->settings_sel == LC_SET_HELP) {
            nav->page = LC_PAGE_HELP;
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

static lc_effect_t handle_page(lc_nav_t *nav, lc_key_t key, const lc_nav_ctx_t *ctx)
{
    switch (nav->page) {
    case LC_PAGE_MONTH:
        return handle_month(nav, key, ctx);
    case LC_PAGE_DAY:
        return handle_day(nav, key, ctx);
    case LC_PAGE_YI:
    case LC_PAGE_JI:
        return handle_detail(nav, key);
    case LC_PAGE_MENU:
        return handle_menu(nav, key);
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
    case LC_PAGE_HELP:
        if (key != LC_KEY_HOLD) return NONE;
        nav->page = LC_PAGE_SETTINGS;
        nav->settings_sel = LC_SET_HELP;
        return RENDER;
    case LC_PAGE_FORTUNE:
        return handle_fortune(nav, key, ctx);
    default:
        return NONE;
    }
}

lc_effect_t lc_nav_handle(lc_nav_t *nav, lc_key_t key, const lc_nav_ctx_t *ctx)
{
    if (key != LC_KEY_UP_DOUBLE && key != LC_KEY_DOWN_DOUBLE) return handle_page(nav, key, ctx);
    bool calendar = nav->page == LC_PAGE_MONTH || nav->page == LC_PAGE_DAY ||
                    nav->page == LC_PAGE_YI || nav->page == LC_PAGE_JI;
    if (calendar) {
        if (key == LC_KEY_UP_DOUBLE) {
            nav->day_offset = 0;
            if (nav->page != LC_PAGE_MONTH) nav->page = LC_PAGE_DAY;
        } else {
            nav->page = LC_PAGE_MONTH;
            nav->haircut = true;
        }
        nav->scroll = 0;
        return RENDER;
    }
    // Elsewhere a double click is two steps.
    lc_key_t step = key == LC_KEY_UP_DOUBLE ? LC_KEY_UP : LC_KEY_DOWN;
    lc_effect_t first = handle_page(nav, step, ctx);
    lc_effect_t second = handle_page(nav, step, ctx);
    return second.type != LC_EFFECT_NONE ? second : first;
}

static bool is_calendar(lc_page_t page)
{
    return page == LC_PAGE_MONTH || page == LC_PAGE_DAY || page == LC_PAGE_YI || page == LC_PAGE_JI;
}

lc_sound_t lc_nav_sound(const lc_nav_t *before, const lc_nav_t *after, lc_key_t key,
                        lc_effect_t effect)
{
    if (effect.type == LC_EFFECT_NONE) return LC_SOUND_NONE;
    if (effect.type == LC_EFFECT_FORTUNE_DRAW) return LC_SOUND_DRAW;
    if (effect.type == LC_EFFECT_LANTERN_LISTEN ||
        effect.type == LC_EFFECT_LANTERN_ACTIVATE) return LC_SOUND_NONE;
    if (after->haircut && !before->haircut) return LC_SOUND_SNIP;
    if (key == LC_KEY_UP_DOUBLE && is_calendar(before->page)) return LC_SOUND_TODAY;
    if (key == LC_KEY_HOLD) return LC_SOUND_BACK;
    if (after->page != before->page) {
        bool flip = (before->page == LC_PAGE_YI && after->page == LC_PAGE_JI) ||
                    (before->page == LC_PAGE_JI && after->page == LC_PAGE_YI);
        return flip ? LC_SOUND_PAGE : LC_SOUND_ENTER;
    }
    int32_t step = after->day_offset - before->day_offset;
    if (step > 1 || step < -1) return LC_SOUND_PAGE;
    return LC_SOUND_TICK;
}
