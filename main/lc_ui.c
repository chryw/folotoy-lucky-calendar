// main/lc_ui.c — Lucky Calendar screens: paper background, ink text and a
// vermilion accent, laid out on a 24 px margin grid for the 240 x 320 panel.
//   status bar y 12-32 | header y 44-88 | content y 100-268 | footer y 272-304
#include "lc_ui.h"

#include "lc_fonts.h"
#include "lc_format.h"
#include "lc_options.h"

#include <stdio.h>
#include <string.h>

#define SCREEN_W 240
#define MARGIN 24
#define CONTENT_W (SCREEN_W - 2 * MARGIN)

#define C_PAPER     0xF6F1E8
#define C_INK       0x1E1B18
#define C_SECOND    0x5C544D
#define C_TERT      0x8C837A
#define C_LINE      0xE0D6C7
#define C_VERMILION 0xB23A2E
#define C_SEAL_INK  0x2B2724
#define C_FEST_BG   0xF1E2DA
#define C_KEY       0xA89C8E
#define C_TRACK     0xE7DED1
#define C_WHITE     0xFFFFFF
#define C_NONE      0xFFFFFFFFu

#define DETAIL_TOP 100
#define DETAIL_H 168
#define CJK_ROW_H 24
#define CJK_COL_GAP 12
#define EN_ROW_H 28
#define LIST_ROW_H 32

static lv_obj_t *s_scr;
static const lc_fonts_t *F;
static const lc_text_t *T;
static lc_lang_t L;

static lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h, uint32_t bg, int radius)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    if (bg != C_NONE) {
        lv_obj_set_style_bg_color(o, lv_color_hex(bg), 0);
        lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    }
    lv_obj_set_style_radius(o, radius, 0);
    return o;
}

// A row container whose children are laid out left to right and centered.
static lv_obj_t *flex_row(lv_obj_t *parent, int gap)
{
    lv_obj_t *o = box(parent, 0, 0, LV_SIZE_CONTENT, LV_SIZE_CONTENT, C_NONE, 0);
    lv_obj_set_flex_flow(o, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(o, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(o, gap, 0);
    return o;
}

static lv_obj_t *label(lv_obj_t *parent, const lv_font_t *font, uint32_t color, const char *s)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_label_set_text(l, s);
    return l;
}

// Single-line text vertically centered in the box (top, h) the way CSS centers
// a line box; w > 0 fixes the width and ends overflow with an ellipsis.
static lv_obj_t *text(lv_obj_t *parent, const lv_font_t *font, uint32_t color, const char *s,
                      int x, int w, int top, int h, lv_text_align_t align)
{
    lv_obj_t *l = label(parent, font, color, s);
    int lh = lv_font_get_line_height(font);
    if (w > 0) {
        lv_obj_set_size(l, w, lh);
        lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_align(l, align, 0);
    }
    lv_obj_set_pos(l, x, top + (h - lh) / 2);
    return l;
}

static void icon(lv_obj_t *parent, const lv_font_t *font, uint32_t color, const char *glyph)
{
    label(parent, font, color, glyph);
}

// ---------------------------------------------------------------- chrome

static void status_battery(int battery)
{
    if (battery < 0) return;
    lv_obj_t *row = flex_row(s_scr, 3);
    const char *glyph = battery < 15 ? LC_ICON_BATTERY_WARN
                      : battery < 40 ? LC_ICON_BATTERY_LOW
                      : battery < 75 ? LC_ICON_BATTERY_MEDIUM
                                     : LC_ICON_BATTERY_FULL;
    icon(row, &lc_icons_18, battery < 15 ? C_VERMILION : C_SECOND, glyph);
    char pct[16];
    snprintf(pct, sizeof(pct), "%d%%", battery);
    label(row, F->caption, C_SECOND, pct);
    lv_obj_set_height(row, 20);
    lv_obj_align(row, LV_ALIGN_TOP_RIGHT, -MARGIN, 12);
}

static void status_title(const char *title)
{
    text(s_scr, F->title, C_SECOND, title, MARGIN, 140, 12, 20, LV_TEXT_ALIGN_LEFT);
}

static void status_chip(const char *s, bool filled)
{
    lv_obj_t *chip = box(s_scr, MARGIN, 13, LV_SIZE_CONTENT, 18, filled ? C_VERMILION : C_NONE, 9);
    lv_obj_set_style_pad_hor(chip, 8, 0);
    if (!filled) {
        lv_obj_set_style_border_width(chip, 1, 0);
        lv_obj_set_style_border_color(chip, lv_color_hex(0xCFC4B4), 0);
    }
    lv_obj_t *l = label(chip, F->chip, filled ? C_WHITE : C_SECOND, s);
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 0, 0);
}

