// main/main.c — FoloToy Lucky Calendar (黄历): startup, input dispatch, power,
// and the glue between navigation, almanac data, networking and the UI.
//
// One app task owns all state. Button callbacks and the network worker only
// enqueue events; rendering happens in the app task under bsp_lvgl_lock().
#include "bsp_audio.h"
#include "bsp_battery.h"
#include "bsp_button.h"
#include "bsp_display.h"
#include "bsp_i2c.h"
#include "bsp_pins.h"
#include "key_guard.h"
#include "lc_almanac.h"
#include "lc_audio.h"
#include "lc_battery.h"
#include "lc_fortune.h"
#include "lc_format.h"
#include "lc_nav.h"
#include "lc_net.h"
#include "lc_options.h"
#include "lc_store.h"
#include "lc_time.h"
#include "lc_ui.h"

#include "esp_log.h"
#include "esp_random.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lvgl.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

static const char *TAG = "lucky_calendar";

#define BUNDLED_YEARS(X) \
    X(2023) X(2024) X(2025) X(2026) X(2027) X(2028) X(2029) X(2030) X(2031)
#define DECLARE_YEAR(y) \
    extern const uint8_t almanac_##y##_start[] asm("_binary_" #y "_bin_start"); \
    extern const uint8_t almanac_##y##_end[] asm("_binary_" #y "_bin_end");
BUNDLED_YEARS(DECLARE_YEAR)
#undef DECLARE_YEAR

#define DIM_PERCENT 8
#define AUTO_SYNC_INTERVAL_S (24 * 3600)
#define KEY_GUARD_MAX_US (10LL * 1000 * 1000)

typedef enum {
    EV_KEY = 0,
    EV_REFRESH,
    EV_TICK,
    EV_REVEAL,
    EV_LANTERN_INPUT,
} event_type_t;

typedef struct {
    event_type_t type;
    bsp_btn_t btn;
    bsp_btn_ev_t ev;
    uint32_t listen_token;
    bool sound_detected;
} event_t;

static QueueHandle_t s_events;
static SemaphoreHandle_t s_data_lock;  // guards s_almanac against the net worker
static lc_almanac_t s_almanac;
static lc_nav_t s_nav;
static lc_prefs_t s_prefs;
static key_guard_t s_key_guard;
static esp_timer_handle_t s_tick_timer;
static esp_timer_handle_t s_reveal_timer;
static int64_t s_reveal_at;
static uint32_t s_listen_token;
static int64_t s_listen_until;
static volatile bool s_ready;

static lc_battery_t s_battery = { .percent = -1 };
static bool s_battery_polling;
static int64_t s_last_input_us;
static bool s_dimmed;
// Drops the rest of a press that only woke the device (from dim or deep sleep).
static bool s_swallow_press;
// Wake key whose press was swallowed (WAKE_BTN_ANY after a deep-sleep key wake),
// and the key whose next double click counts once.
#define WAKE_BTN_ANY (-2)
static int s_wake_btn = -1;
static int s_collapse_btn = -1;
static bool s_audio_ok;
static lc_date_t s_last_today;
static int s_last_clock = -1;  // minutes since midnight last drawn

// ---------------------------------------------------------------- data

static bool install(const uint8_t *data, size_t size)
{
    lc_year_t year;
    if (lc_almanac_parse(data, size, &year) != LC_ALMANAC_OK) return false;
    const uint8_t *dropped = lc_almanac_install(&s_almanac, &year);
    if (dropped == data) return false;
    free((void *)dropped);
    return true;
}

static void load_almanac(void)
{
    lc_almanac_init(&s_almanac);
    static const struct {
        int year;
        const uint8_t *start;
        const uint8_t *end;
    } bundled[] = {
#define BUNDLED_ENTRY(y) { y, almanac_##y##_start, almanac_##y##_end },
        BUNDLED_YEARS(BUNDLED_ENTRY)
#undef BUNDLED_ENTRY
    };
    _Static_assert(sizeof(bundled) / sizeof(bundled[0]) == LC_ALMANAC_BUNDLED_YEARS,
                   "almanac bundle capacity must match embedded years");
    for (size_t i = 0; i < sizeof(bundled) / sizeof(bundled[0]); i++) {
        lc_year_t year;
        size_t size = (size_t)(bundled[i].end - bundled[i].start);
        if (lc_almanac_parse(bundled[i].start, size, &year) != LC_ALMANAC_OK ||
            year.year != bundled[i].year || !lc_almanac_add_bundled(&s_almanac, &year)) {
            ESP_LOGE(TAG, "bundled %d almanac is invalid", bundled[i].year);
        }
    }
    int years[LC_ALMANAC_CACHE_YEARS];
    int count = lc_store_list_years(years, LC_ALMANAC_CACHE_YEARS);
    for (int i = 0; i < count; i++) {
        size_t size = 0;
        uint8_t *data = lc_store_load_year(years[i], &size);
        if (data && !install(data, size)) free(data);
    }
}

