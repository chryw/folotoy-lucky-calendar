#!/usr/bin/env python3
"""Generate Lucky Calendar yearly almanac files from the 6tail lunar library.

Each output file is the unit bundled in firmware and downloaded by the device
update. The device only stores category bit masks, festival IDs and lunar dates,
so new data never needs glyphs the bundled fonts lack.

Usage:
    pip install lunar_python==1.5.2
    python tools/gen_almanac.py 2023 2024 2025 2026 2027 2028 2029 2030 2031
"""

from __future__ import annotations

import argparse
import datetime as dt
import struct
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = ROOT / "data" / "almanac"

MAGIC = b"LKCL"
FORMAT_VERSION = 1
RECORD_SIZE = 12
# Bump when regenerated data changes so devices replace an older copy.
DATA_REVISION = 1

# Order defines the bit index and the on-screen order. Keep in sync with
# LC_CAT_* in main/lc_almanac.h.
CATEGORIES: list[tuple[str, tuple[str, ...]]] = [
    ("wedding", ("嫁娶", "纳采", "订盟", "冠笄", "问名", "纳婿", "归宁", "合帐", "裁衣")),
    ("prayer", ("祭祀", "祈福", "开光", "斋醮", "安香", "求嗣", "塑绘", "造庙", "普渡", "谢土", "解除", "酬神")),
    ("travel", ("出行", "赴任", "归岫", "乘船")),
    ("move", ("入宅", "移徙", "出火", "进人口", "分居")),
    ("ground", ("动土", "起基", "掘井", "开池", "开渠", "放水", "筑堤", "塞穴", "平治道涂", "造桥", "定磉")),
    ("build", ("修造", "上梁", "竖柱", "盖屋", "拆卸", "安门", "作梁", "补垣", "坏垣", "破屋", "修饰垣墙",
               "造仓", "架马", "合脊", "开柱眼", "修门", "作灶", "安碓磑", "开厕")),
    ("business", ("开市", "挂匾", "开仓", "出货财")),
    ("trade", ("交易", "立券", "纳财", "置产")),
    ("bed", ("安床",)),
    ("funeral", ("安葬", "入殓", "成服", "除服", "移柩", "行丧", "修坟", "立碑", "开生坟", "合寿木", "破土", "启钻")),
    ("medical", ("治病", "求医", "针灸", "探病", "经络")),
    ("haircut", ("理发", "整手足甲")),
    ("farming", ("栽种", "纳畜", "牧养", "造畜稠", "教牛马", "伐木", "畋猎", "捕捉", "结网", "取渔", "割蜜", "断蚁")),
    ("friends", ("会亲友",)),
    ("study", ("入学", "习艺")),
    ("lawsuit", ("词讼",)),
    ("chores", ("沐浴", "扫舍", "雕刻", "造船", "造车器", "安机械")),
]
TERM_TO_CATEGORY = {term: index for index, (_, terms) in enumerate(CATEGORIES) for term in terms}
HAIRCUT_CATEGORY = 11
NOTHING_ADVISED = "诸事不宜"
IGNORED_TERMS = {"馀事勿取", "无", "雇佣"}  # Hiring has no matching display category.
HAIRCUT_TERMS = {"理发", "剃头"}

FLAG_HAIRCUT = 0x01
FLAG_JI_ALL = 0x02

# Festival IDs; keep in sync with LC_FEST_* in main/lc_almanac.h. Earlier entries
# win when one day has several festivals.
LUNAR_FESTIVALS = {
    "春节": 1, "元宵节": 2, "龙头节": 3, "端午节": 4, "七夕节": 5, "中元节": 6,
    "中秋节": 7, "重阳节": 8, "腊八节": 9, "小年": 10, "除夕": 11,
}
JIEQI_FESTIVALS = {"清明": 12, "冬至": 13}
SOLAR_FESTIVALS = {
    "元旦节": 14, "情人节": 15, "劳动节": 16, "母亲节": 17, "儿童节": 18, "父亲节": 19,
    "国庆节": 20, "万圣节前夜": 21, "感恩节": 22, "平安夜": 23, "圣诞节": 24,
}