typedef enum {
    KEY_NONE = 0,
    KEY_UPDOWN,
    KEY_UP,
    KEY_DOWN,
    KEY_OK,
    KEY_HOLD,
} key_hint_t;

typedef struct {
    key_hint_t key;
    lc_str_t text;      // LC_STR_COUNT = no text
    const char *glyph;  // icon shown instead of text (lc_icons_12)
} hint_t;

static void footer(const hint_t *hints, int count)
{
    box(s_scr, MARGIN, 272, CONTENT_W, 1, C_LINE, 0);
    lv_obj_t *bar = flex_row(s_scr, 10);
    lv_obj_set_size(bar, CONTENT_W, 31);
    lv_obj_set_pos(bar, MARGIN, 273);
    for (int i = 0; i < count; i++) {
        lv_obj_t *seg = flex_row(bar, 3);
        switch (hints[i].key) {
        case KEY_UPDOWN:
            icon(seg, &lc_icons_12, C_SECOND, LC_ICON_CHEVRONS_UP_DOWN);
            break;
        case KEY_UP:
            icon(seg, &lc_icons_12, C_SECOND, LC_ICON_CHEVRON_UP);
            break;
        case KEY_DOWN:
            icon(seg, &lc_icons_12, C_SECOND, LC_ICON_CHEVRON_DOWN);
            break;
        case KEY_OK:
        case KEY_HOLD: {
            lv_obj_t *cap = box(seg, 0, 0, LV_SIZE_CONTENT, 15, C_NONE, 4);
            lv_obj_set_style_border_width(cap, 1, 0);
            lv_obj_set_style_border_color(cap, lv_color_hex(C_KEY), 0);
            lv_obj_set_style_pad_hor(cap, 3, 0);
            lv_obj_t *k = label(cap, F->key, C_SECOND, hints[i].key == KEY_OK ? "OK" : "HOLD");
            lv_obj_align(k, LV_ALIGN_LEFT_MID, 0, 0);
            break;
        }
        default:
            break;
        }
        if (hints[i].glyph) icon(seg, &lc_icons_12, C_TERT, hints[i].glyph);
        else if (hints[i].text != LC_STR_COUNT) label(seg, F->caption, C_TERT, T->str[hints[i].text]);
    }
}

// ---------------------------------------------------------------- home

static void render_home(const lc_view_t *v)
{
    const lc_nav_t *nav = v->nav;
    lc_date_t date = lc_date_add(v->today, nav->day_offset);
    char buf[64];

    if (!v->time_valid) {
        status_chip(T->str[LC_STR_DATE_NOT_SET], false);
    } else {
        lc_fmt_relative(L, nav->day_offset, buf, sizeof(buf));
        status_chip(buf, nav->day_offset == 0);
    }
    status_battery(v->battery);

    snprintf(buf, sizeof(buf), "%d", date.day);
    text(s_scr, F->numeral, C_INK, buf, 0, SCREEN_W, 44, 84, LV_TEXT_ALIGN_CENTER);
    lc_fmt_greg_line(L, date, buf, sizeof(buf));
    text(s_scr, F->body, C_SECOND, buf, MARGIN, CONTENT_W, 132, 20, LV_TEXT_ALIGN_CENTER);
    box(s_scr, 72, 166, 96, 1, C_LINE, 0);

    lc_day_t day;
    bool has_data = lc_almanac_lookup(v->almanac, date, &day);
    if (has_data) {
        lc_fmt_lunar(L, &day, buf, sizeof(buf));
        text(s_scr, F->lunar, C_VERMILION, buf, MARGIN, CONTENT_W, 180, 34, LV_TEXT_ALIGN_CENTER);
        if (day.festival != LC_FEST_NONE) {
            lv_obj_t *chip = box(s_scr, 0, 226, LV_SIZE_CONTENT, 24, C_FEST_BG, 12);
            lv_obj_set_style_pad_hor(chip, 12, 0);
            lv_obj_t *l = label(chip, F->title, C_VERMILION, T->festival[day.festival]);
            lv_obj_align(l, LV_ALIGN_LEFT_MID, 0, 0);
            lv_obj_align(chip, LV_ALIGN_TOP_MID, 0, 226);
        }
    } else {
        lc_fmt_no_data(L, date.year, buf, sizeof(buf));
        text(s_scr, F->head, C_SECOND, buf, MARGIN, CONTENT_W, 180, 24, LV_TEXT_ALIGN_CENTER);
        text(s_scr, F->caption, C_TERT, T->str[LC_STR_NO_DATA_HINT], MARGIN, CONTENT_W, 206, 16,
             LV_TEXT_ALIGN_CENTER);
    }

    hint_t hints[3] = { { KEY_UPDOWN, LC_STR_HINT_DAY, NULL } };
    int n = 1;
    if (has_data) hints[n++] = (hint_t){ KEY_OK, LC_STR_HINT_DETAILS, NULL };
    hints[n++] = (hint_t){ KEY_HOLD, LC_STR_HINT_MENU, NULL };
    footer(hints, n);
}

