#!/usr/bin/env python3
"""Turns the simulator's .ppm screenshots into .png, twice the size by default.

    python3 shot.py a.ppm b.ppm            writes a.png and b.png beside them
    python3 shot.py --sheet out.png a.ppm b.ppm c.ppm   all on one sheet, three across
"""
import struct
import sys
import zlib


def read(path):
    data = open(path, "rb").read()
    parts = data.split(b"\n", 3)
    w, h = map(int, parts[1].split())
    return w, h, parts[3][:w * h * 3]


def write(path, w, h, rows):
    raw = b"".join(b"\0" + r for r in rows)
    chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) +
                chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def main():
    args = sys.argv[1:]
    if args and args[0] == "--sheet":
        out, shots, gap, across = args[1], [read(p) for p in args[2:]], 8, 3
        w, h = shots[0][0], shots[0][1]
        blank, rows = b"\x28" * 3, []
        for i in range(0, len(shots), across):
            line = shots[i:i + across]
            for y in range(h):
                row = b""
                for x in range(min(across, len(shots))):
                    row += line[x][2][y * w * 3:(y + 1) * w * 3] if x < len(line) else blank * w
                    row += blank * gap
                rows.append(row)
            rows += [blank * (len(rows[0]) // 3)] * gap
        write(out, len(rows[0]) // 3, len(rows), rows)
        return
    for path in args:
        w, h, px = read(path)
        rows = []
        for y in range(h):
            row = px[y * w * 3:(y + 1) * w * 3]
            big = b"".join(row[x:x + 3] * 2 for x in range(0, len(row), 3))
            rows += [big, big]
        write(path.rsplit(".", 1)[0] + ".png", w * 2, h * 2, rows)


main()
