#!/usr/bin/env python3
"""Generate the Lucky Calendar LVGL fonts and icon font.

One font family per UI language, never mixed inside a language:
  * English and 简体中文: Noto Sans CJK SC (its Latin glyphs serve English)
  * 繁體中文: Noto Sans CJK TC
Icons: Lucide (ISC) icon font.

Each language's glyph inventory comes from its main/lc_text_<lang>.c table plus
the dynamic characters the code formats at run time (digits, ASCII for Wi-Fi
names). Sources are downloaded into build/font-cache and verified by SHA-256.

Usage: pip install fonttools==4.60.1; python tools/gen_fonts.py
(needs Node.js; installs lv_font_conv 1.5.3 into the cache)
"""

from __future__ import annotations

import hashlib
import shutil
import subprocess
import sys
import tarfile
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
from check_glyphs import scan_source  # noqa: E402

CACHE = ROOT / "build" / "font-cache"
OUT_DIR = ROOT / "assets" / "fonts" / "lucky-calendar"
LV_FONT_CONV = "lv_font_conv@1.5.3"

NOTO = "https://github.com/notofonts/noto-cjk/raw/f8d157532fbfaeda587e826d4cd5b21a49186f7c/Sans/OTF"
SOURCES = {
    "NotoSansCJKsc-Regular.otf": (
        f"{NOTO}/SimplifiedChinese/NotoSansCJKsc-Regular.otf",
        "2c76254f6fc379fddfce0a7e84fb5385bb135d3e399294f6eeb6680d0365b74b",
    ),
    "NotoSansCJKsc-Medium.otf": (
        f"{NOTO}/SimplifiedChinese/NotoSansCJKsc-Medium.otf",
        "ca094f6b0001fb048ca39ddd797a0cdb0179e1e55c6561e111c49c3e6a61d7b7",
    ),
    "NotoSansCJKtc-Regular.otf": (
        f"{NOTO}/TraditionalChinese/NotoSansCJKtc-Regular.otf",
        "dce08bd4fd91aa8aa76ed8fea4b694c2dfb8550f67871e326843212ddbeb88b4",
    ),
    "NotoSansCJKtc-Medium.otf": (
        f"{NOTO}/TraditionalChinese/NotoSansCJKtc-Medium.otf",
        "2905dd3de65d7b7de764596e2294978407986f4cc0a66c9584c5b95c5aa9572e",
    ),
    "lucide-static-1.96.0.tgz": (
        "https://registry.npmjs.org/lucide-static/-/lucide-static-1.96.0.tgz",
        "55faf332b704730797ac13af8158324f35ac6e700076f9850c537d342a21ee58",
    ),
}

LANGS = {
    # lang: (text table, regular font, medium font)
    "en": ("main/lc_text_en.c", "NotoSansCJKsc-Regular.otf", "NotoSansCJKsc-Medium.otf"),
    "hans": ("main/lc_text_zh_hans.c", "NotoSansCJKsc-Regular.otf", "NotoSansCJKsc-Medium.otf"),
    "hant": ("main/lc_text_zh_hant.c", "NotoSansCJKtc-Regular.otf", "NotoSansCJKtc-Medium.otf"),
}
# Fortune texts are kept out of "all": only the styles that render them
# (CJK verse M17, note R15) carry their glyphs, which keeps Flash use small.
FORTUNES = {
    "en": "main/lc_fortune_en.c",
    "hans": "main/lc_fortune_zh_hans.c",
    "hant": "main/lc_fortune_zh_hant.c",
}

ASCII = "".join(chr(c) for c in range(0x20, 0x7F))
DIGITS = "0123456789"
# Characters the code adds around table text (separators, keycaps, units).
EXTRA = "\u00B7\u2026%:-/"

# (style name, weight, px, inventory) — inventory "all" is the full table text.
TEXT_STYLES = {
    "en": [
        ("r12", "R", 12, "all"), ("m12", "M", 12, "all"), ("m10", "M", 10, "OKHOLD"),
        ("m13", "M", 13, "all"), ("r13", "R", 13, "all"), ("r15", "R", 15, "all"),
        ("m16", "M", 16, "all"), ("r16", "R", 16, "all"),
        ("m26", "M", 26, DIGITS + ":-"), ("m76", "M", 76, DIGITS + ":"),
    ],
    "cjk": [
        ("r12", "R", 12, "all"), ("m12", "M", 12, "all"), ("m10", "M", 10, "OKHOLD"),
        ("m13", "M", 13, "all"), ("r13", "R", 13, "all"), ("r15", "R", 15, "fortune"),
        ("m16", "M", 16, "all"), ("r17", "R", 17, "all"), ("m17", "M", 17, "fortune"),
        ("m26", "M", 26, "lunar"), ("m76", "M", 76, DIGITS + ":"),
    ],
}

