#!/usr/bin/env python3
"""Draw the sky, clouds and 7-segment digits for the 480 x 320 screen.

Adapted from v1/tools/gen_sprites.py. It does not touch the Kirby sprites:
those are v1's file, copied unchanged.

Scenery is drawn at half size and doubled, so its pixels match Kirby's, who is
shown at 2x. The sky's colour gradient is drawn at full size.
"""
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "firmware" / "main" / "src" / "ui"

ROOM_W, ROOM_H, ROOMS = 480, 320, 5
HW, HH = ROOM_W // 2, ROOM_H // 2  # half-size room

GOLD = (255, 229, 102, 255)
CREAM = (255, 236, 214, 255)
PINK = (255, 142, 200, 255)
DIM = (126, 94, 154, 255)
CLEAR = (0, 0, 0, 0)


def blank(w, h):
    return [[CLEAR] * w for _ in range(h)]


def plot(px, x, y, c):
    if 0 <= y < len(px) and 0 <= x < len(px[0]):
        px[y][x] = c


def mix(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


def rgb565(c):
    return ((c[0] & 0xF8) << 8) | ((c[1] & 0xFC) << 3) | (c[2] >> 3)


# ---- Sky ----

def sky_colour(y):
    """Bottom row of rooms is y 320-639, top row is 0-319."""
    stops = [(0, (3, 3, 16)), (190, (6, 5, 23)), (320, (9, 7, 30)),
             (445, (24, 15, 58)), (530, (74, 30, 104)), (640, (174, 68, 140))]
    for (y0, a), (y1, b) in zip(stops, stops[1:]):
        if y <= y1:
            return mix(a, b, (y - y0) / (y1 - y0))
    return stops[-1][1]


def mini_star(px, x, y):
    plot(px, x, y, CREAM)
    for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
        plot(px, x + dx, y + dy, GOLD)


def moon(px, cx, cy, r):
    for y in range(cy - r, cy + r + 1):
        for x in range(cx - r, cx + r + 1):
            d = math.hypot(x - cx, y - cy)
            if d > r or math.hypot(x - cx - r * 0.42, y - cy + r * 0.2) < r * 0.8:
                continue
            edge = r - d < 1.3 and x <= cx
            plot(px, x, y, GOLD if edge else (190, 148, 202, 255) if y > cy + r * 0.35 else CREAM)


def hills(px, humps, colour):
    top_of_room = HH
    for x in range(len(px[0])):
        top = min((cy - ry * math.sqrt(1 - ((x - cx) / rx) ** 2)
                   for cx, cy, rx, ry in humps if abs(x - cx) <= rx), default=None)
        if top is not None:
            for y in range(max(top_of_room, int(top)), len(px)):
                px[y][x] = colour


def hump_row(base, height, width, shift, wobble):
    """Rolling hills that join up from the last room back to the first."""
    world = HW * ROOMS
    out = []
    count = ROOMS * 2
    for i in range(-1, count + 2):
        k = i % count
        out.append((i * world / count + shift, HH + base + wobble[k % 8], width + wobble[-k % 8] * 2,
                    height + wobble[k % 8]))
    return out


def scenery():
    px = blank(HW * ROOMS, HH * 2)
    # Scatter stars evenly but not in a visible grid. Fixed seed, so every
    # build gives the same sky.
    seed = 77
    def rnd(n):
        nonlocal seed
        seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
        return (seed >> 12) % n
    for cell_y in range(12):
        for cell_x in range(ROOMS * 9):
            x = cell_x * 27 + rnd(24)
            y = cell_y * 21 + rnd(18)
            kind = rnd(20)
            behind_digits = y >= HH and 30 <= x % HW <= HW - 30 and y < HH + 72
            behind_words = y % HH < 14 or (y >= HH * 2 - 14)
            if behind_digits or behind_words:
                continue
            if y < HH and 10 <= x % HW <= HW - 10:  # settings pages: keep it quiet
                if kind < 9:
                    plot(px, x, y, DIM)
                continue
            if kind == 0:
                mini_star(px, x, y)
            elif kind < 13:
                plot(px, x, y, (DIM, GOLD, CREAM, DIM)[kind % 4])
    moon(px, 218, HH + 32, 11)
    hills(px, hump_row(142, 24, 74, 20, [0, 3, -2, 4, 1, -3, 2, -1]), (94, 43, 116, 255))
    hills(px, hump_row(152, 25, 84, 66, [2, -2, 3, 0, -3, 1, 4, -1]), (54, 27, 82, 255))
    hills(px, hump_row(160, 20, 76, 5, [-1, 2, 0, 3, -2, 1, -3, 2]), (28, 16, 50, 255))
    return px


def make_sky():
    bayer = ((0, 8, 2, 10), (12, 4, 14, 6), (3, 11, 1, 9), (15, 7, 13, 5))
    front = scenery()
    out = []
    for y in range(ROOM_H * 2):
        base = sky_colour(y)
        # Mix neighbouring screen colours in a fine pattern to avoid banding.
        pattern = []
        for x in range(4):
            limit = (bayer[y & 3][x] + 0.5) / 16
            c = []
            for v, step in zip(base, (8, 4, 8)):
                low = int(v // step) * step
                c.append(min(255, low + step) if (v - low) / step > limit else low)
            pattern.append(rgb565(c))
        for x in range(ROOM_W * ROOMS):
            f = front[y // 2][x // 2]
            out.append(rgb565(f) if f[3] else pattern[x & 3])
    # One picture per room, because LVGL's pictures can be at most 2047 wide.
    world = ROOM_W * ROOMS
    return [p for room in range(ROOMS) for y in range(ROOM_H * 2)
            for p in out[y * world + room * ROOM_W:y * world + (room + 1) * ROOM_W]]


def pack(pixels):
    """Runs of 'same as 4 pixels ago', with plain pixels in between.
    Word with the top bit set: repeat that many. Otherwise: that many follow."""
    out, plain, i = [], [], 0
    def flush():
        while plain:
            part = plain[:0x7FFF]
            out.append(len(part))
            out.extend(part)
            del plain[:0x7FFF]
    while i < len(pixels):
        n = 0
        while i + n < len(pixels) and i + n >= 4 and n < 0x7FFF and pixels[i + n] == pixels[i + n - 4]:
            n += 1
        if n >= 3:
            flush()
            out.append(0x8000 | n)
            i += n
        else:
            plain.append(pixels[i])
            i += 1
    flush()
    return out


# ---- Clouds ----

def cloud(w, h, puffs):
    outline, shadow = (76, 52, 108, 255), (126, 92, 160, 255)
    body, blush = (210, 174, 220, 255), (244, 202, 224, 255)
    light, top = (255, 232, 240, 255), (255, 248, 232, 255)
    px = blank(w, h)
    def hits(x, y, grow=0):
        found = []
        for cx, cy, rx, ry in puffs:
            dx, dy = (x - cx) / (rx + grow), (y - cy) / (ry + grow)
            if dx * dx + dy * dy <= 1:
                found.append((dx * dx + dy * dy, dy))
        return found
    for y in range(h):
        for x in range(w):
            inside = hits(x, y)
            if inside:
                dy = min(inside)[1]
                px[y][x] = (top if dy < -0.38 else light if dy < 0.02 else blush if dy < 0.52
                            else body if dy < 0.78 else shadow)
            elif hits(x, y, 1):
                px[y][x] = outline
    return px


CLOUDS = {
    "cloud_big": (118, 30, [(48, 8, 15, 7), (70, 8, 16, 7), (59, 13, 29, 11), (32, 15, 18, 8),
                            (88, 15, 19, 8), (15, 19, 12, 6), (105, 19, 10, 6)]),
    "cloud_mid": (62, 20, [(12, 13, 10, 5), (25, 8, 14, 7), (38, 8, 14, 7), (50, 12, 10, 6), (32, 13, 20, 6)]),
    "cloud_small": (36, 14, [(8, 9, 7, 4), (18, 6, 10, 5), (28, 9, 7, 4)]),
}


# ---- Digits: v1's gold 7-segment design, half as big again ----

DW, DH, CW = 54, 96, 21
HI, LO, EDGE, GLOW = (255, 236, 140, 255), (255, 210, 64, 255), (186, 140, 32, 255), (255, 220, 90, 90)
SEGMENTS = {"A": (12, 4, 30, 12), "B": (40, 15, 12, 30), "C": (40, 51, 12, 30), "D": (12, 80, 30, 12),
            "E": (3, 51, 12, 30), "F": (3, 15, 12, 30), "G": (12, 42, 30, 12)}
LIT = {"0": "ABCDEF", "1": "BC", "2": "ABDEG", "3": "ABCDG", "4": "BCFG", "5": "ACDFG",
       "6": "ACDEFG", "7": "ABC", "8": "ABCDEFG", "9": "ABCDFG", "-": "G"}


def glyph(w, blocks):
    px = blank(w, DH)
    for x, y, bw, bh in blocks:
        for yy in range(y - 1, y + bh + 1):
            for xx in range(x - 1, x + bw + 1):
                if 0 <= yy < DH and 0 <= xx < w and not px[yy][xx][3]:
                    px[yy][xx] = EDGE
        for yy in range(y, y + bh):
            for xx in range(x, x + bw):
                plot(px, xx, yy, HI if ((xx // 3) + (yy // 3)) & 1 else LO)
    out = [row[:] for row in px]
    for y in range(DH):
        for x in range(w):
            if px[y][x][3] == 255:
                for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                    if 0 <= y + dy < DH and 0 <= x + dx < w and not px[y + dy][x + dx][3]:
                        out[y + dy][x + dx] = GLOW
    return out


# ---- Output ----

def image(name, px):
    data = []
    for row in px:
        for c in row:
            v = rgb565(c) if c[3] else 0
            data += [v & 255, v >> 8, c[3]]
    lines = [f"static const uint8_t {name}_map[] = {{"]
    lines += ["    " + ",".join(map(str, data[i:i + 30])) + "," for i in range(0, len(data), 30)]
    lines += ["};", f"static const lv_img_dsc_t {name} = {{"
              f"{{LV_IMG_CF_TRUE_COLOR_ALPHA, 0, 0, {len(px[0])}, {len(px)}}}, sizeof({name}_map), {name}_map}};", ""]
    return "\n".join(lines)


HEAD = "// Made by v2/tools/gen_art.py. Don't edit by hand.\n#pragma once\n"


def main():
    parts = [HEAD + "#include <lvgl.h>\n",
             f"constexpr int DIGIT_W = {DW}, DIGIT_H = {DH}, COLON_W = {CW};\n"]
    for ch, lit in LIT.items():
        parts.append(image("digit_" + ("dash" if ch == "-" else ch), glyph(DW, [SEGMENTS[s] for s in lit])))
    parts.append(image("digit_colon", glyph(CW, [(3, 24, 15, 15), (3, 60, 15, 15)])))
    parts.append(image("digit_dot", glyph(CW, [(4, 80, 12, 12)])))
    (OUT / "art_digits.h").write_text("\n".join(parts))

    (OUT / "art_clouds.h").write_text(
        HEAD + "#include <lvgl.h>\n// Half size. sprites.cpp doubles them.\n\n" +
        "\n".join(image(n, cloud(*spec)) for n, spec in CLOUDS.items()))

    pixels = make_sky()
    packed = pack(pixels)
    lines = [HEAD + "#include <cstdint>\n// Packed RGB565. See pack() in gen_art.py and sky_unpack() in sprites.cpp.",
             f"constexpr int SKY_ROOMS = {ROOMS}, SKY_W = {ROOM_W}, SKY_H = {ROOM_H * 2};",
             "static const uint16_t sky_packed[] = {"]
    lines += ["    " + ",".join(map(str, packed[i:i + 24])) + "," for i in range(0, len(packed), 24)]
    lines.append("};\n")
    (OUT / "art_sky.h").write_text("\n".join(lines))
    print(f"sky: {len(pixels) * 2 // 1024} KB unpacked, {len(packed) * 2 // 1024} KB packed")


if __name__ == "__main__":
    main()
