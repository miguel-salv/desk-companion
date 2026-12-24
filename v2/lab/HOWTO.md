# How to build a prototype

Read [`BRIEF.md`](BRIEF.md) first. Everything here is run from `v2/lab/`.

## Start

```bash
cp -R _base NAME
```

Your folder now has its own full copy of the v2 firmware, simulator, relay and tests, plus the lab's additions below. Change anything inside it. Never change `_base`, `tools/` or another prototype. If `_base` has a bug, fix it in your copy and say so in your report.

## What `_base` adds to v2

- **`core/feature.h`**: the logic half of a feature. No LVGL, no waiting, and it can be tested on the Mac. `core/example.h` is a small working one. Replace it with yours in `core/all_features.cpp`.
- **`ui/more.h`**: a sixth room, More, with a tile per feature. Your screen is created when opened and deleted when closed. List it in `ui/all_screens.cpp`.
- **`Features::send`**: sends to the same feature on the other clock, encrypted, once and in order. It returns `Full` when 12 are waiting, so combine what is waiting into one message.
- **`Features::save` and `load`**: one file each, all or nothing. A save takes some milliseconds and wears the flash, so save when something changes, never on a timer.
- **Crash protection**: three crashes in a row start the clock without features. The timer now survives a restart.
- **Also**: `sound_notes()` for your own notes, `Platform::motion()` and `lux()` (pretend in the simulator, not written for the board), `Kirby::destroy()`, and `Brain::hour()`, `quiet()`, `light_up()` and `feature_busy()`.

A feature may also change existing screens in its own copy, such as the clock page or the night clock. Keep those changes small and list them in its README, because someone has to merge them later.

## Commands

| Command | What it does |
| --- | --- |
| `tools/build.sh NAME` | Builds the simulator and tests into `build/NAME` |
| `SANITIZE=1 tools/build.sh NAME` | The same with memory checks, into `build/NAME-san` |
| `tools/test.sh NAME` | Every test, in four parts at once |
| `build/NAME/clock_tests part_of_a_name` | Only those tests |
| `build/NAME/clock_sim --script "..."` | One clock without a window. Commands are in `run_script` in `sim/main.cpp` |
| `tools/duo.sh NAME "script a" "script b"` | Two linked clocks through a real relay. `TROUBLE=1` makes it lose, repeat and shuffle |
| `python3 tools/shot.py a.ppm` | Turns a screenshot into `a.png`. `--sheet all.png a.ppm b.ppm` puts several on one sheet |
| `tools/board.sh NAME` | Compiles for the board. **The lead runs this, not you** |

Script commands the lab added: `open TAG`, `shut`, `feat TAG anything` (runs your `debug()`), `tilt x y z`, `knock`, `lux n`, `hour 22` (skip to that hour), `power` (power cut, then the script carries on), `touch`.

Keep commands quick: under a minute each, with independent ones side by side in one call. Several agents share this Mac (8 cores, 8 GB), so don't raise `JOBS`, and run the `SANITIZE` build once near the end, not every time.

## What to know about LVGL and the board

- LVGL 8.4, 16-bit colour, C++17. LVGL has 192 KB of its own memory and the existing screens use about 133 KB. Open and close your screen 50 times and check with the `say` command that memory comes back.
- Large buffers belong in `malloc`, which lands in PSRAM on the board. A full 480 x 320 picture is 300 KB.
- Redraw only what changed. The `cost` command says how much is sent each second. **100% takes 31 ms of the board's time**, and 3,200% is all of it. Aim for under 1,000% while something moves and under 100% when still.
- Reuse `label`, `button`, `box`, `picture`, `Digits`, `Wheel` and the colours in `ui/widgets.h`. The two fonts are 16 and 24 pixels high and have only upper-case shapes, digits and common marks.
- Touch targets: at least 44 pixels high.
- `update()` runs every loop, so cache what you showed and change only differences.

## Done means

1. It works in the simulator, alone and with the other clock if it is linked.
2. `tests/NAME_tests.cpp` covers the logic: ordinary use, both people acting at once, messages that are late, repeated or from an older version, a power cut at any point, storage full, an unknown time, midnight and a time zone change, and pairing afresh. All the older tests still pass, and pass again with `SANITIZE=1`.
3. A test shows the alarm and timer still ring while your feature is busy, open or failing.
4. `shots/` has 3 to 6 screenshots as `.png`, taken in daytime at full brightness (`hour 14; touch`). Look at every one yourself and fix anything cut off, overlapping or ugly.
5. `README.md` in your folder, one page: what it is, how to try it, what changed in existing files, what it saves and sends (sizes), memory and redraw cost, what can only be checked on the real board, poses to draw (words only), and known problems.

## Found while building

- `hour N` in a script drops the link for a moment. Use `wait 3000; hour 14; pass 100`.
- Rain alone costs about 1,350% on the clock page in `_base`, so measure your own cost in clear weather and give the difference.
- If something covers a page in the middle of a drag, the finger can press whatever appears, such as Dismiss. Guard your own drags against it.
- `LV_MIN` and `LV_MAX` work out their arguments twice, so never put a call with side effects inside them.
- A screen with a `pointer` gets no drag protection from `_base`: a drag that starts on a button still taps it. Handle it in your screen, as `next-time` does, and test it.
- A playing voice is heard instead of the alarm tune until something stops it. Any screen that plays a voice must stop it the moment the alarm or timer rings.