ICONS = {
    "chevron-up": 0xE070, "chevron-down": 0xE06D, "chevrons-up-down": 0xE211,
    "chevron-right": 0xE06F,
    "battery-low": 0xE056, "battery-medium": 0xE057, "battery-full": 0xE055,
    "battery-warning": 0xE3AC, "scissors": 0xE14E, "calendar-check": 0xE2B7,
    "calendar-days": 0xE2B9, "settings": 0xE154, "languages": 0xE0FE, "globe": 0xE0E8,
    "wifi": 0xE1AE, "wifi-off": 0xE1AF, "refresh-cw": 0xE145, "sun": 0xE178,
    "timer": 0xE1E0, "bluetooth": 0xE05C,
    "clock": 0xE087, "circle-help": 0xE082, "cookie": 0xE26B, "scroll-text": 0xE45F,
    "volume-2": 0xE1AB,
}
ICON_SIZES = {
    12: ["chevron-up", "chevron-down", "chevrons-up-down", "scissors"],
    16: ["chevron-right", "scissors", "calendar-check", "calendar-days", "settings",
         "languages", "globe", "wifi", "wifi-off", "refresh-cw", "sun", "timer", "bluetooth",
         "clock", "circle-help", "cookie", "scroll-text", "volume-2"],
    18: ["battery-low", "battery-medium", "battery-full", "battery-warning"],
}


def fetch(name: str) -> Path:
    url, digest = SOURCES[name]
    path = CACHE / name
    if not path.exists():
        CACHE.mkdir(parents=True, exist_ok=True)
        print(f"downloading {url}")
        with urllib.request.urlopen(url) as response, path.open("wb") as out:
            shutil.copyfileobj(response, out)
    actual = hashlib.sha256(path.read_bytes()).hexdigest()
    if actual != digest:
        raise SystemExit(f"{name}: SHA-256 {actual} does not match pinned {digest}")
    return path


def table_text(relative: str) -> list[str]:
    text = (ROOT / relative).read_text(encoding="utf-8")
    return ["".join(chr(c) for c in literal.codepoints) for literal in scan_source(text)]


def lunar_text(strings: list[str]) -> str:
    # Lunar line glyphs: month/day names and the leap prefix (the CJK tables
    # list them as 2-character strings; the prefix is the single 闰/閏).
    chars = set()
    for s in strings:
        if any(c in s for c in "月初十廿"):
            chars |= set(s)
    chars |= {"\u95F0", "\u958F"} & set("".join(strings))
    return "".join(sorted(chars))


def converter() -> list[str]:
    script = CACHE / "node_modules" / "lv_font_conv" / "lv_font_conv.js"
    if not script.exists():
        npm = shutil.which("npm") or "npm"
        subprocess.run([npm, "install", "--prefix", str(CACHE), LV_FONT_CONV], check=True)
    return ["node", str(script)]


def conv(font: Path, size: int, symbols: str, ranges: str | None, name: str) -> None:
    out = OUT_DIR / f"{name}.c"
    cmd = converter() + [
        "--font", str(font), "--size", str(size), "--bpp", "4", "--format", "lvgl",
        "--no-compress", "--lv-include", "lvgl.h", "--lv-font-name", name,
        "--output", str(out)]
    if symbols:
        cmd += ["--symbols", symbols]
    if ranges:
        cmd += ["--range", ranges]
    subprocess.run(cmd, check=True)
    # Keep generated sources stable: drop the converter's absolute input path.
    text = out.read_text(encoding="utf-8").replace(str(font), font.name)
    out.write_text(text, encoding="utf-8", newline="\n")
    print(f"{out.relative_to(ROOT).as_posix()}: {len(set(symbols))} symbols")


def main() -> int:
    for name in SOURCES:
        fetch(name)
    # Rebuilt every run so the subset always matches ICONS.
    lucide = CACHE / "lucide-icons.ttf"
    full = CACHE / "lucide.ttf"
    if not full.exists():
        with tarfile.open(CACHE / "lucide-static-1.96.0.tgz") as archive:
            member = archive.getmember("package/font/lucide.ttf")
            full.write_bytes(archive.extractfile(member).read())
    # lv_font_conv's parser rejects Lucide's layout tables; keep only the
    # needed outlines.
    from fontTools import subset

    options = subset.Options()
    options.layout_features = []
    options.drop_tables += ["GSUB", "GPOS", "GDEF"]
    font = subset.load_font(str(full), options)
    subsetter = subset.Subsetter(options)
    subsetter.populate(unicodes=list(ICONS.values()))
    subsetter.subset(font)
    subset.save_font(font, str(lucide), options)

    OUT_DIR.mkdir(parents=True, exist_ok=True)
    for old in OUT_DIR.glob("*.c"):
        old.unlink()

    for lang, (table, regular, medium) in LANGS.items():
        strings = table_text(table)
        all_text = "".join(sorted(set("".join(strings) + ASCII + EXTRA)))
        inventories = {
            "all": all_text,
            "lunar": "".join(sorted(set(lunar_text(strings) + DIGITS + ":-"))),
            "fortune": "".join(sorted(set(all_text + "".join(table_text(FORTUNES[lang]))))),
        }
        styles = TEXT_STYLES["en" if lang == "en" else "cjk"]
        for style, weight, size, inventory in styles:
            symbols = inventories.get(inventory, inventory)
            font = CACHE / (regular if weight == "R" else medium)
            conv(font, size, symbols, None, f"lc_font_{lang}_{style}")

    for size, names in ICON_SIZES.items():
        ranges = ",".join(f"0x{ICONS[n]:X}" for n in names)
        conv(lucide, size, "", ranges, f"lc_icons_{size}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
