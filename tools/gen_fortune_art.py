#!/usr/bin/env python3
"""Generate the Lucky Calendar fortune artwork as LVGL 9 ARGB8888 images.

Shapes are drawn at 4x with Pillow and downsampled for smooth edges, in the
app palette (paper, vermilion, jade, ink). Output:
  assets/images/lucky-calendar/lc_img_cookie.c       closed fortune cookie (EN)
  assets/images/lucky-calendar/lc_img_cookie_open.c  cracked halves (EN)
  assets/images/lucky-calendar/lc_img_qiantong.c     签筒 with bamboo sticks (CJK)
"""

from __future__ import annotations

import math
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "assets" / "images" / "lucky-calendar"
S = 4  # supersampling

GOLD = (222, 160, 78, 255)
GOLD_LIGHT = (243, 203, 132, 255)
GOLD_DARK = (176, 112, 44, 255)
OUTLINE = (128, 74, 30, 255)
PAPER = (255, 251, 242, 255)
VERMILION = (178, 58, 46, 255)
VERMILION_DARK = (128, 38, 30, 255)
BAMBOO = (219, 178, 110, 255)
BAMBOO_DARK = (150, 106, 52, 255)
BRASS = (214, 170, 84, 255)


def canvas(w: int, h: int) -> tuple[Image.Image, ImageDraw.ImageDraw]:
    img = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))
    return img, ImageDraw.Draw(img)


def p(*xy: float) -> list[float]:
    return [v * S for v in xy]


def arc_points(cx: float, cy: float, rx: float, ry: float, a0: float, a1: float,
               n: int = 40) -> list[tuple[float, float]]:
    return [((cx + rx * math.cos(math.radians(a0 + (a1 - a0) * i / n))) * S,
             (cy + ry * math.sin(math.radians(a0 + (a1 - a0) * i / n))) * S) for i in range(n + 1)]


def cookie_body(d: ImageDraw.ImageDraw, ox: float, oy: float, scale: float = 1.0) -> None:
    """A folded fortune cookie: two rounded wings meeting at a central crease."""
    def t(pts):
        return [(ox * S + x * scale, oy * S + y * scale) for x, y in pts]
    # Outer silhouette: upper dome, then the two wing tips curling under.
    outline = (arc_points(50, 46, 46, 36, 180, 360) +
               arc_points(84, 58, 12, 12, 300, 450) +
               [(72 * S, 66 * S), (60 * S, 54 * S), (50 * S, 50 * S), (40 * S, 54 * S),
                (28 * S, 66 * S)] +
               arc_points(16, 58, 12, 12, 90, 240))
    d.polygon(t(outline), fill=GOLD, outline=OUTLINE, width=int(2 * S * scale))
    # The hollow of the fold, seen from the front.
    hollow = [(30, 64), (40, 56), (50, 53), (60, 56), (70, 64), (60, 60), (50, 58), (40, 60)]
    d.polygon(t([(x * S, y * S) for x, y in hollow]), fill=GOLD_DARK)
    # Crease from the top of the dome down into the fold.
    d.line(t([(50 * S, 14 * S), (49 * S, 30 * S), (50 * S, 52 * S)]), fill=OUTLINE,
           width=int(2 * S * scale))
    # Highlights on both wings.
    d.line(t(arc_points(32, 40, 16, 18, 200, 260, 12)), fill=GOLD_LIGHT, width=int(4 * S * scale))
    d.line(t(arc_points(68, 40, 16, 18, 280, 330, 12)), fill=GOLD_LIGHT, width=int(3 * S * scale))


def cookie() -> Image.Image:
    w, h = 124, 92
    img, d = canvas(w, h)
    # Saucer.
    d.ellipse(p(6, 66, 118, 90), fill=(236, 223, 206, 255), outline=(201, 180, 152, 255),
              width=2 * S)
    d.ellipse(p(26, 71, 98, 85), outline=(214, 196, 170, 255), width=S)
    cookie_body(d, 12, 8)
    # Paper slip peeking out of the fold.
    d.polygon(p(72, 66, 110, 57, 112, 64, 75, 73), fill=PAPER, outline=(207, 183, 149, 255))
    d.line(p(84, 65, 104, 60.5), fill=VERMILION, width=S)
    return img


def cookie_open() -> Image.Image:
    w, h = 140, 60
    img, d = canvas(w, h)
    for flip in (False, True):
        half, hd = canvas(64, 56)
        shell = (arc_points(36, 40, 30, 30, 180, 300) + [(48 * S, 50 * S), (40 * S, 46 * S),
                                                           (28 * S, 52 * S)] +
                 arc_points(12, 44, 8, 8, 90, 200))
        hd.polygon(shell, fill=GOLD, outline=OUTLINE, width=2 * S)
        hd.polygon(p(20, 46, 30, 42, 44, 46, 30, 48), fill=GOLD_DARK)
        hd.line(arc_points(30, 36, 16, 18, 200, 255, 10), fill=GOLD_LIGHT, width=3 * S)
        # Broken edge crumbs.
        for x, y in ((50, 30), (54, 38), (47, 22)):
            hd.ellipse(p(x - 1.5, y - 1.5, x + 1.5, y + 1.5), fill=GOLD_DARK)
        if flip:
            half = half.transpose(Image.FLIP_LEFT_RIGHT)
        half = half.rotate(-12 if not flip else 12, resample=Image.BICUBIC, expand=False)
        img.alpha_composite(half, ((76 if flip else 0) * S, 2 * S))
    return img


