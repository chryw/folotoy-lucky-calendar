**English** · [简体中文](README.zh_CN.md)

# Lucky Calendar · 黄历

A Chinese almanac for lunar dates, festivals, daily Favor and Avoid, and lucky
haircut days. Draw a fortune stick or open a fortune cookie, then make a steady
sound or press OK to mark your note with a vermilion seal.

For FoloToy AI Passport (Standard and Motion). Works offline in English,
简体中文, and 繁體中文, with calendar data for 2023–2031 and optional Wi-Fi updates.

[Try in your browser](https://apsimulator.folotoy.com/?play=403) ·
[View on FoloToy](https://ai-passport.folotoy.com/plays/403/) ·
[Quick start](docs/development/release/lucky-calendar/how-to-play.en.txt) ·
[Download firmware](https://github.com/chryw/folotoy-lucky-calendar/releases)

## Preview

<p align="center">
  <a href="assets/images/lucky-calendar/lucky-calendar-cover.en.png"><img src="assets/images/lucky-calendar/lucky-calendar-cover.en.png" width="340" alt="Chinese Almanac cover showing the Gregorian and lunar dates for Lunar New Year 2027"></a>
  <a href="assets/images/lucky-calendar/lucky-calendar-almanac.en.png"><img src="assets/images/lucky-calendar/lucky-calendar-almanac.en.png" width="340" alt="The daily almanac shows Favor and Avoid on separate pages"></a>
</p>
<p align="center">
  <a href="assets/images/lucky-calendar/lucky-calendar-haircut.en.png"><img src="assets/images/lucky-calendar/lucky-calendar-haircut.en.png" width="340" alt="Scissors mark February's lucky haircut days in the month view"></a>
  <a href="assets/images/lucky-calendar/lucky-calendar-fortune.en.png"><img src="assets/images/lucky-calendar/lucky-calendar-fortune.en.png" width="340" alt="An opened fortune cookie and the prompt to stamp its message"></a>
</p>

## Pages and keys

The pages form three levels: month → day → 宜 / 忌. Press OK to select or go
deeper and hold OK to go back. On any calendar page, double-click UP to jump to
today and double-click DOWN to open the month with haircut days marked. On the
day page, hold UP to draw a fortune. Double-clicks are hard to time on this
keypad, so the menu also opens haircut days and the fortune. The app starts on
the month calendar. Calendar pages show no key hints; the full guide
is in **Settings → How to use**.

| Page | UP / DOWN | OK | Hold OK |
| --- | --- | --- | --- |
| Month calendar | Previous / next day; hold for previous / next month | Open the day | Exit haircut mode, then menu |
| Day: date, lunar date, festival, haircut day, time | Previous / next day; hold UP for a fortune | Open 宜 | Month |
| 宜 Favor | Scroll; past the end opens 忌 | — | Day |
| 忌 Avoid | Scroll; above the top returns to 宜 | — | Day |
| Fortune | From a note, DOWN opens the seal | Draw; on a note, draw again | Back |
| Seal | — | Stamp without the mic; return from the sealed note | Return to the note |
| Menu | Choose | Open | Back |
| Settings | Choose | Change or open | Back |

UP and DOWN wait about 300 ms after a press to tell a single press from a
double click, so a quick second press counts as the shortcut rather than a
second step.

List footers draw each key as an outlined keycap. A gesture is a vermilion mark
after the key: two dots mean double-click and a bar means hold.

Every page uses the same layout: the page name (Month, Day, Almanac or a
settings page) at top left, the battery at top right, then the month or date
being viewed. Today is always marked in solid vermilion: a filled disc in the
month grid and a **Today** tag on the day page.

The month and day pages share one selected date. In the month grid, an ink
ring marks the selected date and weekends use deep red digits. Below the grid
the selected date and its lunar date appear, with its festival if any. In
haircut mode, haircut days have jade digits with a small scissors mark, and a
card below the grid shows the same mark, the month's count and the next
haircut day.

The 宜 / 忌 pages show the date and lunar date under the page name, then the
**Favor** or **Avoid** heading with the page number.

The menu has **Back to today**, **Haircut days**, the fortune (**Fortune
cookie** in English, **抽签** in Chinese) and **Settings**. Settings covers
language, day page design, date and time, time zone (default US Pacific),
Wi-Fi, almanac update, brightness, screen-off delay, sound and **How to use**. Both day
designs keep the date group (date, lunar date, and the Today, festival and
haircut tags) on top and the time below; **Date** enlarges the day of month and
**Clock** enlarges the time. Both designs mark
festivals in vermilion and haircut days in jade, and show the Gregorian date
in red on [nationwide U.S. federal holidays][us-holidays], including observed
days when a holiday falls on the weekend. The clock stays its usual color.

[us-holidays]: https://www.opm.gov/policy-data-oversight/pay-leave/federal-holidays/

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

The firmware embeds 2023–2031 (about 39 KiB total). Updates check the current
and next year in this repository. A newer revision can override a bundled
year after validation; the firmware keeps up to two downloads in NVS
without removing the built-in data.

The files come from [6tail/lunar-python](https://github.com/6tail/lunar-python)
(MIT), which follows the 协纪辨方书 rules used by common almanac sites. The
2027-02-06 entry was checked against laohuangli.org. Future lunar dates and
almanac entries can be generated in advance; recommendations may differ
from other almanacs.

To regenerate or add a year:

```bash
pip install lunar_python==1.5.2
python tools/gen_almanac.py 2023 2024 2025 2026 2027 2028 2029 2030 2031
```

Raise `DATA_REVISION` in `tools/gen_almanac.py` when changing published data,
so devices replace their stored copy.

## Fortune

English uses an American restaurant fortune cookie: press OK to crack it open
and read a one-line message on a paper slip with six lucky numbers. Chinese
uses 抽签 instead: press OK to shake the 签筒, then read the stick number, its
grade, a four-character verse and a short 解签 reading. The Chinese sticks are
about home feng shui: light, tidiness, plants, airflow and seating.

All 32 messages per language are original. Following common advice for
fortune writing, they stay short and positive, avoid promises about money,
health or relationships, and turn any hurdle into a practical next step.
Chinese grades are 上上, 上吉 and 中吉 only; a 中吉 names a small obstacle
together with how to handle it. A new draw never repeats the previous one.

With the note open, press **DOWN** to seal it. Make a steady sound (a puff or
hum works if loud enough), or press **OK**, and a red 吉 seal stamps the note
with a chime. Every reading is a keeper, so the sealed note is yours to take
along; a 中吉 stick also shows the reading's practical advice.
Hold **OK** to return to the same note. The mic listens for about five seconds
only on this screen and reacts to sound level, not words. No audio is saved
or sent anywhere.

## Sound

Short effects play through the speaker: a paper tick for each day, a page
turn for months and 宜 / 忌, wood taps to open and go back, a rising chime for
today, a snip for haircut days, a cookie crunch or 签筒 rattle for the
fortune. They are synthesized on the device, so no audio files are stored.
**Settings → Sound** sets Off, Low (default) or High. The codec sleeps after a
few seconds of silence.

## Fonts and icons

Text uses Noto Sans CJK, sans-serif only. English and 简体中文 use the SC
font. 繁體中文 uses the TC font, so each language renders in one family with
no mixed glyphs. Icons come from [Lucide](https://lucide.dev). Both are
subset to the exact characters in `main/lc_text_*.c`; the Chinese fortune
texts in `main/lc_fortune_*.c` are added only to the two styles that render
them.

The fortune cookie and 签筒 pictures are drawn by
`tools/gen_fortune_art.py` (Pillow) into
`assets/images/lucky-calendar/`; see
[assets/README.md](assets/README.md#lucky-calendar-fortune-art).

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

- `tests/test_lucky_calendar.c`: calendar math, data files, navigation, text
  formats, fortune draws and sound effects.
- `tests/test_lucky_calendar_fonts.py`: per-language glyph coverage, icon
  glyphs and text width against the layout.

`--firmware` exports `build/lucky-calendar-full.bin`, a byte-for-byte copy of the
verified `FoloToy-AI-Passport-full.bin` used by the tooling. To flash it, see
[build and test](docs/development/engineering/build-and-test.md).

## Source map

This branch replaces the baseline hardware-test demo. The board contract,
BSP, and repository rules are unchanged; see the
[project documentation](docs/README.md).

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
| `main/lc_fortune*.c` | Fortune messages and draw |
| `main/lc_sfx.c`, `main/lc_audio.c` | Sound effect synthesis and playback task |
| `tools/gen_almanac.py`, `tools/gen_fonts.py`, `tools/gen_fortune_art.py` | Data, font and picture generators |

## Community listing

The [build pipeline](docs/development/ci/CI-build-and-release.md#community-preview)
packages the verified merged firmware, the title and opening description
from each README, the standalone quick starts, and the same
[localized cover and gallery](assets/README.md#lucky-calendar-listing-artwork)
shown above. Publish with **Both editions (Standard + Motion)**.