// ---------------------------------------------------------------- 宜 / 忌

typedef struct {
    const char *name;
    uint32_t color;
    uint32_t dot;
    bool strong;
} item_t;

static item_t detail_item(const lc_detail_t *d, int index, bool ji)
{
    uint32_t accent = ji ? C_SEAL_INK : C_VERMILION;
    item_t item = { NULL, C_INK, accent, false };
    if (d->empty) {
        item.name = T->str[LC_STR_NOTHING_LISTED];
        item.color = C_TERT;
        item.dot = C_TERT;
        return item;
    }
    if (d->ji_all) {
        if (index == 0) {
            item.name = T->str[LC_STR_JI_ALL];
            item.strong = true;
            return item;
        }
        index--;
    }
    item.name = T->category[d->cats[index]];
    if (!ji && d->cats[index] == LC_CAT_HAIRCUT) {
        item.color = C_VERMILION;
        item.strong = true;
    }
    return item;
}

static void render_detail(const lc_view_t *v)
{
    const lc_nav_t *nav = v->nav;
    bool ji = nav->page == LC_PAGE_JI;
    lc_date_t date = lc_date_add(v->today, nav->day_offset);
    lc_day_t day;
    if (!lc_almanac_lookup(v->almanac, date, &day)) return;
    lc_detail_t d;
    lc_detail_build(L, &day, ji, &d);
    char buf[64];

    lc_fmt_detail_status(L, date, &day, buf, sizeof(buf));
    status_title(buf);
    status_battery(v->battery);

    lv_obj_t *seal = box(s_scr, MARGIN, 46, 40, 40, ji ? C_SEAL_INK : C_VERMILION, 8);
    lv_obj_t *mark = F->seal ? label(seal, F->seal, C_WHITE, T->str[ji ? LC_STR_JI_SEAL : LC_STR_YI_SEAL])
                             : label(seal, &lc_icons_24, C_WHITE, ji ? LC_ICON_X : LC_ICON_CHECK);
    lv_obj_center(mark);
    text(s_scr, F->head, C_INK, T->str[ji ? LC_STR_JI_TITLE : LC_STR_YI_TITLE], 74, 100, 47, 22,
         LV_TEXT_ALIGN_LEFT);
    if (!d.empty) {
        lc_fmt_count(L, d.items, buf, sizeof(buf));
        text(s_scr, F->caption, C_TERT, buf, 74, 100, 69, 16, LV_TEXT_ALIGN_LEFT);
    }
    text(s_scr, F->caption, C_TERT, ji ? "2 / 2" : "1 / 2", MARGIN + 120, CONTENT_W - 120, 48,
         16, LV_TEXT_ALIGN_RIGHT);

    if (lc_lang_is_cjk(L)) {
        int col_w = (CONTENT_W - CJK_COL_GAP) / 2;
        for (int i = 0; i < d.items; i++) {
            item_t it = detail_item(&d, i, ji);
            int x = MARGIN + (i % 2) * (col_w + CJK_COL_GAP);
            int y = DETAIL_TOP + (i / 2) * CJK_ROW_H;
            int w = d.empty ? CONTENT_W - 13 : col_w - 13;  // the empty note spans both columns
            box(s_scr, x, y + (CJK_ROW_H - 5) / 2, 5, 5, it.dot, 3);
            text(s_scr, it.strong ? F->item_strong : F->item, it.color, it.name, x + 13, w,
                 y, CJK_ROW_H, LV_TEXT_ALIGN_LEFT);
        }
    } else {
        lv_obj_t *vp = box(s_scr, MARGIN, DETAIL_TOP, CONTENT_W, DETAIL_H, C_NONE, 0);
        int first = nav->scroll;
        int last = first + d.visible_rows;
        for (int i = first; i < d.items && i <= last; i++) {
            item_t it = detail_item(&d, i, ji);
            int y = (i - first) * EN_ROW_H;
            box(vp, 0, y + (EN_ROW_H - 5) / 2, 5, 5, it.dot, 3);
            text(vp, it.strong ? F->item_strong : F->item, it.color, it.name, 15, CONTENT_W - 29, y,
                 EN_ROW_H, LV_TEXT_ALIGN_LEFT);
        }
        int max = d.rows - d.visible_rows;
        if (max > 0) {
            const int track_top = 4, track_h = DETAIL_H - 8;
            box(vp, CONTENT_W - 5, track_top, 3, track_h, C_TRACK, 2);
            int thumb_h = track_h * d.visible_rows / d.rows;
            if (thumb_h < 16) thumb_h = 16;
            int thumb_top = track_top + (track_h - thumb_h) * nav->scroll / max;
            box(vp, CONTENT_W - 5, thumb_top, 3, thumb_h, C_TERT, 2);
            // Fades show that more rows continue past the edge.
            for (int edge = 0; edge < 2; edge++) {
                bool more = edge == 0 ? nav->scroll > 0 : nav->scroll < max;
                if (!more) continue;
                lv_obj_t *fade = box(vp, 0, edge == 0 ? 0 : DETAIL_H - 16, CONTENT_W - 14, 16,
                                     C_PAPER, 0);
                lv_obj_set_style_bg_grad_color(fade, lv_color_hex(C_PAPER), 0);
                lv_obj_set_style_bg_grad_dir(fade, LV_GRAD_DIR_VER, 0);
                lv_obj_set_style_bg_main_opa(fade, edge == 0 ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
                lv_obj_set_style_bg_grad_opa(fade, edge == 0 ? LV_OPA_TRANSP : LV_OPA_COVER, 0);
            }
        }
    }

    lc_detail_keys_t keys = lc_nav_detail_keys(nav);
    hint_t hints[3];
    if (ji) {
        hints[0] = keys.up_to_yi ? (hint_t){ KEY_UP, LC_STR_HINT_TO_YI, NULL }
                                 : (hint_t){ KEY_UPDOWN, LC_STR_COUNT, NULL };
    } else {
        hints[0] = keys.down_to_ji ? (hint_t){ KEY_DOWN, LC_STR_HINT_TO_JI, NULL }
                                   : (hint_t){ KEY_UPDOWN, LC_STR_COUNT, NULL };
    }
    // The scissors match the Haircut days menu entry and keep the English footer in one line.
    hints[1] = (hint_t){ KEY_OK, LC_STR_COUNT, LC_ICON_SCISSORS };
    hints[2] = (hint_t){ KEY_HOLD, LC_STR_HINT_BACK, NULL };
    footer(hints, 3);
}

// ---------------------------------------------------------------- haircut days

static void render_haircut(const lc_view_t *v)
{
    const lc_nav_t *nav = v->nav;
    int year = nav->haircut_year, month = nav->haircut_month;
    char buf[64];
    status_title(T->str[LC_STR_HAIRCUT_TITLE]);
    status_battery(v->battery);

    lc_fmt_month_title(L, year, month, buf, sizeof(buf));
    text(s_scr, F->head, C_INK, buf, MARGIN, CONTENT_W, 44, 28, LV_TEXT_ALIGN_CENTER);

    for (int c = 0; c < 7; c++) {
        int x = MARGIN + c * CONTENT_W / 7;
        int w = MARGIN + (c + 1) * CONTENT_W / 7 - x;
        text(s_scr, F->caption, C_TERT, T->weekday_initial[c], x, w, 76, 16, LV_TEXT_ALIGN_CENTER);
    }

    uint32_t good = 0;
    bool has_data = lc_almanac_haircut_month(v->almanac, year, month, &good);
    int first = lc_month_first_column(year, month);
    int days = lc_days_in_month(year, month);
    // Six-week months tighten the rows so the grid stays clear of the summary line.
    int row_h = (first + days + 6) / 7 > 5 ? 24 : 26;
    for (int d = 1; d <= days; d++) {
        int cell = first + d - 1;
        int col = cell % 7, row = cell / 7;
        int cx = MARGIN + col * CONTENT_W / 7 + CONTENT_W / 14;
        int cy = 96 + row * row_h + row_h / 2;
        bool is_good = (good >> (d - 1)) & 1u;
        lc_date_t date = { (int16_t)year, (int8_t)month, (int8_t)d };
        bool is_today = v->time_valid && lc_date_equal(date, v->today);
        if (is_good || is_today) {
            lv_obj_t *dot = box(s_scr, cx - 11, cy - 11, 22, 22, is_good ? C_VERMILION : C_NONE, 11);
            if (is_today) {
                lv_obj_set_style_border_width(dot, 2, 0);
                lv_obj_set_style_border_color(dot, lv_color_hex(C_INK), 0);
            }
        }
        snprintf(buf, sizeof(buf), "%d", d);
        text(s_scr, F->title, is_good ? C_WHITE : C_INK, buf, cx - 13, 26, cy - 13, 26,
             LV_TEXT_ALIGN_CENTER);
    }

    if (!has_data) {
        snprintf(buf, sizeof(buf), "%s", T->str[LC_STR_MONTH_NO_DATA]);
    } else {
        lc_date_t from = { (int16_t)year, (int8_t)month, 1 };
        if (v->time_valid && v->today.year == year && v->today.month == month) from = v->today;
        lc_date_t next;
        if (lc_almanac_next_haircut(v->almanac, from, 400, &next)) {
            lc_fmt_next_good(L, next, buf, sizeof(buf));
        } else {
            snprintf(buf, sizeof(buf), "%s", T->str[LC_STR_NEXT_NONE]);
        }
    }
    text(s_scr, F->value, C_SECOND, buf, MARGIN, CONTENT_W, 250, 18, LV_TEXT_ALIGN_CENTER);

    hint_t hints[] = { { KEY_UPDOWN, LC_STR_HINT_MONTH, NULL },
                       { KEY_HOLD, LC_STR_HINT_BACK, NULL } };
    footer(hints, 2);
}

// ---------------------------------------------------------------- lists

static void list_row(int y, const char *glyph, const char *name, const char *value, bool selected)
{
    lv_obj_t *row = box(s_scr, 16, y, 208, LIST_ROW_H, selected ? C_VERMILION : C_NONE, 8);
    lv_obj_t *ic = label(row, &lc_icons_16, selected ? C_WHITE : C_SECOND, glyph);
    lv_obj_align(ic, LV_ALIGN_LEFT_MID, 10, 0);
    text(row, F->body, selected ? C_WHITE : C_INK, name, 36, 0, 0, LIST_ROW_H, LV_TEXT_ALIGN_LEFT);
    if (value && value[0]) {
        text(row, F->value, selected ? C_WHITE : C_TERT, value, 110, 88, 0, LIST_ROW_H,
             LV_TEXT_ALIGN_RIGHT);
    }
}

static void list_footer(void)
{
    hint_t hints[] = { { KEY_UPDOWN, LC_STR_COUNT, NULL }, { KEY_OK, LC_STR_HINT_SELECT, NULL },
                       { KEY_HOLD, LC_STR_HINT_BACK, NULL } };
    footer(hints, 3);
}

static void render_menu(const lc_view_t *v)
{
    status_title(T->str[LC_STR_MENU_TITLE]);
    status_battery(v->battery);
    static const char *const ICONS[LC_MENU_COUNT] = { LC_ICON_CALENDAR_CHECK, LC_ICON_SCISSORS,
                                                      LC_ICON_SETTINGS };
    const lc_str_t names[LC_MENU_COUNT] = { LC_STR_MENU_TODAY, LC_STR_HAIRCUT_TITLE,
                                            LC_STR_MENU_SETTINGS };
    for (int i = 0; i < LC_MENU_COUNT; i++) {
        list_row(44 + i * LIST_ROW_H, ICONS[i], T->str[names[i]], NULL, v->nav->menu_sel == i);
    }
    list_footer();
}

static const char *wifi_state_text(lc_wifi_state_t state)
{
    switch (state) {
    case LC_WIFI_STATE_SAVED: return T->str[LC_STR_WIFI_SAVED];
    case LC_WIFI_STATE_CONNECTING: return T->str[LC_STR_WIFI_CONNECTING];
    case LC_WIFI_STATE_CONNECTED: return T->str[LC_STR_WIFI_CONNECTED];
    case LC_WIFI_STATE_FAILED: return T->str[LC_STR_WIFI_FAILED];
    default: return T->str[LC_STR_WIFI_NOT_SET];
    }
}

static void update_value(const lc_view_t *v, char *buf, size_t size)
{
    static const lc_str_t STATES[] = {
        [LC_UPD_CHECKING] = LC_STR_UPD_CHECKING, [LC_UPD_UPDATED] = LC_STR_UPD_UPDATED,
        [LC_UPD_LATEST] = LC_STR_UPD_LATEST, [LC_UPD_NO_WIFI] = LC_STR_UPD_NO_WIFI,
        [LC_UPD_FAILED] = LC_STR_UPD_FAILED,
    };
    if (v->net.update != LC_UPD_IDLE) {
        snprintf(buf, size, "%s", T->str[STATES[v->net.update]]);
        return;
    }
    int lo = 0, hi = 0;
    for (int i = 0; i < v->almanac->count; i++) {
        int y = v->almanac->years[i].year;
        if (!lo || y < lo) lo = y;
        if (y > hi) hi = y;
    }
    if (!lo) {
        snprintf(buf, size, "%s", T->str[LC_STR_UPD_NONE]);
    } else if (lo == hi) {
        snprintf(buf, size, "%d", lo);
    } else {
        snprintf(buf, size, "%d-%d", lo, hi);
    }
}

static void render_settings(const lc_view_t *v)
{
    status_title(T->str[LC_STR_MENU_SETTINGS]);
    status_battery(v->battery);
    char values[LC_SET_COUNT][32];
    snprintf(values[LC_SET_LANGUAGE], 32, "%s", T->language[L]);
    if (v->time_valid) {
        lc_fmt_date_iso(v->today, values[LC_SET_DATE], 32);
    } else {
        snprintf(values[LC_SET_DATE], 32, "%s", T->str[LC_STR_WIFI_NOT_SET]);
    }
    snprintf(values[LC_SET_TZ], 32, "%s", T->timezone[v->tz]);
    snprintf(values[LC_SET_WIFI], 32, "%s", wifi_state_text(v->net.wifi));
    update_value(v, values[LC_SET_UPDATE], 32);
    snprintf(values[LC_SET_BRIGHTNESS], 32, "%d%%", LC_BRIGHTNESS_LEVELS[v->brightness]);
    lc_fmt_sleep(L, v->sleep, values[LC_SET_SLEEP], 32);

    static const char *const ICONS[LC_SET_COUNT] = {
        LC_ICON_LANGUAGES, LC_ICON_CALENDAR_DAYS, LC_ICON_GLOBE, LC_ICON_WIFI,
        LC_ICON_REFRESH, LC_ICON_SUN, LC_ICON_TIMER,
    };
    static const lc_str_t NAMES[LC_SET_COUNT] = {
        LC_STR_SET_LANGUAGE, LC_STR_SET_DATE, LC_STR_SET_TZ, LC_STR_SET_WIFI,
        LC_STR_SET_UPDATE, LC_STR_SET_BRIGHTNESS, LC_STR_SET_SLEEP,
    };
    for (int i = 0; i < LC_SET_COUNT; i++) {
        list_row(44 + i * LIST_ROW_H, ICONS[i], T->str[NAMES[i]], values[i],
                 v->nav->settings_sel == i);
    }
    list_footer();
}

static void render_wifi(const lc_view_t *v)
{
    status_title(T->str[LC_STR_SET_WIFI]);
    status_battery(v->battery);

    text(s_scr, F->head, C_INK, wifi_state_text(v->net.wifi), MARGIN, CONTENT_W, 46, 22,
         LV_TEXT_ALIGN_LEFT);
    const char *network = v->net.ssid;
    if (!network[0] && v->net.wifi != LC_WIFI_STATE_NOT_SET) network = T->str[LC_STR_WIFI_HIDDEN_NAME];
    text(s_scr, F->value, C_SECOND, network, MARGIN, CONTENT_W, 68, 18, LV_TEXT_ALIGN_LEFT);
    static const lc_str_t MSGS[] = {
        [LC_NET_MSG_NONE] = LC_STR_COUNT, [LC_NET_MSG_SYNCING] = LC_STR_SYNCING,
        [LC_NET_MSG_SYNC_OK] = LC_STR_SYNC_OK, [LC_NET_MSG_SYNC_FAILED] = LC_STR_SYNC_FAILED,
        [LC_NET_MSG_FORGOTTEN] = LC_STR_FORGOTTEN,
    };
    if (MSGS[v->net.msg] != LC_STR_COUNT) {
        text(s_scr, F->caption, v->net.msg == LC_NET_MSG_SYNC_FAILED ? C_VERMILION : C_TERT,
             T->str[MSGS[v->net.msg]], MARGIN, CONTENT_W, 86, 16, LV_TEXT_ALIGN_LEFT);
    }
    box(s_scr, MARGIN, 110, CONTENT_W, 1, C_LINE, 0);

    static const char *const ICONS[LC_WIFI_COUNT] = { LC_ICON_REFRESH, LC_ICON_BLUETOOTH,
                                                      LC_ICON_WIFI_OFF };
    static const lc_str_t NAMES[LC_WIFI_COUNT] = { LC_STR_WIFI_SYNC, LC_STR_WIFI_SETUP,
                                                   LC_STR_WIFI_FORGET };
    for (int i = 0; i < LC_WIFI_COUNT; i++) {
        list_row(118 + i * LIST_ROW_H, ICONS[i], T->str[NAMES[i]], NULL, v->nav->wifi_sel == i);
    }
    list_footer();
}

static void render_provision(const lc_view_t *v)
{
    status_title(T->str[LC_STR_PROV_TITLE]);
    status_battery(v->battery);

    lv_obj_t *col = box(s_scr, MARGIN, 46, CONTENT_W, LV_SIZE_CONTENT, C_NONE, 0);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(col, 4, 0);
    static const lc_str_t STEPS[3] = { LC_STR_PROV_STEP1, LC_STR_PROV_STEP2, LC_STR_PROV_STEP3 };
    for (int i = 0; i < 3; i++) {
        lv_obj_t *row = box(col, 0, 0, CONTENT_W, LV_SIZE_CONTENT, C_NONE, 0);
        lv_obj_t *badge = box(row, 0, 1, 18, 18, C_SECOND, 9);
        char num[4];
        snprintf(num, sizeof(num), "%d", i + 1);
        lv_obj_center(label(badge, F->caption, C_WHITE, num));
        lv_obj_t *step = label(row, F->value, C_INK, T->str[STEPS[i]]);
        lv_obj_set_width(step, CONTENT_W - 26);
        lv_obj_set_pos(step, 26, 0);
        if (i == 0) {
            lv_obj_t *name = label(col, F->title, C_VERMILION, T->str[LC_STR_PROV_MINI_NAME]);
            lv_obj_set_width(name, CONTENT_W - 26);
            lv_obj_set_style_margin_left(name, 26, 0);
            lv_obj_set_style_margin_bottom(name, 6, 0);
        }
    }

    static const lc_str_t STATES[] = {
        [LC_PROV_OFF] = LC_STR_PROV_STARTING, [LC_PROV_STARTING] = LC_STR_PROV_STARTING,
        [LC_PROV_WAITING] = LC_STR_PROV_WAITING, [LC_PROV_PHONE] = LC_STR_PROV_PHONE,
        [LC_PROV_CONNECTING] = LC_STR_WIFI_CONNECTING, [LC_PROV_DONE] = LC_STR_PROV_DONE,
        [LC_PROV_FAILED] = LC_STR_PROV_FAILED,
    };
    box(s_scr, MARGIN, 214, CONTENT_W, 1, C_LINE, 0);
    lv_obj_t *status = flex_row(s_scr, 8);
    uint32_t color = v->net.prov == LC_PROV_FAILED ? C_VERMILION
                   : v->net.prov == LC_PROV_DONE    ? C_VERMILION
                                                    : C_INK;
    icon(status, &lc_icons_16, color, v->net.prov == LC_PROV_DONE ? LC_ICON_WIFI : LC_ICON_BLUETOOTH);
    label(status, F->head, color, T->str[STATES[v->net.prov]]);
    lv_obj_set_height(status, 40);
    lv_obj_align(status, LV_ALIGN_TOP_MID, 0, 224);

    hint_t hints[] = { { KEY_HOLD, LC_STR_HINT_STOP, NULL } };
    footer(hints, 1);
}

// ---------------------------------------------------------------- date editor

static void date_field(lv_obj_t *row, const char *s, bool selected)
{
    lv_obj_t *f = box(row, 0, 0, LV_SIZE_CONTENT, 40, selected ? C_VERMILION : C_NONE, 6);
    lv_obj_set_style_pad_hor(f, 6, 0);
    if (!selected) {
        lv_obj_set_style_border_side(f, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_width(f, 2, 0);
        lv_obj_set_style_border_color(f, lv_color_hex(C_LINE), 0);
    }
    lv_obj_t *l = label(f, F->digits, selected ? C_WHITE : C_INK, s);
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 0, 0);
}

static void render_date(const lc_view_t *v)
{
    const lc_nav_t *nav = v->nav;
    status_title(T->str[LC_STR_DATE_TITLE]);
    status_battery(v->battery);
    char buf[8];

    lv_obj_t *rows[2];
    for (int r = 0; r < 2; r++) {
        rows[r] = flex_row(s_scr, 2);
        lv_obj_set_size(rows[r], CONTENT_W, 44);
        lv_obj_set_pos(rows[r], MARGIN, r == 0 ? 100 : 168);
    }
    const int values[LC_DATE_FIELD_COUNT] = { nav->edit.date.year, nav->edit.date.month,
                                              nav->edit.date.day, nav->edit.hour, nav->edit.minute };
    for (int i = 0; i < LC_DATE_FIELD_COUNT; i++) {
        lv_obj_t *row = rows[i < LC_DATE_FIELD_HOUR ? 0 : 1];
        if (i == LC_DATE_FIELD_MONTH || i == LC_DATE_FIELD_DAY) label(row, F->digits, C_TERT, "-");
        if (i == LC_DATE_FIELD_MINUTE) label(row, F->digits, C_TERT, ":");
        snprintf(buf, sizeof(buf), i == LC_DATE_FIELD_YEAR ? "%04d" : "%02d", values[i]);
        date_field(row, buf, nav->date_field == i);
    }
    char weekday[32];
    snprintf(weekday, sizeof(weekday), "%s", T->weekday[lc_weekday(nav->edit.date)]);
    text(s_scr, F->value, C_TERT, weekday, MARGIN, CONTENT_W, 146, 18, LV_TEXT_ALIGN_CENTER);

    bool last = nav->date_field == LC_DATE_FIELD_COUNT - 1;
    hint_t hints[] = { { KEY_UPDOWN, LC_STR_COUNT, NULL },
                       { KEY_OK, last ? LC_STR_HINT_SAVE : LC_STR_HINT_NEXT, NULL },
                       { KEY_HOLD, LC_STR_HINT_CANCEL, NULL } };
    footer(hints, 3);
}

// ---------------------------------------------------------------- entry points

void lc_ui_init(void)
{
    s_scr = lv_obj_create(NULL);
    lv_obj_remove_flag(s_scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(s_scr, lv_color_hex(C_PAPER), 0);
    lv_obj_set_style_bg_opa(s_scr, LV_OPA_COVER, 0);
    lv_screen_load(s_scr);
}

void lc_ui_render(const lc_view_t *v)
{
    if (!s_scr) return;
    L = v->lang;
    F = lc_fonts(L);
    T = lc_text(L);
    lv_obj_clean(s_scr);
    switch (v->nav->page) {
    case LC_PAGE_HOME: render_home(v); break;
    case LC_PAGE_YI:
    case LC_PAGE_JI: render_detail(v); break;
    case LC_PAGE_HAIRCUT: render_haircut(v); break;
    case LC_PAGE_MENU: render_menu(v); break;
    case LC_PAGE_SETTINGS: render_settings(v); break;
    case LC_PAGE_DATE: render_date(v); break;
    case LC_PAGE_WIFI: render_wifi(v); break;
    case LC_PAGE_PROVISION: render_provision(v); break;
    }
}
