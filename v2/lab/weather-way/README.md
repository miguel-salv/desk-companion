# Weather on its way

Kirby is now, and the right edge of the clock page is six hours from now. If rain is due, a dark cloud drifts in from the right and reaches Kirby when the rain could start. It moves 30 pixels an hour, and small marks under it show the hours it covers.

- **Clear for six hours:** the page looks as it always did, with the star at Kirby's right. The star only shines when a fresh forecast covers all six hours and has nothing in them.
- **On its way:** dark cloud for rain, pale for snow, darkest with lightning for a storm, both drops and flakes for sleet or ice, bars for fog, smoke or dust, bent streaks for wind. More drops means more rain. A faint cloud means only a chance (20 to 49%). Under 20% isn't shown.
- **Raining now:** the falling rain stops at the hour it should be over, with that hour marked.
- **Not known:** a hollow cloud with a `?`, never an empty sky. It shows with no forecast, no time, a gap in the forecast, or a forecast over 3 hours old. After 12 hours the old one isn't repeated at all.
- **One tap on the sky right of Kirby:** plain words for 12 seconds, such as RAIN BY 5 PM / AFTER 2 PM, GONE BY 8 PM / 80% LIKELY. If the forecast moved, it admits it: IT WAS BY 3 PM. On a dry day it mentions a drop of 10F or more.
- **A tap on the words, or More, Hours ahead:** the next 21 hours in rows.
- **Theirs:** the Friend page adds a line such as SNOW THERE BY 4 PM, in their time.
- **Night:** the dim night clock is unchanged. It makes no sound and never lights the screen.

**Why "by":** OpenWeatherMap's free forecast comes in 3-hour steps, and gives rain "for the last 3 hours" before each time ([docs](https://openweathermap.org/api/forecast5)). So it can say rain between 2 and 5, but not at 3:40.

## Try it

From `v2/lab/`:

```bash
tools/build.sh weather-way && tools/test.sh weather-way
build/weather-way/clock_sim          # press H to skip an hour and watch the clouds move
build/weather-way/clock_sim --script "sky Clouds; forecast Clear Rain30 Storm Snow:9 Clear; wait 3000; hour 14; touch; wait 4000; shot a.ppm"
```

`forecast` takes one word for each three hours, starting with the ones we are in: Clear, Clouds, Drizzle, Rain, Snow, Sleet, Storm, Fog, Smoke, Wind, with a chance and millimetres if you like (`Rain80:12`). `Gap` leaves one out and `End` stops. `sky` sets the weather now. Set both before the first `wait`, or allow an hour for the next download.

## Changes to existing files

| File | Change |
| --- | --- |
| `core/weather.*` | Keeps the next ten 3-hour steps (condition number, chance, amount, gusts, fog, temperature), which v2 read and threw away |
| `core/friend.*` | One optional short text, `w`, in the status the clocks already share. Older clocks ignore it |
| `ui/page_clock.cpp` | Five lines for this feature. The rain is redrawn more cheaply (below) |
| `ui/page_friend.cpp` | One line of text under their weather, which moved up 6 pixels |
| `ui/ui.*`, `main.ino`, `sim/main.cpp` | `ui_drawn_rows` now gives each band of changed rows, not everything between the first and last |
| `sim/sim_platform.*` | Forecast that matches the weather now, and the script commands |
| `core/all_features.cpp`, `ui/all_screens.cpp`, `tests/tests.cpp`, `check.h`, `fake_platform.h` | Lists it, and lets tests supply replies |

New: `core/weather_way.*`, `ui/weather_way.*`, `tests/weather_way_tests.cpp`. The small example feature moved to `tests/`, to keep testing the feature layer.

**When merging:** the lantern in `goodnight-light` hangs in the same part of the sky from 8 PM, so its pull must win over this tap.

## Costs, measured in the simulator

| | Before | Now |
| --- | --- | --- |
| Clock page, dry | 613% | 611% |
| Clock page, cloud on its way | | 611%, nothing extra |
| Rain (32-second average, Kirby held at "wet") | 863% | 670 to 690% |
| Snow (Kirby held at "cold") | 944% | 622% |
| A new forecast sliding in | | about 900 to 1,100% for 3 seconds |

LVGL adds 5 rows above and below anything that moves. The rain now marks exactly the rows it touches, and drops fall in level pairs. Size, colour, speed and number are the same. The remaining cost is Kirby floating.

- **LVGL memory:** 133 KB in total, the same as before. It comes back after opening and closing the page 50 times.
- **Pictures:** 45 KB for three tinted copies of the existing cloud, in PSRAM.
- **Saved:** nothing. **Sent:** about 20 bytes more in the status, never in the queue.

## Tests

126 pass, and again with `SANITIZE=1`. 25 are here: 19 for this feature and 6 for the feature layer. They cover each kind of weather, missing, old, broken and changed forecasts, an unknown or wrong time, half-hour time zones, the clocks changing, odd messages from the other clock, two weeks of bad Wi-Fi, and the alarm and timer ringing through it.

## Only the real board, or real weather, can show

- Whether the screen accepts several bands of rows per picture, and whether that tears. If not, send first to last again in `main.ino`.
- How long reading the longer reply takes, and its memory.
- Whether the dark clouds stand out on the real screen.
- **How often the forecast is right.** No real reply has been read yet, only ones written from the docs. The limits (20%, 50%, light, heavy) are first guesses, at the top of `ForecastStep` and in `strength()`.

## Poses to draw (optional)

Kirby holding an umbrella, and Kirby in a scarf.

## Known problems

- A cloud beside Kirby can mean "any minute" or "in three hours". The forecast can't tell them apart.
- Sleet and freezing rain look the same in the sky. The words differ.
- Temperatures are in F and wind in mph everywhere, like the rest of v2.
- If no city or key is set, the `?` cloud stays until one is.
- Weather is lost in a power cut, so the `?` shows for a few seconds after a restart, or until the Wi-Fi is back.
