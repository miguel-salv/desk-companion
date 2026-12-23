#!/usr/bin/env python3
"""Author pixel Kirby, 7-seg digits, and a warp-star. No third-party deps."""
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "firmware" / "main" / "ui"
PREV = ROOT / ".impeccable" / "mocks"

# palette keys for Kirby 24x24 (scaled 2x -> 48x48)
# . transparent
# o outline   #5a1838
# p body      #ff8ec8
# h highlight #ffd2e6
# s shade     #e868a8
# f feet      #dc3050
# d feet dark #b02040
# w eye white #fff8f0
# k pupil     #1a1018
# i iris      #3a3870
# b blush     #ff5a8c
# m mouth     #6e2038

KIRBY_24 = [
    ".......oooooooo.........",
    ".....ooppppppppoo.......",
    "....ohhpppppppppoo......",
    "...ohhhhpppppppppoo.....",
    "..oohhhhhhpppppppoo.....",
    ".oohhhhhhpppppppppoo....",
    ".ohhhhwwkk..wwkkhhpo....",
    ".ophhwwikki..ikkwhpo....",
    ".ophhwkkiik..kiikwhpo...",
    ".oppbbkkiik..kiikbbpo...",
    ".oppbbhhhh....hhbbppo...",
    ".oopppphhhmmhhhhppoo....",
    "..oppppphhhhhhppppo.....",
    "..ooppppppppppppoo......",
    "...ooppppppppppoo.......",
    "..oooffoo....offooo.....",
    "..ooffdfo....odffoo.....",
    "...oooo........ooo......",
]

PAL = {
    ".": None,
    "o": (90, 24, 56, 255),
    "p": (255, 142, 200, 255),
    "h": (255, 210, 230, 255),
    "s": (232, 104, 168, 255),
    "f": (220, 48, 80, 255),
    "d": (176, 32, 64, 255),
    "w": (255, 248, 240, 255),
    "k": (26, 16, 24, 255),
    "i": (58, 56, 112, 255),
    "b": (255, 90, 140, 255),
    "m": (110, 32, 56, 255),
}


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def scale2(src, tw):
    h = len(src)
    w = len(src[0])
    out = []
    for y in range(h):
        row = []
        for x in range(w):
            row.append(src[y][x])
            row.append(src[y][x])
        out.append(row)
        out.append(list(row))
    return out


def map_to_rgba(rows):
    h = len(rows)
    w = len(rows[0])
    px = [[(0, 0, 0, 0) for _ in range(w)] for _ in range(h)]
    for y, row in enumerate(rows):
        for x, ch in enumerate(row):
            c = PAL.get(ch)
            if c:
                px[y][x] = c
    return px


def crop_alpha(px):
    h, w = len(px), len(px[0])
    minx, miny, maxx, maxy = w, h, 0, 0
    for y in range(h):
        for x in range(w):
            if px[y][x][3]:
                minx = min(minx, x)
                maxx = max(maxx, x)
                miny = min(miny, y)
                maxy = max(maxy, y)
    return [row[minx:maxx + 1] for row in px[miny:maxy + 1]]


def pad_to(px, w, h):
    src_h, src_w = len(px), len(px[0])
    ox = (w - src_w) // 2
    oy = h - src_h  # sit on the bottom so feet plant
    if oy < 0:
        oy = 0
    out = [[(0, 0, 0, 0) for _ in range(w)] for _ in range(h)]
    for y in range(src_h):
        for x in range(src_w):
            yy, xx = y + oy, x + ox
            if 0 <= yy < h and 0 <= xx < w:
                out[yy][xx] = px[y][x]
    return out


def scale_nn(px, n=2):
    h, w = len(px), len(px[0])
    out = [[(0, 0, 0, 0) for _ in range(w * n)] for _ in range(h * n)]
    for y in range(h):
        for x in range(w):
            c = px[y][x]
            for dy in range(n):
                for dx in range(n):
                    out[y * n + dy][x * n + dx] = c
    return out


def stamp(px, x0, y0, art, pal):
    for y, row in enumerate(art):
        for x, ch in enumerate(row):
            if ch == ".":
                continue
            yy, xx = y0 + y, x0 + x
            if 0 <= yy < len(px) and 0 <= xx < len(px[0]):
                px[yy][xx] = pal[ch]


