// main/lc_options.h — user-selectable option tables. Pure C.
#pragma once

#include <stdint.h>

typedef enum {
    LC_TZ_PACIFIC = 0,
    LC_TZ_MOUNTAIN,
    LC_TZ_CENTRAL,
    LC_TZ_EASTERN,
    LC_TZ_ALASKA,
    LC_TZ_HAWAII,
    LC_TZ_UTC,
    LC_TZ_LONDON,
    LC_TZ_CENTRAL_EUROPE,
    LC_TZ_BEIJING,
    LC_TZ_TAIPEI,
    LC_TZ_TOKYO,
    LC_TZ_SYDNEY,
    LC_TZ_COUNT,
} lc_tz_t;

#define LC_BRIGHTNESS_COUNT 4
#define LC_SLEEP_COUNT 5
#define LC_SLEEP_ALWAYS_ON 0
#define LC_SOUND_COUNT 3  // off, low, high

// Day page designs: a large date or a large clock.
typedef enum {
    LC_LAYOUT_DATE = 0,
    LC_LAYOUT_CLOCK,
    LC_LAYOUT_COUNT,
} lc_layout_t;

// POSIX TZ strings with daylight-saving rules.
extern const char *const LC_TZ_POSIX[LC_TZ_COUNT];
extern const uint8_t LC_BRIGHTNESS_LEVELS[LC_BRIGHTNESS_COUNT];
// Seconds of inactivity before deep sleep; LC_SLEEP_ALWAYS_ON disables it.
extern const uint16_t LC_SLEEP_SECONDS[LC_SLEEP_COUNT];
// Codec output volume per sound level; 0 is silent.
extern const uint8_t LC_SOUND_VOLUME[LC_SOUND_COUNT];

#define LC_DEFAULT_TZ LC_TZ_PACIFIC
#define LC_DEFAULT_BRIGHTNESS 2
#define LC_DEFAULT_SLEEP 2
#define LC_DEFAULT_LAYOUT LC_LAYOUT_DATE
#define LC_DEFAULT_SOUND 1
#define LC_DIM_SECONDS 45