def qiantong() -> Image.Image:
    w, h = 112, 128
    img, d = canvas(w, h)
    d.ellipse(p(20, 116, 92, 126), fill=(232, 218, 202, 255))
    # Sticks behind the rim, fanned; one stands taller (the one about to fall).
    sticks = [(-14, 18, False), (-7, 12, False), (0, 16, False), (7, 10, False),
              (14, 18, False), (3, 2, True)]
    for angle, top, tall in sticks:
        stick, sd = canvas(w, h)
        x0 = 54
        sd.rounded_rectangle(p(x0, top, x0 + 6, 70), radius=2 * S, fill=BAMBOO,
                             outline=BAMBOO_DARK, width=S)
        sd.rounded_rectangle(p(x0, top, x0 + 6, top + 9), radius=2 * S,
                             fill=VERMILION if tall else VERMILION_DARK)
        stick = stick.rotate(angle, resample=Image.BICUBIC, center=(57 * S, 80 * S))
        img.alpha_composite(stick)
    d = ImageDraw.Draw(img)
    # Cup: a slightly tapered cylinder with a dark mouth and brass bands.
    body = [(28, 44), (84, 44), (80, 110), (32, 110)]
    d.polygon(p(*[v for xy in body for v in xy]), fill=VERMILION)
    d.ellipse(p(32, 104, 80, 116), fill=VERMILION)
    d.ellipse(p(32, 104, 80, 116), outline=VERMILION_DARK, width=2 * S)
    d.line(p(28, 44, 32, 110), fill=VERMILION_DARK, width=2 * S)
    d.line(p(84, 44, 80, 110), fill=VERMILION_DARK, width=2 * S)
    for y in (56, 98):
        inset = (y - 44) * 4 / 66
        d.line(p(28 + inset + 1, y, 84 - inset - 1, y), fill=BRASS, width=3 * S)
    # Shine.
    d.line(p(38, 60, 36, 94), fill=(214, 106, 88, 255), width=3 * S)
    # Mouth of the cup over the sticks' bases.
    d.ellipse(p(28, 38, 84, 50), fill=(89, 43, 35, 255), outline=VERMILION_DARK, width=2 * S)
    # Front of the stick bundle inside the mouth.
    for x in (44, 50, 56, 62, 68):
        d.rounded_rectangle(p(x - 2, 40, x + 2, 46), radius=S, fill=BAMBOO_DARK)
    # A round brass medallion.
    d.ellipse(p(46, 66, 66, 86), fill=BRASS, outline=(160, 118, 44, 255), width=S)
    d.ellipse(p(51, 71, 61, 81), outline=VERMILION_DARK, width=2 * S)
    return img


def to_lvgl(img: Image.Image, name: str) -> None:
    small = img.resize((img.width // S, img.height // S), Image.LANCZOS)
    w, h = small.size
    raw = small.tobytes()
    data = bytearray(len(raw))
    data[0::4], data[1::4], data[2::4], data[3::4] = raw[2::4], raw[1::4], raw[0::4], raw[3::4]
    # LVGL ARGB8888 is stored B, G, R, A.
    lines = []
    for i in range(0, len(data), 24):
        lines.append("    " + ", ".join(f"0x{v:02X}" for v in data[i:i + 24]) + ",")
    src = (f"// Generated by tools/gen_fortune_art.py. Do not edit.\n"
           f"#include \"lvgl.h\"\n\n"
           f"static const uint8_t {name}_map[] = {{\n" + "\n".join(lines) + "\n};\n\n"
           f"const lv_image_dsc_t {name} = {{\n"
           f"    .header = {{\n"
           f"        .magic = LV_IMAGE_HEADER_MAGIC,\n"
           f"        .cf = LV_COLOR_FORMAT_ARGB8888,\n"
           f"        .w = {w},\n        .h = {h},\n        .stride = {w * 4},\n"
           f"    }},\n"
           f"    .data_size = sizeof({name}_map),\n"
           f"    .data = {name}_map,\n"
           f"}};\n")
    (OUT / f"{name}.c").write_text(src, encoding="utf-8", newline="\n")
    print(f"{name}: {w}x{h}")


def main() -> int:
    OUT.mkdir(parents=True, exist_ok=True)
    to_lvgl(cookie(), "lc_img_cookie")
    to_lvgl(cookie_open(), "lc_img_cookie_open")
    to_lvgl(qiantong(), "lc_img_qiantong")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
