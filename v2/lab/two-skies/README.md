# Two Skies

The clock page's painted sky follows the real sun: dawn, day, dusk, and v2's own night. Leave the clock alone for 90 seconds and it becomes one landscape under two skies, yours on the left and theirs on the right, with their time in the top corner. Nobody has to do anything.

- **The sun is where it really is.** Its height on the screen follows its height in the sky, so it stays low in winter. It keeps clear of the time.
- **Two small houses** stand on the hills. Their windows light up when it gets dark there, until 11 PM. That comes from the sun, not from what anybody is doing.
- **Same city** (within about 280 km): one sky, and the houses stand side by side. The corner gives the next sunset or sunrise.
- **Their clock is off:** their sun keeps moving, because it is worked out here. After 2 hours it says HEARD 3 HR AGO and stops showing their weather.
- **Place not known yet, or no time:** v2's painted sky, exactly as now. Nothing is guessed.
- **More, Two Skies:** both days as strips of sky colour, sunrise and sunset, how much daylight changed since yesterday, and the sharing button.
- **At night** the night clock is untouched. Waking the clock between 9 PM and 7 AM never shows a bright sky, even under a midnight sun.

## The place

It comes from the weather reply v2 already asks for, which includes the city's coordinates ([docs](https://openweathermap.org/api/current)). There is no extra request. This clock keeps its own to a tenth of a degree and sends only **whole degrees**, an area about 110 km across, encrypted like everything else.

**Sharing: Off** removes the place from the other clock and also stops v2 sending the city's name. The temperature, weather and time zone are still sent, as in v2. If their clock is off, the change arrives when it is back.

## Try it

From `v2/lab/`:

```bash
tools/build.sh two-skies && tools/test.sh two-skies
tools/duo.sh two-skies
```

In a window, press N to leave it alone and H to skip an hour. In scripts, `feat skies` takes `them 36 140 540` (latitude, longitude, minutes from UTC), `weather 0 1` (yours and theirs: 0 clear, 1 rain, 2 wind, 3 snow, 4 cloud) and `share off`. `them` only shows on a paired clock. To move this clock, use `set city London,GB`. The simulator knows the places of nine cities.

## Changes to existing files

| File | Change |
| --- | --- |
| `core/weather.h`, `weather.cpp` | Reads the coordinates in the reply |
| `core/friend.h`, `friend.cpp` | Can leave the city's name out of the status. The place message isn't counted in "1 WAITING" |
| `ui/page_clock.cpp` | The sky goes in first. Rain keeps to your side. Their time replaces the ALARM hint at rest, and the corner line shows when nothing else needs it |
| `ui/ui.cpp` | One call each loop |
| `all_features.cpp`, `all_screens.cpp`, `tests.cpp`, `check.h` | Lists it in place of the example |
| `sim_platform.cpp`, `fake_platform.h` | Coordinates in the pretend weather |

New: `core/two_skies*` (logic, sun, painting), `ui/two_skies_sky.*`, `tests/two_skies_tests.cpp`. The art files are unchanged: the painter only reads the picture, and a test checks that a clear night comes out identical to it.

## Costs, from the simulator

| | |
| --- | --- |
| Saved | One file, under 100 bytes plus the city's name. When something changes, and up to 4 times a day for "last heard" |
| Sent | About 20 bytes before encryption, only when the place or sharing changes. At most one waits |
| Memory | 300 KB for the picture and 1 KB for the painter, always. The page in More adds 4 KB of LVGL's and 73 KB of pictures while open. All of it came back after 50 openings |
| Clock page, clear weather | 608%, against 609% in `_base` |
| Going between one sky and two | About 200% extra, once, over half a second |
| The sun moving | About 630 repaints a day, in four bands each. Only changed rows are sent |

## Checks

127 tests pass, and again with `SANITIZE=1`. 26 are in this feature's file: 23 for the skies and 3 for the feature layer.

- **Sun:** 23 days in 8 cities, from Quito to Tromso, match the US Naval Observatory's published times to within a minute. From whole degrees, the error is up to 3 minutes, so their times are shown to the nearest 5. Midnight sun and polar night are covered.
- **Reading the time:** every dot behind the text was checked for 11 sun heights, 3 kinds of weather, and one sky or two. The worst contrast is 5.1 to 1 for the time and 4.6 to 1 for the top corners.
- **Link:** a week offline, a lossy relay, power cuts, both changing at once, a full disk, odd and newer messages, a new city, pairing afresh.
- The alarm and timer ring while the sky is being changed, and over the open page.

## Only the real board can show

- How long a repaint takes. The Mac needs 1 ms for a full sky. The board will be many times slower, and up to a quarter of a sky is painted in one go.
- Whether Kirby's floating stutters for a moment during a repaint.
- How the colours and the fine dither look on the real panel, and at 50% brightness.
- Flash size and real free memory. It hasn't been compiled for the board yet.

## Poses to draw

None.

## Known problems

- Only the clock page changes. By day there is a hard edge against the other rooms' night sky during the 0.2-second slide.
- In one city it says much less, as the judges expected.
- The moon is the painted crescent. It shows when it's dark, not when the real moon is up.
- Rain and snow on their side don't fall. They are painted, and cost nothing.
- If their clock is off when their daylight saving changes, their time is an hour out until it is back. v2's Friend page has the same problem.
- After a restart with their clock off, "HEARD" can be up to 6 hours too old.
- OpenWeatherMap calls looking up weather by city name deprecated. It still works, but v2 depends on it too.

## Screenshots

In `shots/`. The two-sky view only appears at rest, so those are at its 50% brightness.