def draw_kirby64(blink=False, pose="idle"):
    """Native 64px Kirby. Tall black ovals, white gleam on top, blue at the bottom."""
    W, H = 64, 64
    px = [[(0, 0, 0, 0) for _ in range(W)] for _ in range(H)]
    pal = {
        "o": (168, 48, 88, 255),
        "p": (255, 142, 200, 255),
        "h": (255, 214, 230, 255),
        "s": (224, 118, 168, 255),
        "f": (220, 48, 80, 255),
        "d": (168, 28, 56, 255),
        "w": (255, 255, 252, 255),
        "k": (8, 6, 10, 255),
        "c": (48, 102, 220, 255),
        "b": (255, 92, 124, 255),
        "m": (128, 36, 56, 255),
    }
    OUT, PINK, SHADE = pal["o"], pal["p"], pal["s"]
    inhale = pose == "inhale"
    squash = pose == "squash"

    fill_ellipse(px, 20.4, 53.6, 10.2, 6.4, OUT)
    fill_ellipse(px, 20.4, 53.6, 8.4, 5.0, pal["f"])
    fill_ellipse(px, 20.8, 55.2, 4.6, 2.3, pal["d"])
    fill_ellipse(px, 43.6, 53.6, 10.2, 6.4, OUT)
    fill_ellipse(px, 43.6, 53.6, 8.4, 5.0, pal["f"])
    fill_ellipse(px, 44.0, 55.2, 4.6, 2.3, pal["d"])

    CX, CY, RX, RY = 32.0, 28.0, 23.6, 23.2
    eye_y, blush_y, mouth_y, hl_y = 25.5, 34.8, 38, 12.0
    if inhale:
        RX *= 1.12
        RY *= 1.12
    elif squash:
        RX *= 1.16
        RY *= 0.82
        CY += 4.0
        eye_y += 3.5
        blush_y += 3.5
        mouth_y += 3
        hl_y += 5
    fill_ellipse(px, CX, CY, RX + 2.3, RY + 2.3, OUT)
    fill_ellipse(px, CX, CY, RX, RY, PINK)

    fill_ellipse(px, 20.5, hl_y, 3.6, 2.8, pal["h"])

    for y in range(H):
        for x in range(W):
            if px[y][x] != PINK:
                continue
            nx = (x - CX) / RX
            ny = (y - CY) / RY
            r2 = nx * nx + ny * ny
            if r2 < 0.62:
                continue
            if nx > 0.25 and ny > 0.15:
                px[y][x] = SHADE

    # Arms after the body so the nubs read as hands, not blush.
    if pose == "wave" or pose == "wave2":
        fill_ellipse(px, 8.6, 38.0, 6.2, 6.6, OUT)
        fill_ellipse(px, 8.6, 38.0, 4.6, 5.0, PINK)
        ax, ay = (48.0, 13.0) if pose == "wave" else (56.5, 19.5)
        fill_ellipse(px, ax, ay, 6.2, 6.6, OUT)
        fill_ellipse(px, ax, ay, 4.6, 5.0, PINK)
    elif inhale:
        fill_ellipse(px, 14.0, 42.0, 5.0, 5.2, OUT)
        fill_ellipse(px, 14.0, 42.0, 3.6, 3.8, PINK)
        fill_ellipse(px, 50.0, 42.0, 5.0, 5.2, OUT)
        fill_ellipse(px, 50.0, 42.0, 3.6, 3.8, PINK)
    elif squash:
        fill_ellipse(px, 7.0, 42.0, 6.8, 5.4, OUT)
        fill_ellipse(px, 7.0, 42.0, 5.0, 4.0, PINK)
        fill_ellipse(px, 57.0, 42.0, 6.8, 5.4, OUT)
        fill_ellipse(px, 57.0, 42.0, 5.0, 4.0, PINK)
    else:
        fill_ellipse(px, 8.6, 38.0, 6.2, 6.6, OUT)
        fill_ellipse(px, 8.6, 38.0, 4.6, 5.0, PINK)
        fill_ellipse(px, 55.4, 38.0, 6.2, 6.6, OUT)
        fill_ellipse(px, 55.4, 38.0, 4.6, 5.0, PINK)

    BLACK, WHITE, BLUE = pal["k"], pal["w"], pal["c"]

    def oval_on(ecx, ecy, rx, ry, color, only=None, n=1.62):
        y0 = max(0, int(ecy - ry - 1))
        y1 = min(H, int(ecy + ry + 2))
        x0 = max(0, int(ecx - rx - 1))
        x1 = min(W, int(ecx + rx + 2))
        for y in range(y0, y1):
            for x in range(x0, x1):
                dx = abs(x + 0.5 - ecx) / rx
                dy = abs(y + 0.5 - ecy) / ry
                if dx ** n + dy ** n > 1.0:
                    continue
                if only is not None and px[y][x] != only:
                    continue
                px[y][x] = color

    def paint_eye(ecx, ecy, rx, ry):
        if blink:
            oval_on(ecx, ecy + 1.0, rx * 0.95, 1.7, OUT, n=2.0)
            return
        # n=1.4 almond: tapers at the poles so the eye reads as a vertical oval, not a capsule.
        oval_on(ecx, ecy, rx, ry, BLACK, n=1.38)
        # Vertical ovals, not 2×2 tiles. Keep a 1px black rim.
        oval_on(ecx, ecy - ry * 0.39, 2.0, 2.2, WHITE, only=BLACK, n=2.0)
        oval_on(ecx, ecy + ry * 0.38, 2.4, 2.2, BLUE, only=BLACK, n=2.0)

    paint_eye(25.0, eye_y, 3.7, 8.0)
    paint_eye(39.0, eye_y, 3.7, 8.0)

    # Cheeks sit under the outer corners of the eyes, not on the arm nubs.
    fill_ellipse(px, 17.8, blush_y, 3.6, 2.1, pal["b"])
    fill_ellipse(px, 46.2, blush_y, 3.6, 2.1, pal["b"])
    if inhale:
        stamp(px, 30, 38, [".mm.", "mmmm", ".mm."], pal)
    elif not blink:
        stamp(px, 29, mouth_y, ["m....m", ".mmmm."], pal)
    return px


def encode_alpha(px):
    data = []
    for row in px:
        for r, g, b, a in row:
            c = rgb565(r, g, b) if a else 0
            data.append(c & 0xFF)
            data.append((c >> 8) & 0xFF)
            data.append(a)
    return data


def encode_true(px):
    data = []
    for row in px:
        for r, g, b, a in row:
            c = rgb565(r, g, b)
            data.append(c & 0xFF)
            data.append((c >> 8) & 0xFF)
    return data


def c_array(name, data, wrap=16):
    lines = [f"static const uint8_t {name}[] = {{"]
    for i in range(0, len(data), wrap):
        chunk = ", ".join(f"0x{v:02x}" for v in data[i:i + wrap])
        lines.append(f"    {chunk},")
    lines.append("};")
    return "\n".join(lines)


def write_ppm(path, px):
    h, w = len(px), len(px[0])
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("wb") as f:
        f.write(f"P6\n{w} {h}\n255\n".encode())
        for row in px:
            for r, g, b, a in row:
                if a == 0:
                    f.write(bytes([12, 10, 18]))
                else:
                    f.write(bytes([r, g, b]))


def fill_ellipse(px, cx, cy, rx, ry, color):
    h, w = len(px), len(px[0])
    rx = max(rx, 0.6)
    ry = max(ry, 0.6)
    for y in range(h):
        for x in range(w):
            dx = (x - cx) / rx
            dy = (y - cy) / ry
            if dx * dx + dy * dy <= 1.0:
                px[y][x] = color