// Runs on the network worker with a validated download.
static bool on_net_data(uint8_t *file, size_t size)
{
    xSemaphoreTake(s_data_lock, portMAX_DELAY);
    lc_year_t year;
    bool installed = lc_almanac_parse(file, size, &year) == LC_ALMANAC_OK && install(file, size);
    if (installed) {
        esp_err_t err = lc_store_save_year(year.year, file, size);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "saving almanac %u failed: %s", year.year, esp_err_to_name(err));
        }
        ESP_LOGI(TAG, "installed almanac %u revision %lu", year.year,
                 (unsigned long)year.revision);
    } else {
        free(file);
    }
    xSemaphoreGive(s_data_lock);
    event_t ev = { .type = EV_REFRESH };
    xQueueSend(s_events, &ev, 0);
    return installed;
}

static void on_net_status(void)
{
    event_t ev = { .type = EV_REFRESH };
    if (s_events) xQueueSend(s_events, &ev, 0);
}

// ---------------------------------------------------------------- view

static bool now(lc_date_t *today, int *hour, int *minute)
{
    bool valid = lc_time_now(today, hour, minute);
    if (!valid) {
        // Clock never set: show the start of the bundled year until the user
        // sets the date or Wi-Fi syncs it.
        lc_date_t fallback = { 2027, 1, 1 };
        *today = fallback;
    }
    return valid;
}

static void sync_detail_rows(lc_date_t today)
{
    lc_day_t day;
    lc_date_t view = lc_date_add(today, s_nav.day_offset);
    if (!lc_almanac_lookup(&s_almanac, view, &day)) {
        lc_nav_set_detail_rows(&s_nav, 1, 1, 1);
        return;
    }
    lc_detail_t yi, ji;
    lc_detail_build((lc_lang_t)s_prefs.lang, &day, false, &yi);
    lc_detail_build((lc_lang_t)s_prefs.lang, &day, true, &ji);
    lc_nav_set_detail_rows(&s_nav, yi.rows, ji.rows, yi.visible_rows);
}

static void render(void)
{
    lc_view_t view = {
        .lang = (lc_lang_t)s_prefs.lang,
        .nav = &s_nav,
        .almanac = &s_almanac,
        .battery = s_battery.percent,
        .tz = s_prefs.tz,
        .brightness = s_prefs.brightness,
        .sleep = s_prefs.sleep,
        .layout = s_prefs.layout,
        .sound = s_prefs.sound,
        .lantern_listening = s_listen_until != 0,
    };
    view.time_valid = now(&view.today, &view.hour, &view.minute);
    lc_net_get_status(&view.net);
    sync_detail_rows(view.today);
    if (!bsp_lvgl_lock(1000)) return;
    lc_ui_render(&view);
    bsp_lvgl_unlock();
}

// ---------------------------------------------------------------- power

static void apply_brightness(void)
{
    bsp_display_backlight(s_dimmed ? DIM_PERCENT : LC_BRIGHTNESS_LEVELS[s_prefs.brightness]);
}

static void log_sleep_step(const char *step, esp_err_t err)
{
    if (err != ESP_OK) ESP_LOGW(TAG, "deep sleep: %s failed: %s", step, esp_err_to_name(err));
}

