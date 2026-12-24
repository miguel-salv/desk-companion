# It Came Back

Tap **Keep** while reading a note, doodle or voice note. Weeks later, on a day neither of you picked, a paper star floats down beside the time on both clocks. Tap it, and that message is back, with its day: A TUESDAY IN MARCH.

- **One box, shared.** Whoever taps Keep has the message in front of them, so their clock sends a copy back to the clock it came from. The sender's own copy was deleted when it was delivered, and isn't needed. Tapping Keep again before closing takes it out, and then nothing is ever sent.
- **How often:** at most one a week, some weeks none, 2 to 12 days apart. Nothing comes back within 3 weeks of being kept, or twice in 13 weeks. One from a year ago that week goes first. In one simulated year with 30 kept, 40 stars came, never more than 21 days apart. With two kept, 4 in half a year.
- **The same one on both:** each clock works out the week's choice from the pairing and the box, then tells the other in case they differ. Off for months, a clock carries on alone and agrees again later.
- **Letting go:** "Only here" deletes it from this clock. "On both clocks" also stops it ever coming back on theirs, but their copy stays in their box, because one person shouldn't be able to delete what the other loves. Neither clock says that anyone let go, and nothing replaces the star that week. A late copy can't bring it back.
- **Stars: off** stops them on this clock only, and deletes nothing.
- **Full:** at 150 kept, 30 of them voice notes, Keep says THE BOX IS FULL and turns into Room. That opens the box to let one go, then returns to the message, which is still unread. Up to 50 more kept on the other clock meanwhile still fit.
- **Paired again:** it asks if this is the same person. "Same person" gives a wiped clock everything back. "Someone new" deletes them. Until then nothing is sent or shown.
- **First month:** the box says what Keep does, then shows what you've kept, with WAIT A FEW WEEKS.
- **Night:** no star falls or shows, and nothing makes a sound by itself.
- Nothing shows who kept what. An opened memory says FROM YOU or FROM THEM, meaning who sent it.

## Try it

From `v2/lab/`:

```bash
tools/build.sh it-came-back && tools/test.sh it-came-back
tools/duo.sh it-came-back
build/it-came-back/clock_sim --script "wait 3000; hour 14; pass 100; feat back add 60 note MISS YOU; feat back add 40 doodle; touch; feat back star; wait 4000; shot a.ppm"
```

Script commands: `feat back add DAYS note|doodle|voice words`, `feat back star N`, `feat back before` (as if just paired again), and `days N`, which skips whole days.

## Changes to existing files

| File | Change |
| --- | --- |
| `ui/letters.cpp`, `.h` | Keep button: two calls. Reply and Close moved a little to fit it. `ink()` is shared |
| `ui/page_clock.cpp` | Two calls and an include, for the star |
| `core/friend.h`, `.cpp` | `put_down()` leaves a message unread. "1 WAITING" and "DELIVERED" no longer count what features send each other. **Check this when merging:** another feature may rely on being counted |
| `sim/main.cpp` | The `days` command |
| `core/all_features.cpp`, `ui/all_screens.cpp`, `tests/tests.cpp`, `tests/check.h` | Lists it in place of the example |

New: `core/it_came_back.*`, `ui/it_came_back*`, `tests/it_came_back_tests.cpp`, which also holds the feature-layer tests.

## Saved and sent

| | |
| --- | --- |
| List | About 60 bytes for each thing kept, so 9 KB at 150. Rewritten when something changes, about 3 times a week otherwise. An empty box writes nothing |
| Each message | A note 60 bytes, a doodle up to 3.4 KB, a voice note up to 55 KB in 8 files |
| Everything full | About 3 MB, counting the spare places and 4 KB blocks, of the 9.9 MB for files |
| Sent | A copy of each kept message, once, in pieces of at most 7.9 KB, and one line a week |

It only sends when nothing else is waiting, one piece at a time, so a note you write waits behind one piece at most. A wiped clock gets a full box back at about a piece a second.

## Costs, measured in the simulator

| | |
| --- | --- |
| LVGL memory | About 1 KB always, about 4 KB more while open. The same after 50 openings |
| Ordinary memory (PSRAM on the board) | 7 KB for the star. While open: 116 KB for six small doodles, 145 KB for a large one, or 220 KB for a 10-second voice note, and 440 KB while it plays |
| Clock page, clear sky | 596% without a star, 661% with one, about 1,000% for the 2.6 seconds it falls |
| Its own pages | 0% when still, 180% while a doodle is drawn again, 497% while a voice note plays |

## Tests

137 pass, and again with `SANITIZE=1`. 36 are here. They cover both people keeping and letting go at once, a lossy relay with power cuts, a power cut at every file of a voice note, a full disk, damaged files, nonsense messages, a year of days, a clock five years ahead, an unknown time, midnight, time zones, a wiped clock, and the alarm and timer ringing meanwhile.

## Only the real board can show

- How long saving takes. Keeping a 10-second voice note makes 10 saves in one go, and the screen (and an alarm due that instant) waits for it. Recording a voice note already does much the same.
- Opening the box reads up to six files, and a full box's list is 9 KB each time it changes.
- Whether the star is noticed from across a room, and easy to hit.
- Real memory and frame rate. It hasn't been compiled for the board yet.

## Poses to draw

None needed. Kirby looking up with both hands cupped, waiting to catch something, would suit the falling star.

## Known problems

- It does nothing for three weeks, so it demos badly. Use `feat back star`.
- It needs people to send things worth keeping, and only the person who received a message can keep it.
- After "On both clocks", their copy is still in their box and they can open it there. The page says so.
- If one of you let something go only on your clock, there may be weeks when the two clocks show different ones.
- If the power goes in the instant between a copy arriving and being saved, that clock misses it until it is next chosen, and then asks for it again.
- Only the last 200 things let go are remembered. That matters only if the other clock sends an older one again after pairing.
- Weekday and month follow the clock's own time zone, so far apart they can differ by a day.
- Reply opens a blank note. It doesn't say which memory it is about.

## Screenshots

In `shots/`: the star on the clock page, Keep, a note that came back, the box, a doodle, and letting go.
