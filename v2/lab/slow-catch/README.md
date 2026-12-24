# Slow Catch

One comet, thrown between the two clocks. When it is yours it hangs on the clock page. Hold it until it follows your finger, pull back and flick. Later it flies in on their screen with the same speed and bend, and hangs there until they feel like throwing it back. Tag: `catch`.

![Hanging](shots/1-hanging.png) ![Seven throws](shots/5-seven-throws.png)

## Try it

From `v2/lab/`: `tools/build.sh slow-catch`, then `tools/duo.sh slow-catch` for two linked windows. `build/slow-catch/clock_sim` alone plays with Kirby. In scripts:

- `feat catch throw [vx vy bend color]` throws it, `feat catch arrive [vx vy bend color sky]` pretends the other clock did, and `feat catch log 7` fills in seven throws.
- Skipping hours breaks the link for a minute, so use `wait 3000; hour 14; pass 100` before testing two clocks.

## How it behaves

- **Throwing or swiping:** the finger must rest on the comet for 0.18 s. A quick swipe that starts there still changes rooms, and a tap opens the last seven throws. Kirby's own tap area is untouched. Too gentle a toss just falls back to its place.
- **Feel:** the comet trails the finger a little, and a hard flick is at most three times as fast as a soft one. Gravity is low, clouds are bouncy.
- **While it is away:** a dotted ring marks its place, the specks of your throw stay in the sky, and the corner says ON ITS WAY, then DELIVERED. Tap the ring and Kirby gives you a spare star to play with.
- **Arriving:** by day it flies in if the screen was touched in the last 20 minutes. Otherwise it waits half in sight at the edge, with one soft chime, until a touch. From 9 PM to 7 AM it is silent and only comes in if tapped. In a game, a note or another room, it waits until the clock page is back.
- **No other clock:** Kirby catches it in his mouth and throws it back after seconds, or up to a minute.
- **Staying fresh:** five colors, chosen by how long you hold. It brings rain, snow, wind or stars from the sky it was thrown through. The tail grows and every dozen throws the comet changes shape. Some landings skip on the clouds or bounce off Kirby's head. No number is ever shown.

## Why there is only ever one

Each clock keeps only the number of throws so far. Even: the clock that made the pairing code has it. Odd: the other one. Only the holder can add one, and the higher number wins. The throw is saved before anything moves, and refused if it can't be saved. A clock without the comet checks after a restart and once a night, so a lost throw is told again. A clock whose file is gone shows no comet until the other one answers.

## Changes to existing files

| File | Change |
| --- | --- |
| `ui/ui.cpp`, `pages.h` | Touches are offered to the comet first. `ui_clock_page()` |
| `ui/page_clock.cpp` | Three calls: create, update, corner words |
| `ui/kirby.h`, `.cpp` | `pose()` holds one of his six sprites for a moment. `still()` stops him floating |
| `core/all_features.cpp`, `ui/all_screens.cpp` | Lists this feature instead of the example |
| `tests/check.h`, `tests.cpp` | `slow_catch_tests()` instead of `feature_tests()`. Those six tests moved into `slow_catch_tests.cpp` |

New: `core/slow_catch.h`, `core/slow_catch.cpp`, `core/slow_catch_flight.cpp`, `ui/slow_catch_view.*`, `ui/slow_catch_screen.cpp`.

## Cost

| | |
| --- | --- |
| Sent | One message of about 40 bytes per throw, and one a night from the clock without the comet |
| Saved | One file under 400 bytes, written two or three times for each throw |
| Screen memory | 2 KB always, 4 KB more while the seven throws are open. No growth after 50 openings |
| Other memory | 18 KB for the picture (PSRAM on the board) |
| Redraw, clock page at rest | 743%. It is 731% without the comet, because Kirby floats |
| Redraw while it flies | 865 to 904%, measured on two throws in calm weather. Kirby holds still to pay for it |
| Redraw, seven throws | 137%, from the moving dot |

Rain already costs about 1,350% on the clock page in v2, with or without the comet.

## Only the real board can tell

- Whether 0.18 s and a 72-pixel target suit a real finger, and whether the touch chip reports a fast flick often enough for speed and bend.
- Frame rate in flight, and how the soft notes sound on the small speaker.
- It has not been compiled for the board yet.

## Poses to draw

None needed. Nice to have: Kirby looking up and to the side, following something with his eyes.

## Known problems

- There is no way to call the comet back. If the other clock is off for a month, it waits there. The spare star is the consolation.
- If the thrower's storage loses the message itself, the comet is missing until the next night check or restart.
- The first flick is not obvious. The words are only on the seven-throws screen.
- A clock without this feature takes the comet and never returns it. Pairing afresh brings it back.
- With the owner's own drawings for a mood, Kirby's open mouth doesn't show, since those replace every pose but the wave.
- The Friend page still says "1 ON THE WAY" for a comet, like any other message.
