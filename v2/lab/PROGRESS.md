# Lab progress

Read this first after a usage limit, then carry on from the first unticked step.

## Setup
- [x] Read the plan, hardware notes, simulator README and v2 code. 101 of 101 existing tests pass (2026-12-23).
- [x] Checksums of every existing v2 file saved in `tools/v2-before.sha`, to prove nothing else changed.
- [x] `BRIEF.md` written. Every agent reads it first.
- [x] `_base/`: shared starting copy of the v2 code, with places for new features to plug in.

## Round 1, ideas
- [x] Six agents wrote `ideas/1-games.json` to `ideas/6-*.json` (15 each): games, apps, two-clock, moods and sounds, ambient and night, phone and two-clock games.
- [x] Merged duplicates into `ideas/merged.json`: 90 ideas became 76.
- [x] Three judges scored them in `ideas/judge-1.json` to `judge-3.json`.
- [x] Ranked all 76 with `tools/rank.py` into `ideas/ranking.json`.
- [x] Picked the top 12 into `ideas/top12.json`. Tomorrow Card (16th) replaced My Sky Today (tied 11th, weaker after a month), because the top 12 had only 2 apps. No phone feature made it: Photo Through the Post was 14th.

## Round 2, prototypes
One high-effort agent each, 5 at a time. Done means `HOWTO.md`'s list is met and the lead has re-run the tests. If a folder exists without a README, its agent was cut off: carry on from what is there.

2026-12-24: the first five builders were cut off by the usage limit and resumed at about 00:50. Files outside `lab/` still matched their checksums.

Later on 2026-12-24: a second usage limit cut off two-skies, it-came-back, meet-middle and odd-star. Resumed at about 10:20, with weather-way started. Tomorrow Card (`tomorrow-card`) is the last to start. Then compile all 12 for the board with `tools/board.sh`, one at a time.

- [x] `morning-voice/` (tag `mvoice`): Morning Voice
- [x] `goodnight-light/` (tag `gnight`): Goodnight Moon and Lantern
- [x] `say-it-later/` (tag `later`): Say It Later
- [x] `next-time/` (tag `next`): Next Time
- [x] `slow-catch/` (tag `catch`): SLOW CATCH
- [x] `chime-halves/` (tag `chime`): Half a Chime Each
- [x] `it-came-back/` (tag `back`): It Came Back
- [x] `two-skies/` (tag `skies`): True Sky, Two Skies
- [x] `meet-middle/` (tag `middle`): MEET IN THE MIDDLE
- [x] `odd-star/` (tag `odd`): THE ODD STAR
- [x] `weather-way/` (tag `front`): WEATHER ON ITS WAY
- [x] `tomorrow-card/` (tag `card`): Tomorrow Card

## Changed plan (owner, 2026-12-24)
**Stop after Round 2.** Rounds 3 and 4 are cancelled to save usage: no judging agents, no improvement rounds, no `combined/` build. The owner picks the winners from the lead's recommendations.

Left to do, by the lead without new agents apart from the last builder:
- [x] Let the running builders finish, then build `tomorrow-card`, the last of the 12.
- [x] Re-run each one's tests and compile each for the board (`tools/board.sh`, one at a time).
- [x] Write `REPORT.md`: recommendations first, every idea ranked, screenshots, how to try each prototype, what failed or is weak, what was not tested because Rounds 3 and 4 were cancelled, what only hardware can tell, bugs found in v2, and a step-by-step plan for adding the chosen ones to v2.
