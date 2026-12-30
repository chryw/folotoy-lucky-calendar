// main/lc_ui.c — Lucky Calendar screens: paper background, ink text and a
// vermilion accent, laid out on a 24 px margin grid for the 240 x 320 panel.
// Every page uses the same zones: the status bar (page name left, battery right),
// then the date or month being viewed, then content. The clock, when shown,
// always sits in the lower band of the day page; Today is always solid vermilion.
//   status bar y 12-32 | context y 40-100 | content y 100-304; list pages end in a footer y 280-314
#include "lc_ui.h"

#include "lc_fonts.h"
#include "lc_format.h"
#include "lc_fortune.h"
#include "lc_images.h"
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
#define C_VERMILION_SHADE 0xA03126
#define C_VERMILION_TINT  0xEFD0C5
#define C_JADE      0x365C4E
#define C_JADE_TINT 0xE0E9DF
#define C_SEAL_INK  0x2B2724
#define C_FEST_BG   0xF1E2DA
#define C_KEY       0xA89C8E
#define C_TRACK     0xE7DED1
#define C_WHITE     0xFFFFFF
#define C_NONE      0xFFFFFFFFu

#define DETAIL_TOP 106
#define DETAIL_H 198
#define CJK_ROW_H 24
#define CJK_COL_GAP 12
#define EN_ROW_H 28
#define LIST_ROW_H 32
#define SETTINGS_ROW_H 23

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

// Hints share one visual language: a physical key is an outlined keycap, and a
// gesture is a vermilion mark after it (two dots = double click, bar = hold).
typedef enum {
    KEY_UPDOWN = 0,
    KEY_UP,
    KEY_DOWN,
    KEY_OK,
} key_hint_t;

typedef enum {
    GESTURE_PRESS = 0,
    GESTURE_DOUBLE,
    GESTURE_HOLD,
} gesture_t;

typedef struct {
    key_hint_t key;
    gesture_t gesture;
    lc_str_t text;
} hint_t;

static void gesture_mark(lv_obj_t *parent, gesture_t gesture)
{
    if (gesture == GESTURE_DOUBLE) {
        lv_obj_t *dots = flex_row(parent, 2);
        box(dots, 0, 0, 4, 4, C_VERMILION, 2);
        box(dots, 0, 0, 4, 4, C_VERMILION, 2);
    } else if (gesture == GESTURE_HOLD) {
        box(parent, 0, 0, 11, 3, C_VERMILION, 2);
    }
}

static lv_obj_t *key_combo(lv_obj_t *parent, key_hint_t key, gesture_t gesture)
{
    lv_obj_t *combo = flex_row(parent, 3);
    lv_obj_t *cap = box(combo, 0, 0, LV_SIZE_CONTENT, 16, C_NONE, 4);
    lv_obj_set_style_border_width(cap, 1, 0);
    lv_obj_set_style_border_color(cap, lv_color_hex(C_KEY), 0);
    lv_obj_set_style_pad_hor(cap, 3, 0);
    lv_obj_set_style_min_width(cap, 18, 0);
    static const char *const GLYPHS[] = { LC_ICON_CHEVRONS_UP_DOWN, LC_ICON_CHEVRON_UP,
                                          LC_ICON_CHEVRON_DOWN };
    lv_obj_t *k = key == KEY_OK ? label(cap, F->key, C_SECOND, "OK")
                                : label(cap, &lc_icons_12, C_SECOND, GLYPHS[key]);
    lv_obj_center(k);
    gesture_mark(combo, gesture);
    return combo;
}

static void footer(const hint_t *hints, int count)
{
    box(s_scr, MARGIN, 280, CONTENT_W, 1, C_LINE, 0);
    lv_obj_t *bar = flex_row(s_scr, 12);
    lv_obj_set_size(bar, CONTENT_W + 8, 30);
    lv_obj_set_pos(bar, MARGIN - 4, 284);
    for (int i = 0; i < count; i++) {
        lv_obj_t *seg = flex_row(bar, 4);
        key_combo(seg, hints[i].key, hints[i].gesture);
        if (hints[i].text != LC_STR_COUNT) label(seg, F->caption, C_TERT, T->str[hints[i].text]);
    }
}

// ---------------------------------------------------------------- day

static void fmt_time(const lc_view_t *v, char *buf, size_t size)
{
    if (v->time_valid) {
        snprintf(buf, size, "%02d:%02d", v->hour, v->minute);
    } else {
        snprintf(buf, size, "--:--");
    }
}