// Terminal once started: enters deep sleep (any key restarts the app) or reboots.
static void enter_deep_sleep(void)
{
    int mv = bsp_button_read_mv();
    if (mv >= 0 && mv < BSP_BTN_MV_RELEASED_MIN) return;  // a key is held; try later
    ESP_LOGI(TAG, "entering deep sleep");
    lc_time_save();
    s_ready = false;
    esp_timer_stop(s_tick_timer);

    int level = 0;
    if (bsp_button_prepare_deep_sleep(&level) != ESP_OK) esp_restart();
    // The three keys share GPIO0 and pull it low: wake on low level (bit mask).
    log_sleep_step("GPIO wake", esp_deep_sleep_enable_gpio_wakeup(1ULL << BSP_BTN_GPIO,
                                                                  ESP_GPIO_WAKEUP_GPIO_LOW));
    // CW2017 and ES8311 share I2C: finish the gauge before the codec.
    log_sleep_step("CW2017", bsp_battery_sleep());
    if (s_audio_ok) {
        if (!lc_audio_shutdown()) {
            ESP_LOGE(TAG, "audio worker did not stop before sleep");
            esp_restart();
        }
        log_sleep_step("ES8311", bsp_audio_sleep());
        log_sleep_step("I2S pins", bsp_audio_prepare_deep_sleep());
    }
    log_sleep_step("I2C pins", bsp_i2c_prepare_deep_sleep());
    // Hold the LVGL lock so no flush reaches the panel after it is switched off.
    if (!bsp_lvgl_lock(1000)) esp_restart();
    log_sleep_step("ST7789", bsp_display_prepare_deep_sleep());
    esp_deep_sleep_start();
    esp_restart();
}

static void power_tick(void)
{
    lc_net_status_t net;
    lc_net_get_status(&net);
    if (net.busy || s_nav.page == LC_PAGE_PROVISION) {
        s_last_input_us = esp_timer_get_time();
        return;
    }
    int64_t idle_s = (esp_timer_get_time() - s_last_input_us) / 1000000;
    if (!s_dimmed && idle_s >= LC_DIM_SECONDS) {
        s_dimmed = true;
        apply_brightness();
    }
    uint16_t sleep_s = LC_SLEEP_SECONDS[s_prefs.sleep];
    if (sleep_s != LC_SLEEP_ALWAYS_ON && idle_s >= sleep_s) enter_deep_sleep();
}

// ---------------------------------------------------------------- actions

static void years_to_fetch(int *a, int *b)
{
    lc_date_t today;
    if (!now(&today, NULL, NULL)) {
        *a = 2027;
        *b = 2028;
        return;
    }
    *a = today.year;
    *b = today.year + 1;
}

static void maybe_auto_sync(bool time_trusted)
{
    int64_t checked = 0;
    int64_t t = (int64_t)time(NULL);
    bool stale = !lc_store_load_i64("checked", &checked) || t - checked > AUTO_SYNC_INTERVAL_S ||
                 checked > t;
    if (time_trusted && !stale) return;
    int a, b;
    years_to_fetch(&a, &b);
    lc_net_sync(false, a, b);
}

static void apply_setting(lc_setting_t setting)
{
    switch (setting) {
    case LC_SET_LANGUAGE:
        s_prefs.lang = (uint8_t)((s_prefs.lang + 1) % LC_LANG_COUNT);
        break;
    case LC_SET_LAYOUT:
        s_prefs.layout = (uint8_t)((s_prefs.layout + 1) % LC_LAYOUT_COUNT);
        break;
    case LC_SET_TZ:
        s_prefs.tz = (uint8_t)((s_prefs.tz + 1) % LC_TZ_COUNT);
        lc_time_set_tz(s_prefs.tz);
        break;
    case LC_SET_BRIGHTNESS:
        s_prefs.brightness = (uint8_t)((s_prefs.brightness + 1) % LC_BRIGHTNESS_COUNT);
        apply_brightness();
        break;
    case LC_SET_SLEEP:
        s_prefs.sleep = (uint8_t)((s_prefs.sleep + 1) % LC_SLEEP_COUNT);
        break;
    case LC_SET_SOUND:
        s_prefs.sound = (uint8_t)((s_prefs.sound + 1) % LC_SOUND_COUNT);
        lc_audio_set_volume(LC_SOUND_VOLUME[s_prefs.sound]);
        break;
    case LC_SET_UPDATE: {
        int a, b;
        years_to_fetch(&a, &b);
        lc_net_update(a, b);
        return;
    }
    default:
        return;
    }
    lc_store_save_prefs(&s_prefs);
}

// English cracks a fortune cookie; Chinese shakes a 签筒.
static lc_sfx_id_t draw_sfx(void)
{
    return s_prefs.lang == LC_LANG_EN ? LC_SFX_CRACK : LC_SFX_SHAKE;
}

static bool lantern_has_step(void)
{
    return lc_fortune_step((lc_lang_t)s_prefs.lang, s_nav.fortune) != NULL;
}

static void reveal_after(uint32_t ms)
{
    s_reveal_at = esp_timer_get_time() + ms * 1000LL;
    if (!s_reveal_timer) return;
    esp_timer_stop(s_reveal_timer);
    if (esp_timer_start_once(s_reveal_timer, ms * 1000ULL) != ESP_OK) {
        ESP_LOGW(TAG, "fortune timer failed; using app tick");
    }
}

