---
target: firmware/main/apps/app_clock.h
total_score: 24
max_score: 40
na_heuristics: 
p0_count: 0
p1_count: 3
timestamp: 2026-08-23T15-54-18Z
slug: main-apps-app-clock-h
---
# Critique: Phosphor Playfield (Stage Clock)

**Target:** `firmware/main/apps/app_clock.h` (+ weather, stopwatch, game) · **Mode:** Operate · **World:** Phosphor Playfield

## Design Health Score

| # | Heuristic | Score | Key Issue |
|---|-----------|-------|-----------|
| 1 | Visibility of System Status | 3 | Armed clock can paint a gold time; unarmed clock is an empty string. In-game lives are unlabeled 8px squares. |
| 2 | Match System / Real World | 3 | Clock and alarm now share 12h + AM/PM. `v WATCH`, `AMPM`, and unlabeled pips are still invented dialect. |
| 3 | User Control and Freedom | 3 | `Cancel` / `Quit` / `Dismiss` exist. Swipe-during-fire eats the gesture; no snooze; mid-game L/R is blocked. |
| 4 | Consistency and Standards | 3 | Shared chrome holds. `WATCH` vs stopwatch, `Quit` on the floor, forecast without a 7-seg hero. |
| 5 | Error Prevention | 2 | 0:00 timer is blocked. Alarm seeds to *now*; first `Armed` can fire inside 30s. Overlay tap starts the game. |
| 6 | Recognition Rather Than Recall | 2 | Four rooms and two swipe axes must be memorized. Star Catcher never says drag. |
| 7 | Flexibility and Efficiency | 2 | Chevron long-press-repeat is the only accelerator. Device is one path. |
| 8 | Aesthetic and Minimalist Design | 3 | Clock / weather / stopwatch earn their pixels. Forecast and in-game `Quit` do not. |
| 9 | Error Recovery | 2 | `SET TIME` names a problem. `UNAVAILABLE` / `NO DATA` do not offer a control. Dismiss does not say the alarm is still on. |
| 10 | Help and Documentation | 1 | 8px carets are the entire manual. Game: none. |
| **Total** | | **24/40** | **Acceptable** |

## Design Specificity Verdict

**Start here.** Authored for this 320×240 desk tube, not a category-interchangeable smart-clock skin.

**LLM assessment:** The 36×64 Warp-Star Gold 7-seg, baked scanline sky, gold lip, 64×64 Kirby, square 1px-gold chrome, and cream-left / pink-right HUD would not drop onto a generic weather widget unchanged. Clock, weather, and stopwatch share one room grammar — that is a system, not a skin swap. The risk is no longer “this could be any clock.” It is four rooms that share a stage while the inhabitant only lives on two of them, and the high-stakes ends (`ALARM`, `TIME UP`, `Game Over`) looking like skipped art passes.

**Deterministic scan:** `detect.mjs --json` was run on `firmware/main/apps/app_clock.h`, on `firmware/main/apps` and `firmware/main/ui` as directories, and on `app_weather.h`, `app_stopwatch.h`, `app_game.h`. Exit code 0 every time; finding count **0**; no rule names; JSON `[]`. That is a **false clean**, not a clean design: scannable extensions are HTML/CSS/JS/TS/Vue/etc. Directory mode enumerated **0** files. File-mode still executed on `.h` sources and returned `[]`. Detector is web-only for this LVGL panel.

**Visual overlays:** No reliable user-visible overlay. No HTML document in the repo; injection skipped. Fallback evidence: SDL sim dumps via `KIRBY_SIM_SHOT` at `/tmp/impeccable-critique-a/{clock,alarm,weather,forecast,stopwatch,timer,game,game_play}.png` and `/tmp/impeccable-critique-b/{clock,alarm,weather,forecast,stopwatch,timer,game}.png`. Fire and game-over were not dumped (1s LVGL timers do not elapse in shot mode); those states judged from source.

## Overall Impression

The first two seconds still work. Giant gold `11:50`, Kirby planted on the lip, two warp-stars, cream `SUN AUG 23` / pink `^ ALARM` — that is the nightstand glance and the 24672 wow. Last critique’s 12h/24h split is gone: the setter is now `11:50` + an `AMPM` tile, and Dismiss no longer deletes tomorrow. Operate still leaks after the glance: the alarm can fire on first arm because it seeds to *now*, Dismiss leaves the bomb set without saying so, Star Catcher never teaches “drag,” and the four-room map is four unlabeled pips plus 8px slang (`v WATCH`). The single biggest opportunity is making the clock tell the truth about the alarm *after* you touch it, and teaching the only room that is supposed to be a game.

