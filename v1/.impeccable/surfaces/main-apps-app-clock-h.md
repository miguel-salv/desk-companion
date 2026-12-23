---
version: 1
slug: "main-apps-app-clock-h"
primary_target: "firmware/main/apps/app_clock.h"
related_targets: ["firmware/main/apps/app_weather.h","firmware/main/apps/app_stopwatch.h","firmware/main/apps/app_game.h"]
---

# Night Popstar — device UI

<!-- impeccable:surface-brief -->

## Scope
The ESP32 320×240 gadget: clock/alarm, weather, stopwatch/timer, catch game. Visitor mode: Operate.

## Audience / job
Desk or nightstand glance at arm’s length, plus a short class demo. Not a handheld.

## Task
Read time, set alarm, check weather, run timer, play the catch game. Kirby is a persistent sprite on the playfield.

## Direction
Night Popstar, composition **Continuous Dream Land**. Giant centered gold 12:00 owns the first lower crop of one 1280×480 ink-to-rose world; cream date and candy-pink ALARM are 8-pixel corner HUD. Kirby floats on the only seven-puff hero cloud. Weather, stopwatch, and game use distinct small/medium cloud arrangements and unique horizontal sky crops, while alarm, forecast, and timer reveal the literal higher crop of their own column with no clouds. The moon, Warp Stars, and islands are distributed landmarks rather than repeated screen stamps. Room navigation is reduced to bare bottom-left pips and an app name with no backing panel.

## Memorable moment
Time is the playfield. Swipe up and the room falls away as the same sky pans into sparse high atmosphere; swipe down and the cloud room returns. Horizontal travel is possible only after landing on the lower row. Five-point Warp Stars, a crescent, and the living actor create the nightstand glow.

## Constraints
Four apps stay. LVGL chrome + sprite actor. 60fps on ESP32. Each app screen references the same baked 1280×480 RGB565 sky (1,228,800 bytes), offset to x=0/-320/-640/-960 and cropped at y=-240 below or y=0 above. Shared RGB565-alpha hero/medium/small clouds total 29,736 bytes. No live sky or cloud particles, duplicated bitmap data, repeated landmarks, or cloud-carried navigation chrome. Huge App must retain at least 100KB program headroom.

## Inventory (Dream Land Panorama)
| Region | Medium |
| Time 12:00 | Gold 36×64 seven-segment bitmaps, center |
| Date / ALARM HUD | cream date; candy-pink ALARM |
| Sky | One baked 1280×480 4×4 ordered-dither atmosphere; four unique columns with continuous hills, sparse dark upper row, and distributed landmarks |
| Distance | Lower crop only: baked asymmetric tiny islands and three candy-hill silhouette planes |
| Foreground clouds | Clock-only seven-puff hero plus reusable five-puff medium and three-puff small tiers; rounded violet undersides, one-pixel outlines, partial-alpha fringes |
| Room navigation | Four bare gold pips plus the cream active-room name at bottom-left; no backing rectangle |
| Topology | Clock/alarm, weather/forecast, stopwatch/timer vertical pairs; game lower-row only; horizontal carousel locked to lower row |
| Kirby | 64×64 bitmap actor (`kirby_actor.h`) |
| Buttons / rollers | square pixel chrome, 1px gold/pink outline |