static void finish_reveal(void)
{
    if (!s_reveal_at || esp_timer_get_time() < s_reveal_at) return;
    s_reveal_at = 0;
    // Every reading ends on the sealed page; OK returns to the note.
    if (lc_nav_fortune_reveal(&s_nav) || lc_nav_lantern_finish(&s_nav, true)) render();
}

static void cancel_listening(void)
{
    if (!s_listen_until) return;
    s_listen_until = 0;
    lc_audio_stop_listening();
}

static void animate_lantern(void)
{
    s_last_input_us = esp_timer_get_time();
    lc_audio_play(lantern_has_step() ? LC_SFX_ENTER : LC_SFX_TODAY);
    reveal_after(LC_LANTERN_ANIMATION_MS);
}

static void apply_effect(lc_effect_t effect)
{
    int a, b;
    switch (effect.type) {
    case LC_EFFECT_SETTING:
        apply_setting((lc_setting_t)effect.arg);
        break;
    case LC_EFFECT_DATE_SAVE:
        lc_time_set_local(s_nav.edit.date, s_nav.edit.hour, s_nav.edit.minute);
        s_nav.day_offset = 0;
        now(&s_last_today, NULL, NULL);
        break;
    case LC_EFFECT_WIFI_SYNC:
        years_to_fetch(&a, &b);
        lc_net_sync(true, a, b);
        break;
    case LC_EFFECT_WIFI_FORGET:
        lc_net_forget();
        break;
    case LC_EFFECT_PROVISION_START:
        lc_net_provision_start();
        break;
    case LC_EFFECT_PROVISION_STOP:
        lc_net_provision_stop();
        break;
    case LC_EFFECT_FORTUNE_DRAW:
        // Reveal the note as the closing chime starts, with or without sound.
        reveal_after(lc_sfx_cue_ms(draw_sfx()) + 120);
        break;
    case LC_EFFECT_LANTERN_LISTEN:
        if (lc_audio_listen(++s_listen_token)) {
            s_listen_until = esp_timer_get_time() + 7000000;
        }
        break;
    case LC_EFFECT_LANTERN_ACTIVATE:
        animate_lantern();
        break;
    default:
        break;
    }
}

static lc_sfx_id_t sound_sfx(lc_sound_t sound)
{
    switch (sound) {
    case LC_SOUND_TICK: return LC_SFX_TICK;
    case LC_SOUND_PAGE: return LC_SFX_PAGE;
    case LC_SOUND_ENTER: return LC_SFX_ENTER;
    case LC_SOUND_BACK: return LC_SFX_BACK;
    case LC_SOUND_TODAY: return LC_SFX_TODAY;
    case LC_SOUND_SNIP: return LC_SFX_SNIP;
    case LC_SOUND_DRAW: return draw_sfx();
    default: return LC_SFX_NONE;
    }
}

static int map_keys(bsp_btn_t btn, bsp_btn_ev_t ev, lc_key_t keys[2])
{
    switch (ev) {
    case BSP_BTN_CLICK:
        keys[0] = btn == BSP_BTN_UP ? LC_KEY_UP : btn == BSP_BTN_DOWN ? LC_KEY_DOWN : LC_KEY_OK;
        return 1;
    case BSP_BTN_DOUBLE:
        // The driver reports two quick presses as one double click, not two clicks.
        keys[0] = btn == BSP_BTN_UP     ? LC_KEY_UP_DOUBLE
                : btn == BSP_BTN_DOWN   ? LC_KEY_DOWN_DOUBLE
                                        : LC_KEY_OK;
        return 1;
    case BSP_BTN_LONG:
        keys[0] = btn == BSP_BTN_UP     ? LC_KEY_UP_LONG
                : btn == BSP_BTN_DOWN   ? LC_KEY_DOWN_LONG
                                        : LC_KEY_HOLD;
        return 1;
    default:
        return 0;
    }
}

