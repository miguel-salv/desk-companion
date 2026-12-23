---
name: Night Popstar
description: A continuous 1280×480 Dream Land world — four unique cloud-room columns below, clear upper sky sheets above, and one hero cloud reserved for Kirby.
colors:
  warp-star-gold: "#ffe566"
  candy-pink: "#ff8ec8"
  stage-cream: "#ffecd6"
  night-ink: "#09071e"
  sky-grape: "#4a1e68"
  horizon-rose: "#ae448c"
  hill-mid: "#361b52"
  hill-near: "#1c1032"
  panel-ink: "#12101c"
  shoe-red: "#dc3050"
  cloud-outline: "#4c346c"
  cloud-shadow: "#7e5ca0"
  cloud-body: "#d2aedc"
  cloud-blush: "#f4cae0"
  cloud-light: "#ffe8f0"
  bronze-key: "#5c3a20"
  text-dim: "#c4a096"
  pressed-pink: "#dc4678"
typography:
  display:
    fontFamily: "Phosphor Seven-Segment"
    fontSize: "64px"
    fontWeight: 400
    lineHeight: 1
    letterSpacing: "normal"
  title:
    fontFamily: "Phosphor 16"
    fontSize: "16px"
    fontWeight: 400
    lineHeight: 1
    letterSpacing: "normal"
  label:
    fontFamily: "Phosphor 8"
    fontSize: "8px"
    fontWeight: 400
    lineHeight: 1
    letterSpacing: "1px"
rounded:
  none: "0px"
spacing:
  hair: "4px"
  grid: "8px"
  hud: "8px"
  strip-gap: "4px"
  stage-btn-y: "140px"
  foreground-cloud-y: "184px"
components:
  button-primary:
    backgroundColor: "{colors.candy-pink}"
    textColor: "{colors.stage-cream}"
    rounded: "{rounded.none}"
    height: "32px"
  button-primary-pressed:
    backgroundColor: "{colors.pressed-pink}"
    textColor: "{colors.stage-cream}"
    rounded: "{rounded.none}"
    height: "32px"
  button-secondary:
    backgroundColor: "{colors.bronze-key}"
    textColor: "{colors.stage-cream}"
    rounded: "{rounded.none}"
    height: "32px"
  button-danger:
    backgroundColor: "{colors.shoe-red}"
    textColor: "{colors.stage-cream}"
    rounded: "{rounded.none}"
    height: "44px"
  seven-seg:
    backgroundColor: "{colors.night-ink}"
    textColor: "{colors.warp-star-gold}"
    rounded: "{rounded.none}"
    height: "64px"
    width: "36px"
  hud-label:
    backgroundColor: "transparent"
    textColor: "{colors.stage-cream}"
    typography: "{typography.label}"
    rounded: "{rounded.none}"
    padding: "8px"
  stepper-chevron:
    backgroundColor: "{colors.night-ink}"
    textColor: "{colors.warp-star-gold}"
    rounded: "{rounded.none}"
    height: "24px"
---

# Design System: Night Popstar

## Overview

**Creative North Star: "Night Popstar"**

The 320×240 ST7789 is a window into a continuous 1280×480 Dream Land world, not a phone and not a toy handheld. Four unique cloud-room columns form the lower row; alarm, forecast, and timer sit directly above their matching columns. Time, temperature, and elapsed seconds remain the score. Kirby is a 64×64 sprite who alone gets the luminous seven-puff hero cloud. Weather, stopwatch, and the game menu use smaller reusable cloud tiers with open sky between them; the catch playfield uses a gapped small/medium deck under Kirby’s feet instead of a second hero cloud. The lower panorama carries ordered-dither dusk and hills continuously across room boundaries, while its crescent, large Warp Stars, and three tiny islands are distributed as landmarks instead of repeated stamps. Each upper crop continues its own column into sparse high atmosphere.

Demo-wow pixel world is the mood: richer and more authored than a quiet bedside clock, still Operate at arm’s length. A glance must read HH:MM. Horizontal swipe changes rooms only on the lower row with a stock 160ms slide; vertical swipe pans the same sky into the upper sheet. Character lives in the clock performer (bob, blink, wave, inhale, tap-to-hop) and in the catch game. Tools stay tools.

