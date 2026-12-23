---
target: firmware/main/apps/app_clock.h
total_score: 21
max_score: 40
na_heuristics: 
p0_count: 0
p1_count: 3
p2_count: 2
timestamp: 2026-08-22T17-49-39Z
slug: main-apps-app-clock-h
---
Method: dual-agent (A: de415667-e49d-4248-b264-b54095df8427 · B: d4d98b9f-d59e-4e36-b609-8c03d00ca7b4)

# Critique: Phosphor Playfield (Stage Clock)

**Target:** `firmware/main/apps/app_clock.h` (+ weather, stopwatch, game) · **Mode:** Operate · **World:** Phosphor Playfield

## Design Health Score

| # | Heuristic | Score | Key Issue |
|---|-----------|-------|-----------|
| 1 | Visibility of System Status | 2 | Armed alarm never appears on the clock (`_ca_refresh_alarm_lbl` is empty); weather failure overwrites `^ FORECAST`; no room position |
| 2 | Match System / Real World | 2 | Clock is 12h (`01:46` + stacked PM); alarm steppers are 0–23 (`13:46`) |
| 3 | User Control and Freedom | 2 | Vertical swipe exits pages; firing swipe/Dismiss permanently disarms; timer Stop is a full reset |
| 4 | Consistency and Standards | 2 | Palette and 7-seg are coherent; hint placement, 24×32 button heights, and 12h/24h split are not |
| 5 | Error Prevention | 2 | Steppers wrap; `00:00` Start is a silent no-op; Dismiss-disarm is the easy wrong tap |
| 6 | Recognition Rather Than Recall | 2 | Vertical `^`/`v` hints exist; horizontal rooms and game drag are memory-only; armed time is not on the clock |
| 7 | Flexibility and Efficiency | 2 | Swipe-only on device; chevrons are +1/−1 with no hold-to-repeat |
| 8 | Aesthetic and Minimalist Design | 3 | Stage Clock owns the tube; setting pages and empty game menu are colder, not noisy |
| 9 | Error Recovery | 2 | Weather names the miss but offers no retry; `00:00` says nothing; forecast fail leaves `---` |
| 10 | Help and Documentation | 2 | Vertical hints are the whole manual; no horizontal map; no game how-to; 8px hints vanish at arm’s length |
| **Total** | | **21/40** | **Acceptable** |

## Design Specificity Verdict

**LLM assessment:** Authored for this 320×240 desk tube, not a category-interchangeable smart-clock skin. The 36×64 Warp-Star Gold 7-seg, baked scanline sky, gold lip, 64×64 Kirby, square 1px-gold chrome, and cream-left / pink-right HUD would not drop onto a generic weather widget unchanged. Weather and stopwatch reuse the playfield without Kirby, so those rooms read as “same arcade scoreboard, different number.” The risk is not generic UI; it is four rooms that share a skin while Kirby only lives on two of them.

**Deterministic scan:** `detect.mjs --json` was run on `firmware/main/apps/app_clock.h`, on `firmware/main/apps` and `firmware/main/ui` as directories, and on 15 individual headers. Exit code 0 every time; finding count **0**; no rule names. That is a **false clean**, not a clean design: scannable extensions are HTML/CSS/JS/TS/Vue/etc. Directory mode enumerated **0** files. File-mode regex still executed on `.h` sources and returned `[]`. Detector is web-only for this LVGL panel.

**Visual overlays:** No reliable user-visible overlay. Injection skipped — native LVGL/SDL 320×240, no HTML document. Fallback evidence: sim dumps at `.impeccable/mocks/critique-a-*.png` and `.impeccable/mocks/critique-b-clock.png`. Assessment B’s “white PM” on the clock dump is a false read of gold/cream on a scaled PNG; the source paints AM/PM with `PHOS_GOLD`.

## Overall Impression

The first two seconds work. Giant gold `01:46`, Kirby planted on the lip, two warp stars — that is the nightstand glance and the 24672 wow. Operate leaks after that: you cannot see whether the alarm is armed, the setter speaks a different clock, and Dismiss deletes tomorrow. The single biggest opportunity is making the clock tell the truth about the alarm without adding chrome the world refused.

## What's Working

1. **Stage Clock glance.** 36×64 gold 7-seg owns the tube at arm’s length. Kirby’s feet sit on the gold lip at (128, 132) with two lip stars — inhabitant, not sticker.
2. **The locked world shipped.** Phosphor black, cream HUD, candy-pink tiles, bronze Off, no mint/cyan, no Game Boy bezel, no `kirby_font_48` clock, radius 0, baked `phos_sky`. DESIGN.md refusals hold on the pixels.
3. **IA fits a desk tube.** Horizontal rooms / vertical pages; setting faces drop the floor for steppers; in-game blocks L/R swipe so drag-Kirby does not eject you.

## Cognitive Load

