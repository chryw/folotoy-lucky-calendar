**English** · [简体中文](README.zh_CN.md)

# Lucky Calendar · 黄历

A Chinese almanac (黄历) for the FoloToy AI Passport. Each day shows the
Gregorian date, the lunar date and any festival. Two detail pages list what
the day is good for (宜) and what to avoid (忌). A haircut page marks the lucky
haircut days of each month.

- Languages: English, 简体中文, 繁體中文
- Data: all of 2027 is built in; newer years download over Wi-Fi
- Controls: the three hardware keys (UP, DOWN, OK)

This branch replaces the baseline hardware-test demo. The board contract,
BSP, and repository rules are unchanged; see the
[project documentation](docs/README.md).

## Pages and keys

Holding OK goes back on every page, and on Home it opens the menu.

| Page | UP / DOWN | OK | Hold OK |
| --- | --- | --- | --- |
| Home: date, lunar date, festival | Previous / next day | Open 宜 | Menu |
| 宜 Good for | Scroll; past the end opens 忌 | Haircut days | Home |
| 忌 Avoid | Scroll; above the top returns to 宜 | Haircut days | Home |
| Haircut days | Previous / next month | — | Back to the page it came from |
| Menu | Choose | Open | Back |
| Settings | Choose | Change or open | Back |

The menu has **Back to today**, **Haircut days** and **Settings**. Settings
covers language, date and time, time zone (default US Pacific), Wi-Fi,
almanac update, brightness and screen-off delay.

The 宜 and 忌 lists use 17 plain categories, such as Wedding, Travel and Move
house, instead of the dozens of classical terms. Chinese shows them in a
two-column grid. English shows one item per line and scrolls, so items never
wrap.

A day is a haircut day when its 宜 list contains 理发 or 剃头 and its 忌 list
contains neither.

## Date, time and Wi-Fi

The date comes from internet time (SNTP) once Wi-Fi is set up. It can also be
set by hand under **Settings → Date**.

Set up Wi-Fi under **Settings → Wi-Fi → Set up via Bluetooth**:

1. In WeChat, open the mini program **蓝牙配网-FoloToy AI PASSPORT**.
2. Pick the device **BLUFI_FoloPassport**.
3. Enter a 2.4 GHz network.

The device stores the network, syncs the time and checks for new almanac data
once a day while it is awake. **Sync now** and **Update data** run the same
steps on demand.

## Almanac data

`data/almanac/<year>.bin` holds one compact file per year (about 4.4 KB). Each
file stores the lunar date, festival, 宜/忌 categories and haircut flag for
every day.

The firmware embeds 2027. Updates download the current and next year from
this repository and keep them in NVS after a checksum check. A file replaces
the stored copy only when its revision is newer.

The files come from [6tail/lunar-python](https://github.com/6tail/lunar-python)
(MIT), which follows the 协纪辨方书 rules used by common almanac sites. The
2027-02-06 entry was checked against laohuangli.org.

To regenerate or add a year:

```bash
pip install lunar_python==1.5.2
python tools/gen_almanac.py 2027 2028
```

Raise `DATA_REVISION` in `tools/gen_almanac.py` when changing published data,
so devices replace their stored copy.

## Fonts and icons

Text uses Noto Sans CJK, sans-serif only. English and 简体中文 use the SC
font. 繁體中文 uses the TC font, so each language renders in one family with
no mixed glyphs. Icons come from [Lucide](https://lucide.dev). Both are
subset to the exact characters in `main/lc_text_*.c`.

To regenerate after changing UI text:

```bash
python tools/gen_fonts.py
```

The script downloads pinned sources into `build/font-cache/` and needs Node.js
for `lv_font_conv`. Sources and licenses are listed in
[assets/README.md](assets/README.md#lucky-calendar-fonts-and-icons).

## Build and test

Use ESP-IDF 5.5.3. The official Docker image works on any host:

```bash
docker run --rm -v "$PWD":/project -w /project espressif/idf:v5.5.3 \
  bash -lc "./tools/validate.sh"
```

`--static` runs the repository checks, glyph coverage and host tests:

- `tests/test_lucky_calendar.c`: calendar math, data files, navigation and
  text formats.
- `tests/test_lucky_calendar_fonts.py`: per-language glyph coverage, icon
  glyphs and text width against the layout.

`--firmware` builds the merged image `FoloToy-AI-Passport-full.bin`. To
flash it, see [build and test](docs/development/engineering/build-and-test.md).

## Source map

| Path | Role |
| --- | --- |
| `main/main.c` | Events, keys, power and screen sleep |
| `main/lc_ui.c` | All screens (LVGL) |
| `main/lc_nav.c` | Page navigation state machine |
| `main/lc_almanac.c` | Data parsing, lookup and haircut queries |
| `main/lc_calendar.c`, `main/lc_format.c` | Date math and localized text |
| `main/lc_text_*.c` | UI text, one file per language |
| `main/lc_net.c`, `main/lc_blufi_security.c` | Wi-Fi, SNTP, data download and BLUFI setup |
| `main/lc_store.c`, `main/lc_time.c` | Saved settings and clock |
| `tools/gen_almanac.py`, `tools/gen_fonts.py` | Data and font generators |
