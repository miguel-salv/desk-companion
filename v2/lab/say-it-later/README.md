# Say It Later (`later`)

Say something now, up to 10 seconds, or pick a short phrase. Drag it to a time, and the clock says it back then. Or send it to the other clock as a parcel: it arrives at once, sits shut on a cloud, and opens at its time.

![Picking a time](shots/2-pick-a-time.png) ![A parcel on the clock page](shots/4-parcel-on-the-clock.png)

More in `shots/`: recording, the list, its time, opened.

## Try it

From `v2/lab/`: `tools/build.sh say-it-later`, then `tools/duo.sh say-it-later` for two windows (it uses the Mac's microphone). Open **More > Say it later** and hold **Hold to talk**. Drag along the sky for the time, tap a day, then **Keep it**. **H** skips an hour.

In scripts: `feat later add 90 WORDS` (for me, in 90 minutes), `send 90 WORDS` (for them), `hum 90` and `humto 90` (the same with a made-up 10-second voice), `open`, `got`, `silent`, or nothing, to list everything.

## What it does when...

| | |
| --- | --- |
| Its time comes | Yours: a chime, then your voice. A parcel: a chime, and it stays shut until tapped, so nobody else in the room hears it first |
| Nobody is there | It calls once more after 10 minutes, then waits on the clock page as TAP ME. Only GOT IT removes it. BACK leaves it waiting |
| The alarm or timer is ringing | They always go first. It speaks 3 seconds after they are dismissed. If one cuts it off, it speaks again |
| Someone is recording, writing, in a game or in setup | It waits until they finish |
| It is night | Parcels wait for 7 AM. Your own still speak, at half volume, if you chose a night time |
| The clock was off | Up to an hour late, as normal. Later than that, one chime for all of them and no voice until tapped |
| The time isn't known | Nothing opens, and nothing new can be kept |
| Whose 8:45? | Theirs. A parcel carries the time on the wall, not an instant, so it stays right through zone and clock changes. The picker shows yours beside it |
| You change your mind | Tap it in the list to move it or take it back, until its time comes. After that: TOO LATE. ITS TIME HAD COME. It never says whether it was opened |
| It repeats weekly | NEXT WEEK on the card keeps it for another 7 days. It is asked each time, so nothing nags for ever |

ALOUD / SILENT at the top is for a shared room: it only lights up.

## Limits, storage and messages

- 12 of your own and on their way, plus 12 parcels from the other clock, up to a year ahead.
- 10 seconds is 55 KB, in seven files of at most 7,900 bytes. Everything full is about 1.3 MB of the 9 MB file area. The list is one file of about 2 KB, saved only on changes.
- A 10-second parcel is eight messages. No more than three wait in the link at once, so notes always have room. The sound stays on the sender until the other clock says it has all of it, and is sent again if something was lost.
- All of it goes through `Features::send`, so it is encrypted like everything else.

## Cost

- Screen memory: 134K of 192K before and after 100 openings, 140K while a card shows, 151K at most (alarm ringing over the picker).
- Playing 10 seconds briefly holds up to three copies of 220 KB in PSRAM, as v2's own voice notes do. This is worked out, not measured.
- Redraw a second: list and picker 0% when still, card playing 215%, clock page unchanged with a parcel waiting (596%, against 604%), and 774% while TAP ME glows. Dragging the time is held to 12 steps a second, about 820% (worked out).

## Changes to existing files

- `core/brain.h`: one getter, `feature_busy()`.
- `ui/page_clock.cpp`: an include and two calls, for the parcel on the right-hand cloud. The second call also opens the card, so it must run on every loop.
- `ui/voice_screen.cpp`: a v2 bug fix. The bars never moved while recording, because `LV_MIN` asked for the level twice and asking resets it.
- `core/all_features.cpp`, `ui/all_screens.cpp`: list this feature instead of the example.

`tests/say_later_tests.cpp` replaces `feature_tests.cpp`. Four of its six tests moved over against this feature. The two about reaching the other clock and surviving a bad relay became the parcel tests.

## Only the real board can tell

- Whether 10 seconds of voice is clear from the 1 W speaker, and loud enough across a room. This matters most.
- How long saving a 7,900-byte part holds up the screen (one is saved each tick), and reading seven of them when a card opens.
- Whether a finger can comfortably place 15 minutes, which is under 5 pixels. The -5 and +5 buttons are there for that.

## Poses to draw

Kirby calling through cupped hands, for when it speaks. Until then: the usual wave, and the mouth moving with the voice.

## Known problems

- Someone counts as there only if they touch the screen. Hearing it from across the room and not tapping means one more call.
- The words are two fixed sets of eight. There is no typing.
- The picker is the busiest screen here: day, time, who and three buttons.
- A recording that hasn't been kept yet survives BACK and the alarm, but not a power cut.
- A parcel can't be moved or refused by the person it is for until it opens.
- The night clock doesn't show that something is waiting. A touch does.