static void handle_key(bsp_btn_t btn, bsp_btn_ev_t ev)
{
    s_last_input_us = esp_timer_get_time();
    if (s_dimmed && ev == BSP_BTN_PRESS) {
        // The press that wakes the screen is not an action.
        s_dimmed = false;
        apply_brightness();
        s_swallow_press = true;
        s_wake_btn = (int)btn;
        return;
    }
    if (s_swallow_press) {
        // Its click/long-press arrives after release; drop events until a new press.
        if (ev != BSP_BTN_PRESS) return;
        s_swallow_press = false;
        // A quick second tap of the wake key makes the driver report a double click
        // that still counts the wake press; that gesture is one step.
        s_collapse_btn = s_wake_btn == WAKE_BTN_ANY || s_wake_btn == (int)btn ? (int)btn : -1;
        s_wake_btn = -1;
    }
    if (s_dimmed) return;
    lc_key_t keys[2];
    int count = map_keys(btn, ev, keys);
    if (!count) return;
    if (s_collapse_btn == (int)btn) {
        s_collapse_btn = -1;
        if (ev == BSP_BTN_DOUBLE) {
            keys[0] = btn == BSP_BTN_UP ? LC_KEY_UP : btn == BSP_BTN_DOWN ? LC_KEY_DOWN : LC_KEY_OK;
        }
    }

    lc_nav_ctx_t ctx;
    lc_time_now(&ctx.today, &ctx.hour, &ctx.minute);
    now(&ctx.today, NULL, NULL);
    bool changed = false;
    for (int i = 0; i < count; i++) {
        sync_detail_rows(ctx.today);
        lc_day_t day;
        ctx.view_has_data =
            lc_almanac_lookup(&s_almanac, lc_date_add(ctx.today, s_nav.day_offset), &day);
        ctx.random = esp_random();
        lc_nav_t before = s_nav;
        lc_effect_t effect = lc_nav_handle(&s_nav, keys[i], &ctx);
        if (effect.type == LC_EFFECT_NONE) continue;
        if (before.fortune_stage == LC_FORTUNE_LANTERN) cancel_listening();
        if (before.fortune_stage == LC_FORTUNE_DRAWING ||
            before.fortune_stage == LC_FORTUNE_LANTERN_ANIMATING) s_reveal_at = 0;
        apply_effect(effect);
        lc_audio_play(sound_sfx(lc_nav_sound(&before, &s_nav, keys[i], effect)));
        changed = true;
    }
    if (changed) render();
}

static void handle_tick(void)
{
    int64_t t = esp_timer_get_time();
    bool redraw = false;
    finish_reveal();
    if (s_listen_until && t >= s_listen_until) {
        cancel_listening();
        redraw = true;
    }
    if (s_battery_polling && t >= s_battery.next_at &&
        lc_battery_sample(&s_battery, bsp_battery_soc_checked(), t)) redraw = true;
    lc_date_t today;
    int hour = 0, minute = 0;
    bool valid = now(&today, &hour, &minute);
    // The month and day pages show the clock.
    int clock = valid ? hour * 60 + minute : -1;
    if (clock != s_last_clock) {
        s_last_clock = clock;
        if (s_nav.page == LC_PAGE_MONTH || s_nav.page == LC_PAGE_DAY) redraw = true;
    }
    if (!lc_date_equal(today, s_last_today)) {
        // A new day: the home page follows "today", and it is a good moment to
        // persist the clock and refresh stale data.
        s_last_today = today;
        redraw = true;
        if (valid) {
            lc_time_save();
            maybe_auto_sync(true);
        }
    }
    if (redraw) render();
    power_tick();
}

static void app_task(void *arg)
{
    (void)arg;
    event_t ev;
    for (;;) {
        if (xQueueReceive(s_events, &ev, portMAX_DELAY) != pdTRUE) continue;
        xSemaphoreTake(s_data_lock, portMAX_DELAY);
        switch (ev.type) {
        case EV_KEY: handle_key(ev.btn, ev.ev); break;
        case EV_REFRESH: render(); break;
        case EV_TICK: handle_tick(); break;
        case EV_REVEAL: finish_reveal(); break;
        case EV_LANTERN_INPUT:
            if (!s_listen_until || ev.listen_token != s_listen_token) break;
            s_listen_until = 0;
            if (ev.sound_detected && lc_nav_lantern_activate(&s_nav)) animate_lantern();
            render();
            break;
        }
        xSemaphoreGive(s_data_lock);
    }
}

// ---------------------------------------------------------------- callbacks

// Runs on the shared esp_timer task: enqueue only.
static void on_key(bsp_btn_t btn, bsp_btn_ev_t ev, void *user)
{
    (void)user;
    if (key_guard_consume(&s_key_guard, ev == BSP_BTN_RELEASE, esp_timer_get_time())) return;
    if (!s_ready) return;
    event_t e = { .type = EV_KEY, .btn = btn, .ev = ev };
    xQueueSend(s_events, &e, 0);
}

