// main/lc_almanac.h — yearly almanac data: parsing, validation and lookup.
// Pure C, covered by host tests. The file format is written by
// tools/gen_almanac.py; keep the enums below in the same order as that script.
#pragma once

#include "lc_calendar.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define LC_ALMANAC_HEADER_SIZE 16
#define LC_ALMANAC_RECORD_SIZE 12
#define LC_ALMANAC_FORMAT_VERSION 1
#define LC_ALMANAC_BUNDLED_YEARS 9
#define LC_ALMANAC_CACHE_YEARS 2
#define LC_ALMANAC_MAX_FILE_SIZE (LC_ALMANAC_HEADER_SIZE + 366 * LC_ALMANAC_RECORD_SIZE + 4)

typedef enum {
    LC_CAT_WEDDING = 0,
    LC_CAT_PRAYER,
    LC_CAT_TRAVEL,
    LC_CAT_MOVE,
    LC_CAT_GROUND,
    LC_CAT_BUILD,
    LC_CAT_BUSINESS,
    LC_CAT_TRADE,
    LC_CAT_BED,
    LC_CAT_FUNERAL,
    LC_CAT_MEDICAL,
    LC_CAT_HAIRCUT,
    LC_CAT_FARMING,
    LC_CAT_FRIENDS,
    LC_CAT_STUDY,
    LC_CAT_LAWSUIT,
    LC_CAT_CHORES,
    LC_CAT_COUNT,
} lc_category_t;

typedef enum {
    LC_FEST_NONE = 0,
    LC_FEST_SPRING,
    LC_FEST_LANTERN,
    LC_FEST_DRAGON_HEAD,
    LC_FEST_DRAGON_BOAT,
    LC_FEST_QIXI,
    LC_FEST_GHOST,
    LC_FEST_MID_AUTUMN,
    LC_FEST_DOUBLE_NINTH,
    LC_FEST_LABA,
    LC_FEST_LITTLE_NEW_YEAR,
    LC_FEST_NEW_YEARS_EVE,
    LC_FEST_QINGMING,
    LC_FEST_WINTER_SOLSTICE,
    LC_FEST_NEW_YEAR,
    LC_FEST_VALENTINE,
    LC_FEST_LABOUR,
    LC_FEST_MOTHER,
    LC_FEST_CHILDREN,
    LC_FEST_FATHER,
    LC_FEST_NATIONAL,
    LC_FEST_HALLOWEEN,
    LC_FEST_THANKSGIVING,
    LC_FEST_CHRISTMAS_EVE,
    LC_FEST_CHRISTMAS,
    LC_FEST_COUNT,
} lc_festival_t;

#define LC_DAY_FLAG_HAIRCUT 0x01u
#define LC_DAY_FLAG_JI_ALL  0x02u

typedef struct {
    uint8_t lunar_month;  // 1..12
    bool leap_month;
    uint8_t lunar_day;    // 1..30
    uint8_t festival;     // lc_festival_t
    uint8_t flags;
    uint32_t yi;          // bit per lc_category_t
    uint32_t ji;
} lc_day_t;

typedef enum {
    LC_ALMANAC_OK = 0,
    LC_ALMANAC_ERR_SIZE,
    LC_ALMANAC_ERR_MAGIC,
    LC_ALMANAC_ERR_VERSION,
    LC_ALMANAC_ERR_YEAR,
    LC_ALMANAC_ERR_CRC,
    LC_ALMANAC_ERR_RECORD,
} lc_almanac_err_t;

typedef struct {
    const uint8_t *data;  // whole file; must outlive this descriptor
    size_t size;
    uint16_t year;
    uint16_t days;
    uint32_t revision;
} lc_year_t;

typedef struct {
    lc_year_t years[LC_ALMANAC_BUNDLED_YEARS + LC_ALMANAC_CACHE_YEARS];
    int count;
    int bundled_count;
} lc_almanac_t;

uint32_t lc_crc32(const uint8_t *data, size_t len);

// Validates the whole file, including every record.
lc_almanac_err_t lc_almanac_parse(const uint8_t *data, size_t size, lc_year_t *out);
bool lc_year_day(const lc_year_t *year, int day_index, lc_day_t *out);

void lc_almanac_init(lc_almanac_t *almanac);
// Registers validated built-in data before installing any downloads.
bool lc_almanac_add_bundled(lc_almanac_t *almanac, const lc_year_t *year);
// A download can override but never evict bundled data. Returns an evicted
// download (caller frees it), NULL, or year->data if the download was rejected.
const uint8_t *lc_almanac_install(lc_almanac_t *almanac, const lc_year_t *year);
const lc_year_t *lc_almanac_find_year(const lc_almanac_t *almanac, int year);
bool lc_almanac_lookup(const lc_almanac_t *almanac, lc_date_t date, lc_day_t *out);
// Searches forward from `from` (inclusive) for a haircut day within max_days.
bool lc_almanac_next_haircut(const lc_almanac_t *almanac, lc_date_t from, int max_days,
                             lc_date_t *out);
// Bit (day - 1) set for every haircut day of the month; false if no data.
bool lc_almanac_haircut_month(const lc_almanac_t *almanac, int year, int month,
                              uint32_t *days_mask);

// Writes the categories of `mask` in display order. Returns the count.
int lc_categories_list(uint32_t mask, uint8_t *out, int max);
int lc_categories_count(uint32_t mask);
