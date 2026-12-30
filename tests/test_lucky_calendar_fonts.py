#!/usr/bin/env python3
"""Lucky Calendar font checks: per-language glyph coverage and text fit.

* Each UI language draws only from its own generated fonts (one family per
  language), and every character of its text table is present in each of them.
* Fixed strings fit the space the UI reserves (widths from the fonts' advance
  widths, matching the layout constants in main/lc_ui.c). English 宜/忌 rows
  must never need to wrap.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from check_glyphs import scan_source  # noqa: E402

FONT_DIR = ROOT / "assets" / "fonts" / "lucky-calendar"
GLYPH_RE = re.compile(r"\{\.bitmap_index = \d+, \.adv_w = (\d+),")
CMAP_RE = re.compile(
    r"\.range_start = (\d+), \.range_length = (\d+), \.glyph_id_start = (\d+),\s*"
    r"\.unicode_list = (\w+), \.glyph_id_ofs_list = (\w+), \.list_length = (\d+), "
    r"\.type = (\w+)")
FAMILY = {"en": "NotoSansCJKsc", "hans": "NotoSansCJKsc", "hant": "NotoSansCJKtc"}
TABLES = {"en": "lc_text_en.c", "hans": "lc_text_zh_hans.c", "hant": "lc_text_zh_hant.c"}
FORTUNES = {"en": "lc_fortune_en.c", "hans": "lc_fortune_zh_hans.c",
            "hant": "lc_fortune_zh_hant.c"}
# Styles that render fortune text: EN message R16; CJK verse M17 and reading R15.
FORTUNE_STYLES = {"en": ["r16"], "hans": ["r15", "m17"], "hant": ["r15", "m17"]}
CLOSING = "，。、；：…"
FULL_STYLES = {"en": ["r12", "m12", "m13", "r13", "r15", "m16", "r16"],
               "hans": ["r12", "m12", "m13", "r13", "r15", "m16", "r17", "m17"],
               "hant": ["r12", "m12", "m13", "r13", "r15", "m16", "r17", "m17"]}

errors: list[str] = []


class Font:
    def __init__(self, name: str):
        self.name = name
        self.text = (FONT_DIR / f"{name}.c").read_text(encoding="utf-8")
        adv = [int(a) / 16 for a in GLYPH_RE.findall(self.text)]
        self.adv: dict[int, float] = {}
        for start, length, gid, ulist, ofs, count, kind in CMAP_RE.findall(self.text):
            start, length, gid, count = int(start), int(length), int(gid), int(count)
            unicode = self.array(ulist) if ulist != "NULL" else None
            offsets = self.array(ofs) if ofs != "NULL" else None
            if kind.endswith("FORMAT0_TINY"):
                pairs = [(start + i, gid + i) for i in range(length)]
            elif kind.endswith("FORMAT0_FULL"):
                pairs = [(start + i, gid + offsets[i]) for i in range(length)]
            elif kind.endswith("SPARSE_TINY"):
                pairs = [(start + unicode[i], gid + i) for i in range(count)]
            else:
                pairs = [(start + unicode[i], gid + offsets[i]) for i in range(count)]
            for cp, g in pairs:
                self.adv[cp] = adv[g]

    def array(self, name: str) -> list[int]:
        match = re.search(rf"{name}\[\]\s*=\s*\{{([^}}]*)\}}", self.text)
        return [int(v, 0) for v in re.findall(r"0x[0-9a-fA-F]+|\d+", match.group(1))]

    def width(self, s: str) -> float:
        return sum(self.adv.get(ord(c), 0) for c in s)

    def missing(self, s: str) -> set[str]:
        return {c for c in s if c >= " " and ord(c) not in self.adv}


def table(lang: str) -> list[str]:
    text = (ROOT / "main" / TABLES[lang]).read_text(encoding="utf-8")
    return ["".join(chr(c) for c in lit.codepoints) for lit in scan_source(text)]


def fit(font: Font, s: str, limit: float, what: str) -> None:
    w = font.width(s)
    if w > limit:
        errors.append(f"{font.name}: {what} {s!r} is {w:.0f}px, limit {limit:.0f}px")


def fortunes(lang: str) -> list[tuple[str, str | None]]:
    """(verse, note) pairs of a fortune table; note is None in English."""
    text = (ROOT / "main" / FORTUNES[lang]).read_text(encoding="utf-8")
    pairs = re.findall(r'\{ "((?:[^"\\]|\\.)*)", (?:"((?:[^"\\]|\\.)*)"|NULL) \}', text)
    return [(v.replace("\\n", "\n"), n or None) for v, n in pairs]


def cjk_wrap(s: str, per_line: int) -> list[str]:
    """Mirror of lc_fmt_cjk_wrap: closing punctuation hangs on the line before."""
    lines, line = [], ""
    for c in s:
        if len(line.rstrip(CLOSING)) >= per_line and c not in CLOSING:
            lines.append(line)
            line = ""
        line += c
    return lines + [line]


def literal(lang: str, key: str) -> str:
    """The string assigned to `[KEY] = "..."` in a language table."""
    text = (ROOT / "main" / TABLES[lang]).read_text(encoding="utf-8")
    match = re.search(rf"\[{key}\] = \"((?:[^\"\\]|\\.)*)\"", text)
    body = match.group(1)
    return re.sub(r"\\u([0-9A-Fa-f]{4})", lambda m: chr(int(m.group(1), 16)), body)


def block(lang: str, field: str) -> list[str]:
    text = (ROOT / "main" / TABLES[lang]).read_text(encoding="utf-8")
    match = re.search(rf"\.{field} = \{{(.*?)\}},", text, re.DOTALL)
    values = re.findall(r"\"((?:[^\"\\]|\\.)*)\"", match.group(1))
    return [re.sub(r"\\u([0-9A-Fa-f]{4})", lambda m: chr(int(m.group(1), 16)), v) for v in values]


def check_coverage() -> None:
    for lang, styles in FULL_STYLES.items():
        chars = "".join(table(lang))
        for style in styles:
            font = Font(f"lc_font_{lang}_{style}")
            if f"{FAMILY[lang]}-" not in font.text:
                errors.append(f"{font.name}: not generated from {FAMILY[lang]}")
            missing = font.missing(chars)
            if missing:
                errors.append(f"{font.name}: missing {''.join(sorted(missing))!r}")
        texts = "".join(v + (n or "") for v, n in fortunes(lang))
        if len(fortunes(lang)) != 32:
            errors.append(f"{lang}: expected 32 fortunes, parsed {len(fortunes(lang))}")
        for style in FORTUNE_STYLES[lang]:
            font = Font(f"lc_font_{lang}_{style}")
            if font.missing(texts):
                errors.append(f"{font.name}: fortune text missing "
                              f"{''.join(sorted(font.missing(texts)))!r}")
        for style, needed in (("m76", "0123456789"), ("m10", "OKHOLD"), ("m26", "0123456789-:")):
            font = Font(f"lc_font_{lang}_{style}")
            if font.missing(needed):
                errors.append(f"{font.name}: missing {''.join(sorted(font.missing(needed)))!r}")
        if lang != "en":
            lunar = Font(f"lc_font_{lang}_m26")
            names = "".join(block(lang, "lunar_month") + block(lang, "lunar_day"))
            names += literal(lang, "LC_STR_LEAP_PREFIX")
            if lunar.missing(names):
                errors.append(f"{lunar.name}: missing {''.join(sorted(lunar.missing(names)))!r}")


CONTENT_W = 192
ICON_W = 12      # lc_icons_12 advance
KEY_PAD = 3 * 2 + 2
KEY_MIN = 18
MARK_W = {"press": 0, "double": 10, "hold": 11}
COMBO_GAP = 3
LABEL_GAP = 4
SEGMENT_GAP = 12
FOOTER_W = CONTENT_W + 8


def combo_width(lang: str, key: str, gesture: str) -> float:
    content = Font(f"lc_font_{lang}_m10").width("OK") if key == "OK" else ICON_W
    cap = max(KEY_MIN, content + KEY_PAD)
    return cap + (COMBO_GAP + MARK_W[gesture] if MARK_W[gesture] else 0)


def footer_width(lang: str, segments: list[tuple[str, str, str | None]]) -> float:
    caption = Font(f"lc_font_{lang}_r12")
    total = 0.0
    for i, (key, gesture, label) in enumerate(segments):
        total += combo_width(lang, key, gesture) + (SEGMENT_GAP if i else 0)
        if label:
            total += LABEL_GAP + caption.width(literal(lang, label))
    return total


FOOTERS = [
    [("updown", "press", None), ("OK", "press", "LC_STR_HINT_SELECT"),
     ("OK", "hold", "LC_STR_HINT_BACK")],
    [("updown", "press", None), ("OK", "press", "LC_STR_HINT_NEXT"),
     ("OK", "hold", "LC_STR_HINT_CANCEL")],
    [("updown", "press", None), ("OK", "press", "LC_STR_HINT_SAVE"),
     ("OK", "hold", "LC_STR_HINT_CANCEL")],
    [("OK", "hold", "LC_STR_HINT_STOP")],
    [("OK", "press", "LC_STR_HINT_DRAW"), ("OK", "hold", "LC_STR_HINT_BACK")],
    [("OK", "press", "LC_STR_HINT_AGAIN"), ("down", "press", "LC_STR_LANTERN")],
]
HELP_ROWS = ("LC_STR_HELP_DAY", "LC_STR_HELP_MONTH", "LC_STR_HELP_OPEN", "LC_STR_HELP_BACK",
             "LC_STR_HELP_TODAY", "LC_STR_HELP_HAIRCUT", "LC_STR_HELP_FORTUNE",
             "LC_STR_HELP_PAGES")
HELP_KEYS_W = 82


def check_fit() -> None:
    for lang in ("en", "hans", "hant"):
        cjk = lang != "en"
        f = {s: Font(f"lc_font_{lang}_{s}") for s in FULL_STYLES[lang]}
        fit(f["m13"], literal(lang, "LC_STR_LANTERN"), 140, "lantern title")
        for key in ("LC_STR_LANTERN_LISTEN", "LC_STR_LANTERN_USE_OK"):
            fit(f["r15"], literal(lang, key), CONTENT_W, "lantern prompt")
        for key in ("LC_STR_LANTERN_SEND", "LC_STR_LANTERN_STEP", "LC_STR_SEAL_DONE"):
            fit(f["m16"], literal(lang, key), CONTENT_W, "seal heading")
        fit(f["r15"], literal(lang, "LC_STR_SEAL_KEEP"), CONTENT_W, "seal prompt")
        if cjk:
            source = (ROOT / "main" / FORTUNES[lang]).read_text(encoding="utf-8")
            action_table = source.split("LC_FORTUNE_STEPS_", 1)[1]
            for lit in scan_source(action_table):
                action = "".join(chr(c) for c in lit.codepoints)
                lines = cjk_wrap(action, 11)
                if f["r15"].missing(action) or len(lines) > 3:
                    errors.append(f"{lang}: unreadable lantern advice {action!r}")
                for line in lines:
                    fit(f["r15"], line, CONTENT_W - 12, "lantern advice")
        item, strong = (f["r17"], f["m17"]) if cjk else (f["r16"], f["m16"])
        # 宜/忌 cells: CJK half-column minus the bullet; English full row minus bullet and scrollbar.
        limit = (CONTENT_W - 12) // 2 - 13 if cjk else CONTENT_W - 29
        for name in block(lang, "category") + [literal(lang, "LC_STR_JI_ALL")]:
            fit(item, name, limit, "宜/忌 item")
            fit(strong, name, limit, "宜/忌 item (highlighted)")
        # The empty note spans both CJK columns.
        fit(item, literal(lang, "LC_STR_NOTHING_LISTED"), CONTENT_W - 13 if cjk else limit,
            "宜/忌 empty note")
        for name in block(lang, "festival"):
            fit(f["m13"], name, CONTENT_W - 24, "festival chip")
        weekdays = block(lang, "weekday")
        abbrs = block(lang, "weekday_abbr")
        wide = lambda font, values: max(values, key=font.width)  # noqa: E731
        fmt = lambda key, *args: literal(lang, key).replace("%%", "%") % args  # noqa: E731
        if cjk:
            fit(f["r15"], fmt("LC_STR_GREG_LINE_FMT", 2027, 12, wide(f["r15"], weekdays)),
                CONTENT_W, "date line")
            lunar = Font(f"lc_font_{lang}_m26")
            longest = (literal(lang, "LC_STR_LEAP_PREFIX") + wide(lunar, block(lang, "lunar_month"))
                       + wide(lunar, block(lang, "lunar_day")))
            fit(lunar, longest, CONTENT_W, "lunar line")
            fit(f["r15"], fmt("LC_STR_DETAIL_STATUS_FMT", 12, 30, longest), CONTENT_W, "detail date")
            fit(f["r13"], fmt("LC_STR_NEXT_GOOD_FMT", 12, 30, wide(f["r13"], abbrs)), CONTENT_W,
                "next good day")
            fit(f["m16"], fmt("LC_STR_MONTH_TITLE_FMT", 2027, 12), CONTENT_W, "month title")
        else:
            months = block(lang, "month_abbr")
            fit(f["r15"], fmt("LC_STR_GREG_LINE_FMT", wide(f["r15"], months), 2027,
                              wide(f["r15"], weekdays)), CONTENT_W, "date line")
            for key in ("LC_STR_LUNAR_FMT", "LC_STR_LUNAR_LEAP_FMT"):
                fit(f["m16"], fmt(key, 12, 30), CONTENT_W, "lunar line")
            short = max((fmt(k, 12, 30) for k in ("LC_STR_LUNAR_SHORT_FMT",
                                                   "LC_STR_LUNAR_SHORT_LEAP_FMT")), key=f["m13"].width)
            fit(f["r15"], fmt("LC_STR_DETAIL_STATUS_FMT", wide(f["r15"], months), 30, short),
                CONTENT_W, "detail date")
            fit(f["m16"], fmt("LC_STR_MONTH_TITLE_FMT", wide(f["m16"], block(lang, "month_long")),
                              2027), CONTENT_W, "month title")
            fit(f["r13"], fmt("LC_STR_NEXT_GOOD_FMT", wide(f["r13"], months), 30,
                              wide(f["r13"], abbrs)), CONTENT_W, "next good day")
        # Haircut card: scissors + title on the left, month count right-aligned.
        count_w = f["r12"].width(fmt("LC_STR_MONTH_COUNT_FMT", 31))
        title_end = 28 + f["m13"].width(literal(lang, "LC_STR_HAIRCUT_TITLE"))
        if title_end + 6 > CONTENT_W - 10 - count_w:
            errors.append(f"{lang}: haircut title and month count overlap")
        fit(f["m13"], literal(lang, "LC_STR_HAIRCUT_DAY"), CONTENT_W - 60, "haircut chip")
        for key in HELP_ROWS:
            fit(f["r13"], literal(lang, key), CONTENT_W - HELP_KEYS_W, "help row")
        for key in ("LC_STR_HELP_CALENDAR", "LC_STR_HELP_SHORTCUTS", "LC_STR_HELP_DETAILS"):
            fit(f["r12"], literal(lang, key), CONTENT_W, "help section")
        for key in ("LC_STR_PAGE_MONTH", "LC_STR_PAGE_DAY", "LC_STR_PAGE_ALMANAC", "LC_STR_MENU_TITLE", "LC_STR_MENU_SETTINGS",
                    "LC_STR_DATE_TITLE", "LC_STR_PROV_TITLE", "LC_STR_SET_HELP",
                    "LC_STR_FORTUNE_TITLE"):
            fit(f["m13"], literal(lang, key), 140, "status title")
        for key in ("LC_STR_TODAY", "LC_STR_DATE_NOT_SET"):
            fit(f["m13"], literal(lang, key), CONTENT_W - 20, "day tag")
        fit(f["m16"], literal(lang, "LC_STR_NO_DATA_FMT").replace("%d", "2027"), CONTENT_W, "no data")
        for key in ("LC_STR_YI_TITLE", "LC_STR_JI_TITLE"):
            fit(f["m16"], literal(lang, key), 120, "detail title")
        # List rows: label from x 36; values right-aligned in [110, 198].
        for key in ("LC_STR_MENU_TODAY", "LC_STR_SET_HELP", "LC_STR_MENU_SETTINGS",
                    "LC_STR_MENU_HAIRCUT", "LC_STR_FORTUNE_TITLE",
                    "LC_STR_WIFI_SYNC", "LC_STR_WIFI_SETUP", "LC_STR_WIFI_FORGET"):
            fit(f["r15"], literal(lang, key), 162, "list row")
        value_sets = {
            "LC_STR_SET_LANGUAGE": block(lang, "language"),
            "LC_STR_SET_DATE": ["2027-12-30", literal(lang, "LC_STR_WIFI_NOT_SET")],
            "LC_STR_SET_TZ": block(lang, "timezone"),
            "LC_STR_SET_WIFI": [literal(lang, k) for k in (
                "LC_STR_WIFI_NOT_SET", "LC_STR_WIFI_SAVED", "LC_STR_WIFI_CONNECTING",
                "LC_STR_WIFI_CONNECTED", "LC_STR_WIFI_FAILED")],
            "LC_STR_SET_UPDATE": ["2027-2028"] + [literal(lang, k) for k in (
                "LC_STR_UPD_CHECKING", "LC_STR_UPD_UPDATED", "LC_STR_UPD_LATEST",
                "LC_STR_UPD_NO_WIFI", "LC_STR_UPD_FAILED", "LC_STR_UPD_NONE")],
            "LC_STR_SET_BRIGHTNESS": ["100%"],
            "LC_STR_SET_SLEEP": [literal(lang, "LC_STR_ALWAYS_ON"),
                                 literal(lang, "LC_STR_SLEEP_MIN_FMT").replace("%d", "10")],
            "LC_STR_SET_SOUND": [literal(lang, k) for k in (
                "LC_STR_SOUND_OFF", "LC_STR_SOUND_LOW", "LC_STR_SOUND_HIGH")],
        }
        for key, values in value_sets.items():
            label_end = 36 + f["r15"].width(literal(lang, key))
            for value in values:
                w = f["r13"].width(value)
                if w > 88 or label_end + 6 > 198 - w:
                    errors.append(f"{lang}: settings row {key} label and value {value!r} overlap")
        # Fortune page: prompt and status lines, then the note itself.
        for key in ("LC_STR_FORTUNE_PROMPT", "LC_STR_FORTUNE_DRAWING"):
            fit(f["r15"], literal(lang, key), CONTENT_W, "fortune prompt")
        if cjk:
            fit(f["m16"], literal(lang, "LC_STR_FORTUNE_NO_FMT").replace("%d", "32"), 120,
                "stick number")
            for key in ("LC_STR_FORTUNE_TOP", "LC_STR_FORTUNE_GOOD", "LC_STR_FORTUNE_FAIR"):
                fit(f["m13"], literal(lang, key), CONTENT_W - 140, "fortune grade")
            for verse, note in fortunes(lang):
                for line in verse.split("\n"):
                    fit(f["m17"], line, CONTENT_W - 24, "fortune verse")
                lines = cjk_wrap(note, 11)
                if len(lines) > 3:
                    errors.append(f"{lang}: fortune note takes {len(lines)} lines: {note!r}")
                for line in lines:
                    fit(f["r15"], line, CONTENT_W - 12, "fortune note line")
        else:
            fit(f["r12"], literal(lang, "LC_STR_FORTUNE_NOTE"), CONTENT_W, "lucky numbers")
            for verse, _ in fortunes(lang):
                # The slip wraps the message in 168 px; three lines fit above the numbers.
                fit(f["r16"], verse, 3 * 168 * 0.85, "fortune message")
        for segments in FOOTERS:
            w = footer_width(lang, segments)
            if w > FOOTER_W:
                errors.append(f"{lang}: footer {segments} is {w:.0f}px, limit {FOOTER_W}px")


def check_icons() -> None:
    header = (ROOT / "main" / "lc_fonts.h").read_text(encoding="utf-8")
    macros = {}
    for name, escaped, cp in re.findall(
            r"#define (LC_ICON_\w+)\s+\"((?:\\x[0-9A-Fa-f]{2})+)\"\s*//\s*U\+([0-9A-F]+)", header):
        decoded = bytes(int(b, 16) for b in escaped.split("\\x")[1:]).decode("utf-8")
        if decoded != chr(int(cp, 16)):
            errors.append(f"{name}: bytes do not encode U+{cp}")
        macros[name] = int(cp, 16)
    ui = (ROOT / "main" / "lc_ui.c").read_text(encoding="utf-8")
    sizes = {size: Font(f"lc_icons_{size}") for size in (12, 16, 18)}
    for name, cp in macros.items():
        used = [int(s) for s in re.findall(rf"lc_icons_(\d+)[^;]*{name}\b", ui)]
        if name == "LC_ICON_SCISSORS":
            used += [12]  # haircut chip, month marks and card
        if name.startswith("LC_ICON_BATTERY"):
            used.append(18)
        if name in ("LC_ICON_LANGUAGES", "LC_ICON_CALENDAR_DAYS", "LC_ICON_GLOBE", "LC_ICON_WIFI",
                    "LC_ICON_REFRESH", "LC_ICON_SUN", "LC_ICON_TIMER", "LC_ICON_CALENDAR_CHECK",
                    "LC_ICON_SETTINGS", "LC_ICON_BLUETOOTH", "LC_ICON_WIFI_OFF",
                    "LC_ICON_CIRCLE_HELP", "LC_ICON_SCISSORS", "LC_ICON_COOKIE",
                    "LC_ICON_SCROLL_TEXT", "LC_ICON_VOLUME"):
            used.append(16)
        for size in set(used):
            if cp not in sizes[size].adv:
                errors.append(f"lc_icons_{size}: missing {name} (U+{cp:04X})")


def main() -> int:
    check_coverage()
    check_fit()
    check_icons()
    if errors:
        for error in errors:
            print(f"ERROR: {error}", file=sys.stderr)
        return 1
    print("test_lucky_calendar_fonts: PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