## What's Working

1. **Stage Clock glance.** Captured clock frames: 36×64 gold 7-seg, stacked AM/PM, Kirby on the lip at (128, 132), two 16px stars, cream date / pink `^ ALARM`. Phosphor Playfield, not themed LVGL.
2. **Phosphor Stepper + 12h setter.** Alarm page is two 36×64 glyphs, gold-rim chevrons, pulsing colon, and a real AM/PM control — a native language, not a phone roller screenshot. Clock and alarm finally speak the same hour.
3. **Room grammar (once you already know it).** Cream HUD left, pink caret right, gold pips, pink primary / bronze secondary / shoe-red danger. Weather `72` + `SUNNY` and stopwatch `00:00.00` + `Start`/`Reset` reuse the scoreboard without dragging Kirby onto rooms DESIGN forbids.

## Cognitive Load

3 checklist failures (moderate): **visual hierarchy** (forecast is a flat 8px table; in-game `Quit` fights Kirby on the floor), **working memory** (room order, swipe axis, `WATCH` = stopwatch, drag-to-move, empty gold string = alarm off), and **progressive disclosure** (game mechanic never shown; rooms never named). Hierarchy, chunking, grouping, single focus, one-thing-at-a-time, and minimal choices (no screen offers five actions) pass.

## Emotional Journey

Peak is the clock’s first two seconds, plus the first catch-hop in-game. Valleys: first horizontal swipe (Kirby gone, vacant set), forecast-as-spreadsheet, `v WATCH` as the way back from a timer you just set. High-stakes ends fail the peak-end rule: alarm fire is 16px `ALARM` + `Dismiss` that stops the song and leaves tomorrow armed with no sentence that says so; timer fire is `TIME UP` + the same tube; game over is `LAST` / `HIGH` / `Play Again` with gems that just vanish. Reassurance at fire is “a red tile exists,” not “you are safe and the alarm still exists in the morning.”

## Priority Issues

### [P1] Alarm can fire on first arm, then stay armed in silence
- **Why it matters:** First run seeds hour/min from `time_get` (`app_clock.h:118–132`). `Armed` on that minute with `tm.tm_sec < 30` starts fire (`app_clock.h:193–207`). `_ca_stop_firing` hides the overlay and does **not** clear `s_ca_alm_active` (`app_clock.h:238–245`). Any swipe also dismisses. Captured `alarm.png` is already `11:50` + `ARMED` — the current minute. Jordan arms “to try it” and gets sirened. Riley dismisses and thinks it is off; it rings again tomorrow. Sleepy swipe intended as “leave this screen” kills the overlay and leaves the bomb set.
- **Fix:** Default seed to +5 min or 07:00 AM, never *now*. After dismiss, keep the gold chip (`7:00 AM`) and show a one-line `STILL ARMED` before the overlay hides. Do not bind swipe to dismiss, or split the gesture: `Dismiss` hit only. Optional second 44px tile: `Snooze`. Off stays the bronze tile on the setter.
- **Suggested command:** `/impeccable harden`

### [P1] Star Catcher never teaches, then traps you on the floor
- **Why it matters:** Menu is `STAR CATCHER` / `LAST 0` / `HIGH 0` / `PLAY` — no “DRAG” (captured `game.png`). Overlay tap *or* `Play` starts (`app_game.h:278–283, 262–266`). In-game `Quit` sits at (88, 204) on the checkers (`app_game.h:388`) — Lip Line Rule violation. L/R swipe does not leave. Class-demo dead air: Jordan taps Kirby (clock taught that) and nothing happens. Casey’s palm hits `Quit` or cannot find it in the tiles.
- **Fix:** One 8px cream line on the menu: `DRAG KIRBY`. Move `Quit` to the y=140 button row (or a 32px tile *above* the lip). Start only from `Play`, not overlay chrome tap. Pause the game loop when `carousel_current() != 3`.
- **Suggested command:** `/impeccable onboard`