static void on_reveal(void *arg)
{
    (void)arg;
    event_t e = { .type = EV_REVEAL };
    if (s_ready) xQueueSend(s_events, &e, 0);
}

static void on_lantern_input(uint32_t token, bool triggered)
{
    event_t e = { .type = EV_LANTERN_INPUT, .listen_token = token, .sound_detected = triggered };
    if (xQueueSend(s_events, &e, 0) != pdTRUE) ESP_LOGW(TAG, "lantern input event queue full");
}

static void on_tick(void *arg)
{
    (void)arg;
    event_t e = { .type = EV_TICK };
    if (s_ready) xQueueSend(s_events, &e, 0);
}

void app_main(void)
{
    ESP_LOGI(TAG, "FoloToy Lucky Calendar starting");
    // A key wake reboots with that key still held; swallow it until released.
    if (esp_sleep_get_wakeup_causes() & (1u << ESP_SLEEP_WAKEUP_GPIO)) {
        key_guard_arm(&s_key_guard, esp_timer_get_time(), KEY_GUARD_MAX_US);
        s_swallow_press = true;
        s_wake_btn = WAKE_BTN_ANY;
    }

    bsp_i2c_init();
    if (bsp_display_init() != ESP_OK || !bsp_lvgl_init()) {
        ESP_LOGE(TAG, "display init failed (MOSI=%d SCLK=%d CS=%d DC=%d BL=%d)",
                 BSP_LCD_MOSI, BSP_LCD_SCLK, BSP_LCD_CS, BSP_LCD_DC, BSP_LCD_BL);
        return;
    }

    if (lc_store_init() != ESP_OK) ESP_LOGW(TAG, "settings will not persist");
    lc_store_load_prefs(&s_prefs);
    lc_time_set_tz(s_prefs.tz);
    bool restored = lc_time_restore();
    if (restored) ESP_LOGI(TAG, "clock restored from the last saved time");

    esp_err_t battery_err = bsp_battery_init();
    // A startup timeout keeps the gauge handle; it can recover while running.
    s_battery_polling = battery_err == ESP_OK || battery_err == ESP_ERR_TIMEOUT;
    if (s_battery_polling) {
        lc_battery_sample(&s_battery, bsp_battery_soc_checked(), esp_timer_get_time());
    }
    // The codec sleeps between sound effects; lc_audio wakes it on demand.
    s_audio_ok = bsp_audio_init() == ESP_OK;
    if (s_audio_ok) bsp_audio_sleep();
    lc_audio_init(s_audio_ok, on_lantern_input);
    lc_audio_set_volume(LC_SOUND_VOLUME[s_prefs.sound]);

    s_data_lock = xSemaphoreCreateMutex();
    s_events = xQueueCreate(12, sizeof(event_t));
    if (!s_data_lock || !s_events) {
        ESP_LOGE(TAG, "out of memory");
        return;
    }
    load_almanac();
    lc_nav_init(&s_nav);
    bool time_valid = now(&s_last_today, NULL, NULL);
    s_last_input_us = esp_timer_get_time();

    if (bsp_lvgl_lock(1000)) {
        lc_ui_init();
        bsp_lvgl_unlock();
    }
    apply_brightness();
    render();

    if (xTaskCreate(app_task, "lc_app", 6144, NULL, 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "cannot start app task");
        return;
    }
    esp_err_t err = bsp_button_init(on_key, NULL);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "buttons unavailable: %s", esp_err_to_name(err));
    } else if (s_key_guard.armed) {
        // A key released before the driver started never reports a release.
        key_guard_sync_released(&s_key_guard, bsp_button_read_mv() >= BSP_BTN_MV_RELEASED_MIN);
    }
    const esp_timer_create_args_t reveal = { .callback = on_reveal, .name = "lc_reveal" };
    if (esp_timer_create(&reveal, &s_reveal_timer) != ESP_OK) ESP_LOGE(TAG, "no reveal timer");
    const esp_timer_create_args_t tick = { .callback = on_tick, .name = "lc_tick" };
    if (esp_timer_create(&tick, &s_tick_timer) == ESP_OK) {
        esp_timer_start_periodic(s_tick_timer, 1000 * 1000);
    }
    s_ready = true;

    if (lc_net_init(on_net_status, on_net_data) == ESP_OK) {
        // A restored (possibly stale) clock is not trusted: sync if Wi-Fi is saved.
        maybe_auto_sync(time_valid && !restored);
    } else {
        ESP_LOGE(TAG, "network worker unavailable");
    }
}
