#!/usr/bin/env python3
"""Pack web/setup.html, with every time zone, into the firmware.

Run after changing the page. The time zones come from this Mac.
"""
import gzip
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "firmware" / "main" / "src" / "core" / "setup_page.h"
ZONEINFO = Path("/usr/share/zoneinfo")


def rule(name):
    """How the zone keeps time, in the short form the clock uses."""
    return (ZONEINFO / name).read_bytes().rstrip(b"\n").rsplit(b"\n", 1)[1].decode()


def main():
    rules, zones, listed = [], [], set()
    for line in (ZONEINFO / "zone.tab").read_text().splitlines():
        if line.startswith("#"):
            continue
        country, _, name = line.split("\t")[:3]
        r = rule(name)
        if r not in rules:
            rules.append(r)
        zones.append(f"{country},{name},{rules.index(r)}")
        listed.add(name)

    # Older names that phones still use, such as Asia/Calcutta.
    links = [l.split()[1:3] for l in (ZONEINFO / "tzdata.zi").read_text().splitlines() if l.startswith("L ")]
    same = {}
    for name in listed:
        same.setdefault((ZONEINFO / name).read_bytes(), name)
    aliases = []
    for target, alias in links:
        if alias in listed or not (ZONEINFO / alias).exists():
            continue
        real = target if target in listed else same.get((ZONEINFO / alias).read_bytes())
        if real:
            aliases.append(f"{alias}={real}")

    data = (f"const RULES = {json.dumps(rules, separators=(',', ':'))};\n"
            f"const ZONES = \"{'|'.join(zones)}\";\nconst ALIASES = \"{'|'.join(aliases)}\";")
    page = (ROOT / "web" / "setup.html").read_text().replace("/*DATA*/", data)
    packed = gzip.compress(page.encode(), 9, mtime=0)
    rows = [", ".join(str(b) for b in packed[i:i + 24]) for i in range(0, len(packed), 24)]
    OUT.write_text("// Made by tools/gen_page.py from web/setup.html. Gzipped.\n#pragma once\n#include <cstdint>\n\n"
                   f"inline const uint8_t SETUP_PAGE[{len(packed)}] = {{\n    " + ",\n    ".join(rows) + ",\n};\n")
    print(f"page: {len(page) // 1024} KB, {len(packed) // 1024} KB packed. {len(zones)} zones, {len(rules)} rules, {len(aliases)} old names")


if __name__ == "__main__":
    main()