### [P1] Navigation is a memory test in 8px
- **Why it matters:** Four unlabeled pips at y=222, below the lip DESIGN said chrome must stay above. Vertical swipe is implied only by `^ ALARM` / `^ FORECAST` / `^ TIMER` — and those labels are not hit targets. Timer back-hint is `v WATCH` (`app_stopwatch.h:367`). Operate at arm’s length; a 3-minute demo will not find forecast or timer, and will not parse `WATCH` as stopwatch.
- **Fix:** Keep pips; add a cream 8px room word on each main face (`CLOCK` / `WEATHER` / `WATCH` or `STOPWATCH` / `GAME`), or make the active pip a named 16px chip. Rename `v WATCH` → `v STOPWATCH` or `v LAP`. If the 8px caret stays, add a real 16px `ALARM` affordance — a second pink tile, not a bigger paragraph.
- **Suggested command:** `/impeccable clarify`

### [P2] Forecast is a spreadsheet on a playfield
- **Why it matters:** Four rows at y=32/64/96/128, all 8px, hi/lo cream (`app_weather.h:344–374`). Floor + lip stars still baked in. Glance weather is gold `72`; glance forecast is squint. Captured `forecast.png` is the weakest frame in the set.
- **Fix:** Gold 16px hi (or a small 7-seg hi) per row; cream 8px lo. Match day casing to the clock (`SUN` not `Sun`). Dim or drop lip stars on this page so the list is the stage.
- **Suggested command:** `/impeccable layout`

### [P2] Fire overlays are the generic ending
- **Why it matters:** `ALARM` / `TIME UP` as 16px gold labels, not 7-seg; `Dismiss` only; no Kirby; no still-armed; no snooze (`app_clock.h:409–432`, `app_stopwatch.h:370–393`). The panel’s job at 7:00am is this screen. It currently looks like a skipped art pass.
- **Fix:** Put the ringing time in the 36×64 gold strip. Pink `Dismiss`, bronze `Snooze`. One hop or inhale on the clock actor behind a transparent tube — DESIGN already allows Kirby on the clock.
- **Suggested command:** `/impeccable delight`

## Persona Red Flags

**Jordan (First-Timer / class demo):** Sees `^ ALARM` and does not know that is a vertical swipe, not a button. Swipes left expecting alarm; lands on `ROYAL OAK` / `72` / `SUNNY`. On the setter, taps the 7-seg digits (not clickable). `Armed` on the current time can immediately fire. Timer `v WATCH` will not parse. Game: `Play` works, then no legend, tap does nothing useful, first stars are still off-screen.

**Riley (Stress Tester):** Seeds to now + `Armed` + `sec < 30` = on-demand fire. `Dismiss` leaves `s_ca_alm_active == true`. Horizontal swipe during fire eats the gesture and does not change room. Timer `0:00` flashes `SET TIME` for 900ms. Start a timer, swipe to clock: fire yanks you to index 2. If a game was `GAME_RUNNING`, `_game_loop_cb` still ticks lives in the dark. Weather fail: `UNAVAILABLE` + 15s retry, `weather_handle_refresh` is empty (`app_weather.h:42`).

**Casey (desk glance / sleepy night tap):** 8px `^ ALARM` is not a night target. The real target is a swipe (`SWIPE_MIN_DIST` 18px) — a sloppy thumb becomes a horizontal room change. Chevron row is 24px; overshoot hits dead 7-seg or toggles `Off`/`Armed`. `Quit` at y=204 is in the palm zone of a device that sits still. Life gems 8×8 do not read as lives at arm’s length. After an interruption, there is no room title — only a filled pip.

## Minor Observations

- Surface brief inventory still lists `kirby_font_48`, mint/cyan HUD, circle Kirby. Dead. Do not implement it.
- DESIGN still specifies square click poofs; `poof_effect.h` is gone from the tree.
- `BTN_GREEN` is an alias for candy pink (`ui_helpers.h:61`); the name lies, the pixel does not.
- Clock armed string uses 12h `%d:%02d` (no leading zero) vs 7-seg always `%02d`.
- In-game `Quit` is a different size language than overlay `Play` (176×32 at y=140).
- Setting-page CTAs sit at y=180 (floor dropped) and feel like a different product than y=140 stage buttons.
- Lip-star X positions wander per room, so the “two stars” motif does not lock.

## Questions to Consider

- If Kirby is only allowed to live on two screens, what is the **one** thing weather and stopwatch do that still feels inhabited — or are those rooms allowed to be vacant sets?
- Should the alarm’s most important sentence after `Dismiss` be “off” or “still 7:00 tomorrow” — and why is that sentence currently the empty string on the unarmed clock?
- Is `v WATCH` a joke, a character line, or a failed label?
- Why is the catch game the only tool that hides its verb, when the clock is willing to paint `^ ALARM`?
- If fire is the nightstand’s real climax, why is that screen the one place the 7-seg scoreboard is not invited?
