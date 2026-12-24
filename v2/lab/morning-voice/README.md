# Morning Voice

A voice note left tonight plays on the other clock right after they turn off their morning alarm.

![Playing](shots/3-playing.png)

## How it works

- **Leaving one:** hold to talk on the Friend page or in More, Morning. After recording, **Morning** sits beside **Send**. The clock then shows the usual ON THE WAY, WAITING and DELIVERED.
- **Hearing one:** the alarm rings exactly as now. When it is turned off, the dawn comes up, Kirby waves and the note plays. Then come Again, Keep and Hold to answer. A morning with no note is a normal morning.
- **When it plays without an alarm:** 1.5 seconds after the first touch between 7 AM and 9 PM. If an alarm is still to come that day, it waits for that. If the alarm rang for 30 minutes and gave up, the next touch plays it. An alarm set between 6 PM and 3 AM doesn't count as a morning one.
- **It isn't lost by a sleepy tap:** taps do nothing while it plays, except **Later**, which brings it back at a touch 10 minutes on. It counts as heard only when it has played to the end. A timer, a power cut or walking away leaves it for the next touch or the next morning.
- **Several:** one a morning, oldest first, with the day it was left. Notes that arrive after someone is up wait for tomorrow.
- **Keep:** the latest one can be heard again in More until the next one plays. Up to 8 can be kept.
- **The sender can't tell when it was played.** Nothing is sent back. DELIVERED only means that it reached the clock. The limit of 5 mornings ahead is counted on the sender's own calendar, so it gives nothing away.

## Try it

```bash
tools/build.sh morning-voice
tools/duo.sh morning-voice        # two windows. In a: Friend, hold to talk, Morning. In b: set an alarm, then H to skip hours
build/morning-voice/clock_sim --script "hour 22; feat mvoice got 6000 1; alarm 7 0; wait 2000; hour 6; pass 3650; tap 240 246; wait 4000; shot a.ppm"
```

`feat mvoice` takes `send MS` (to the other clock), `got MS HOURS_AGO` (straight into this one's box), `damage` (spoils the oldest waiting) and `status`.

## Saved and sent

| | Size |
| --- | --- |
| Sent | A normal voice note, up to 7 encrypted messages and 55 KB, with one bit set. Counts as 1 of the 20 waiting |
| In the box | Up to 20 waiting, 8 kept and the latest one: 1.6 MB at most, of 9.9 MB. A copy of each part, then a list of under 2 KB with a checksum for each |

- Each note is copied out of the inbox one part a tick, then removed from it, so it takes no place among the notes. A power cut at any point neither loses nor repeats it.
- If it can't be copied, because the box or storage is full, it stays in the inbox and plays from there. If more than 3 are stuck there, they open as ordinary voice notes, so they can't block what is behind them. That takes about 3 weeks of daily notes with nobody home.
- A damaged or missing recording is skipped for the next one. Nothing is shown in the morning, and More says ONE COULD NOT BE PLAYED.
- Pairing afresh deletes them all, kept ones too. If features are switched off after crashes, morning notes open as ordinary voice notes.

## Cost

- **LVGL memory:** 8 KB while either screen is open, and all of it comes back (135 KB before and after 50 openings).
- **PSRAM:** up to about 660 KB for a moment as a 10-second note opens, then 440 KB while it shows, much like today's voice notes. The sound code keeps its 220 KB copy afterwards, as it does now.
- **Redraw:** about 650 to 680% while playing, 0% when still.
- **Code:** about 840 lines.

## Changed in existing files

| File | Change |
| --- | --- |
| `core/link.h` | `Message::morning()`: the top bit of the number of parts. `parts()` ignores it |
| `core/friend.*` | `send_voice` takes `morning`. `whole_voice()` split out of `to_read()`. `hold_mornings` and `put_back()` |
| `core/brain.*` | `touches()`, `alarm_offs()`, `alarm_off_day()`, `hold_news()`. `dismiss()` counts alarms turned off by a person |
| `ui/voice_screen.*` | The Morning button and its icon, narrower buttons, and a label for the hold-to-talk button |
| `ui/ui.cpp` | Calls the screen before the covers, and doesn't swipe or draw the rooms under it |
| `tests/feature_tests.cpp` | The feature-layer tests now carry the small example feature themselves |

## Tests

133 pass, and again with `SANITIZE=1`. The 26 in `tests/morning_voice_tests.cpp` cover the alarm with a recording that is missing, damaged, half arrived, listed wrongly or on failed storage; power cuts at 60 points; a bad connection; a week offline; a full box; full storage; and clocks with no time or the wrong time. In the simulator, the ringing screen and its sound are the same, byte for byte, as in `_base`, with a good or a damaged note waiting.

## Only the real board can tell

- Whether a voice sounds clear and warm from a 1 W speaker just after a loud alarm, and whether the amplifier clicks as it switches off and on in between.
- How long reading 55 KB takes. The clock page may show for a moment between the alarm and the dawn.
- Whether copying a part (8 KB) into flash makes the screen stutter.
- Whether the dawn's see-through strips draw fast enough.

## Poses to draw

Optional: Kirby just woken, sitting with a small stretch. For now he waves.

## Known problems

- Both clocks need this version. An older one drops a morning note without a word.
- "5 mornings" is the sender's guess. If the other clock was off for a week, more than 5 can be waiting.
- A note that arrives even a minute after the alarm is turned off waits until the next day.
- Kept notes can't be named, and there is no sound level setting for the voice.
