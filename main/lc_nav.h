// main/lc_nav.h — page/navigation state machine for the three hardware keys.
// Pure C, covered by host tests; the app applies the returned effects.
//
// Gestures: click OK selects or goes deeper, HOLD (long-press OK) goes back.
// On the calendar pages (month, day, 宜, 忌) UP x2 jumps to today and DOWN x2
// opens the month with haircut days marked.
//   Month     UP/DOWN previous/next day, long UP/DOWN previous/next month,
//             OK open the day, HOLD leave haircut mode or open the menu
//   Day       UP/DOWN previous/next day, long UP fortune, OK 宜 page, HOLD month
//   宜 / 忌    UP/DOWN scroll; past the edge switch 宜 <-> 忌; HOLD day
//   Fortune   OK draw again, DOWN open the lantern from a note, HOLD back
//   Menu / Settings / Wi-Fi   UP/DOWN move (x2: two steps), OK select, HOLD back
//   Date edit UP/DOWN change (long press: by 10), OK next field / save, HOLD cancel
#pragma once

#include "lc_calendar.h"

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    LC_PAGE_MONTH = 0,
    LC_PAGE_DAY,
    LC_PAGE_YI,
    LC_PAGE_JI,
    LC_PAGE_MENU,
    LC_PAGE_SETTINGS,
    LC_PAGE_DATE,
    LC_PAGE_WIFI,
    LC_PAGE_PROVISION,
    LC_PAGE_HELP,
    LC_PAGE_FORTUNE,
} lc_page_t;

typedef enum {
    LC_KEY_UP = 0,
    LC_KEY_DOWN,
    LC_KEY_OK,
    LC_KEY_HOLD,
    LC_KEY_UP_LONG,
    LC_KEY_DOWN_LONG,
    LC_KEY_UP_DOUBLE,
    LC_KEY_DOWN_DOUBLE,
} lc_key_t;

typedef enum {
    LC_MENU_TODAY = 0,
    LC_MENU_HAIRCUT,   // same as DOWN x2: the double click is unreliable on this keypad
    LC_MENU_FORTUNE,
    LC_MENU_SETTINGS,
    LC_MENU_COUNT,
} lc_menu_item_t;

typedef enum {
    LC_SET_LANGUAGE = 0,
    LC_SET_LAYOUT,
    LC_SET_DATE,
    LC_SET_TZ,
    LC_SET_WIFI,
    LC_SET_UPDATE,
    LC_SET_BRIGHTNESS,
    LC_SET_SLEEP,
    LC_SET_SOUND,
    LC_SET_HELP,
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
    LC_EFFECT_FORTUNE_DRAW,   // start the draw; call lc_nav_fortune_reveal() when it lands
    LC_EFFECT_LANTERN_LISTEN,
    LC_EFFECT_LANTERN_ACTIVATE,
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
    uint32_t random;     // fresh random bits for a fortune draw
} lc_nav_ctx_t;

typedef struct {
    lc_date_t date;
    int8_t hour;
    int8_t minute;
} lc_edit_t;

typedef enum {
    LC_FORTUNE_CLOSED = 0,  // cookie / 签筒 waiting for OK
    LC_FORTUNE_DRAWING,     // shaking or cracking; keys wait for the reveal
    LC_FORTUNE_OPEN,        // reading the note
    LC_FORTUNE_LANTERN,
    LC_FORTUNE_LANTERN_ANIMATING,
    LC_FORTUNE_LANTERN_STEP,
} lc_fortune_stage_t;

#define LC_LANTERN_ANIMATION_MS 950

typedef struct {
    lc_page_t page;
    int32_t day_offset;      // selected date (month and day pages) relative to today
    bool haircut;            // month page marks haircut days
    int16_t scroll;          // first visible row on 宜/忌
    int16_t rows[2];         // content rows of 宜 / 忌 for the viewed date
    int16_t visible_rows;
    int8_t menu_sel;
    int8_t settings_sel;
    int8_t wifi_sel;
    int8_t date_field;
    lc_edit_t edit;
    uint8_t fortune_stage;   // lc_fortune_stage_t
    int8_t fortune;          // drawn index, -1 before the first draw
    uint8_t fortune_back;    // page HOLD returns to
    uint32_t fortune_seed;   // lucky numbers of the drawn cookie
} lc_nav_t;

void lc_nav_init(lc_nav_t *nav);
// Called before each render once the 宜/忌 layout of the viewed date is known.
void lc_nav_set_detail_rows(lc_nav_t *nav, int yi_rows, int ji_rows, int visible_rows);
lc_effect_t lc_nav_handle(lc_nav_t *nav, lc_key_t key, const lc_nav_ctx_t *ctx);
// Ends a draw; returns false when no draw was in progress (e.g. cancelled).
bool lc_nav_fortune_reveal(lc_nav_t *nav);
bool lc_nav_lantern_activate(lc_nav_t *nav);
bool lc_nav_lantern_finish(lc_nav_t *nav, bool show_step);

// Feedback sound for a handled key: compare the state before and after it.
typedef enum {
    LC_SOUND_NONE = 0,
    LC_SOUND_TICK,    // step: day, list row, setting value
    LC_SOUND_PAGE,    // month change, 宜 <-> 忌
    LC_SOUND_ENTER,   // open a page
    LC_SOUND_BACK,    // HOLD back
    LC_SOUND_TODAY,   // jump to today
    LC_SOUND_SNIP,    // haircut days on
    LC_SOUND_DRAW,    // fortune draw (cookie crack or 签筒 shake by language)
} lc_sound_t;

lc_sound_t lc_nav_sound(const lc_nav_t *before, const lc_nav_t *after, lc_key_t key,
                        lc_effect_t effect);

typedef struct {
    bool scroll_up;     // UP scrolls the list
    bool scroll_down;   // DOWN scrolls the list
    bool up_to_yi;      // UP switches to 宜 (on 忌 at the top)
    bool down_to_ji;    // DOWN switches to 忌 (on 宜 at the bottom)
} lc_detail_keys_t;

lc_detail_keys_t lc_nav_detail_keys(const lc_nav_t *nav);
int lc_nav_max_scroll(const lc_nav_t *nav);
