// main/lc_calendar.h — Gregorian date math. Pure C, covered by host tests.
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int16_t year;
    int8_t month;  // 1..12
    int8_t day;    // 1..31
} lc_date_t;

bool lc_is_leap_year(int year);
int lc_days_in_month(int year, int month);
int lc_days_in_year(int year);
bool lc_date_valid(lc_date_t date);
bool lc_date_equal(lc_date_t a, lc_date_t b);

// Days since 1970-01-01 (negative before). Valid for years 1..9999.
int32_t lc_date_to_days(lc_date_t date);
lc_date_t lc_date_from_days(int32_t days);
lc_date_t lc_date_add(lc_date_t date, int32_t days);
// b - a in days.
int32_t lc_date_diff(lc_date_t a, lc_date_t b);

// 0 = Sunday .. 6 = Saturday.
int lc_weekday(lc_date_t date);
// Nationwide US federal holidays since 2000, including Friday/Monday observance.
bool lc_is_us_federal_holiday(lc_date_t date);
// 0-based day index inside its year.
int lc_day_of_year(lc_date_t date);

// Month grid with Sunday as the first column.
int lc_month_first_column(int year, int month);
int lc_month_rows(int year, int month);

// Moves (year, month) by delta months.
void lc_month_add(int *year, int *month, int delta);