2 checklist failures (moderate): **working memory** (4-room map + armed time are not on screen) and **minimal choices** (alarm/timer show 5 controls: 4 chevrons + Off/Start). Hierarchy, chunking, grouping, single focus, one-thing-at-a-time, and progressive disclosure pass.

## Emotional Journey

Peak is the clock’s first two seconds. Valleys are sky-only setters (correct per DESIGN.md, colder). High-stakes ends fail the peak-end rule: alarm fire is 16px `ALARM` + Dismiss that also disarms; timer fire is `TIME UP` + the same; game over is LAST/HIGH on an empty stage with Kirby hidden. Reassurance at fire is “a button exists,” not “you are safe and the alarm still exists in the morning.”

## Priority Issues

### [P1] Armed state is invisible on the clock
- **Why it matters:** The nightstand job is “is the alarm on?” without a swipe. `_ca_refresh_alarm_lbl()` is an empty stub. HUD stays `SAT AUG 22` + `^ ALARM` whether armed or not.
- **Fix:** When armed, keep `^ ALARM` and add a persistent gold/pink time+ARMED chip in the cream HUD.
- **Suggested command:** `/impeccable clarify`

### [P1] Clock is 12h; alarm is 24h
- **Why it matters:** Shipped shots: clock `01:46` + `PM`; alarm steppers `13:46` (range 0–23). Jordan will arm 7 and get 07:00 when they meant 7 PM.
- **Fix:** Same face on both pages — 12h steppers + stacked gold AM/PM, or 24h on the clock.
- **Suggested command:** `/impeccable clarify`

### [P1] Dismiss permanently disarms
- **Why it matters:** `_ca_stop_firing()` sets `s_ca_alm_active = false` and saves prefs. Any swipe during fire does the same. One sleepy tap deletes tomorrow.
- **Fix:** Dismiss = stop song + hide overlay; leave armed. Optional second tile: Off. Do not bind swipe to disarm.
- **Suggested command:** `/impeccable harden`

### [P2] Horizontal rooms and the game are undocumented
- **Why it matters:** Vertical hints exist. No room pips, no “swipe sideways.” Game overlay is `STAR CATCHER` / LAST / HIGH / PLAY with no “drag Kirby.”
- **Fix:** Four 8px gold pips on the lip of every playfield. One 8px line on the game overlay: `DRAG KIRBY`.
- **Suggested command:** `/impeccable onboard`

### [P2] Edge states fail silently
- **Why it matters:** Timer `00:00` Start is a no-op. Weather miss replaces `^ FORECAST`. Forecast fail leaves `---`. Negative temps drop the sign. City clips at 196px.
- **Fix:** Dead Start → flash `SET TIME`. Keep `^ FORECAST` and put status under the temp. Show a minus glyph.
- **Suggested command:** `/impeccable harden`

## Persona Red Flags

**Jordan (Confused First-Timer):** Will read `01:46` and never find weather or the game. `13:46` vs `PM` looks like a second, broken clock. Bronze `OFF` is not obviously a toggle. Play yields a bare playfield with no drag copy.

**Riley (Deliberate Stress Tester):** Empty weather eats the forecast hint. Long city clips with no ellipsis language. Alarm swipe writes `on=false`. `00:00` Start is a dead control. Negative °F lies (two digits, no minus).

**Miguel (Desk Owner):** 7-seg is readable at arm’s length; 8px `SAT AUG 22` / `^ ALARM` are ~1.2 mm on a 2.4" panel. Cannot confirm armed without a vertical swipe. Dismiss-disarm is how you oversleep. Demo wow is the clock; the next swipe is a leap of faith he has to narrate.

**Sam (size/target only):** Cream on phosphor black contrast is fine (~18:1). Failure is size: 8px HUD, 8×8 life gems, and 224×24 setting CTAs vs the 32px stage tile.

## Minor Observations

- Stopwatch `^ TIMER` sits mid-face at y=124; clock/weather put the same hint in a corner.
- Game Quit is 144×24 at y=204 — below the gold lip (y=189). Lip Line Rule violation.
- Forecast day labels use leftover `KIRBY_ACCENT_WARM` (gold). Scoreboard Rule: gold is time/score/rim, not `SAT`.
- Weather `F` is 16px beside 64px digits — optically a footnote.
- Timer Stop = full reset; stopwatch Stop/Resume. Different verbs, same word family.
- Steppers have no long-press repeat.
- Alarm overlay does not show the time that fired.
- `KIRBY_FONT_CLOCK` (`kirby_font_48`) is still declared — unused trap.
- Poofs are on-world and easy to miss at arm’s length.

## Questions to Consider

- If the clock cannot say the alarm is armed, is it a clock you can sleep next to?
- Why does the scoreboard speak 12-hour on the stage and 24-hour in the wings?
- Should Dismiss mean “I’m awake” or “never ring again”?
- Would four 8px gold pips on the lip teach the carousel without adding chrome the world refused?