static void chip(lv_obj_t *parent, const char *glyph, const char *s, uint32_t ink, uint32_t bg)
{
    lv_obj_t *c = box(parent, 0, 0, LV_SIZE_CONTENT, 24, bg, 12);
    lv_obj_set_style_pad_hor(c, 10, 0);
    if (bg == C_NONE) {
        lv_obj_set_style_border_width(c, 1, 0);
        lv_obj_set_style_border_color(c, lv_color_hex(C_KEY), 0);
    }
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(c, 4, 0);
    if (glyph) icon(c, &lc_icons_12, ink, glyph);
    label(c, F->title, ink, s);
}

// Lunar date, then the day's tags (Today, festival, haircut), shared by both day
// designs so the same facts always appear in the same order.
static void day_almanac(const lc_view_t *v, lc_date_t date, int top, int lunar_h)
{
    char buf[64];
    lc_day_t day;
    bool data = lc_almanac_lookup(v->almanac, date, &day);
    int tags_top = top + lunar_h + 8;
    if (data) {
        lc_fmt_lunar(L, &day, buf, sizeof(buf));
        text(s_scr, F->lunar, C_VERMILION, buf, MARGIN, CONTENT_W, top, lunar_h,
             LV_TEXT_ALIGN_CENTER);
    } else {
        lc_fmt_no_data(L, date.year, buf, sizeof(buf));
        text(s_scr, F->head, C_SECOND, buf, MARGIN, CONTENT_W, top, 24, LV_TEXT_ALIGN_CENTER);
        text(s_scr, F->caption, C_TERT, T->str[LC_STR_NO_DATA_HINT], MARGIN, CONTENT_W, top + 26,
             16, LV_TEXT_ALIGN_CENTER);
        tags_top = top + 50;
    }

    lv_obj_t *row = box(s_scr, MARGIN, tags_top, CONTENT_W, LV_SIZE_CONTENT, C_NONE, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 6, 0);
    lv_obj_set_style_pad_row(row, 6, 0);
    if (!v->time_valid) {
        chip(row, NULL, T->str[LC_STR_DATE_NOT_SET], C_SECOND, C_NONE);
    } else if (lc_date_equal(date, v->today)) {
        chip(row, NULL, T->str[LC_STR_TODAY], C_WHITE, C_VERMILION);
    }
    if (data && day.festival != LC_FEST_NONE) {
        chip(row, NULL, T->festival[day.festival], C_VERMILION_SHADE, C_FEST_BG);
    }
    if (data && (day.yi & (1u << LC_CAT_HAIRCUT))) {
        chip(row, LC_ICON_SCISSORS, T->str[LC_STR_HAIRCUT_DAY], C_JADE, C_JADE_TINT);
    }
}

