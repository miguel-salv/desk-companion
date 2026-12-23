# Product

<!-- impeccable:product-schema 1 -->

Interview form was cancelled; the owner approved the inferred record below with “go” on 2026-08-21. Facts marked *[inferred]* were not independently specified beyond that approval.

## Platform

web

Impeccable’s platform axis only accepts `web` / `ios` / `android` / `adaptive`. This record uses `web` so later work does not load iOS or Android design language. The shipped product is a dedicated ESP32 panel, not a browser app.

## Stack

ESP32 firmware (Arduino) + LVGL 8 + Arduino_GFX on an ST7789 IPS panel + a desktop SDL simulator (`sim/`, `kirby_sim`) that renders the same 320×240 RGB565 screens. Locked overdrive direction: LVGL stays the UI framework for screens, swipe carousel, rollers, buttons, and type; a small sprite/canvas engine *inside* LVGL draws Kirby, particles, atmosphere, and cinematic transitions. Not React, not a full LovyanGFX/game-engine rewrite of chrome.

## Users

Primary user is the device owner: a student who glances at the panel as a daily desk or nightstand clock (time, weather, timer) and also has to land the same device in a short live class demo (24672 PS7). Confirmed 2026-08-21: this is a **desktop gadget that sits still**, not a handheld. Viewing distance is arm’s length on a 320×240 landscape panel, touch-only.

## Product Purpose

A Kirby-character gadget that is a usable clock, weather view, stopwatch/timer, and catch game. Success is: the four tools still work on-device, and the panel feels like a small glowing desk object rather than themed LVGL widgets or a pretend handheld. *[inferred]* The first two seconds should read as a real clock/weather/timer that Kirby lives inside — tools first, character as the delight — while still wowing in a short demo.

## Positioning

Kirby inhabits the device as a persistent actor across the four apps, with sprite motion and atmosphere the widget kit cannot fake, still running on the same ESP32 panel. A neighboring LVGL clock demo cannot truthfully copy a living character who survives swipes.

## Operating Context

Physical hardware: ESP32, ST7789 320×240 landscape IPS, CST816 touch, audio, idle backlight dim. The object lives on a desk or nightstand; it is not carried. Visual worlds that assume a handheld (d-pad, pocket LCD, Game Boy bezel as the product) fight that fact. Firmware in `firmware/main/` (Arduino sketch + header apps). Desktop preview: `sim/README.md` — integer nearest-neighbor scale of the panel, canned Royal Oak weather, SDL audio, no live OpenWeatherMap/idle backlight. Horizontal swipe changes app (clock, weather, stopwatch, game); vertical swipe opens in-app pages (alarm, forecast, timer). Alarm, timer set-point, and game high score persist in Preferences. Default weather city in firmware is Royal Oak, MI.

## Capabilities and Constraints

Confirmed capabilities:

- Clock with date; alarm with hour/minute rollers, arm/off, firing overlay
- Weather now + forecast (OpenWeatherMap on device; canned data in sim)
- Stopwatch and countdown timer with firing overlay
- Catch-falling-stars game with lives, score, high score
- Touch swipes, UI sounds on device, click poofs

Constraints:

- Must run on this ESP32 panel at 320×240 RGB565; RAM, flash, and a 60fps budget bind animation
- Must keep all four apps *[inferred]*; visuals, motion, and how screens connect may change; do not drop alarm, forecast, timer, or scoring unless the owner says so
- No React or web runtime on the panel
- Kirby likeness is fan/school work, not a Nintendo-licensed product; do not invent partnership, official branding, or commercial claims

Undecided: exact sprite-sheet source (original drawing vs referenced stills), whether SquareLine/EEZ is used as a design-time helper, demo-day rubric details beyond “must wow and still work as a clock.”

## Brand Commitments

Name and character: Kirby. The owner locked a Dream Land visual-world replacement with Kirby as a persistent actor (walk, float, inhale) plus particle poofs and warp-star-class transitions. Current purple-pink LVGL gradients, asterisk decorations, and circle-composed Kirby in the game are incumbent evidence to replace, not identity to preserve. Do not claim official Nintendo identity systems.

## Evidence on Hand

Runnable firmware and simulator; custom `kirby_font`; palette and widget helpers in `firmware/main/ui/ui_helpers.h`; poof as a fading pink circle in `firmware/main/ui/poof_effect.h`; Kirby in the game as stacked LVGL circles (`firmware/main/apps/app_game.h`). No DESIGN.md. No licensed Kirby sprite sheets, photos, or Nintendo assets in the repo. Do not fabricate testimonials, course grades, or performance benchmarks.

## Product Principles

1. The panel is a clock you can live with, not a demo that forgets the time.
2. Kirby is present in the world, not a sticker on LVGL chrome.
3. Motion and sprites must survive the ESP32: 60fps or simplify.
4. The four tools stay; the look and how they connect can change.
5. Professional here means a tiny glowing screen that belongs on a desk, at 320×240, not a React website and not a fake Game Boy.
