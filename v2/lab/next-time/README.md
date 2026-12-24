# Next Time

The next date that matters, for one person or for both. Kirby walks along a path to a big star and stands a little closer each day. Tag `next`.

![The clock page](shots/1-clock-page.png)

## What it does

- **Six kinds of date:** call, date night, visit, trip, birthday, big day. There is one *next* of each kind for both of you, and one of each just for you.
- **No typing.** Pick what it is, tap a day, and tap ASK. That is 4 touches from an empty page, or 5 for a call, which also has a time. The time is dragged along a bar that shows your day above theirs, with the nights dark. The first guess is a time when both of you are up.
- **Asking:** the other person gets YES, OTHER TIME and NOT NOW. If something was already agreed, it stays on both clocks until they say yes to moving it.
- **Clock page:** two small lines beside Kirby, such as CALL / 8 DAYS, TOMORROW, 8:00 PM, 42 MIN, NOW, or CALL? / REPLY. Tap them to open the card. With nothing planned they aren't there.
- **Whole days are dates, times are moments.** A visit on 14 January is 14 January on both clocks. A call at 8 PM in New York shows as 1 AM tomorrow in London, and each clock counts days on its own calendar.
- **Calls chime once, 5 minutes before.** If that falls between 9 PM and 7 AM the chime is off, the card says NO CHIME, and CHANGE turns it on for that clock only. Everything else gets one line in the morning: VISIT IS TODAY!
- **On the day** Kirby reaches the star and the sky fills with stars. **Afterwards** the card offers SAME TIME NEXT WEEK, SAME DAY NEXT YEAR or PICK ANOTHER DAY. It tidies itself away after two days.
- **Empty:** THE STAR CAN WAIT.

| Pick a day | Pick a time | They ask |
| --- | --- | --- |
| ![](shots/2-pick-a-day.png) | ![](shots/3-pick-a-time.png) | ![](shots/4-they-ask.png) |

| On the path | The day |
| --- | --- |
| ![](shots/5-on-the-path.png) | ![](shots/6-the-day.png) |

## Try it

From `v2/lab/`:

```bash
tools/build.sh next-time
tools/duo.sh next-time        # two linked clocks. MORE, then NEXT TIME
tools/test.sh next-time
```

For scripts: `feat next ask call 1 20:00` (a day from now, 8 PM), `ask visit 21`, `own trip 5`, `yes call`, `no call`, `off call`, `ownoff trip`, `chime call`. Each prints every card.

## How both clocks end on the same answer

Each clock keeps two halves of every date: what I last said and what they last said. It only ever changes its own half. The rules that join the halves are the same on both, so once both halves have arrived the answer is the same, in whatever order.

| At the same moment | Both clocks show |
| --- | --- |
| Both ask for the same time | Agreed. YOU BOTH PICKED THE SAME TIME |
| Both ask for different times | The sooner one, still waiting for a yes. If it has already gone by, the other one |
| One says yes, the other changes it | The new question. The yes was to the old one |
| One keeps it, the other calls it off | Off |

- A YES only counts for the exact plan that was on the screen. If it changed under your finger, nothing is sent.
- A yes that arrives after a call has ended says YES, BUT THE TIME HAS PASSED. Within the hour, the call is still on.
- An unanswered question whose time goes by says THE TIME HAS PASSED, and no "no" is announced.
- NOT SENT YET shows until the other clock has confirmed the message.

## Files

New: `core/next_time.*` (rules), `core/next_zone.*` (time zones), `ui/next_time_screen.cpp`, `ui/next_time_glance.*`, `tests/next_time_tests.cpp`.

Changed in existing files:

| File | Change |
| --- | --- |
| `ui/page_clock.cpp` | 3 lines: the include, create and update of the two small lines |
| `core/brain.h` | 1 line: `feature_busy()` can be read, so banners wait for a game to finish |
| `core/all_features.cpp`, `ui/all_screens.cpp` | Lists this feature instead of the example |
| `tests/check.h`, `tests/tests.cpp`, `tests/feature_tests.cpp` | Lists the new tests. The four that used the example are now two in `next_time_tests.cpp`, and its power-cut test is `power_cuts_and_a_bad_relay_still_agree` |

`core/example.*` is gone.

## Costs

- **Saves:** one file, `f-next-dates`, 647 bytes with all twelve dates in use. Written only when something changes.
- **Sends:** the whole set of shared dates each time, usually under 200 bytes and at most about 450, with this clock's time zone. At most one waits at a time, however many changes are made while the link is down. It sends nothing at all until someone opens the page. After that, it sends one message at each restart, so a message lost in a power cut is made up for.
- **Memory (simulator):** 1.7 KB for the logic. The clock page's two lines and the banner add about 1 KB of LVGL memory. The open screen adds about 6 KB more, and all of it came back after 60 openings.
- **Redraw:** the open card 43%, about 300% for the second or so in which Kirby hops along, and the time bar while dragging 130%. The clock page went from 965% to 977%.
- **Time:** working out twelve cards takes under 1 microsecond on the Mac, four times a second for the logic. Not measured on the board.

## Only the real board can tell

- Whether the time bar is easy to drag. Half an hour is 8 pixels wide, about 1.2 mm. The -5 and +5 keys fix a miss.
- Whether the two small lines can be read from across a desk at half brightness.
- How the four short tunes sound on the 1 W speaker, and whether the 5-minute chime can be heard from the next room.
- How long the big star takes to draw. It is the small star at three times the size, scaled as it is drawn.

## Poses to draw

Optional. Until then he hops along with squash and idle.

- **Walking:** two frames, side view, facing right.
- **Arrived:** both arms up, eyes shut and smiling, for the day itself.

## Known problems

- One of each kind. Two trips can't both be planned, but one can be put under BIG DAY.
- No label of your own, so "BIG DAY" doesn't say what it is.
- The calendar scrolls four weeks at a tap, so a birthday eleven months away takes 11 taps, or holding the key.
- Weeks start on Sunday and times are in 12 hours, as on the rest of the clock.
- Before the other clock has sent its time zone, their time is worked out from what their clock says today. A date after their next summer-time change could be an hour out until they swap zones, which takes a few seconds once one of you opens the page.
- If they decline while you are away, the banner may be missed. The card still says so until the day has passed.
