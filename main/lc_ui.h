// main/lc_ui.h — Lucky Calendar screens. Call only from the LVGL task or while
// holding bsp_lvgl_lock().
#pragma once

#include "lc_almanac.h"
#include "lc_nav.h"
#include "lc_net.h"
#include "lc_text.h"

typedef struct {
    lc_lang_t lang;
    const lc_nav_t *nav;
    const lc_almanac_t *almanac;
    lc_date_t today;
    bool time_valid;
    int hour;             // local time, valid when time_valid
    int minute;
    uint8_t layout;       // lc_layout_t
    int battery;          // 0..100, -1 when unavailable
    uint8_t tz;
    uint8_t brightness;   // index into LC_BRIGHTNESS_LEVELS
    uint8_t sleep;        // index into LC_SLEEP_SECONDS
    uint8_t sound;        // index into LC_SOUND_VOLUME
    bool lantern_listening;
    lc_net_status_t net;
} lc_view_t;

void lc_ui_init(void);
void lc_ui_render(const lc_view_t *view);