Confirmed refusals: Game Boy bezels, CRT cabinet chrome, mint/ice cyan HUD, React chrome, circle-composed Kirby, `kirby_font_48` as the clock, drop shadows, rounded cards, and a Kirby walk cycle on every room.

**Key Characteristics:**

- Giant centered Warp-Star Gold 7-seg (36×64 glyphs) owns the first glance
- Candy Pink is Kirby and the primary tile; Stage Cream is HUD copy
- One shared baked 1280×480 sky, cropped horizontally per room and vertically per row
- Reusable alpha clouds: clock-only hero plus small and medium tiers; no full-width floor plane
- Square chrome: radius 0, 1px gold rim, no LVGL shadows
- Kirby only on the clock (living idle) and in the catch game

## Colors

A Night Popstar desk stage: ink-indigo sky, grape and rose atmosphere, gold scoreboard, candy-pink actor, cream HUD. No mint. No ice cyan.

### Primary
- **Warp-Star Gold**: 7-seg digits, colon, AM/PM, stage stars, score, gold 1px rims, chevron press fill, and one tiny cloud glint. The scoreboard color. If it is not time, score, or a rim, it probably should not be gold.

### Secondary
- **Candy Pink**: Kirby body, primary buttons (Play, Start, Armed), page-hint accents (`^ ALARM`, weather status). The living color. Rarity is not the point — presence is — but it never becomes a full-screen wash.

### Tertiary
- **Shoe Red**: Kirby feet and danger tiles (Dismiss, destructive). Keep it off HUD text.

### Neutral
- **Night Ink**: chrome wells and fallback screen fill (the sky bitmap is the field).
- **Sky Grape / Horizon Rose / Hill Mid / Hill Near**: baked panorama depth planes only.
- **Panel Ink**: recessed chrome, pressed-dark mixes, stepper well.
- **Stage Cream**: HUD and button labels (date, city, HOUR/MIN, Reset/Off copy).
- **Text Dim**: unused leftover; do not promote it into HUD.
- **Cloud Outline / Cloud Shadow / Cloud Body / Cloud Blush / Cloud Light**: one shared cream–pink–lavender material across every cloud tier. The hero is only modestly brighter and more opaque for foreground depth; smaller clouds never shift gray or purple.
- **Bronze Key**: secondary / off buttons (Reset, Off, Quit companions).

### Named Rules
**The No-Cyan Rule.** HUD is cream left, pink right. Mint, ice cyan, and leftover `KIRBY_*` gradient aliases are dead tokens — they already resolve to Night Ink or gold. Do not resurrect them as color.

**The Scoreboard Rule.** Numeric hero values are Warp-Star Gold 7-seg bitmaps. Labels around them are Stage Cream or Candy Pink 8px/16px phosphor type. Never paint the clock with `kirby_font_48`.

## Typography

**Display Font:** Phosphor Seven-Segment (36×64 gold bitmaps; colon/dot 14×64)
**Body Font:** Phosphor 16 (`phos_font_16`)
**Label/Mono Font:** Phosphor 8 (`phos_font_8`)

**Character:** Chunked arcade type with 1px letter-space on HUD. The 7-seg is the display face; the two bitmap fonts are the only readable copy on a 320-wide tube at arm’s length.

### Hierarchy
- **Display** (400, 64px glyph height, line-height 1): Clock `HH:MM`, weather `00`, stopwatch `00:00.00`, timer `00:00`, alarm/timer steppers. Gap 4px between glyphs. Colon pulses 70→cover over 520ms.
- **Title** (400, 16px, line-height 1): AM/PM stacked as `A\nM` / `P\nM` in gold; weather tag; LAST/HIGH; in-game score; firing-overlay words (`ALARM`).
- **Label** (400, 8px, letter-spacing 1px): Date, city, `^ ALARM` / `^ FORECAST` / `v CLOCK`, HOUR/MIN, hints. Cream top-left, pink top-right.

### Named Rules
**The Two-Size Rule.** Copy is 8px or 16px. There is no third text size. Display numbers are bitmaps, not a third font.

## Layout

