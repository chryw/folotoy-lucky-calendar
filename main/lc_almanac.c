#include "lc_almanac.h"

#include <string.h>

static uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

uint32_t lc_crc32(const uint8_t *data, size_t len)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

static void decode_record(const uint8_t *p, lc_day_t *out)
{
    out->lunar_month = p[0] & 0x7F;
    out->leap_month = (p[0] & 0x80) != 0;
    out->lunar_day = p[1];
    out->festival = p[2];
    out->flags = p[3];
    out->yi = rd32(p + 4);
    out->ji = rd32(p + 8);
}

lc_almanac_err_t lc_almanac_parse(const uint8_t *data, size_t size, lc_year_t *out)
{
    if (!data || size < LC_ALMANAC_HEADER_SIZE + 4) return LC_ALMANAC_ERR_SIZE;
    if (memcmp(data, "LKCL", 4) != 0) return LC_ALMANAC_ERR_MAGIC;
    if (data[4] != LC_ALMANAC_FORMAT_VERSION || data[5] != LC_ALMANAC_RECORD_SIZE) {
        return LC_ALMANAC_ERR_VERSION;
    }
    uint16_t year = rd16(data + 8);
    uint16_t days = rd16(data + 10);
    if (year < 1900 || year > 2199 || days != lc_days_in_year(year)) return LC_ALMANAC_ERR_YEAR;
    size_t expected = LC_ALMANAC_HEADER_SIZE + (size_t)days * LC_ALMANAC_RECORD_SIZE + 4;
    if (size != expected) return LC_ALMANAC_ERR_SIZE;
    if (lc_crc32(data, size - 4) != rd32(data + size - 4)) return LC_ALMANAC_ERR_CRC;

    const uint32_t valid_mask = (1u << LC_CAT_COUNT) - 1u;
    for (uint16_t i = 0; i < days; i++) {
        lc_day_t day;
        decode_record(data + LC_ALMANAC_HEADER_SIZE + (size_t)i * LC_ALMANAC_RECORD_SIZE, &day);
        if (day.lunar_month < 1 || day.lunar_month > 12 || day.lunar_day < 1 ||
            day.lunar_day > 30 || day.festival >= LC_FEST_COUNT ||
            (day.yi & ~valid_mask) || (day.ji & ~valid_mask)) {
            return LC_ALMANAC_ERR_RECORD;
        }
    }
    if (out) {
        out->data = data;
        out->size = size;
        out->year = year;
        out->days = days;
        out->revision = rd32(data + 12);
    }
    return LC_ALMANAC_OK;
}

bool lc_year_day(const lc_year_t *year, int day_index, lc_day_t *out)
{
    if (!year || day_index < 0 || day_index >= year->days) return false;
    decode_record(year->data + LC_ALMANAC_HEADER_SIZE + (size_t)day_index * LC_ALMANAC_RECORD_SIZE,
                  out);
    return true;
}

void lc_almanac_init(lc_almanac_t *almanac)
{
    memset(almanac, 0, sizeof(*almanac));
}

bool lc_almanac_add_bundled(lc_almanac_t *almanac, const lc_year_t *year)
{
    if (almanac->count != almanac->bundled_count ||
        almanac->bundled_count >= LC_ALMANAC_BUNDLED_YEARS ||
        lc_almanac_find_year(almanac, year->year)) return false;
    almanac->years[almanac->count++] = *year;
    almanac->bundled_count++;
    return true;
}

const uint8_t *lc_almanac_install(lc_almanac_t *almanac, const lc_year_t *year)
{
    const lc_year_t *existing = lc_almanac_find_year(almanac, year->year);
    if (existing && existing->revision >= year->revision) return year->data;
    for (int i = almanac->bundled_count; i < almanac->count; i++) {
        if (almanac->years[i].year != year->year) continue;
        const uint8_t *old = almanac->years[i].data;
        almanac->years[i] = *year;
        return old;
    }
    if (almanac->count - almanac->bundled_count < LC_ALMANAC_CACHE_YEARS) {
        almanac->years[almanac->count++] = *year;
        return NULL;
    }
    int oldest = almanac->bundled_count;
    for (int i = oldest + 1; i < almanac->count; i++) {
        if (almanac->years[i].year < almanac->years[oldest].year) oldest = i;
    }
    if (almanac->years[oldest].year > year->year) return year->data;
    const uint8_t *old = almanac->years[oldest].data;
    almanac->years[oldest] = *year;
    return old;
}

const lc_year_t *lc_almanac_find_year(const lc_almanac_t *almanac, int year)
{
    for (int i = almanac->count - 1; i >= 0; i--) {
        if (almanac->years[i].year == year) return &almanac->years[i];
    }
    return NULL;
}

bool lc_almanac_lookup(const lc_almanac_t *almanac, lc_date_t date, lc_day_t *out)
{
    if (!lc_date_valid(date)) return false;
    return lc_year_day(lc_almanac_find_year(almanac, date.year), lc_day_of_year(date), out);
}

bool lc_almanac_next_haircut(const lc_almanac_t *almanac, lc_date_t from, int max_days,
                             lc_date_t *out)
{
    for (int i = 0; i < max_days; i++) {
        lc_date_t date = lc_date_add(from, i);
        lc_day_t day;
        if (!lc_almanac_lookup(almanac, date, &day)) continue;
        if (day.flags & LC_DAY_FLAG_HAIRCUT) {
            *out = date;
            return true;
        }
    }
    return false;
}

bool lc_almanac_haircut_month(const lc_almanac_t *almanac, int year, int month,
                              uint32_t *days_mask)
{
    *days_mask = 0;
    const lc_year_t *data = lc_almanac_find_year(almanac, year);
    if (!data || month < 1 || month > 12) return false;
    lc_date_t first = { (int16_t)year, (int8_t)month, 1 };
    int start = lc_day_of_year(first);
    int count = lc_days_in_month(year, month);
    for (int d = 0; d < count; d++) {
        lc_day_t day;
        if (lc_year_day(data, start + d, &day) && (day.flags & LC_DAY_FLAG_HAIRCUT)) {
            *days_mask |= 1u << d;
        }
    }
    return true;
}

int lc_categories_list(uint32_t mask, uint8_t *out, int max)
{
    int n = 0;
    for (int i = 0; i < LC_CAT_COUNT && n < max; i++) {
        if (mask & (1u << i)) out[n++] = (uint8_t)i;
    }
    return n;
}

int lc_categories_count(uint32_t mask)
{
    int n = 0;
    for (int i = 0; i < LC_CAT_COUNT; i++) {
        if (mask & (1u << i)) n++;
    }
    return n;
}
