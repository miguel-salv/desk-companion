#!/usr/bin/env python3
"""Turn the PNGs in v2/poses into art the clock can use.

    python3 tools/gen_poses.py          convert
    python3 tools/gen_poses.py --show   convert, rebuild the simulator, and open it

File names and sizes are explained in poses/README.md.
"""
import re
import struct
import subprocess
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "firmware" / "main" / "src" / "ui" / "art_poses.h"

# In the order of Feeling, in core/mood.h.
MOODS = ["calm", "sunny", "windy", "wet", "cold", "drowsy", "sleepy", "lonely", "happy", "excited", "puffed"]
SMALL, LARGE, MOST_FRAMES, FRAME_MS = 64, 128, 8, 250
NAME = re.compile(r"([a-z]+)(?:-(\d+))?(?:@(\d+)ms)?$")


class Problem(Exception):
    pass


def read_png(data):
    """Returns width, height and rows of (r, g, b, a)."""
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise Problem("it isn't a PNG, whatever its name says. Export it as PNG")
    at, body, palette, clear, head = 8, b"", None, None, None
    while at + 8 <= len(data):
        size, kind = struct.unpack(">I4s", data[at:at + 8])
        chunk = data[at + 8:at + 8 + size]
        if len(chunk) != size:
            raise Problem("the file is cut short. Export it again")
        if zlib.crc32(kind + chunk) != int.from_bytes(data[at + 8 + size:at + 12 + size], "big"):
            raise Problem("the file is damaged. Export it again")
        if kind == b"IHDR":
            head = struct.unpack(">IIBBBBB", chunk)
        elif kind == b"PLTE":
            palette = [tuple(chunk[i:i + 3]) for i in range(0, size, 3)]
        elif kind == b"tRNS":
            clear = chunk
        elif kind == b"IDAT":
            body += chunk
        elif kind == b"IEND":
            break
        at += 12 + size
    if not head:
        raise Problem("the file is damaged. Export it again")
    w, h, depth, colour, _, _, interlaced = head
    if interlaced:
        raise Problem("it is saved as interlaced. Export it again with that switched off")
    if w > 4096 or h > 4096:
        raise Problem(f"it is {w} x {h}, which is far too big")
    parts = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}.get(colour)
    if not parts or depth not in (1, 2, 4, 8, 16) or (colour == 3 and not palette):
        raise Problem("it is a kind of PNG this script can't read. Export it as ordinary RGBA")
    try:
        raw = zlib.decompress(body)
    except zlib.error:
        raise Problem("the file is damaged. Export it again")
    line = (w * depth * parts + 7) // 8
    step = max(1, depth * parts // 8)
    if len(raw) < (line + 1) * h:
        raise Problem("the file is cut short. Export it again")

    rows, before = [], bytearray(line)
    for y in range(h):
        how, row = raw[y * (line + 1)], bytearray(raw[y * (line + 1) + 1:(y + 1) * (line + 1)])
        for i in range(line):
            a = row[i - step] if i >= step else 0
            b = before[i]
            c = before[i - step] if i >= step else 0
            if how == 1:
                row[i] = (row[i] + a) & 255
            elif how == 2:
                row[i] = (row[i] + b) & 255
            elif how == 3:
                row[i] = (row[i] + (a + b) // 2) & 255
            elif how == 4:
                p = a + b - c
                near = min((abs(p - a), 0, a), (abs(p - b), 1, b), (abs(p - c), 2, c))[2]
                row[i] = (row[i] + near) & 255
        before = row

        if depth == 16:
            values = [struct.unpack_from(">H", row, i)[0] for i in range(0, line, 2)]
        elif depth == 8:
            values = list(row)
        else:
            values = [row[i * depth // 8] >> (8 - depth - i * depth % 8) & ((1 << depth) - 1) for i in range(w * parts)]
        most = (1 << depth) - 1
        out = []
        for x in range(w):
            v = tuple(values[x * parts:(x + 1) * parts])
            if colour == 3:
                if v[0] >= len(palette):
                    raise Problem("the file is damaged. Export it again")
                out.append(palette[v[0]] + (clear[v[0]] if clear and v[0] < len(clear) else 255,))
                continue
            see_through = clear and colour in (0, 2) and v == struct.unpack(f">{parts}H", clear)
            v = tuple(c * 255 // most for c in v)
            alpha = v[-1] if colour in (4, 6) else 0 if see_through else 255
            out.append((v[:1] * 3 if colour in (0, 4) else v[:3]) + (alpha,))
        rows.append(out)
    return w, h, rows


def fit(w, h, rows):
    """64 x 64, shrinking a clean enlargement. 128 x 128 stays if it has the detail."""
    if w != h:
        raise Problem(f"it is {w} x {h}. It needs to be square, 64 x 64")
    if w > SMALL and w % SMALL == 0:
        n = w // SMALL
        if all(rows[y][x] == rows[y // n * n][x // n * n] for y in range(h) for x in range(w)):
            return SMALL, [row[::n] for row in rows[::n]]
    if w in (SMALL, LARGE):
        return w, rows
    raise Problem(f"it is {w} x {h}. It needs to be 64 x 64, or a clean enlargement of that such as 512 x 512")


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def find(folder):
    """Returns {mood: (milliseconds, [paths in order])}."""
    found = {}
    for path in sorted(folder.iterdir()):
        if path.suffix.lower() != ".png" or path.name.startswith("."):
            continue
        m = NAME.match(path.stem.lower())
        if not m or m[1] not in MOODS:
            raise Problem(f"{path.name}: that isn't a mood. Use one of: {', '.join(MOODS)}")
        number = int(m[2] or 1)
        ms, frames = found.setdefault(m[1], [None, {}])
        if number in frames:
            raise Problem(f"{path.name}: {frames[number].name} already has that number")
        if not 1 <= number <= MOST_FRAMES:
            raise Problem(f"{path.name}: number them from 1 to {MOST_FRAMES}")
        if m[3]:
            found[m[1]][0] = max(30, int(m[3]))
        frames[number] = path
    for mood, (ms, frames) in found.items():
        missing = [n for n in range(1, max(frames) + 1) if n not in frames]
        if missing:
            raise Problem(f"{mood}-{missing[0]}.png is missing. Number them from 1 with no gaps")
    return {mood: (ms or FRAME_MS, [frames[n] for n in sorted(frames)]) for mood, (ms, frames) in found.items()}


def convert(folder):
    """Returns the header's text, and a line about each mood."""
    found = find(folder)
    parts = ["// Made by v2/tools/gen_poses.py from v2/poses. Don't edit by hand.\n#pragma once\n#include <lvgl.h>\n"]
    art, sets, notes, size = [], [], [], 0
    for mood in MOODS:
        ms, paths = found.get(mood, (FRAME_MS, []))
        sets.append(f"    {{{len(art)}, {len(paths)}, {ms}}},  // {mood}")
        for i, path in enumerate(paths):
            try:
                w, rows = fit(*read_png(path.read_bytes()))
            except Problem as e:
                raise Problem(f"{path.name}: {e}")
            if all(c[3] for row in rows for c in row):
                notes.append(f"  note: {path.name} has no see-through background, so he will be in a box")
            data = []
            for row in rows:
                for r, g, b, a in row:
                    v = rgb565(r, g, b) if a else 0
                    data += [v & 255, v >> 8, a]
            name = f"own_{mood}_{i + 1}"
            parts.append(f"static const uint8_t {name}[] = {{")
            parts += ["    " + ",".join(map(str, data[k:k + 30])) + "," for k in range(0, len(data), 30)]
            parts.append("};\n")
            art.append(f"    {{{{LV_IMG_CF_TRUE_COLOR_ALPHA, 0, 0, {w}, {w}}}, sizeof({name}), {name}}},")
            size += len(data)
        if paths:
            notes.append(f"  {mood}: {len(paths)} picture{'s' if len(paths) > 1 else ''}")
    parts.append(f"constexpr int OWN_POSES = {len(art)};")
    parts.append("static const lv_img_dsc_t own_art[OWN_POSES + 1] = {\n" + "\n".join(art + ["    {},"]) + "\n};")
    parts.append("struct OwnSet { int first, count, ms; };  // one for each Feeling, in order")
    parts.append(f"static const OwnSet own_sets[{len(MOODS)}] = {{\n" + "\n".join(sets) + "\n};\n")
    return "\n".join(parts), notes, size, list(found)


def main():
    show = "--show" in sys.argv[1:]
    try:
        text, notes, size, moods = convert(ROOT / "poses")
    except Problem as e:
        sys.exit(f"Nothing was changed. {e}")
    if not OUT.exists() or OUT.read_text() != text:
        OUT.write_text(text)
    print("\n".join(notes) if notes else "  no drawings yet, so every mood uses the original sprites")
    if moods:
        print(f"  {size // 1024} KB added to the app")
    if not show:
        return
    first = next((m for m in MOODS if m in moods), "calm")
    for command in (["cmake", "-B", "sim/build", "-S", "sim"], ["cmake", "--build", "sim/build", "-j6", "--target", "clock_sim"]):
        done = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
        if done.returncode:
            sys.exit(done.stdout[-3000:] + done.stderr[-3000:])
    print(f"  opening the simulator with Kirby feeling {first}. Press M for the next mood")
    subprocess.run([str(ROOT / "sim/build/clock_sim"), "--mood", first])


if __name__ == "__main__":
    main()