def stamp_pixel_cells(px, x0, y0, w, h, c_hi, c_lo):
    for y in range(y0, y0 + h):
        for x in range(x0, x0 + w):
            if 0 <= y < len(px) and 0 <= x < len(px[0]):
                on = ((x // 2) + (y // 2)) & 1
                px[y][x] = c_hi if on else c_lo


GOLD_HI = (255, 236, 140, 255)
GOLD_LO = (255, 210, 64, 255)
GOLD_OUT = (186, 140, 32, 255)
GOLD_BLOOM = (255, 220, 90, 90)


def draw_seg(px, x, y, w, h):
    # outline
    for yy in range(y - 1, y + h + 1):
        for xx in range(x - 1, x + w + 1):
            if 0 <= yy < len(px) and 0 <= xx < len(px[0]):
                if px[yy][xx][3] == 0:
                    px[yy][xx] = GOLD_OUT
    stamp_pixel_cells(px, x, y, w, h, GOLD_HI, GOLD_LO)


def make_digit(which):
    # 36 x 64
    W, H = 36, 64
    px = [[(0, 0, 0, 0) for _ in range(W)] for _ in range(H)]
    t = 8
    segs = {
        "A": (8, 3, 20, t),
        "B": (27, 10, t, 20),
        "C": (27, 34, t, 20),
        "D": (8, 53, 20, t),
        "E": (2, 34, t, 20),
        "F": (2, 10, t, 20),
        "G": (8, 28, 20, t),
    }
    on = {
        "0": "ABCDEF",
        "1": "BC",
        "2": "ABDEG",
        "3": "ABCDG",
        "4": "BCFG",
        "5": "ACDFG",
        "6": "ACDEFG",
        "7": "ABC",
        "8": "ABCDEFG",
        "9": "ABCDFG",
        "-": "G",
    }[which]
    for name in on:
        x, y, w, h = segs[name]
        draw_seg(px, x, y, w, h)
    # bloom: any empty neighbor of gold gets faint gold
    bloom = [row[:] for row in px]
    for y in range(H):
        for x in range(W):
            if px[y][x][3] == 255:
                for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                    ny, nx = y + dy, x + dx
                    if 0 <= ny < H and 0 <= nx < W and px[ny][nx][3] == 0:
                        bloom[ny][nx] = GOLD_BLOOM
    return bloom


def make_colon():
    W, H = 14, 64
    px = [[(0, 0, 0, 0) for _ in range(W)] for _ in range(H)]
    for cy in (16, 40):
        draw_seg(px, 2, cy, 10, 10)
    bloom = [row[:] for row in px]
    for y in range(H):
        for x in range(W):
            if px[y][x][3] == 255:
                for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                    ny, nx = y + dy, x + dx
                    if 0 <= ny < H and 0 <= nx < W and px[ny][nx][3] == 0:
                        bloom[ny][nx] = GOLD_BLOOM
    return bloom


def make_dot():
    W, H = 14, 64
    px = [[(0, 0, 0, 0) for _ in range(W)] for _ in range(H)]
    draw_seg(px, 3, 50, 8, 8)
    return px


def make_star():
    # 16x16 4-point warp star
    W = H = 16
    px = [[(0, 0, 0, 0) for _ in range(W)] for _ in range(H)]
    cx, cy = 7.5, 7.5
    for y in range(H):
        for x in range(W):
            dx, dy = abs(x - cx), abs(y - cy)
            # diamond + axis spike
            if (dx + dy <= 6) or (dx <= 1 and dy <= 7) or (dy <= 1 and dx <= 7):
                on = ((x // 2) + (y // 2)) & 1
                px[y][x] = GOLD_HI if on else GOLD_LO
            if (dx + dy <= 2):
                px[y][x] = (255, 252, 220, 255)
    return px


def _plot(px, x, y, c):
    if 0 <= y < len(px) and 0 <= x < len(px[0]):
        px[y][x] = c


def _mix(a, b, t):
    t = 0.0 if t < 0 else (1.0 if t > 1 else t)
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3)) + (255,)


def _fill_polygon(px, points, color):
    """Small scanline polygon fill for authored pixel-art silhouettes."""
    if len(points) < 3:
        return
    h, w = len(px), len(px[0])
    min_y = max(0, int(min(y for _, y in points)))
    max_y = min(h - 1, int(max(y for _, y in points)))
    for y in range(min_y, max_y + 1):
        cuts = []
        for i, (x1, y1) in enumerate(points):
            x2, y2 = points[(i + 1) % len(points)]
            if y1 == y2 or y < min(y1, y2) or y >= max(y1, y2):
                continue
            cuts.append(x1 + (y - y1) * (x2 - x1) / (y2 - y1))
        cuts.sort()
        for i in range(0, len(cuts) - 1, 2):
            x0 = max(0, int(math.ceil(cuts[i])))
            x1 = min(w - 1, int(math.floor(cuts[i + 1])))
            for x in range(x0, x1 + 1):
                px[y][x] = color


def _star5(px, cx, cy, r, color, outline=None):
    """Five-point Warp Star, rasterized at native resolution."""
    def points(radius, inner):
        out = []
        for i in range(10):
            a = -math.pi / 2 + i * math.pi / 5
            rr = radius if (i & 1) == 0 else inner
            out.append((cx + math.cos(a) * rr, cy + math.sin(a) * rr))
        return out

    if outline is not None:
        _fill_polygon(px, points(r + 1.4, (r + 1.4) * 0.48), outline)
    _fill_polygon(px, points(r, r * 0.46), color)
    if r >= 5:
        _plot(px, cx - 1, cy - max(1, r // 3), (255, 252, 220, 255))


def _mini_star(px, cx, cy, gold, cream):
    _plot(px, cx, cy, cream)
    for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
        _plot(px, cx + dx, cy + dy, gold)


def _crescent(px, cx, cy, r, face, shadow, rim, outline, glow):
    """Layered native-pixel crescent with a sky-preserving inner cutout."""
    cut_cx = cx + r * 0.40
    cut_cy = cy - r * 0.16
    cut_r = r * 0.80

    def inside(x, y, grow=0.0):
        outer = math.hypot(x - cx, y - cy)
        cut = math.hypot(x - cut_cx, y - cut_cy)
        return outer <= r + grow and cut >= cut_r - grow

    for y in range(cy - r - 4, cy + r + 5):
        for x in range(cx - r - 4, cx + r + 5):
            if inside(x, y, 3.0) and not inside(x, y, 1.4):
                if ((x + y * 3) & 3) == 0:
                    _plot(px, x, y, glow)
                continue
            if inside(x, y, 1.2):
                _plot(px, x, y, outline)
            if not inside(x, y):
                continue

            d = math.hypot(x - cx, y - cy)
            outer_edge = r - d
            if outer_edge < 1.45 and x <= cx + 1 and y <= cy + r * 0.45:
                color = rim
            elif y >= cy + r * 0.26 or x >= cx + r * 0.28:
                color = shadow
            else:
                color = face
            _plot(px, x, y, color)

    # Two tiny face glints keep the moon luminous rather than metallic.
    _plot(px, cx - r // 3, cy - r // 2, (255, 252, 232, 255))
    _plot(px, cx - r // 3 - 1, cy - r // 2 + 1, face)


def _paint_hills(px, hills, color):
    """Union of low rolling hills, filled to the bottom of the sky sheet."""
    h, w = len(px), len(px[0])
    for x in range(w):
        top = h
        for cx, cy, rx, ry in hills:
            nx = (x - cx) / rx
            if abs(nx) > 1:
                continue
            top = min(top, int(cy - ry * math.sqrt(max(0.0, 1.0 - nx * nx))))
        if top >= h:
            continue
        for y in range(max(0, top), h):
            px[y][x] = color


def _floating_island(px, cx, cy, w, rim, body, shadow):
    """Tiny side-stage island: luminous cap, tapered candy-rock underside."""
    half = w // 2
    _fill_polygon(
        px,
        [
            (cx - half + 1, cy + 2),
            (cx + half - 3, cy + 1),
            (cx + half - 7, cy + 7),
            (cx + 3, cy + 10),
            (cx - 2, cy + 15),
            (cx - 7, cy + 9),
            (cx - half + 5, cy + 6),
        ],
        body,
    )
    _fill_polygon(
        px,
        [
            (cx - half + 7, cy + 6),
            (cx + half - 7, cy + 6),
            (cx + 3, cy + 9),
            (cx, cy + 14),
            (cx - 4, cy + 9),
        ],
        shadow,
    )
    # Broken, asymmetric meadow caps avoid the continuous ellipse that read as a UFO.
    for x in range(cx - half + 2, cx - 1):
        _plot(px, x, cy + (1 if x < cx - half // 2 else 0), rim)
    for x in range(cx + 2, cx + half - 3):
        _plot(px, x, cy + (0 if x < cx + half // 2 else 2), rim)
    for ox, oy in ((-9, 1), (-5, -1), (-1, 0), (5, -2), (9, 1)):
        _plot(px, cx + ox, cy + oy, rim)
        _plot(px, cx + ox + 1, cy + oy, rim)
        _plot(px, cx + ox, cy + oy + 1, body)
    _plot(px, cx + 5, cy - 4, rim)
    _plot(px, cx + 5, cy - 3, rim)
    _plot(px, cx + 4, cy - 4, rim)
    _plot(px, cx + 6, cy - 4, rim)


def _in_digit_box(x, y):
    """Quiet band under clock / weather / stopwatch 7-seg."""
    local_x = x % 320
    return 60 <= local_x <= 260 and 32 <= y <= 120


def _sky_at(y):
    """Dream Land night wash: ink-indigo, grape air, then a luminous rose horizon."""
    top = (9, 7, 30)
    upper = (24, 15, 58)
    dusk = (74, 30, 104)
    horizon = (174, 68, 140)
    if y < 94:
        return _mix(top, upper, y / 94.0)
    if y < 158:
        return _mix(upper, dusk, (y - 94) / 64.0)
    return _mix(dusk, horizon, (y - 158) / 81.0)


def _upper_sky_at(y):
    """Higher atmosphere ending exactly at the room sky's top color."""
    zenith = (3, 3, 16)
    deep = (6, 5, 23)
    seam = (9, 7, 30)
    if y < 144:
        return _mix(zenith, deep, y / 144.0)
    return _mix(deep, seam, (y - 144) / 95.0)


def make_sky():
    """Continuous four-column world: 1280px across and two 240px rows high."""
    W, H = 1280, 480
    ROOM_Y = 240
    GOLD = (255, 229, 102, 255)
    CREAM = (255, 236, 214, 255)
    STAR_DIM = (126, 94, 154, 255)
    HAZE = (232, 112, 176, 255)
    PINK = (255, 142, 200, 255)
    px = []
    bayer4 = (
        (0, 8, 2, 10),
        (12, 4, 14, 6),
        (3, 11, 1, 9),
        (15, 7, 13, 5),
    )
    for y in range(H):
        row = []
        base = _upper_sky_at(y) if y < ROOM_Y else _sky_at(y - ROOM_Y)
        for x in range(W):
            # Quantize each channel with the display's actual 5/6/5 steps. Choosing
            # adjacent buckets through Bayer coverage changes shade spatially instead
            # of allowing a whole scanline to flip color at once.
            threshold = (bayer4[y & 3][x & 3] + 0.5) / 16.0

            def q565(v, step):
                lo = (v // step) * step
                frac = (v - lo) / step
                return min(255, lo + step) if frac > threshold else lo

            row.append(
                (
                    q565(base[0], 8),
                    q565(base[1], 4),
                    q565(base[2], 8),
                    255,
                )
            )
        px.append(row)

    # Upper-sheet atmosphere is sparse and unique in every world column.
    upper_dots = [
        # Clock / alarm column.
        (10, 18), (30, 72), (51, 136), (72, 224), (142, 20),
        (210, 204), (254, 30), (298, 92), (314, 220), (286, 232),
        # Weather / forecast column.
        (331, 34), (350, 118), (374, 210), (402, 18), (451, 154),
        (512, 226), (558, 48), (600, 104), (628, 16), (637, 188),
        # Stopwatch / timer column.
        (648, 188), (670, 26), (696, 222), (744, 86), (786, 12),
        (842, 178), (888, 38), (922, 214), (944, 118), (956, 20),
        # Game's unused upper column still completes the authored world.
        (970, 66), (1002, 218), (1040, 22), (1084, 142), (1126, 48),
        (1174, 206), (1212, 92), (1248, 18), (1266, 176), (1274, 232),
    ]
    for i, (x, y) in enumerate(upper_dots):
        px[y][x] = CREAM if i % 6 == 0 else (GOLD if i % 2 else STAR_DIM)
    _star5(px, 18, 42, 6, GOLD, (74, 48, 66, 255))
    _star5(px, 662, 198, 5, GOLD, (66, 42, 62, 255))
    _star5(px, 1252, 54, 5, PINK, (56, 30, 66, 255))
    for x, y in (
        (44, 102), (280, 64), (12, 174), (248, 196),
        (346, 72), (610, 212), (636, 52), (688, 126),
        (936, 202), (974, 34), (1218, 188), (1270, 116),
    ):
        _mini_star(px, x, y, GOLD, CREAM)

    # Large Warp Stars are landmarks distributed across the four-room world.
    _star5(px, 18, ROOM_Y + 23, 7, GOLD, (124, 72, 54, 255))
    _star5(px, 624, ROOM_Y + 83, 6, GOLD, (124, 72, 54, 255))
    _star5(px, 1260, ROOM_Y + 34, 6, GOLD, (124, 72, 54, 255))

    dots = [
        # Clock.
        (8, 48), (28, 70), (47, 28), (57, 112), (76, 17), (89, 138),
        (106, 18), (128, 14), (151, 25), (176, 10), (199, 20), (224, 8),
        (247, 28), (266, 18), (309, 42), (315, 112), (286, 104), (270, 142),
        (252, 128), (212, 139), (167, 142), (96, 158), (43, 160), (7, 128),
        # Weather.
        (326, 22), (342, 62), (371, 142), (398, 18), (430, 154), (468, 24),
        (505, 12), (548, 20), (582, 144), (611, 26), (634, 68), (639, 132),
        (330, 112), (354, 166), (416, 136), (476, 162), (530, 148), (602, 170),
        # Stopwatch.
        (646, 48), (666, 20), (702, 146), (738, 18), (772, 156), (814, 24),
        (852, 10), (896, 144), (928, 22), (952, 62), (958, 132), (680, 170),
        (724, 132), (786, 168), (842, 142), (910, 164), (944, 104), (650, 116),
        # Game.
        (966, 18), (984, 74), (1012, 148), (1048, 24), (1080, 162), (1116, 12),
        (1158, 152), (1194, 26), (1232, 138), (1264, 72), (1274, 158), (970, 124),
        (1002, 166), (1062, 136), (1128, 172), (1180, 142), (1248, 112), (1272, 20),
    ]
    for i, (x, y) in enumerate(dots):
        if _in_digit_box(x, y):
            continue
        px[ROOM_Y + y][x] = CREAM if i % 5 == 0 else (GOLD if i % 2 else STAR_DIM)

    crosses = [
        (35, 53), (8, 102), (311, 134), (266, 165), (41, 174),
        (346, 94), (382, 172), (616, 128), (636, 40), (562, 166),
        (652, 96), (694, 176), (920, 150), (948, 28), (876, 172),
        (978, 98), (1022, 174), (1226, 158), (1268, 118), (1172, 168),
    ]
    for x, y in crosses:
        if _in_digit_box(x, y):
            continue
        _mini_star(px, x, ROOM_Y + y, GOLD, CREAM)

    # The clock-only moon sits in the open right gutter below the ALARM hint.
    # Paint it after the star field so no background sparkle cuts through it.
    _crescent(
        px, 288, ROOM_Y + 58, 14,
        CREAM,
        (190, 148, 202, 255),
        GOLD,
        (54, 32, 82, 255),
        (112, 72, 136, 255),
    )

    # Three islands across 1280px: weather, stopwatch, and game.
    _floating_island(
        px, 350, ROOM_Y + 116, 27, (232, 162, 202, 255), (132, 58, 132, 255), (58, 24, 82, 255)
    )
    _floating_island(
        px, 900, ROOM_Y + 118, 29, (222, 146, 194, 255), (118, 48, 124, 255), (52, 21, 78, 255)
    )
    _floating_island(
        px, 1240, ROOM_Y + 108, 25, (232, 162, 202, 255), (126, 54, 130, 255), (56, 23, 80, 255)
    )

    # Candy hills are authored across the full width so room boundaries join exactly.
    _paint_hills(
        px,
        [
            (-30, ROOM_Y + 209, 90, 42), (112, ROOM_Y + 206, 98, 39),
            (286, ROOM_Y + 213, 124, 46), (492, ROOM_Y + 205, 108, 39),
            (676, ROOM_Y + 214, 132, 48), (886, ROOM_Y + 207, 112, 41),
            (1072, ROOM_Y + 211, 126, 45), (1288, ROOM_Y + 205, 108, 39),
        ],
        (94, 43, 116, 255),
    )
    _paint_hills(
        px,
        [
            (-54, ROOM_Y + 222, 118, 47), (136, ROOM_Y + 218, 128, 48),
            (350, ROOM_Y + 224, 132, 52), (566, ROOM_Y + 219, 122, 48),
            (770, ROOM_Y + 223, 136, 52), (988, ROOM_Y + 217, 126, 46),
            (1198, ROOM_Y + 223, 138, 51), (1360, ROOM_Y + 219, 92, 45),
        ],
        (54, 27, 82, 255),
    )
    _paint_hills(
        px,
        [
            (34, ROOM_Y + 232, 92, 39), (194, ROOM_Y + 229, 118, 43),
            (386, ROOM_Y + 233, 102, 40), (566, ROOM_Y + 230, 116, 42),
            (760, ROOM_Y + 232, 108, 41), (944, ROOM_Y + 229, 120, 43),
            (1140, ROOM_Y + 233, 112, 41), (1306, ROOM_Y + 230, 96, 40),
        ],
        (28, 16, 50, 255),
    )

    for x, y in (
        (11, 181), (81, 184), (207, 181), (305, 183),
        (356, 178), (442, 184), (574, 177), (632, 182),
        (676, 180), (758, 185), (862, 178), (946, 183),
        (986, 179), (1078, 184), (1186, 177), (1260, 182),
    ):
        _plot(px, x, ROOM_Y + y, HAZE)
        if x in (81, 574, 862, 1186):
            _plot(px, x + 1, ROOM_Y + y, GOLD)
    return px


def make_wx(kind):
    """16x16 weather glyph. Gold/cream/pink, plus rain blue."""
    W = H = 16
    px = [[(0, 0, 0, 0) for _ in range(W)] for _ in range(H)]
    G = GOLD_HI
    GL = GOLD_LO
    C = (255, 236, 214, 255)
    P = (255, 142, 200, 255)
    K = (18, 10, 22, 255)
    BL = (74, 148, 255, 255)
    if kind == "sun":
        fill_ellipse(px, 7.5, 7.5, 4.2, 4.2, K)
        fill_ellipse(px, 7.5, 7.5, 3.4, 3.4, G)
        fill_ellipse(px, 6.4, 6.4, 1.2, 1.2, C)
        for a in range(8):
            ang = a * math.pi / 4
            x = int(round(7.5 + 6.2 * math.cos(ang)))
            y = int(round(7.5 + 6.2 * math.sin(ang)))
            _plot(px, x, y, GL)
    elif kind == "rain":
        fill_ellipse(px, 8.0, 5.5, 5.2, 3.2, K)
        fill_ellipse(px, 8.0, 5.5, 4.4, 2.5, C)
        for x, y in ((4, 10), (7, 12), (10, 11), (13, 13)):
            _plot(px, x, y, BL)
            _plot(px, x, y + 1, BL)
    elif kind == "wind":
        for y, x0, n in ((4, 2, 11), (7, 4, 10), (10, 3, 9)):
            for x in range(x0, x0 + n):
                _plot(px, x, y, C if (x + y) & 1 else P)
    elif kind == "snow":
        cx, cy = 7, 7
        for i in range(-5, 6):
            _plot(px, cx + i, cy, C)
            _plot(px, cx, cy + i, C)
        for i in range(-3, 4):
            _plot(px, cx + i, cy + i, C)
            _plot(px, cx + i, cy - i, C)
        _plot(px, 2, 2, C)
        _plot(px, 12, 12, C)
    else:
        fill_ellipse(px, 6.0, 8.0, 4.0, 2.8, K)
        fill_ellipse(px, 10.0, 7.0, 4.4, 3.0, K)
        fill_ellipse(px, 6.0, 8.0, 3.2, 2.1, C)
        fill_ellipse(px, 10.0, 7.0, 3.6, 2.3, C)
    return px


def _make_cloud_asset(w, h, puffs, palette, fringe_alpha, glint=None):
    """Paint one reusable alpha cloud from overlapping authored puffs."""
    CLEAR = (0, 0, 0, 0)
    cloud_px = [[CLEAR for _ in range(w)] for _ in range(h)]

    def memberships(cloud_puffs, x, y, grow=0):
        hits = []
        for cx, cy, rx, ry in cloud_puffs:
            erx = rx + grow
            ery = ry + grow
            dx = (x - cx) / erx
            dy = (y - cy) / ery
            d2 = dx * dx + dy * dy
            if d2 <= 1.0:
                hits.append((d2, dx, dy, cx, cy))
        return hits

    outline, shadow, body, blush, cloud, cream = palette
    fringe = (outline[0], outline[1], outline[2], fringe_alpha)
    for y in range(h):
        for x in range(w):
            if memberships(puffs, x, y, grow=2):
                cloud_px[y][x] = fringe
            if memberships(puffs, x, y, grow=1):
                cloud_px[y][x] = outline

    # Shade from each nearest puff's own axis so every lobe remains round.
    for y in range(h):
        for x in range(w):
            hits = memberships(puffs, x, y)
            if not hits:
                continue
            _, dx, dy, _, _ = min(hits, key=lambda hit: hit[0])
            if dy < -0.38:
                color = cream
            elif dy < 0.02:
                color = cloud
            elif dy < 0.52:
                color = blush
            elif dy < 0.78:
                color = body
            else:
                color = shadow
            if color == cloud and dx < -0.15 and ((x + y * 3) & 7) == 0:
                color = cream
            cloud_px[y][x] = color

    if glint is not None:
        _mini_star(cloud_px, glint[0], glint[1],
                   (255, 229, 102, 255), cream)
    return cloud_px


def make_clouds():
    """Hero, medium, and small cloud tiers shared by all lower rooms."""
    hero_palette = (
        (76, 52, 108, 255),
        (126, 92, 160, 255),
        (210, 174, 220, 255),
        (244, 202, 224, 255),
        (255, 232, 240, 255),
        (255, 248, 232, 255),
    )
    distant_palette = (
        (78, 56, 110, 225),
        (122, 94, 154, 235),
        (202, 170, 214, 242),
        (236, 198, 222, 246),
        (250, 226, 236, 250),
        (255, 242, 226, 252),
    )

    hero = _make_cloud_asset(
        152, 45,
        [
            (65, 10, 19, 9), (90, 10, 21, 10),
            (77, 18, 37, 14), (42, 21, 23, 11),
            (118, 21, 24, 11), (21, 26, 16, 8),
            (140, 26, 11, 8),
        ],
        hero_palette, 90, glint=(44, 20),
    )
    medium = _make_cloud_asset(
        80, 27,
        [
            (16, 17, 14, 7), (32, 11, 18, 10), (49, 10, 18, 10),
            (64, 16, 14, 8), (42, 18, 25, 8),
        ],
        distant_palette, 70,
    )
    small = _make_cloud_asset(
        48, 19,
        [(11, 12, 10, 5), (24, 8, 14, 7), (38, 12, 9, 5)],
        distant_palette, 60,
    )
    return hero, medium, small


def make_chevron(up=True):
    W, H = 16, 8
    px = [[(0, 0, 0, 0) for _ in range(W)] for _ in range(H)]
    G = GOLD_HI
    D = GOLD_LO
    rows = [
        ".......gg.......",
        "......gggg......",
        ".....ggddgg.....",
        "....ggd..dgg....",
        "...ggd....dgg...",
        "..ggd......dgg..",
        ".ggd........dgg.",
        "gg............gg",
    ]
    if not up:
        rows = list(reversed(rows))
    stamp(px, 0, 0, rows, {"g": G, "d": D})
    return px


def img_dsc(var, data_name, w, h, alpha=True):
    cf = "LV_IMG_CF_TRUE_COLOR_ALPHA" if alpha else "LV_IMG_CF_TRUE_COLOR"
    return f"""
static const lv_img_dsc_t {var} = {{
#if LV_BIG_ENDIAN_SYSTEM
    {{{h}, {w}, 0, 0, {cf}}},
#else
    {{{cf}, 0, 0, {w}, {h}}},
#endif
    sizeof({data_name}),
    {data_name},
}};
"""


def main():
    idle = draw_kirby64(False)
    blink = draw_kirby64(True)
    wave = draw_kirby64(False, "wave")
    wave2 = draw_kirby64(False, "wave2")
    inhale = draw_kirby64(False, "inhale")
    squash = draw_kirby64(False, "squash")

    write_ppm(PREV / "kirby-idle.ppm", idle)
    write_ppm(PREV / "kirby-blink.ppm", blink)
    write_ppm(PREV / "kirby-wave.ppm", wave)
    write_ppm(PREV / "kirby-wave2.ppm", wave2)
    write_ppm(PREV / "kirby-inhale.ppm", inhale)
    write_ppm(PREV / "kirby-squash.ppm", squash)

    parts = [
        "#ifndef KIRBY_SPRITE_H",
        "#define KIRBY_SPRITE_H",
        "",
        "#include <lvgl.h>",
        "",
        "#define KIRBY_SPR_W 64",
        "#define KIRBY_SPR_H 64",
        "",
        c_array("kirby_idle_map", encode_alpha(idle)),
        "",
        c_array("kirby_blink_map", encode_alpha(blink)),
        "",
        c_array("kirby_wave_map", encode_alpha(wave)),
        "",
        c_array("kirby_wave2_map", encode_alpha(wave2)),
        "",
        c_array("kirby_inhale_map", encode_alpha(inhale)),
        "",
        c_array("kirby_squash_map", encode_alpha(squash)),
        img_dsc("kirby_spr_idle", "kirby_idle_map", 64, 64),
        img_dsc("kirby_spr_blink", "kirby_blink_map", 64, 64),
        img_dsc("kirby_spr_wave", "kirby_wave_map", 64, 64),
        img_dsc("kirby_spr_wave2", "kirby_wave2_map", 64, 64),
        img_dsc("kirby_spr_inhale", "kirby_inhale_map", 64, 64),
        img_dsc("kirby_spr_squash", "kirby_squash_map", 64, 64),
        "",
        c_array("warp_star_map", encode_alpha(make_star())),
        img_dsc("warp_star_spr", "warp_star_map", 16, 16),
        "",
        c_array("wx_sun_map", encode_alpha(make_wx("sun"))),
        img_dsc("wx_sun_spr", "wx_sun_map", 16, 16),
        c_array("wx_rain_map", encode_alpha(make_wx("rain"))),
        img_dsc("wx_rain_spr", "wx_rain_map", 16, 16),
        c_array("wx_wind_map", encode_alpha(make_wx("wind"))),
        img_dsc("wx_wind_spr", "wx_wind_map", 16, 16),
        c_array("wx_snow_map", encode_alpha(make_wx("snow"))),
        img_dsc("wx_snow_spr", "wx_snow_map", 16, 16),
        c_array("wx_cloud_map", encode_alpha(make_wx("cloud"))),
        img_dsc("wx_cloud_spr", "wx_cloud_map", 16, 16),
        c_array("wx_sun32_map", encode_alpha(scale_nn(make_wx("sun")))),
        img_dsc("wx_sun_spr32", "wx_sun32_map", 32, 32),
        c_array("wx_rain32_map", encode_alpha(scale_nn(make_wx("rain")))),
        img_dsc("wx_rain_spr32", "wx_rain32_map", 32, 32),
        c_array("wx_wind32_map", encode_alpha(scale_nn(make_wx("wind")))),
        img_dsc("wx_wind_spr32", "wx_wind32_map", 32, 32),
        c_array("wx_snow32_map", encode_alpha(scale_nn(make_wx("snow")))),
        img_dsc("wx_snow_spr32", "wx_snow32_map", 32, 32),
        c_array("wx_cloud32_map", encode_alpha(scale_nn(make_wx("cloud")))),
        img_dsc("wx_cloud_spr32", "wx_cloud32_map", 32, 32),
        c_array("chev_up_map", encode_alpha(make_chevron(True))),
        img_dsc("chev_up_spr", "chev_up_map", 16, 8),
        c_array("chev_dn_map", encode_alpha(make_chevron(False))),
        img_dsc("chev_dn_spr", "chev_dn_map", 16, 8),
        "",
        "#endif",
        "",
    ]
    (OUT / "kirby_sprite.h").write_text("\n".join(parts))

    dparts = [
        "#ifndef PHOS_DIGITS_H",
        "#define PHOS_DIGITS_H",
        "",
        "#include <lvgl.h>",
        "",
        "#define PHOS_DIGIT_W 36",
        "#define PHOS_DIGIT_H 64",
        "#define PHOS_COLON_W 14",
        "#define PHOS_DOT_W 14",
        "",
    ]
    glyphs = list("0123456789-")
    for g in glyphs:
        px = make_digit(g)
        tag = "dash" if g == "-" else g
        dparts.append(c_array(f"phos_d{tag}_map", encode_alpha(px)))
        dparts.append(img_dsc(f"phos_d{tag}", f"phos_d{tag}_map", 36, 64))
        write_ppm(PREV / f"digit-{tag}.ppm", px)
    colon = make_colon()
    dparts.append(c_array("phos_colon_map", encode_alpha(colon)))
    dparts.append(img_dsc("phos_colon", "phos_colon_map", 14, 64))
    write_ppm(PREV / "digit-colon.ppm", colon)
    dot = make_dot()
    dparts.append(c_array("phos_dot_map", encode_alpha(dot)))
    dparts.append(img_dsc("phos_dot", "phos_dot_map", 14, 64))
    write_ppm(PREV / "digit-dot.ppm", dot)

    dparts.append(
        """
static const lv_img_dsc_t *phos_glyph(char c) {
    switch (c) {
    case '0': return &phos_d0;
    case '1': return &phos_d1;
    case '2': return &phos_d2;
    case '3': return &phos_d3;
    case '4': return &phos_d4;
    case '5': return &phos_d5;
    case '6': return &phos_d6;
    case '7': return &phos_d7;
    case '8': return &phos_d8;
    case '9': return &phos_d9;
    case ':': return &phos_colon;
    case '.': return &phos_dot;
    default:  return &phos_ddash;
    }
}
"""
    )
    dparts.append("#endif\n")
    (OUT / "phos_digits.h").write_text("\n".join(dparts))

    # Reusable alpha foregrounds: one clock-only hero and two distant tiers.
    cloud_hero, cloud_medium, cloud_small = make_clouds()
    fparts = [
        "#ifndef PHOS_CLOUD_SPRITES_H",
        "#define PHOS_CLOUD_SPRITES_H",
        "",
        "#include <lvgl.h>",
        "",
        "#define PHOS_CLOUD_HERO_W 152",
        "#define PHOS_CLOUD_HERO_H 45",
        "#define PHOS_CLOUD_MEDIUM_W 80",
        "#define PHOS_CLOUD_MEDIUM_H 27",
        "#define PHOS_CLOUD_SMALL_W 48",
        "#define PHOS_CLOUD_SMALL_H 19",
        "",
        c_array("phos_cloud_hero_map", encode_alpha(cloud_hero)),
        img_dsc("phos_cloud_hero", "phos_cloud_hero_map", 152, 45, alpha=True),
        c_array("phos_cloud_medium_map", encode_alpha(cloud_medium)),
        img_dsc("phos_cloud_medium", "phos_cloud_medium_map", 80, 27, alpha=True),
        c_array("phos_cloud_small_map", encode_alpha(cloud_small)),
        img_dsc("phos_cloud_small", "phos_cloud_small_map", 48, 19, alpha=True),
        "",
        "#endif",
        "",
    ]
    (OUT / "phos_floor.h").write_text("\n".join(fparts))

    sky = make_sky()
    sparts = [
        "#ifndef PHOS_SKY_H",
        "#define PHOS_SKY_H",
        "",
        "#include <lvgl.h>",
        "",
        "#define PHOS_SKY_W 1280",
        "#define PHOS_SKY_HEIGHT 480",
        "",
        c_array("phos_sky_map", encode_true(sky)),
        img_dsc("phos_sky", "phos_sky_map", 1280, 480, alpha=False),
        "",
        "#endif",
        "",
    ]
    (OUT / "phos_sky.h").write_text("\n".join(sparts))
    write_ppm(PREV / "phos-sky.ppm", sky)
    write_ppm(PREV / "phos-sky-upper.ppm", sky[:240])
    write_ppm(PREV / "phos-sky-room.ppm", sky[240:])
    for room_index, name in enumerate(("clock", "weather", "stopwatch", "game")):
        x_start = room_index * 320
        write_ppm(
            PREV / f"phos-upper-{name}.ppm",
            [row[x_start:x_start + 320] for row in sky[:240]],
        )
    write_ppm(PREV / "phos-cloud-hero.ppm", cloud_hero)
    write_ppm(PREV / "phos-cloud-medium.ppm", cloud_medium)
    write_ppm(PREV / "phos-cloud-small.ppm", cloud_small)

    def room_preview(room_index, placements):
        x_start = room_index * 320
        room = [row[x_start:x_start + 320] for row in sky[240:]]
        for asset, x0, y0 in placements:
            for y, row in enumerate(asset):
                yy = y0 + y
                if not (0 <= yy < 240):
                    continue
                for x, pixel in enumerate(row):
                    xx = x0 + x
                    if not (0 <= xx < 320) or not pixel[3]:
                        continue
                    a = pixel[3] / 255.0
                    bg = room[yy][xx]
                    room[yy][xx] = (
                        int(bg[0] + (pixel[0] - bg[0]) * a),
                        int(bg[1] + (pixel[1] - bg[1]) * a),
                        int(bg[2] + (pixel[2] - bg[2]) * a),
                        255,
                    )
        return room

    room_clouds = {
        "clock": (0, [(cloud_small, 18, 197), (cloud_small, 258, 193), (cloud_hero, 84, 184)]),
        "weather": (1, [(cloud_medium, 12, 199), (cloud_small, 122, 184), (cloud_medium, 226, 200)]),
        "stopwatch": (2, [(cloud_small, 14, 198), (cloud_medium, 104, 190), (cloud_small, 258, 201)]),
        "game": (3, [(cloud_small, 8, 210), (cloud_medium, 120, 203), (cloud_small, 264, 210)]),
        "game-play": (3, [
            (cloud_small, 16, 190), (cloud_medium, 76, 184),
            (cloud_small, 168, 188), (cloud_medium, 228, 185),
        ]),
    }
    for name, (room_index, placements) in room_clouds.items():
        write_ppm(PREV / f"phos-room-{name}.ppm", room_preview(room_index, placements))
    print(
        "wrote sprites",
        (OUT / "kirby_sprite.h").stat().st_size,
        (OUT / "phos_digits.h").stat().st_size,
        (OUT / "phos_floor.h").stat().st_size,
        (OUT / "phos_sky.h").stat().st_size,
    )


if __name__ == "__main__":
    main()
