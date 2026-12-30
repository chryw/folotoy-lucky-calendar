#pragma once

#include <stdbool.h>
#include <stdint.h>

#define LC_BATTERY_REFRESH_US (30LL * 1000 * 1000)
#define LC_BATTERY_RETRY_US (5LL * 1000 * 1000)

typedef struct {
    int percent;  // Last usable reading; -1 hides the indicator.
    int64_t next_at;
} lc_battery_t;

// Returns true when the indicator should be redrawn. A rejected reading keeps
// the previous good percentage and retries sooner.
static inline bool lc_battery_sample(lc_battery_t *battery, int reading, int64_t now)
{
    bool valid = reading >= 0 && reading <= 100;
    battery->next_at = now + (valid ? LC_BATTERY_REFRESH_US : LC_BATTERY_RETRY_US);
    if (!valid || reading == battery->percent) return false;
    battery->percent = reading;
    return true;
}