def festival_id(solar, lunar) -> int:
    names = list(lunar.getFestivals())
    if lunar.getMonth() == 7 and lunar.getDay() == 15:
        names.append("中元节")
    if lunar.getMonth() == 12 and lunar.getDay() == 23:
        names.append("小年")
    for name in names:
        if name in LUNAR_FESTIVALS:
            return LUNAR_FESTIVALS[name]
    jieqi = lunar.getJieQi()
    if jieqi in JIEQI_FESTIVALS:
        return JIEQI_FESTIVALS[jieqi]
    for name in solar.getFestivals():
        if name in SOLAR_FESTIVALS:
            return SOLAR_FESTIVALS[name]
    return 0


def category_mask(terms: list[str], day: dt.date) -> int:
    mask = 0
    for term in terms:
        if term in IGNORED_TERMS or term == NOTHING_ADVISED:
            continue
        if term not in TERM_TO_CATEGORY:
            raise SystemExit(f"{day}: unmapped almanac term {term!r}; add it to CATEGORIES")
        mask |= 1 << TERM_TO_CATEGORY[term]
    return mask


def build_year(year: int) -> tuple[bytes, dict[str, int]]:
    from lunar_python import Solar

    records = bytearray()
    stats = {"days": 0, "haircut": 0, "both": 0, "max_yi": 0, "max_ji": 0}
    day = dt.date(year, 1, 1)
    while day.year == year:
        solar = Solar.fromYmd(day.year, day.month, day.day)
        lunar = solar.getLunar()
        month = lunar.getMonth()
        leap = month < 0
        yi_terms = list(lunar.getDayYi())
        ji_terms = list(lunar.getDayJi())
        yi = category_mask(yi_terms, day)
        ji = category_mask(ji_terms, day)
        # A broad category can collect a 宜 term and a different 忌 term
        # (宜纳采 + 忌嫁娶). Showing it on both pages reads as a contradiction,
        # so the category's headline term (first in its list) decides; when
        # neither page names it, 忌 wins because a missed caution costs more.
        both = yi & ji
        if both:
            stats["both"] += 1
            for index in range(len(CATEGORIES)):
                bit = 1 << index
                if not both & bit:
                    continue
                if CATEGORIES[index][1][0] in yi_terms:
                    ji &= ~bit
                else:
                    yi &= ~bit
        flags = 0
        if any(t in HAIRCUT_TERMS for t in yi_terms) and not any(t in HAIRCUT_TERMS for t in ji_terms):
            flags |= FLAG_HAIRCUT
            yi |= 1 << HAIRCUT_CATEGORY
            ji &= ~(1 << HAIRCUT_CATEGORY)
            stats["haircut"] += 1
        else:
            # Keep the 宜 page consistent with the haircut calendar: nail
            # trimming alone does not make a "Haircut" day.
            yi &= ~(1 << HAIRCUT_CATEGORY)
        if NOTHING_ADVISED in ji_terms:
            flags |= FLAG_JI_ALL
        records += struct.pack(
            "<BBBBII",
            abs(month) | (0x80 if leap else 0),
            lunar.getDay(),
            festival_id(solar, lunar),
            flags,
            yi,
            ji,
        )
        stats["days"] += 1
        stats["max_yi"] = max(stats["max_yi"], bin(yi).count("1"))
        stats["max_ji"] = max(stats["max_ji"], bin(ji).count("1"))
        day += dt.timedelta(days=1)

    header = MAGIC + struct.pack("<BBHHHI", FORMAT_VERSION, RECORD_SIZE, 0, year, stats["days"], DATA_REVISION)
    body = header + bytes(records)
    return body + struct.pack("<I", zlib.crc32(body) & 0xFFFFFFFF), stats


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("years", nargs="+", type=int)
    args = parser.parse_args()
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    for year in args.years:
        data, stats = build_year(year)
        path = OUT_DIR / f"{year}.bin"
        path.write_bytes(data)
        print(f"{path.relative_to(ROOT).as_posix()}: {len(data)} bytes, {stats}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
