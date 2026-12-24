# Tomorrow Card (`card`)

From 8 PM a small card stands beside Kirby and says what will ring in the morning. Tap it, then tap once more: **Usual**, **Later**, **Day off**, or **Own time**. It counts for one morning, then the usual alarm is back by itself. If you ignore it, the usual alarm rings.

![The clock page in the evening](shots/1-clock-page-in-the-evening.png) ![The card](shots/2-the-card.png)

More in `shots/`: the usual week, the other clock's wake time, the alarm page, the night clock.

## Try it

From `v2/lab/`: `tools/build.sh tomorrow-card`, then `tools/duo.sh tomorrow-card` for two windows. Arm the alarm, then press **H** until 8 PM and tap the card. At other hours, use **Tomorrow** on the alarm page or in More.

In scripts, `feat card` prints what will ring. Add `usual`, `none`, `other`, a time in minutes (`540`), `every 6 540` (Saturdays at 9:00), `share on` or `share off`.

## What it does when...

| | |
| --- | --- |
| You ignore it | The usual alarm rings. The card never opens, lights up or makes a sound by itself |
| It is after midnight | It says TODAY and means this morning, until that alarm has gone |
| You change your mind | Tap again, until the alarm has gone. A day off chosen for today can be undone until noon |
| A weekday is always different | After a choice, **Every Friday** keeps it from now on. **Week** shows all seven days, to change or put back. Nothing is guessed from your habits |
| You use the alarm page | What you set there is what happens next, as in v2, even if the card or that weekday said otherwise |
| Features are switched off after crashes | The choice still rings, because it lives in `Alarm`. The alarm page can still replace it |
| It can't be saved | It says so and nothing changes. A choice only counts once it has been read back |
| The time isn't known | It offers no choices. As in v2, no alarm can ring until the time is known |
| The clocks change, or the time zone does | The choice keeps its date and its time on the wall |

## Sharing

Off until its owner turns it on, under **Week**. Then the other card says THEY'RE UP AT 2:00 PM HERE, in that person's own time, or THEY CAN SLEEP IN. The line goes away when that moment comes. It never says whether the alarm rang or anyone got up, and it isn't mutual. It is sent only while the card is out, so nothing leaves when the alarm rings. Pairing afresh turns it off.

## Changes to existing files

| File | Change |
| --- | --- |
| `core/alarm.*` | The main one: a time for each weekday, and one changed morning, on top of the usual alarm |
| `core/brain.*` | Loads and saves those. A new time zone no longer counts as setting the alarm by hand |
| `ui/page_clock.cpp` | The small card, a line and a button on the alarm page, a narrower Armed button |
| `ui/ui.cpp`, `ui/pages.h` | The night clock and the ringing screen show the time that really applies. `alarm_text` is gone |
| `ui/widgets.*` | A button can be silent |
| `core/all_features.cpp`, `ui/all_screens.cpp`, `tests/*` | Lists it in place of the example. The pretend storage can stop at any write |

New: `core/tomorrow_card.*`, `ui/tomorrow_card_screen.*`, `tests/tomorrow_card_tests.cpp`, which also holds the feature-layer tests.

**When merging:** anything that reads `alarm.hour` and `alarm.on` to learn what will ring must use `alarm.next()` or `alarm.at(day)`. Morning Voice does this in `alarm_to_come` and `wakes`. The small card stands on the left, where a visiting Kirby goes, so it hides during visits.

## Costs, measured in the simulator

| | |
| --- | --- |
| Saved | One number for the choice, a short text for the week, one file under 100 bytes for the rest. Only on changes |
| Sent | About 15 bytes before encryption, usually once an evening. One waits at a time |
| Screen memory | 2 KB always, about 10 KB more while open. The same after 50 openings |
| Redraw | The card 0%, picking a time 5%. The clock page is no higher with the small card out (590%, against 611%) |

## Tests

133 pass, and again with `SANITIZE=1`. 32 are here. One makes 12,000 random changes in three time zones, including across clock changes, and checks that what is shown as next is what rings next. Others cut the power at each write, fill the storage, corrupt it, and ring the alarm and timer while the card is busy. Two zones at once was checked by eye in the simulator, because the tests can only be in one.

## Only the real board can tell

- Whether the speaker wakes a heavy sleeper. This matters more than anything here.
- Whether the settings storage behaves as the read-back check expects when it is full.
- Whether the card is comfortable to read and tap in a dark room.
- Real memory, flash and speed. It hasn't been compiled for the board yet.

## Poses to draw

None needed. Kirby yawning in a nightcap beside the card would suit it.

## Known problems

- One changed morning at a time, and only the next one. It can't set Friday on Wednesday.
- A weekday's own time only counts while the usual alarm is armed.
- The Back button still clicks at night. The card's own buttons don't.
- v2 waits 1.5 seconds before saving the alarm page, so a power cut in that time loses that change. The card saves at once.
- As in v2, moving the time zone back past an alarm that has rung makes it ring again.
- If the other clock is off when you stop sharing, it keeps the last time until it is back or that time passes.
- Left out: ringing early for snow, copying the other clock's time, and dates or lists on the card.
