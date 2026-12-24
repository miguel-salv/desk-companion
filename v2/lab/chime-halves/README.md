# Half a chime each

On the hour the clock plays four soft notes. Two are yours and two are theirs, and either of you can move your two stars at any time. Both clocks play the same tune, each at its own local hour, so a chime that sounds different means the other person changed it.

- **Choosing:** More, Chime. Drag your gold stars up and down, and each note sounds as you pass it. When you let go, you hear all four together. The pink planets are theirs, so touching one only plays it.
- **Always in tune:** the eight heights are a five-note scale, so no two of them clash.
- **On the hour:** four small stars light up beside Kirby as the notes play. A note the other person has moved twinkles, once. Any touch hushes the chime. Tapping the small stars opens the page, where the off switch is.
- **Off switch:** CHIME ON, OFF TODAY (back by itself tomorrow), OFF.
- **Hours:** tap any hours from 7 AM to 8 PM, or EVERY HOUR, or NOON AND 6. It starts at 9 AM to 6 PM, on SOFT.
- **Their change** makes no sound, banner or light when it arrives. The next chime differs, and the tile in More says NEW NOTES until you have heard them.
- **Kirby** picks for anyone who hasn't chosen: something new each day, the same on both clocks.
- **Silent** at night, while the alarm or timer rings, while the timer is counting (it could be mistaken for it), during a voice note, a recording or a game. After a restart, a time jump or a time zone change it waits for the next hour. A missed chime is never made up.

## Try it

From `v2/lab/`:

```bash
tools/build.sh chime-halves && tools/test.sh chime-halves
tools/duo.sh chime-halves
```

Press 6, then click Chime. Skipping an hour with H is a time jump, so it doesn't chime. To hear a real one, use F to speed up to ×60 and back to ×1 just before the hour. In scripts, `feat chime` takes `ring`, `move 0 5` (your first star, height 0 to 7), `theirs 3 4`, `off`, `today` and `on`.

## Changes to existing files

| File | Change |
| --- | --- |
| `audio/sound.h`, `sound.cpp` | `sound_bells()` and `sound_bells_stop()`. `sound_fill()` ends by mixing the bells in |
| `ui/page_clock.cpp` | Two calls: adds the small stars, and `chime_update()` every loop |
| `core/brain.h` | `is_feature_busy()`, to read what `feature_busy()` set |
| `core/all_features.cpp`, `ui/all_screens.cpp`, `tests/tests.cpp`, `tests/check.h` | Lists it in place of the example |

New: `core/chime_halves.*`, `core/bells.*`, `ui/chime_screen.*`, `tests/chime_halves_tests.cpp`.

## The sound

The engine plays one flat sine at a time, which sounds like a beep. `core/bells.*` adds up to four notes that ring over one another, each a sine with two quiet overtones that fade on their own. The chime lasts 2.7 seconds. If any other sound starts, it fades out in 25 ms. If something else is already playing, it is dropped after 0.3 seconds, not played late.

Tests checked all 4,096 tunes on LOUD, and every seventh on SOFT and MEDIUM. The loudest samples were 2,369 on SOFT, 4,738 on MEDIUM and 8,986 on LOUD, out of 32,767, so none clip. A button click is about 12,000. No jump between samples is steeper than the notes themselves make, even when a chime is cut off or a finger races over the stars.

## Costs, measured in the simulator

| | |
| --- | --- |
| Saved | One file, under 64 bytes, 3 seconds after the last change. Chiming alone saves nothing |
| Sent | About 15 bytes before encryption. However much you fiddle, one message at most waits |
| LVGL memory | Under 1 KB always, 5 KB with the page open, 21 KB with the hours open. It all came back after opening and closing 50 times |
| Clock page while chiming | 981% and 1,096% in two runs. The same page without a chime is 902 to 922%, mostly Kirby |
| Chime page | About 610% when left alone, also mostly Kirby. About 590% holding a star |
| Sound | Roughly 3% of one core while ringing. Worked out, not measured |

## Tests

135 pass, and again with `SANITIZE=1`. 34 are here: 30 for the chime and 4 for the feature layer. They cover both people changing at once, a month offline, a lossy relay with power cuts, a full disk, odd messages, eight sizes of time jump, clock changes in three time zones, pairing afresh, and the alarm and timer ringing on time meanwhile.

## Only the real board can show

- **Whether SOFT is right.** It may be too quiet or still too much for an office. The three levels are one line in `core/bells.cpp`.
- **Whether the amplifier clicks** as it switches on. That would spoil a soft chime, and the samples can't show it.
- How the lowest notes (494 and 587 Hz) sound from a small speaker in a plastic case.
- Real memory, flash, frame rate and sound load. It hasn't been compiled for the board yet.

## Poses to draw

None needed. If you want one: Kirby with his eyes closed and head tilted, listening.

## Known problems

- It is on from the start, so a new owner may hear a chime before knowing what it is. Tapping the small stars explains it. Starting switched off would be the safer choice for a gift.
- It has the same hours every day, weekends included.
- If the other clock is off, yours shows "1 WAITING" on the clock page until it is back.
- Two people could pick do, re, mi, do, which begins some well-known tunes. The other clock tower phrases tested can't be spelled with these notes, and Kirby didn't pick that one on any of the 250 days tested.
- If the power goes in the instant between taking a message and saving it, that change is missed until either person next moves a star.
- With the clocks in different time zones, Kirby's picks can differ for the hours when the dates do.
- The time can be up to a second or two behind, and so can the chime.

## Screenshots

In `shots/`: the page the first time, moving a star, the hours, the tile in More, the chime on the hour with a changed note twinkling, and off for today.
