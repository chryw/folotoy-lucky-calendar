// main/lc_store.h — NVS persistence: preferences, last known time, and
// downloaded almanac years. NVS is initialised without ever erasing user data.
#pragma once

#include "esp_err.h"
#include "lc_almanac.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t lang;
    uint8_t tz;
    uint8_t brightness;
    uint8_t sleep;
    uint8_t layout;  // lc_layout_t
    uint8_t sound;   // index into LC_SOUND_VOLUME
} lc_prefs_t;

esp_err_t lc_store_init(void);
void lc_store_load_prefs(lc_prefs_t *prefs);
void lc_store_save_prefs(const lc_prefs_t *prefs);

bool lc_store_load_i64(const char *key, int64_t *value);
void lc_store_save_i64(const char *key, int64_t value);

// Keeps at most LC_ALMANAC_CACHE_YEARS downloaded years, dropping the oldest.
esp_err_t lc_store_save_year(int year, const uint8_t *data, size_t size);
// Returns a malloc()ed copy or NULL.
uint8_t *lc_store_load_year(int year, size_t *size);
int lc_store_list_years(int *years, int max);
