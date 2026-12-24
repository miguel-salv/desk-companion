#!/usr/bin/env python3
"""Checks the pose converter. The pictures here are plain colour patterns."""
import struct
import sys
import tempfile
import unittest
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import gen_poses as g  # noqa: E402


def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


def png(w, h, pixel, colour=6, depth=8, extra=b"", how=0, interlaced=0):
    """pixel(x, y) gives the raw bytes of one pixel."""
    step = len(pixel(0, 0))
    raw, before = b"", bytes(w * step)
    for y in range(h):
        row = b"".join(pixel(x, y) for x in range(w))
        a = bytes(step) + row
        c = bytes(step) + before
        def guess(i):
            if how == 1: return a[i]
            if how == 2: return before[i]
            if how == 3: return (a[i] + before[i]) // 2
            if how == 4:
                p = a[i] + before[i] - c[i]
                d = [abs(p - a[i]), abs(p - before[i]), abs(p - c[i])]
                return (a[i], before[i], c[i])[d.index(min(d))]
            return 0
        raw += bytes([how]) + bytes((v - guess(i)) & 255 for i, v in enumerate(row))
        before = row
    head = struct.pack(">IIBBBBB", w, h, depth, colour, 0, 0, interlaced)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", head) + extra + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b"")


def pattern(x, y):
    return bytes([x * 4 % 256, y * 4 % 256, (x ^ y) * 4 % 256, 0 if x < 8 else 255])


class Poses(unittest.TestCase):
    def folder(self, **files):
        d = Path(tempfile.mkdtemp())
        for name, data in files.items():
            (d / (name.replace("_", "-") + ".png")).write_bytes(data)
        return d

    def refused(self, words, **files):
        with self.assertRaises(g.Problem) as e:
            g.convert(self.folder(**files))
        self.assertIn(words, str(e.exception))

    def test_every_way_of_packing_reads_the_same(self):
        want = [[tuple(pattern(x, y)) for x in range(64)] for y in range(64)]
        for how in range(5):
            self.assertEqual(g.read_png(png(64, 64, pattern, how=how)), (64, 64, want))

    def test_other_kinds_of_png(self):
        red = (255, 0, 0, 255)
        deep = png(64, 64, lambda x, y: b"\xff\xff\0\0\0\0\xff\xff", depth=16)
        plain = png(64, 64, lambda x, y: b"\xff\0\0", colour=2)
        listed = png(64, 64, lambda x, y: b"\x01", colour=3, extra=chunk(b"PLTE", b"\0\0\0\xff\0\0") + chunk(b"tRNS", b"\0"))
        for data in (deep, plain, listed):
            self.assertEqual(g.read_png(data)[2][5][5], red)
        see = png(64, 64, lambda x, y: b"\0", colour=3, extra=chunk(b"PLTE", b"\0\0\0") + chunk(b"tRNS", b"\0"))
        self.assertEqual(g.read_png(see)[2][0][0][3], 0)
        grey = png(64, 64, lambda x, y: b"\x80\x40", colour=4)
        self.assertEqual(g.read_png(grey)[2][0][0], (128, 128, 128, 64))

    def test_sizes(self):
        big = png(512, 512, lambda x, y: pattern(x // 8, y // 8))
        self.assertEqual(g.convert(self.folder(happy=big))[0], g.convert(self.folder(happy=png(64, 64, pattern)))[0])
        self.assertIn("128, 128}", g.convert(self.folder(happy=png(128, 128, pattern)))[0])
        self.refused("64 x 64", happy=png(100, 100, pattern))
        self.refused("64 x 64", happy=png(512, 512, pattern))
        self.refused("square", happy=png(64, 32, pattern))

    def test_names_and_frames(self):
        p = png(64, 64, pattern)
        d = self.folder(happy_1=p, happy_2=p, calm=p)
        (d / "happy-1.png").rename(d / "happy-1@120ms.png")
        (d / "notes.txt").write_text("ignored")
        text = g.convert(d)[0]
        self.assertIn("OWN_POSES = 3;", text)
        self.assertIn("{1, 2, 120},  // happy", text)
        self.assertIn("{0, 1, 250},  // calm", text)
        self.refused("isn't a mood", hapy=p)
        self.refused("happy-2.png is missing", happy_1=p, happy_3=p)
        self.refused("already has that number", happy=p, happy_1=p)

    def test_bad_files_are_explained(self):
        good = png(64, 64, pattern)
        self.refused("isn't a PNG", happy=b"GIF89a")
        self.refused("interlaced", happy=png(64, 64, pattern, interlaced=1))
        self.refused("cut short", happy=good[:-200])
        self.refused("damaged", happy=good[:100] + bytes([good[100] ^ 1]) + good[101:])

    def test_solid_backgrounds_are_pointed_out(self):
        notes = g.convert(self.folder(happy=png(64, 64, lambda x, y: b"\1\2\3\xff")))[1]
        self.assertTrue(any("in a box" in n for n in notes))

    def test_names_match_the_clock(self):
        cpp = (ROOT / "firmware/main/src/core/mood.cpp").read_text()
        names = cpp[cpp.index("names[FEELINGS] = {"):cpp.index("};")]
        self.assertEqual([m for m in names.split('"') if m.isalpha()], g.MOODS)

    def test_no_drawings_is_fine(self):
        self.assertIn("OWN_POSES = 0;", g.convert(self.folder())[0])


if __name__ == "__main__":
    unittest.main()
