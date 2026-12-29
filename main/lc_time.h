// main/lc_time.h — local wall-clock time from the system clock and a POSIX TZ.
// The RTC keeps time across deep sleep; after a power loss the last saved time
// is restored and flagged as approximate until Wi-Fi sync or manual setting.
#pragma once

#include "lc_calendar.h"

#include <stdbool.h>
#include <stdint.h>

void lc_time_set_tz(int tz);
// Returns false while the clock has never been set.
bool lc_time_now(lc_date_t *date, int *hour, int *minute);
void lc_time_set_local(lc_date_t date, int hour, int minute);
// Restores the saved epoch after a cold boot. Returns true if restored.
bool lc_time_restore(void);
void lc_time_save(void);