static void render_day(const lc_view_t *v)
{
    lc_date_t date = lc_date_add(v->today, v->nav->day_offset);
    bool holiday = lc_is_us_federal_holiday(date);
    uint32_t date_color = holiday ? C_VERMILION_SHADE : C_SECOND;
    char buf[64];

    status_title(T->str[LC_STR_PAGE_DAY]);
    status_battery(v->battery);

    // Both designs keep the date group on top and the clock in the lower band;
    // only the emphasis changes.
    if (v->layout == LC_LAYOUT_CLOCK) {
        lc_fmt_full_date(L, date, buf, sizeof(buf));
        text(s_scr, F->body, date_color, buf, MARGIN, CONTENT_W, 42, 20, LV_TEXT_ALIGN_CENTER);
        day_almanac(v, date, 64, 34);
        box(s_scr, 72, 178, 96, 1, C_LINE, 0);
        fmt_time(v, buf, sizeof(buf));
        text(s_scr, F->numeral, C_INK, buf, 0, SCREEN_W, 190, 96, LV_TEXT_ALIGN_CENTER);
    } else {
        snprintf(buf, sizeof(buf), "%d", date.day);
        text(s_scr, F->numeral, holiday ? date_color : C_INK, buf, 0, SCREEN_W, 40, 80,
             LV_TEXT_ALIGN_CENTER);
        lc_fmt_greg_line(L, date, buf, sizeof(buf));
        text(s_scr, F->body, date_color, buf, MARGIN, CONTENT_W, 122, 20, LV_TEXT_ALIGN_CENTER);
        day_almanac(v, date, 146, 32);
        box(s_scr, 72, 246, 96, 1, C_LINE, 0);
        fmt_time(v, buf, sizeof(buf));
        text(s_scr, F->digits, C_SECOND, buf, MARGIN, CONTENT_W, 258, 34, LV_TEXT_ALIGN_CENTER);
    }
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
    // Haircut always reads in the same jade as the haircut calendar.
    if (!ji && d->cats[index] == LC_CAT_HAIRCUT) {
        item.color = C_JADE;
        item.dot = C_JADE;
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

    status_title(T->str[LC_STR_PAGE_ALMANAC]);
    status_battery(v->battery);

    lc_fmt_detail_status(L, date, &day, buf, sizeof(buf));
    text(s_scr, F->body, C_SECOND, buf, MARGIN, CONTENT_W, 42, 20, LV_TEXT_ALIGN_LEFT);
    text(s_scr, F->head, ji ? C_INK : C_VERMILION, T->str[ji ? LC_STR_JI_TITLE : LC_STR_YI_TITLE],
         MARGIN, 120, 68, 24, LV_TEXT_ALIGN_LEFT);
    text(s_scr, F->caption, C_TERT, ji ? "2 / 2" : "1 / 2", MARGIN + 120, CONTENT_W - 120, 68,
         24, LV_TEXT_ALIGN_RIGHT);
    box(s_scr, MARGIN, 96, CONTENT_W, 1, C_LINE, 0);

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
}

// ---------------------------------------------------------------- month

#define GRID_TOP 88
#define MONTH_FOOT 252

static void render_month(const lc_view_t *v)
{
    const lc_nav_t *nav = v->nav;
    lc_date_t sel = lc_date_add(v->today, nav->day_offset);
    int year = sel.year, month = sel.month;
    char buf[64];

    status_title(T->str[LC_STR_PAGE_MONTH]);
    status_battery(v->battery);

    lc_fmt_month_title(L, year, month, buf, sizeof(buf));
    text(s_scr, F->head, C_INK, buf, MARGIN, CONTENT_W, 40, 24, LV_TEXT_ALIGN_CENTER);

    for (int c = 0; c < 7; c++) {
        int x = MARGIN + c * CONTENT_W / 7;
        int w = MARGIN + (c + 1) * CONTENT_W / 7 - x;
        bool weekend = c == 0 || c == 6;
        text(s_scr, F->caption, weekend ? C_VERMILION_SHADE : C_TERT, T->weekday_initial[c], x, w, 68,
             16, LV_TEXT_ALIGN_CENTER);
    }

    uint32_t good = 0;
    bool month_data = lc_almanac_haircut_month(v->almanac, year, month, &good);
    uint32_t marked = nav->haircut ? good : 0;
    int first = lc_month_first_column(year, month);
    int days = lc_days_in_month(year, month);
    int weeks = (first + days + 6) / 7;
    int row_h = weeks > 5 ? 26 : 28;
    // Conventional markers: Today is a solid vermilion disc, the selected day an
    // ink ring. Haircut days get a distinct jade scissors mark instead of a shape.
    for (int d = 1; d <= days; d++) {
        int cell = first + d - 1;
        int col = cell % 7, row = cell / 7;
        int cx = MARGIN + col * CONTENT_W / 7 + CONTENT_W / 14;
        int cy = GRID_TOP + row * row_h + row_h / 2;
        lc_date_t date = { (int16_t)year, (int8_t)month, (int8_t)d };
        bool is_today = v->time_valid && lc_date_equal(date, v->today);
        bool haircut = (marked >> (d - 1)) & 1u;
        if (d == sel.day) {
            int r = is_today ? 14 : 13;
            lv_obj_t *ring = box(s_scr, cx - r, cy - r, 2 * r, 2 * r, C_NONE, LV_RADIUS_CIRCLE);
            lv_obj_set_style_border_width(ring, 2, 0);
            lv_obj_set_style_border_color(ring, lv_color_hex(C_INK), 0);
        }
        if (is_today) box(s_scr, cx - 11, cy - 11, 22, 22, C_VERMILION, LV_RADIUS_CIRCLE);
        uint32_t color = is_today ? C_WHITE
                       : haircut  ? C_JADE
                       : col == 0 || col == 6 ? C_VERMILION_SHADE
                                              : C_INK;
        snprintf(buf, sizeof(buf), "%d", d);
        text(s_scr, F->title, color, buf, cx - 13, 26, cy - 9, 18, LV_TEXT_ALIGN_CENTER);
        if (haircut) {
            lv_obj_t *mark = label(s_scr, &lc_icons_12, C_JADE, LC_ICON_SCISSORS);
            lv_obj_set_pos(mark, cx + 6, cy - 16);
        }
    }

    // Below the grid: what the markers mean for the current mode.
    lc_day_t day;
    if (nav->haircut) {
        lv_obj_t *card = box(s_scr, MARGIN, MONTH_FOOT, CONTENT_W, 52, C_NONE, 10);
        lv_obj_set_style_border_width(card, 1, 0);
        lv_obj_set_style_border_color(card, lv_color_hex(C_LINE), 0);
        lv_obj_t *mark = label(card, &lc_icons_12, C_JADE, LC_ICON_SCISSORS);
        lv_obj_set_pos(mark, 10, 9);
        text(card, F->title, C_JADE, T->str[LC_STR_HAIRCUT_TITLE], 28, 100, 6, 20, LV_TEXT_ALIGN_LEFT);
        if (month_data) {
            int count = 0;
            for (uint32_t m = good; m; m &= m - 1) count++;
            lc_fmt_month_count(L, count, buf, sizeof(buf));
            text(card, F->caption, C_TERT, buf, 100, CONTENT_W - 110, 6, 20, LV_TEXT_ALIGN_RIGHT);
        }
        lc_date_t next;
        if (lc_almanac_next_haircut(v->almanac, sel, 400, &next)) {
            lc_fmt_next_good(L, next, buf, sizeof(buf));
        } else {
            snprintf(buf, sizeof(buf), "%s", T->str[LC_STR_NEXT_NONE]);
        }
        text(card, F->value, C_SECOND, buf, 10, CONTENT_W - 20, 27, 18, LV_TEXT_ALIGN_LEFT);
        return;
    }
    // Normal mode: the selected day's date and lunar date, plus its festival.
    if (lc_almanac_lookup(v->almanac, sel, &day)) {
        lc_fmt_detail_status(L, sel, &day, buf, sizeof(buf));
        text(s_scr, F->value, C_SECOND, buf, MARGIN, CONTENT_W, MONTH_FOOT + 4, 18,
             LV_TEXT_ALIGN_CENTER);
        if (day.festival != LC_FEST_NONE) {
            text(s_scr, F->title, C_VERMILION_SHADE, T->festival[day.festival], MARGIN, CONTENT_W,
                 MONTH_FOOT + 26, 18, LV_TEXT_ALIGN_CENTER);
        }
    } else {
        text(s_scr, F->value, C_SECOND, T->str[LC_STR_MONTH_NO_DATA], MARGIN, CONTENT_W, MONTH_FOOT + 4, 18,
             LV_TEXT_ALIGN_CENTER);
    }
}

// ---------------------------------------------------------------- lists

static void list_row(int y, int h, const char *glyph, const char *name, const char *value,
                     bool selected)
{
    lv_obj_t *row = box(s_scr, 16, y, 208, h, selected ? C_VERMILION : C_NONE, 8);
    lv_obj_t *ic = label(row, &lc_icons_16, selected ? C_WHITE : C_SECOND, glyph);
    lv_obj_align(ic, LV_ALIGN_LEFT_MID, 10, 0);
    text(row, F->body, selected ? C_WHITE : C_INK, name, 36, 0, 0, h, LV_TEXT_ALIGN_LEFT);
    if (value && value[0]) {
        text(row, F->value, selected ? C_WHITE : C_TERT, value, 110, 88, 0, h,
             LV_TEXT_ALIGN_RIGHT);
    }
}

static void list_footer(void)
{
    hint_t hints[] = { { KEY_UPDOWN, GESTURE_PRESS, LC_STR_COUNT },
                       { KEY_OK, GESTURE_PRESS, LC_STR_HINT_SELECT },
                       { KEY_OK, GESTURE_HOLD, LC_STR_HINT_BACK } };
    footer(hints, 3);
}

static void render_menu(const lc_view_t *v)
{
    status_title(T->str[LC_STR_MENU_TITLE]);
    status_battery(v->battery);
    const char *const icons[LC_MENU_COUNT] = {
        LC_ICON_CALENDAR_CHECK, LC_ICON_SCISSORS,
        lc_lang_is_cjk(L) ? LC_ICON_SCROLL_TEXT : LC_ICON_COOKIE, LC_ICON_SETTINGS,
    };
    const lc_str_t names[LC_MENU_COUNT] = { LC_STR_MENU_TODAY, LC_STR_MENU_HAIRCUT,
                                            LC_STR_FORTUNE_TITLE, LC_STR_MENU_SETTINGS };
    for (int i = 0; i < LC_MENU_COUNT; i++) {
        list_row(44 + i * LIST_ROW_H, LIST_ROW_H, icons[i], T->str[names[i]], NULL,
                 v->nav->menu_sel == i);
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
    snprintf(values[LC_SET_LAYOUT], 32, "%s",
             T->str[v->layout == LC_LAYOUT_CLOCK ? LC_STR_LAYOUT_CLOCK : LC_STR_LAYOUT_DATE]);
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
    snprintf(values[LC_SET_SOUND], 32, "%s", T->str[LC_STR_SOUND_OFF + v->sound]);
    values[LC_SET_HELP][0] = '\0';

    static const char *const ICONS[LC_SET_COUNT] = {
        LC_ICON_LANGUAGES, LC_ICON_CLOCK, LC_ICON_CALENDAR_DAYS, LC_ICON_GLOBE, LC_ICON_WIFI,
        LC_ICON_REFRESH, LC_ICON_SUN, LC_ICON_TIMER, LC_ICON_VOLUME, LC_ICON_CIRCLE_HELP,
    };
    static const lc_str_t NAMES[LC_SET_COUNT] = {
        LC_STR_SET_LANGUAGE, LC_STR_SET_LAYOUT, LC_STR_SET_DATE, LC_STR_SET_TZ, LC_STR_SET_WIFI,
        LC_STR_SET_UPDATE, LC_STR_SET_BRIGHTNESS, LC_STR_SET_SLEEP, LC_STR_SET_SOUND,
        LC_STR_SET_HELP,
    };
    // Ten rows fit above the footer at 23 px each.
    for (int i = 0; i < LC_SET_COUNT; i++) {
        list_row(44 + i * SETTINGS_ROW_H, SETTINGS_ROW_H, ICONS[i], T->str[NAMES[i]], values[i],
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
        list_row(118 + i * LIST_ROW_H, LIST_ROW_H, ICONS[i], T->str[NAMES[i]], NULL,
                 v->nav->wifi_sel == i);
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

    hint_t hints[] = { { KEY_OK, GESTURE_HOLD, LC_STR_HINT_STOP } };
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
    hint_t hints[] = { { KEY_UPDOWN, GESTURE_PRESS, LC_STR_COUNT },
                       { KEY_OK, GESTURE_PRESS, last ? LC_STR_HINT_SAVE : LC_STR_HINT_NEXT },
                       { KEY_OK, GESTURE_HOLD, LC_STR_HINT_CANCEL } };
    footer(hints, 3);
}

// ---------------------------------------------------------------- how to use

#define HELP_KEYS_W 82
#define HELP_ROW_H 20

typedef struct {
    key_hint_t keys[2];  // second key KEY_UPDOWN = none
    gesture_t gesture;
    lc_str_t text;
} help_row_t;

static int help_section(int y, lc_str_t title, const help_row_t *rows, int count)
{
    text(s_scr, F->caption, C_TERT, T->str[title], MARGIN, CONTENT_W, y, 16, LV_TEXT_ALIGN_LEFT);
    y += 18;
    for (int i = 0; i < count; i++) {
        lv_obj_t *keys = flex_row(s_scr, 6);
        key_combo(keys, rows[i].keys[0], rows[i].gesture);
        if (rows[i].keys[1] != KEY_UPDOWN) key_combo(keys, rows[i].keys[1], rows[i].gesture);
        lv_obj_set_pos(keys, MARGIN, y + 1);
        lv_obj_set_height(keys, 18);
        text(s_scr, F->value, C_INK, T->str[rows[i].text], MARGIN + HELP_KEYS_W,
             CONTENT_W - HELP_KEYS_W, y, HELP_ROW_H, LV_TEXT_ALIGN_LEFT);
        y += HELP_ROW_H;
    }
    return y + 6;
}

static void render_help(const lc_view_t *v)
{
    status_title(T->str[LC_STR_SET_HELP]);
    status_battery(v->battery);

    static const help_row_t CALENDAR[] = {
        { { KEY_UP, KEY_DOWN }, GESTURE_PRESS, LC_STR_HELP_DAY },
        { { KEY_UP, KEY_DOWN }, GESTURE_HOLD, LC_STR_HELP_MONTH },
        { { KEY_OK, KEY_UPDOWN }, GESTURE_PRESS, LC_STR_HELP_OPEN },
        { { KEY_OK, KEY_UPDOWN }, GESTURE_HOLD, LC_STR_HELP_BACK },
    };
    static const help_row_t SHORTCUTS[] = {
        { { KEY_UP, KEY_UPDOWN }, GESTURE_DOUBLE, LC_STR_HELP_TODAY },
        { { KEY_DOWN, KEY_UPDOWN }, GESTURE_DOUBLE, LC_STR_HELP_HAIRCUT },
        { { KEY_UP, KEY_UPDOWN }, GESTURE_HOLD, LC_STR_HELP_FORTUNE },
    };
    static const help_row_t DETAILS[] = {
        { { KEY_UP, KEY_DOWN }, GESTURE_PRESS, LC_STR_HELP_PAGES },
    };
    int y = help_section(42, LC_STR_HELP_CALENDAR, CALENDAR, 4);
    y = help_section(y, LC_STR_HELP_SHORTCUTS, SHORTCUTS, 3);
    help_section(y, LC_STR_HELP_DETAILS, DETAILS, 1);

    // Legend: what the gesture marks mean.
    box(s_scr, MARGIN, 280, CONTENT_W, 1, C_LINE, 0);
    lv_obj_t *legend = flex_row(s_scr, 12);
    lv_obj_set_size(legend, CONTENT_W + 8, 30);
    lv_obj_set_pos(legend, MARGIN - 4, 284);
    static const gesture_t G[] = { GESTURE_DOUBLE, GESTURE_HOLD };
    static const lc_str_t S[] = { LC_STR_HELP_DOUBLE, LC_STR_HELP_HOLD };
    for (int i = 0; i < 2; i++) {
        lv_obj_t *seg = flex_row(legend, 5);
        gesture_mark(seg, G[i]);
        label(seg, F->caption, C_SECOND, T->str[S[i]]);
    }
}

// ---------------------------------------------------------------- fortune

static void shake_x(void *obj, int32_t v)
{
    lv_obj_set_style_translate_x(obj, v, 0);
}

// The cookie / 签筒 waiting for OK, or shaking until main.c reveals the draw.
static void fortune_vessel(bool cjk, bool drawing)
{
    lv_obj_t *img = lv_image_create(s_scr);
    lv_image_set_src(img, cjk ? &lc_img_qiantong : &lc_img_cookie);
    lv_obj_align(img, LV_ALIGN_TOP_MID, 0, cjk ? 62 : 92);
    if (drawing) {
        // A sideways shake; image rotation would need a full-size layer in RAM.
        lv_anim_t a;
        lv_anim_init(&a);
        lv_anim_set_var(&a, img);
        lv_anim_set_exec_cb(&a, shake_x);
        lv_anim_set_values(&a, -6, 6);
        lv_anim_set_duration(&a, 70);
        lv_anim_set_reverse_duration(&a, 70);
        lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
        lv_anim_start(&a);
    }
    text(s_scr, F->body, drawing ? C_VERMILION : C_SECOND,
         T->str[drawing ? LC_STR_FORTUNE_DRAWING : LC_STR_FORTUNE_PROMPT], MARGIN, CONTENT_W,
         222, 24, LV_TEXT_ALIGN_CENTER);
}

static lv_obj_t *wrapped(lv_obj_t *parent, const lv_font_t *font, uint32_t color, const char *s,
                         int w, int line_space)
{
    lv_obj_t *l = label(parent, font, color, s);
    lv_obj_set_width(l, w);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(l, line_space, 0);
    return l;
}

static lv_obj_t *column(lv_obj_t *parent, int y, int gap)
{
    lv_obj_t *c = box(parent, MARGIN, y, CONTENT_W, LV_SIZE_CONTENT, C_WHITE, 6);
    lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(c, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_ver(c, 12, 0);
    lv_obj_set_style_pad_row(c, gap, 0);
    lv_obj_set_style_border_width(c, 1, 0);
    return c;
}

static void fortune_cookie_slip(const lc_nav_t *nav)
{
    lv_obj_t *img = lv_image_create(s_scr);
    lv_image_set_src(img, &lc_img_cookie_open);
    lv_obj_align(img, LV_ALIGN_TOP_MID, 0, 40);

    // The paper slip: white with thin red rules, like the real thing.
    lv_obj_t *slip = column(s_scr, 108, 0);
    lv_obj_set_style_radius(slip, 2, 0);
    lv_obj_set_style_border_color(slip, lv_color_hex(C_VERMILION_TINT), 0);
    lv_obj_set_style_border_side(slip, LV_BORDER_SIDE_TOP | LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(slip, 2, 0);
    lv_obj_set_style_pad_ver(slip, 14, 0);
    wrapped(slip, F->item, C_INK, lc_fortune_get(L, nav->fortune)->verse, CONTENT_W - 24, 4);

    uint8_t nums[LC_LUCKY_NUMBERS];
    lc_fortune_lucky_numbers(nav->fortune_seed, nums);
    char buf[32];
    int n = 0;
    for (int i = 0; i < LC_LUCKY_NUMBERS; i++) {
        n += snprintf(buf + n, sizeof(buf) - n, i ? "  %d" : "%d", nums[i]);
    }
    text(s_scr, F->caption, C_TERT, T->str[LC_STR_FORTUNE_NOTE], MARGIN, CONTENT_W, 222, 16,
         LV_TEXT_ALIGN_CENTER);
    text(s_scr, F->head, C_VERMILION, buf, MARGIN, CONTENT_W, 240, 24, LV_TEXT_ALIGN_CENTER);
}

static void fortune_stick(const lc_nav_t *nav)
{
    char buf[32];
    snprintf(buf, sizeof(buf), T->str[LC_STR_FORTUNE_NO_FMT], nav->fortune + 1);
    text(s_scr, F->head, C_VERMILION, buf, MARGIN, 120, 42, 24, LV_TEXT_ALIGN_LEFT);
    static const lc_str_t GRADES[] = { LC_STR_FORTUNE_TOP, LC_STR_FORTUNE_GOOD,
                                       LC_STR_FORTUNE_FAIR };
    lc_fortune_grade_t grade = lc_fortune_grade(nav->fortune);
    lv_obj_t *row = flex_row(s_scr, 0);
    if (grade == LC_FORTUNE_TOP) {
        chip(row, NULL, T->str[GRADES[grade]], C_WHITE, C_VERMILION);
    } else if (grade == LC_FORTUNE_GOOD) {
        chip(row, NULL, T->str[GRADES[grade]], C_VERMILION_SHADE, C_VERMILION_TINT);
    } else {
        chip(row, NULL, T->str[GRADES[grade]], C_VERMILION_SHADE, C_NONE);
    }
    lv_obj_align(row, LV_ALIGN_TOP_RIGHT, -MARGIN, 42);

    // The 签纸: verse on top, then the reading under a 解签 caption.
    const lc_fortune_t *f = lc_fortune_get(L, nav->fortune);
    lv_obj_t *card = column(s_scr, 76, 8);
    lv_obj_set_style_border_color(card, lv_color_hex(C_VERMILION), 0);
    wrapped(card, F->item_strong, C_INK, f->verse, CONTENT_W - 24, 6);
    box(card, 0, 0, 120, 1, C_VERMILION_TINT, 0);
    label(card, F->caption, C_TERT, T->str[LC_STR_FORTUNE_NOTE]);
    // 11 full-width glyphs a line (165 px) plus room for a hanging mark (180 px):
    // every note (<= 33 glyphs) takes 3 lines.
    char note_buf[160];
    lc_fmt_cjk_wrap(f->note, 11, note_buf, sizeof(note_buf));
    lv_obj_t *note = wrapped(card, F->body, C_INK, note_buf, CONTENT_W - 12, 5);
    lv_obj_set_style_text_align(note, LV_TEXT_ALIGN_LEFT, 0);
}

// v runs 0..256: the seal drops from 1.6x and inks in as it lands.
static void stamp_down(void *obj, int32_t v)
{
    lv_image_set_scale(obj, 256 + (256 - v) * 154 / 256);
    lv_obj_set_style_image_opa(obj, v >= 128 ? LV_OPA_COVER : (lv_opa_t)(v * 2), 0);
}

// The drawn slip with its verse on the left and the 吉 seal (or an empty slot) on
// the right, like a signed scroll. The slip and the `reserve` px of text under it
// are centred between the header and footer; returns the slip for that text.
static lv_obj_t *seal_slip(const lc_nav_t *nav, bool stamped, bool animate, int reserve)
{
    const int seal = 60, inset = 14, verse_w = CONTENT_W - 2 * inset - seal - 14;
    lv_obj_t *slip = box(s_scr, MARGIN, 44, CONTENT_W, 92, C_WHITE, 3);
    lv_obj_add_flag(slip, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    lv_obj_set_style_border_width(slip, 1, 0);
    lv_obj_set_style_border_color(slip, lv_color_hex(C_VERMILION), 0);
    bool cjk = lc_lang_is_cjk(L);
    lv_obj_t *verse = wrapped(slip, cjk ? F->item_strong : F->value, C_INK,
                              lc_fortune_get(L, nav->fortune)->verse, verse_w, cjk ? 6 : 2);
    lv_obj_set_style_text_align(verse, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_update_layout(verse);
    int h = LV_MAX(92, lv_obj_get_height(verse) + 2 * inset);
    lv_obj_set_height(slip, h);
    lv_obj_set_y(slip, LV_MAX(44, 159 - (h + reserve) / 2));
    lv_obj_align(verse, LV_ALIGN_LEFT_MID, inset, 0);
    if (!stamped && !animate) {
        lv_obj_t *slot = box(slip, 0, 0, seal - 4, seal - 4, C_NONE, 6);
        lv_obj_set_style_border_width(slot, 1, 0);
        lv_obj_set_style_border_color(slot, lv_color_hex(C_VERMILION_TINT), 0);
        lv_obj_align(slot, LV_ALIGN_RIGHT_MID, -inset - 2, 0);
        return slip;
    }
    lv_obj_t *img = lv_image_create(slip);
    lv_image_set_src(img, &lc_img_seal);
    lv_obj_align(img, LV_ALIGN_RIGHT_MID, -inset, 0);
    if (!animate) return slip;
    stamp_down(img, 0);
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, img);
    lv_anim_set_exec_cb(&a, stamp_down);
    lv_anim_set_values(&a, 0, 256);
    lv_anim_set_duration(&a, 420);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
    lv_anim_start(&a);
    return slip;
}

static lv_obj_t *below(const lv_font_t *font, uint32_t color, const char *s, lv_obj_t *above,
                       int gap)
{
    lv_obj_t *l = wrapped(s_scr, font, color, s, CONTENT_W - 12, 5);
    lv_obj_align_to(l, above, LV_ALIGN_OUT_BOTTOM_MID, 0, gap);
    return l;
}

// Every reading is a keeper: seal it and take it along. A 中吉 adds its advice.
static void render_lantern(const lc_view_t *v)
{
    const lc_nav_t *nav = v->nav;
    const char *advice = lc_fortune_step(L, nav->fortune);
    bool done = nav->fortune_stage == LC_FORTUNE_LANTERN_STEP;
    bool animate = nav->fortune_stage == LC_FORTUNE_LANTERN_ANIMATING;
    status_title(T->str[LC_STR_LANTERN]);
    status_battery(v->battery);
    lv_obj_t *slip = seal_slip(nav, done, animate, advice ? 125 : 80);
    if (done && advice) {
        char buf[160];
        lc_fmt_cjk_wrap(advice, 11, buf, sizeof(buf));
        below(F->body, C_INK, buf, below(F->head, C_VERMILION, T->str[LC_STR_LANTERN_STEP], slip, 18), 8);
    } else {
        lv_obj_t *head = below(F->head, C_VERMILION,
                               T->str[done ? LC_STR_SEAL_DONE : LC_STR_LANTERN_SEND], slip, 26);
        if (animate) return;
        lc_str_t sub = done ? LC_STR_SEAL_KEEP
                     : v->lantern_listening ? LC_STR_LANTERN_LISTEN : LC_STR_LANTERN_USE_OK;
        below(F->body, C_SECOND, T->str[sub], head, 8);
    }
    if (done) {
        hint_t hints[] = { { KEY_OK, GESTURE_PRESS, LC_STR_HINT_BACK } };
        footer(hints, 1);
    } else {
        hint_t hints[] = { { KEY_OK, GESTURE_PRESS, LC_STR_HINT_SELECT },
                           { KEY_OK, GESTURE_HOLD, LC_STR_HINT_BACK } };
        footer(hints, 2);
    }
}

static void render_fortune(const lc_view_t *v)
{
    const lc_nav_t *nav = v->nav;
    if (nav->fortune_stage >= LC_FORTUNE_LANTERN) {
        render_lantern(v);
        return;
    }
    bool cjk = lc_lang_is_cjk(L);
    status_title(T->str[LC_STR_FORTUNE_TITLE]);
    status_battery(v->battery);

    if (nav->fortune_stage == LC_FORTUNE_OPEN && nav->fortune >= 0) {
        if (cjk) {
            fortune_stick(nav);
        } else {
            fortune_cookie_slip(nav);
        }
        hint_t hints[] = { { KEY_OK, GESTURE_PRESS, LC_STR_HINT_AGAIN },
                           { KEY_DOWN, GESTURE_PRESS, LC_STR_LANTERN } };
        footer(hints, 2);
        return;
    }
    bool drawing = nav->fortune_stage == LC_FORTUNE_DRAWING;
    fortune_vessel(cjk, drawing);
    if (drawing) {
        hint_t hints[] = { { KEY_OK, GESTURE_HOLD, LC_STR_HINT_BACK } };
        footer(hints, 1);
    } else {
        hint_t hints[] = { { KEY_OK, GESTURE_PRESS, LC_STR_HINT_DRAW },
                           { KEY_OK, GESTURE_HOLD, LC_STR_HINT_BACK } };
        footer(hints, 2);
    }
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
    case LC_PAGE_MONTH: render_month(v); break;
    case LC_PAGE_DAY: render_day(v); break;
    case LC_PAGE_YI:
    case LC_PAGE_JI: render_detail(v); break;
    case LC_PAGE_MENU: render_menu(v); break;
    case LC_PAGE_SETTINGS: render_settings(v); break;
    case LC_PAGE_DATE: render_date(v); break;
    case LC_PAGE_WIFI: render_wifi(v); break;
    case LC_PAGE_PROVISION: render_provision(v); break;
    case LC_PAGE_HELP: render_help(v); break;
    case LC_PAGE_FORTUNE: render_fortune(v); break;
    }
}
