# Goodnight light

From 8 PM a dark lantern hangs from the moon on the clock page. Pull it down until it lights, and let go. Your clock goes straight to its dim night view, and a small warm light hangs in the other clock's sky until morning.

- **One light** beside the time means they said goodnight. **Two** means you both did. If they haven't, the night clock is pixel for pixel what it was before, and nothing on your screen says so.
- **By accident:** nothing is sent for 8 seconds, and any touch takes it back. After that, use More, Goodnight, Take it back.
- **Pulling again** the same night only dims the screen. A cord without a lantern shows you have already given it.
- **Morning:** the light stays until your first touch after 7 AM, then floats away. That way you still see one sent after you fell asleep. If nobody touches the clock, it goes at noon.
- **Late or offline:** a light that arrives after the morning is dropped. After a week offline, only tonight's can show.
- **Time zones:** it shows while it is night at either end, and ends once both mornings have come. Eight hours apart, it is there over breakfast, goes when they get up, and is back for your night.
- **Quiet:** pulling, sending and arriving make no sound and never wake or brighten the screen. Before 9 PM, pulling also starts quiet hours early on that clock, until you touch it.
- **Not paired:** the lantern still dims your own clock.

A tap doesn't give the light, because a finger waking the screen would do it by accident. It shows PULL DOWN instead. The one-tap way is the button in More.

## Try it

From `v2/lab/`:

```bash
tools/build.sh goodnight-light && tools/test.sh goodnight-light
tools/duo.sh goodnight-light
```

In the windows, press H until it is evening, then pull the lantern. Skipping hours breaks the link for up to a minute, so give it that long. In scripts, `feat gnight` takes `pull`, `back` or `theirs 5` (a light from 5 minutes ago), and `drag 436 125 436 220` pulls the lantern.

## Changes to existing files

| File | Change |
| --- | --- |
| `core/brain.h`, `brain.cpp` | `sleep_now()`: dim and quiet until a touch or 7 AM. `last_touch()` |
| `core/display_mode.h` | `EVENING`, 8 PM |
| `ui/ui.cpp` | Four hooks: touch down, touch up, the night clock, and every loop |
| `ui/page_clock.cpp` | One line, to add the lantern |
| `core/all_features.cpp`, `ui/all_screens.cpp`, `tests/tests.cpp`, `tests/check.h` | Lists it in place of the example |

New: `core/goodnight_light.*`, `ui/goodnight_light.*`, `tests/goodnight_light_tests.cpp`. The feature-layer tests moved into that last file.

## Costs, measured in the simulator

| | |
| --- | --- |
| Saved | One file, under 80 bytes. About 7 small saves a night on each clock, counting the link's own. None on a night without a goodnight |
| Sent | About 32 bytes before encryption. At most one waits at a time, however long the other clock is off |
| Memory | 2 KB of LVGL's, always. 3 KB more while its page is open, and it comes back. 3.7 KB for the two pictures |
| Night clock, light showing | 0% |
| Night clock, moving | 145 to 225% for the first few seconds, and up to 525% for 3 seconds if it joins theirs |
| Clock page while pulling | About 1,090%, the same as without it |

## Tests

130 pass, and again with `SANITIZE=1`. 29 are here: 24 for the light and 5 for the feature layer. They cover both people at once, a lossy relay for 30 nights, a power cut at 60 moments, a full disk, an unknown or wrong time, four time zone cases, the clocks changing, pairing afresh, and the alarm and timer ringing during a pull.

## Only the real board can show

- Whether the light can be seen at 4% backlight, and whether it is too much beside a bed. Its colours are at the top of `ui/goodnight_light.cpp`.
- Whether the backlight flickers that low.
- How the pull feels. The touch panel's directions are still a guess in v2. A missed reading of up to 120 ms is forgiven, but a stray touch in the next 8 seconds would take the light back.
- Real memory, flash and frame rate. It hasn't been compiled for the board yet.

## Poses to draw

None.

## Known problems

- If the other clock is off, yours shows "1 WAITING" until it is back, even after that goodnight has expired.
- The power going in the 8 seconds after a pull means no goodnight was given. The lantern is back on its cord, so you can see that.
- If the power goes in the instant between taking a message and saving it, that light is lost. The feature layer works that way on purpose.
- The bedtime hours, 8 PM to 5 AM, are fixed.
- The button in More clicks like every other button. The pull is silent.
- Nothing explains the lantern the first time, apart from the hint on a tap and the page in More.

## Screenshots

In `shots/`. Two are brightened so you can see them: `3-given-brightened.png`, and the right half of `4-both-real-and-brightened.png`. Its left half is how dim it really is.
