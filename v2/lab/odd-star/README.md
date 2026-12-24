# The Odd Star

Once a day, one star on the clock's ordinary pages behaves strangely. Tap it and it bursts into a line to read. Hold an empty patch of sky to hide a star of your own with a few words, and it turns up in the same place on the other clock. Tag: `odd`.

![A star with a dot circling it](shots/1-odd-star.png) ![Found](shots/4-found.png)

## Try it

From `v2/lab/`: `tools/build.sh odd-star`, then `tools/duo.sh odd-star` for two linked windows, or `build/odd-star/clock_sim` alone. Hold empty sky for a second, pick some words, press Hide. In scripts:

- `feat odd put FROM PAGE X Y TRICK DAYS WORDS` hangs up a star. FROM: 0 the clock, 1 them, 2 you, 3 their answer. PAGE: 0 to 5 is the lower row of rooms, 6 to 11 the upper.
- `feat odd list` says where today's star is. `feat odd day` starts the next day. `feat odd shelf` keeps 30.
- `oddcheck` says whether anything on the open page is in the sky a star may use. Run it after moving anything on a page.

## How it behaves

- **The daily star** is on a page and in a place worked out from the date. There are 16 tricks: each comes once in 16 days, and on about half the days a second one takes turns with it. It does its trick for 1.5 to 4 seconds, then rests for 8 (20 when the clock is left alone). It gets a little bigger from 2 PM, and from 5 PM comes to the clock page. At midnight it is gone and nothing is said.
- **What it holds:** one of 74 lines of our own. All are used before one repeats. On the four days a month when the moon is new, half or full, it says that.
- **Hiding:** the finger must stay still for 0.95 s on sky with no button, Kirby or star under it. A ring of dots fills around it. Moving 16 pixels cancels it, and it is still a swipe if quick. It is off in games, notes and doodles. You can choose the star's trick, or leave out the words. Three a day.
- **Nothing is announced**, and the one who hid it is told once not to watch for it. The finder can press Tell Them. The answer is also a star, in the same place in the other sky.
- **Never found:** it is bigger after 2 days, glows after 3, moves beside Kirby on the clock page after 6, and stays until tapped. If more than 30 are waiting, the oldest goes straight to the shelf.
- **Several at once:** one per page, oldest first, with a minute between two on one page. If both people chose the same place, the card says so.
- **Night:** stars stay still and silent. One that arrives at night comes out at 7 AM.
- **Without another clock:** the daily star is the same, and a star you hide comes back to you 3 to 12 days later.
- **The shelf** (More, Odd Star) keeps the last 40. When full, the clock's own lines go first. Hint says which page to look at.
- **Date changes:** going back one day changes nothing. Any other jump counts as one day, so a wrong clock can't lose or age a star by much.

## Changes to existing files

| File | Change |
| --- | --- |
| `ui/ui.cpp` | `open_page()`, and one line each in create, update, touch down, touch up and swipe |
| `core/all_features.cpp`, `ui/all_screens.cpp` | Lists this feature instead of the example |
| `sim/main.cpp` | The `oddcheck` command |
| `tests/check.h`, `tests.cpp` | `odd_star_tests()` instead of `feature_tests()`. Its six tests are in `odd_star_tests.cpp`, using this feature |

New: `core/odd_star.h`, `odd_star.cpp`, `odd_star_tricks.cpp`, `odd_star_lines.cpp`, `ui/odd_star_view.*`, `odd_star_draw.h`, `odd_star_screen.cpp`.

## Cost

| | |
| --- | --- |
| Sent | About 40 to 80 bytes per hidden star or answer. Several waiting go as one message |
| Saved | One file, 4.7 KB at the very most and usually under 2 KB. Written when a star is found, hidden or arrives, and once a day only while one is waiting |
| Screen memory | Under 1 KB always. 3 KB more with the shelf open, 5 KB with the words. No growth after 50 openings |
| Redraw, clock page | 584 to 789% during a trick, against 569 to 641% without a star, because Kirby floats |
| Redraw, a still page | 0% at rest. 25 to 76% averaged over 2 seconds with a trick or a glowing star |

Measured with the weather off, so without rain.

## Only the real board can tell

- Whether a 10-pixel star (1.5 mm) is noticed from a desk chair, and whether 14 pixels in the afternoon is enough.
- Whether a real finger stays within 16 pixels for a second, and whether the ring shows around it.
- It has not been compiled for the board yet.

## Poses to draw

None.

## Known problems

- Holding the sky can't be discovered by itself. Only the shelf explains it.
- The places are a fixed table for today's layouts. If something covers a star's place, it moves to the nearest free sky on that page when the page opens. If More is full of tiles, a hidden star moves to the empty sky above it, and the daily one waits until 5 PM. Tried with 12 tiles.
- Another feature that takes touches on the clock page, such as Slow Catch, must agree with this one on who is asked first.
- Star Lines and the stopwatch have little empty sky, so stars there are always in the same strip.
- If a crash comes just as a star arrives, before it is saved, it is lost. That is how `_base` hands out messages.
- The screen's touch rules were tried with scripts in the simulator, not in the automatic tests.
