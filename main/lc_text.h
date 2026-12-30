// main/lc_text.h — localized UI text. Each language lives in its own
// lc_text_<lang>.c file; tools/gen_fonts.py builds that language's glyph subset
// from the file, so keep every displayed non-ASCII string in these tables.
#pragma once

#include "lc_almanac.h"
#include "lc_options.h"

typedef enum {
    LC_LANG_EN = 0,
    LC_LANG_ZH_HANS,
    LC_LANG_ZH_HANT,
    LC_LANG_COUNT,
} lc_lang_t;

typedef enum {
    // Page names (status bar)
    LC_STR_PAGE_MONTH = 0,
    LC_STR_PAGE_DAY,
    LC_STR_PAGE_ALMANAC,
    // Home
    LC_STR_TODAY,
    LC_STR_DATE_NOT_SET,
    LC_STR_GREG_LINE_FMT,      // EN: %s month, %d year, %s weekday; CJK: %d year, %d month, %s weekday
    LC_STR_FULL_DATE_FMT,      // EN: %s weekday, %s month, %d day, %d year; CJK: %d year, %d month, %d day, %s weekday
    LC_STR_LUNAR_FMT,          // EN only: %d month, %d day
    LC_STR_LUNAR_LEAP_FMT,     // EN only
    LC_STR_LUNAR_SHORT_FMT,    // EN only
    LC_STR_LUNAR_SHORT_LEAP_FMT,
    LC_STR_LEAP_PREFIX,        // CJK only
    LC_STR_NO_DATA_FMT,        // %d year
    LC_STR_NO_DATA_HINT,
    // Detail pages
    LC_STR_DETAIL_STATUS_FMT,  // EN: %s month, %d day, %s lunar; CJK: %d month, %d day, %s lunar
    LC_STR_YI_TITLE,
    LC_STR_JI_TITLE,
    LC_STR_NOTHING_LISTED,
    LC_STR_JI_ALL,
    // Footer hints
    LC_STR_HINT_BACK,
    LC_STR_HINT_SELECT,
    LC_STR_HINT_NEXT,
    LC_STR_HINT_SAVE,
    LC_STR_HINT_CANCEL,
    LC_STR_HINT_STOP,
    // Haircut
    LC_STR_HAIRCUT_TITLE,
    LC_STR_HAIRCUT_DAY,
    LC_STR_MONTH_COUNT_FMT,    // %d
    LC_STR_MONTH_TITLE_FMT,    // EN: %s month, %d year; CJK: %d year, %d month
    LC_STR_NEXT_GOOD_FMT,      // EN: %s month, %d day, %s weekday; CJK: %d month, %d day, %s weekday
    LC_STR_NEXT_NONE,
    LC_STR_MONTH_NO_DATA,
    // Menu
    LC_STR_MENU_TITLE,
    LC_STR_MENU_TODAY,
    LC_STR_MENU_HAIRCUT,
    LC_STR_MENU_SETTINGS,
    // Fortune: cookie (EN) / 抽签 (CJK)
    LC_STR_FORTUNE_TITLE,      // page name and menu row
    LC_STR_FORTUNE_PROMPT,
    LC_STR_FORTUNE_DRAWING,
    LC_STR_FORTUNE_NO_FMT,     // CJK only: %d stick number
    LC_STR_FORTUNE_TOP,        // CJK only: grades
    LC_STR_FORTUNE_GOOD,
    LC_STR_FORTUNE_FAIR,
    LC_STR_FORTUNE_NOTE,       // EN: lucky numbers label; CJK: 解签 label
    LC_STR_HINT_DRAW,
    LC_STR_HINT_AGAIN,
    LC_STR_LANTERN,
    LC_STR_LANTERN_LISTEN,
    LC_STR_LANTERN_USE_OK,
    LC_STR_LANTERN_SEND,
    LC_STR_LANTERN_STEP,
    LC_STR_SEAL_DONE,
    LC_STR_SEAL_KEEP,
    // Settings
    LC_STR_SET_LANGUAGE,
    LC_STR_SET_LAYOUT,
    LC_STR_LAYOUT_DATE,
    LC_STR_LAYOUT_CLOCK,
    LC_STR_SET_DATE,
    LC_STR_SET_TZ,
    LC_STR_SET_WIFI,
    LC_STR_SET_UPDATE,
    LC_STR_SET_BRIGHTNESS,
    LC_STR_SET_SLEEP,
    LC_STR_SET_SOUND,
    LC_STR_SOUND_OFF,
    LC_STR_SOUND_LOW,
    LC_STR_SOUND_HIGH,
    LC_STR_SLEEP_MIN_FMT,
    LC_STR_ALWAYS_ON,
    LC_STR_UPD_CHECKING,
    LC_STR_UPD_UPDATED,
    LC_STR_UPD_LATEST,
    LC_STR_UPD_NO_WIFI,
    LC_STR_UPD_FAILED,
    LC_STR_UPD_NONE,
    // Wi-Fi
    LC_STR_WIFI_NOT_SET,
    LC_STR_WIFI_SAVED,
    LC_STR_WIFI_CONNECTING,
    LC_STR_WIFI_CONNECTED,
    LC_STR_WIFI_FAILED,
    LC_STR_WIFI_SYNC,
    LC_STR_WIFI_SETUP,
    LC_STR_WIFI_FORGET,
    LC_STR_WIFI_HIDDEN_NAME,
    LC_STR_SYNCING,
    LC_STR_SYNC_OK,
    LC_STR_SYNC_FAILED,
    LC_STR_FORGOTTEN,
    // Bluetooth provisioning
    LC_STR_PROV_TITLE,
    LC_STR_PROV_STEP1,
    LC_STR_PROV_MINI_NAME,
    LC_STR_PROV_STEP2,
    LC_STR_PROV_STEP3,
    LC_STR_PROV_STARTING,
    LC_STR_PROV_WAITING,
    LC_STR_PROV_PHONE,
    LC_STR_PROV_DONE,
    LC_STR_PROV_FAILED,
    // Date editor
    LC_STR_DATE_TITLE,
    // How to use
    LC_STR_SET_HELP,
    LC_STR_HELP_DOUBLE,
    LC_STR_HELP_HOLD,
    LC_STR_HELP_CALENDAR,
    LC_STR_HELP_SHORTCUTS,
    LC_STR_HELP_DETAILS,
    LC_STR_HELP_DAY,
    LC_STR_HELP_MONTH,
    LC_STR_HELP_OPEN,
    LC_STR_HELP_BACK,
    LC_STR_HELP_TODAY,
    LC_STR_HELP_HAIRCUT,
    LC_STR_HELP_FORTUNE,
    LC_STR_HELP_PAGES,
    LC_STR_COUNT,
} lc_str_t;

typedef struct {
    const char *str[LC_STR_COUNT];
    const char *category[LC_CAT_COUNT];
    const char *festival[LC_FEST_COUNT];
    const char *weekday[7];         // Sunday first
    const char *weekday_abbr[7];
    const char *weekday_initial[7]; // month grid header
    const char *month_abbr[12];     // EN only
    const char *month_long[12];     // EN only
    const char *lunar_month[12];    // CJK only
    const char *lunar_day[30];      // CJK only
    const char *timezone[LC_TZ_COUNT];
    const char *language[LC_LANG_COUNT];
} lc_text_t;

extern const lc_text_t LC_TEXT_EN;
extern const lc_text_t LC_TEXT_ZH_HANS;
extern const lc_text_t LC_TEXT_ZH_HANT;

const lc_text_t *lc_text(lc_lang_t lang);
static inline bool lc_lang_is_cjk(lc_lang_t lang) { return lang != LC_LANG_EN; }