Fixed 320×240 landscape. No breakpoints. An 8px grid. The sky asset is 1280×480: app columns begin at x=0, 320, 640, and 960; upper sheets read rows 0–239 and lower rooms read rows 240–479. Each app screen mounts the same root-level image at x=0, -320, -640, or -960 and y=-240; room and sheet containers stay transparent. The clock-only crescent is centered at local (288, 58), in the right gutter below the ALARM hint and clear of the digits. Clock places the 152×45 hero cloud at (84, 184), framed by small clouds at (18, 197) and (258, 193). Weather, stopwatch, and the game menu each compose three small/medium clouds below their controls with deliberate gaps. The running catch game swaps that menu trio for a four-stone play deck — small at (16, 190) and (168, 188), medium at (76, 184) and (228, 185) — so Kirby’s feet at y=196 plant on the puff crowns without making a full-width floor. Room buttons live at y=140. Kirby’s clock rest is (128, 132) so both feet contact the hero cloud’s upper puffs. Game Kirby uses the same rest y on the play deck. Stage stars are 16px widgets at y=168. Room navigation is four bare gold pips at y=229 plus a cream app name at y=227, floating directly over the dark hill with no backing panel.

Rooms are full-bleed lower-row playfields. Horizontal swipe is a paired LVGL move-left / move-right slide (160ms): outgoing and incoming screens move together with matched easing, preserving the panorama seam. It is ignored while an upper sheet is open. Every in-room page sits directly above its room — swipe up to animate the shared sky from y=-240 to y=0, swipe down to land. Alarm, timer, and forecast contain no clouds or room HUD, so lists, steppers, and sheet CTAs (y=192) can use the full 240.

**The Floating Cloud Rule.** The foreground never touches a screen edge and never forms a continuous horizon. The pale hero cloud exists only in the clock room under Kirby. Other lower rooms use distinct arrangements of the small and medium tiers, and upper sheets use none. The game play deck is still four gapped stones, not a meadow or a reused hero. Every silhouette gets a one-pixel outline plus a partial-alpha fringe. The navigation HUD is separate; clouds never carry room chrome.

## Elevation & Depth

Baked layers, not shadows. Depth is a stack of bitmap planes: high atmosphere, lower celestial gradient and sparse star field, tiny distant islands, three hill silhouettes, reusable cloud tiers, then HUD / 7-seg / Kirby / stage stars in z-order. Each cloud’s lavender underside and alpha fringe supply volume; no LVGL shadow is added. Buttons darken with a vertical mix toward black; they do not lift.

### Shadow Vocabulary
None. LVGL image shadows and drop-shadow cards are banned — they are both off-world and expensive.

### Named Rules
**The Baked Atmosphere Rule.** Ordered-dither high atmosphere, dusk, one 28px layered crescent, distributed five-point Warp Stars, three tiny asymmetric islands, and horizontally continuous hills live in one 1280×480 `phos_sky`. The crescent uses a cream face, gold-lit edge, lavender underside, dark violet outline, and sparse native-pixel halo. The `phos_cloud_hero`, `phos_cloud_medium`, and `phos_cloud_small` alpha sprites are composed as static images in lower containers. A few `ui_stage_star` widgets above them are allowed. A sky of live twinkle widgets, repeated landmark stamp, duplicated page sky, or scanline rows is not.

## Shapes

Everything is square. Radius is 0 on buttons, steppers, poof bits, cards (weather’s “card” is a transparent layout box). Chrome is a 1px Warp-Star Gold stroke. Poofs are 6×6 and 8×8 squares in pink/gold/cream/shoe-red — not circles. Kirby is a 64×64 bitmap with locked face pixels, not stacked LVGL circles. 7-seg glyphs are 36×64 capsules of gold phosphor, not outline fonts.

**The Square Chrome Rule.** Radius 0. One-pixel gold rim. Pressed state is a darker mix of the same fill, never a rounded pill.

## Components

Dream Land sprites with scoreboard discipline: the 7-seg is the hero, buttons are candy-pink (or bronze) tiles with gold rims, Kirby is the only living sprite.

