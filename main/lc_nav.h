// main/lc_nav.h — page/navigation state machine for the three hardware keys.
// Pure C, covered by host tests; the app applies the returned effects.
//
// Keys (HOLD = long-press OK, always "back"):
//   Home      UP/DOWN previous/next day, OK 宜 page, HOLD menu
//   宜 / 忌    UP/DOWN scroll; past the edge switch 宜 <-> 忌; OK haircut days; HOLD home
//   Haircut   UP/DOWN previous/next month; HOLD back to where it was opened
//   Menu / Settings / Wi-Fi   UP/DOWN move, OK select, HOLD back
//   Date edit UP/DOWN change (long press: by 10), OK next field / save, HOLD cancel
#pragma once

#include "lc_calendar.h"

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    LC_PAGE_HOME = 0,
    LC_PAGE_YI,
    LC_PAGE_JI,
    LC_PAGE_HAIRCUT,
    LC_PAGE_MENU,
    LC_PAGE_SETTINGS,
    LC_PAGE_DATE,
    LC_PAGE_WIFI,
    LC_PAGE_PROVISION,
} lc_page_t;

typedef enum {
    LC_KEY_UP = 0,
    LC_KEY_DOWN,
    LC_KEY_OK,
    LC_KEY_HOLD,
    LC_KEY_UP_LONG,
    LC_KEY_DOWN_LONG,
} lc_key_t;

typedef enum {
    LC_MENU_TODAY = 0,
    LC_MENU_HAIRCUT,
    LC_MENU_SETTINGS,
    LC_MENU_COUNT,
} lc_menu_item_t;

typedef enum {
    LC_SET_LANGUAGE = 0,
    LC_SET_DATE,
    LC_SET_TZ,
    LC_SET_WIFI,
    LC_SET_UPDATE,
    LC_SET_BRIGHTNESS,
    LC_SET_SLEEP,
    LC_SET_COUNT,
} lc_setting_t;

typedef enum {
    LC_WIFI_SYNC = 0,
    LC_WIFI_SETUP,
    LC_WIFI_FORGET,
    LC_WIFI_COUNT,
} lc_wifi_item_t;

typedef enum {
    LC_DATE_FIELD_YEAR = 0,
    LC_DATE_FIELD_MONTH,
    LC_DATE_FIELD_DAY,
    LC_DATE_FIELD_HOUR,
    LC_DATE_FIELD_MINUTE,
    LC_DATE_FIELD_COUNT,
} lc_date_field_t;

#define LC_EDIT_YEAR_MIN 2000
#define LC_EDIT_YEAR_MAX 2099

typedef enum {
    LC_EFFECT_NONE = 0,       // nothing changed
    LC_EFFECT_RENDER,         // state changed; redraw
    LC_EFFECT_SETTING,        // apply setting `arg` (lc_setting_t), then redraw
    LC_EFFECT_DATE_SAVE,      // store nav.edit as the local date/time
    LC_EFFECT_WIFI_SYNC,
    LC_EFFECT_WIFI_FORGET,
    LC_EFFECT_PROVISION_START,
    LC_EFFECT_PROVISION_STOP,
} lc_effect_type_t;

typedef struct {
    lc_effect_type_t type;
    int arg;
} lc_effect_t;

typedef struct {
    lc_date_t today;
    int hour;
    int minute;
    bool view_has_data;  // almanac exists for today + day_offset
} lc_nav_ctx_t;

typedef struct {
    lc_date_t date;
    int8_t hour;
    int8_t minute;
} lc_edit_t;

typedef struct {
    lc_page_t page;
    int32_t day_offset;      // viewed date relative to today
    int16_t scroll;          // first visible row on 宜/忌
    int16_t rows[2];         // content rows of 宜 / 忌 for the viewed date
    int16_t visible_rows;
    int16_t haircut_year;
    int8_t haircut_month;
    lc_page_t haircut_return;
    int8_t menu_sel;
    int8_t settings_sel;
    int8_t wifi_sel;
    int8_t date_field;
    lc_edit_t edit;
} lc_nav_t;

void lc_nav_init(lc_nav_t *nav);
// Called before each render once the 宜/忌 layout of the viewed date is known.
void lc_nav_set_detail_rows(lc_nav_t *nav, int yi_rows, int ji_rows, int visible_rows);
lc_effect_t lc_nav_handle(lc_nav_t *nav, lc_key_t key, const lc_nav_ctx_t *ctx);

typedef struct {
    bool scroll_up;     // UP scrolls the list
    bool scroll_down;   // DOWN scrolls the list
    bool up_to_yi;      // UP switches to 宜 (on 忌 at the top)
    bool down_to_ji;    // DOWN switches to 忌 (on 宜 at the bottom)
} lc_detail_keys_t;

lc_detail_keys_t lc_nav_detail_keys(const lc_nav_t *nav);
int lc_nav_max_scroll(const lc_nav_t *nav);
