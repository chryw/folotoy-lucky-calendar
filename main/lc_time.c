#include "lc_time.h"

#include "lc_options.h"
#include "lc_store.h"

#include <stdlib.h>
#include <sys/time.h>
#include <time.h>

// Any time before this means the clock was never set.
#define LC_MIN_VALID_EPOCH 1767225600LL  // 2026-01-01 00:00 UTC

void lc_time_set_tz(int tz)
{
    if (tz < 0 || tz >= LC_TZ_COUNT) tz = LC_DEFAULT_TZ;
    setenv("TZ", LC_TZ_POSIX[tz], 1);
    tzset();
}

bool lc_time_now(lc_date_t *date, int *hour, int *minute)
{
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    date->year = (int16_t)(tm.tm_year + 1900);
    date->month = (int8_t)(tm.tm_mon + 1);
    date->day = (int8_t)tm.tm_mday;
    if (hour) *hour = tm.tm_hour;
    if (minute) *minute = tm.tm_min;
    return (int64_t)now >= LC_MIN_VALID_EPOCH;
}

void lc_time_set_local(lc_date_t date, int hour, int minute)
{
    struct tm tm = {
        .tm_year = date.year - 1900,
        .tm_mon = date.month - 1,
        .tm_mday = date.day,
        .tm_hour = hour,
        .tm_min = minute,
        .tm_isdst = -1,
    };
    struct timeval tv = { .tv_sec = mktime(&tm), .tv_usec = 0 };
    settimeofday(&tv, NULL);
    lc_time_save();
}

bool lc_time_restore(void)
{
    if ((int64_t)time(NULL) >= LC_MIN_VALID_EPOCH) return false;
    int64_t saved;
    if (!lc_store_load_i64("epoch", &saved) || saved < LC_MIN_VALID_EPOCH) return false;
    struct timeval tv = { .tv_sec = (time_t)saved, .tv_usec = 0 };
    settimeofday(&tv, NULL);
    return true;
}

void lc_time_save(void)
{
    int64_t now = (int64_t)time(NULL);
    if (now >= LC_MIN_VALID_EPOCH) lc_store_save_i64("epoch", now);
}
