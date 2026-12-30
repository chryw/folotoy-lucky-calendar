#include "lc_calendar.h"

bool lc_is_leap_year(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

int lc_days_in_month(int year, int month)
{
    static const int8_t DAYS[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (month < 1 || month > 12) return 0;
    if (month == 2 && lc_is_leap_year(year)) return 29;
    return DAYS[month - 1];
}

int lc_days_in_year(int year)
{
    return lc_is_leap_year(year) ? 366 : 365;
}

bool lc_date_valid(lc_date_t date)
{
    return date.year >= 1 && date.year <= 9999 && date.month >= 1 && date.month <= 12 &&
           date.day >= 1 && date.day <= lc_days_in_month(date.year, date.month);
}

bool lc_date_equal(lc_date_t a, lc_date_t b)
{
    return a.year == b.year && a.month == b.month && a.day == b.day;
}

// Howard Hinnant's days_from_civil / civil_from_days.
int32_t lc_date_to_days(lc_date_t date)
{
    int32_t y = date.year - (date.month <= 2 ? 1 : 0);
    int32_t era = (y >= 0 ? y : y - 399) / 400;
    int32_t yoe = y - era * 400;
    int32_t m = date.month;
    int32_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + date.day - 1;
    int32_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

lc_date_t lc_date_from_days(int32_t days)
{
    days += 719468;
    int32_t era = (days >= 0 ? days : days - 146096) / 146097;
    int32_t doe = days - era * 146097;
    int32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int32_t y = yoe + era * 400;
    int32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int32_t mp = (5 * doy + 2) / 153;
    int32_t d = doy - (153 * mp + 2) / 5 + 1;
    int32_t m = mp + (mp < 10 ? 3 : -9);
    lc_date_t out = { (int16_t)(y + (m <= 2 ? 1 : 0)), (int8_t)m, (int8_t)d };
    return out;
}

lc_date_t lc_date_add(lc_date_t date, int32_t days)
{
    return lc_date_from_days(lc_date_to_days(date) + days);
}

int32_t lc_date_diff(lc_date_t a, lc_date_t b)
{
    return lc_date_to_days(b) - lc_date_to_days(a);
}

int lc_weekday(lc_date_t date)
{
    int32_t days = lc_date_to_days(date);
    // 1970-01-01 was a Thursday.
    int32_t w = (days + 4) % 7;
    return (int)(w < 0 ? w + 7 : w);
}

static bool fixed_us_holiday(lc_date_t date)
{
    switch (date.month) {
    case 1: return date.day == 1;
    case 6: return date.day == 19 && date.year >= 2021;
    case 7: return date.day == 4;
    case 11: return date.day == 11;
    case 12: return date.day == 25;
    default: return false;
    }
}

bool lc_is_us_federal_holiday(lc_date_t date)
{
    if (date.year < 2000) return false;
    if (fixed_us_holiday(date)) return true;

    int weekday = lc_weekday(date);
    // Fixed holidays falling on a weekend are also observed on Friday or Monday.
    if (weekday == 5 && fixed_us_holiday(lc_date_add(date, 1))) return true;
    if (weekday == 1 && fixed_us_holiday(lc_date_add(date, -1))) return true;

    int day = date.day;
    if (weekday == 1) {
        switch (date.month) {
        case 1:
        case 2: return day >= 15 && day <= 21;
        case 5: return day >= 25;
        case 9: return day <= 7;
        case 10: return day >= 8 && day <= 14;
        }
    }
    return weekday == 4 && date.month == 11 && day >= 22 && day <= 28;
}

int lc_day_of_year(lc_date_t date)
{
    lc_date_t first = { date.year, 1, 1 };
    return (int)lc_date_diff(first, date);
}

int lc_month_first_column(int year, int month)
{
    lc_date_t first = { (int16_t)year, (int8_t)month, 1 };
    return lc_weekday(first);
}

int lc_month_rows(int year, int month)
{
    int cells = lc_month_first_column(year, month) + lc_days_in_month(year, month);
    return (cells + 6) / 7;
}

void lc_month_add(int *year, int *month, int delta)
{
    int index = *year * 12 + (*month - 1) + delta;
    *year = index / 12;
    *month = index % 12 + 1;
}
