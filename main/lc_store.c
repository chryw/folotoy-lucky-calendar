#include "lc_store.h"

#include "lc_options.h"
#include "lc_text.h"

#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *TAG = "lc_store";
static const char *NS_CFG = "lc_cfg";
static const char *NS_DATA = "lc_data";
static bool s_ready;

esp_err_t lc_store_init(void)
{
    if (s_ready) return ESP_OK;
    esp_err_t err = nvs_flash_init();
    if (err != ESP_OK) {
        // Never erase: the partition may hold the user's Wi-Fi and settings.
        ESP_LOGE(TAG, "NVS init failed: %s (not erased)", esp_err_to_name(err));
        return err;
    }
    s_ready = true;
    return ESP_OK;
}

static uint8_t get_u8(nvs_handle_t h, const char *key, uint8_t fallback, uint8_t limit)
{
    uint8_t value = fallback;
    if (nvs_get_u8(h, key, &value) != ESP_OK || value >= limit) value = fallback;
    return value;
}

void lc_store_load_prefs(lc_prefs_t *prefs)
{
    prefs->lang = LC_LANG_EN;
    prefs->tz = LC_DEFAULT_TZ;
    prefs->brightness = LC_DEFAULT_BRIGHTNESS;
    prefs->sleep = LC_DEFAULT_SLEEP;
    prefs->layout = LC_DEFAULT_LAYOUT;
    prefs->sound = LC_DEFAULT_SOUND;
    nvs_handle_t h;
    if (!s_ready || nvs_open(NS_CFG, NVS_READONLY, &h) != ESP_OK) return;
    prefs->lang = get_u8(h, "lang", prefs->lang, LC_LANG_COUNT);
    prefs->tz = get_u8(h, "tz", prefs->tz, LC_TZ_COUNT);
    prefs->brightness = get_u8(h, "bright", prefs->brightness, LC_BRIGHTNESS_COUNT);
    prefs->sleep = get_u8(h, "sleep", prefs->sleep, LC_SLEEP_COUNT);
    prefs->layout = get_u8(h, "layout", prefs->layout, LC_LAYOUT_COUNT);
    prefs->sound = get_u8(h, "sound", prefs->sound, LC_SOUND_COUNT);
    nvs_close(h);
}

void lc_store_save_prefs(const lc_prefs_t *prefs)
{
    nvs_handle_t h;
    if (!s_ready || nvs_open(NS_CFG, NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_u8(h, "lang", prefs->lang);
    nvs_set_u8(h, "tz", prefs->tz);
    nvs_set_u8(h, "bright", prefs->brightness);
    nvs_set_u8(h, "sleep", prefs->sleep);
    nvs_set_u8(h, "layout", prefs->layout);
    nvs_set_u8(h, "sound", prefs->sound);
    if (nvs_commit(h) != ESP_OK) ESP_LOGW(TAG, "prefs commit failed");
    nvs_close(h);
}

bool lc_store_load_i64(const char *key, int64_t *value)
{
    nvs_handle_t h;
    if (!s_ready || nvs_open(NS_CFG, NVS_READONLY, &h) != ESP_OK) return false;
    bool ok = nvs_get_i64(h, key, value) == ESP_OK;
    nvs_close(h);
    return ok;
}

void lc_store_save_i64(const char *key, int64_t value)
{
    nvs_handle_t h;
    if (!s_ready || nvs_open(NS_CFG, NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_i64(h, key, value) == ESP_OK) nvs_commit(h);
    nvs_close(h);
}

static void year_key(int year, char *key, size_t size)
{
    snprintf(key, size, "y%d", year);
}

int lc_store_list_years(int *years, int max)
{
    int n = 0;
    if (!s_ready) return 0;
    nvs_iterator_t it = NULL;
    esp_err_t err = nvs_entry_find(NVS_DEFAULT_PART_NAME, NS_DATA, NVS_TYPE_BLOB, &it);
    while (err == ESP_OK && n < max) {
        nvs_entry_info_t info;
        nvs_entry_info(it, &info);
        if (info.key[0] == 'y') years[n++] = atoi(info.key + 1);
        err = nvs_entry_next(&it);
    }
    nvs_release_iterator(it);
    return n;
}

esp_err_t lc_store_save_year(int year, const uint8_t *data, size_t size)
{
    nvs_handle_t h;
    if (!s_ready) return ESP_ERR_INVALID_STATE;
    esp_err_t err = nvs_open(NS_DATA, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;

    int years[8];
    int count = lc_store_list_years(years, 8);
    bool present = false;
    for (int i = 0; i < count; i++) present |= years[i] == year;
    if (!present && count >= LC_ALMANAC_CACHE_YEARS) {
        int oldest = 0;
        for (int i = 1; i < count; i++) {
            if (years[i] < years[oldest]) oldest = i;
        }
        char key[8];
        year_key(years[oldest], key, sizeof(key));
        nvs_erase_key(h, key);
    }
    char key[8];
    year_key(year, key, sizeof(key));
    err = nvs_set_blob(h, key, data, size);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err;
}

uint8_t *lc_store_load_year(int year, size_t *size)
{
    nvs_handle_t h;
    if (!s_ready || nvs_open(NS_DATA, NVS_READONLY, &h) != ESP_OK) return NULL;
    char key[8];
    year_key(year, key, sizeof(key));
    size_t len = 0;
    uint8_t *buf = NULL;
    if (nvs_get_blob(h, key, NULL, &len) == ESP_OK && len > 0) {
        buf = malloc(len);
        if (buf && nvs_get_blob(h, key, buf, &len) != ESP_OK) {
            free(buf);
            buf = NULL;
        }
    }
    nvs_close(h);
    *size = len;
    return buf;
}