### Buttons
- **Shape:** Square tiles (radius 0) with a 1px gold border and a vertical darken toward black.
- **Primary:** Candy Pink fill, Stage Cream 16px label. Play (176×32 at x=72), Start, Armed.
- **Pressed:** Darker mix of the fill (`lv_color_mix` toward black). No scale, no shadow.
- **Secondary:** Bronze Key fill, cream label (Reset, Off).
- **Danger:** Shoe Red fill, cream label, taller hit (Dismiss 180×44).

### Cards / Containers
- **Corner Style:** Square, usually transparent. Weather’s center box is a layout frame, not a card.
- **Background:** One screen-root `ui_world_sky_create`; room, sheet, alert, and game overlay containers are transparent.
- **Shadow Strategy:** None.
- **Border:** None on rooms. Chrome borders belong on buttons and stepper chevrons only.
- **Internal Padding:** 8px HUD; steppers use 16px pad around the 64px digits.

### Inputs / Fields
No text fields. Time entry is the **Phosphor Stepper**: two 36×64 gold digits in a well, gold-rimmed chevron tiles (24px) above and below, phosphor-black rest / gold press. Colon between hour and minute steppers pulses like the clock.

### Navigation
Horizontal carousel, 160ms paired move-left / move-right, lower row only. Both screens use the same ease-out path so their edges never separate. Alarm, forecast, and timer must swipe down before moving left or right. Vertical page slides synchronize the sky y offset over the same 160ms. No warp-star flash or room-change VFX. In-room pages use 8px cream/pink hints (`^ ALARM`, `v CLOCK`). That is the entire nav chrome.

### Seven-Seg Scoreboard
Centered (or optically centered with stacked gold AM/PM). Glyphs 36×64, colon/dot 14×64, 4px gaps. Pulse the colon only (70→cover, 520ms). Do not spawn one `lv_img` per letter of a word.

### Kirby Actor
64×64 bitmap. Clock: bob ±6px / 640ms, irregular blink 2.0–4.2s (about 1 in 4 double), poses every 12–22s (wave: six 120ms frame swaps; inhale: 900ms hold), tap-to-hop (squash, pop −16px, land, tiny bounce). Game: `bob=false`, 2.6s blink, catch-hop only, feet planted on the play-deck crowns at rest y=132. Face pixels are locked. Not on weather, stopwatch, alarm, timer, or the game menu.

### Lip Star
16px warp-star bitmap at y=168. Infinite y-bob ±3px / 700ms ease-in-out. Clock uses two to frame Kirby; Weather and the game menu use one; Stopwatch uses none so its button rail stays clear. Not a repeated per-room cadence or particle field.

### Click Poof
Eight squares (6 or 8px) in pink/gold/cream/shoe-red, 240–436ms ease-out, then delete. Not a fading pink circle.

## Do's and Don'ts

### Do:
- **Do** put numeric heroes in Warp-Star Gold 7-seg (36×64) and HUD in Phosphor 8/16.
- **Do** plant Kirby’s clock feet on the two upper cloud puffs and his in-game feet on the play-deck crowns; keep two stage stars, not a constellation of widgets.
- **Do** use Candy Pink primary tiles and Bronze Key secondary tiles with 1px gold rims and radius 0.
- **Do** bake Night Popstar dusk, five-point Warp Stars, tiny islands, and three hill planes into `phos_sky`; crop it at the lip on rooms, show the full 240 on setting and fire sheets.
- **Do** keep Kirby’s living idle on the clock and his catch hop in-game.

### Don't:
- **Don't** draw Game Boy bezels, CRT cabinets, mint/cyan HUD, or React-style cards and shadows.
- **Don't** put Kirby on weather, stopwatch, alarm, timer, or the game menu; no walk cycle, no lean poses, no random idle hop.
- **Don't** use `kirby_font_48` for the clock, one `lv_img` per letter, per-tile objects, LVGL image shadows, or extra infinite opacity animations.
- **Don't** add a second full sky bitmap or live sky-twinkle widgets — `LV_ASSERT_HANDLER` is `while(1)` on malloc fail.
- **Don't** restore the warp-star room-change VFX; swipe stays the stock 160ms slide.
- **Don't** reopen Kirby’s face pixels (eyes, gleam, blush, nubs) or swap squash frames on the bob.
