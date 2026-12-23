# Kirby GUI simulator

Runs the same LVGL screens as the ESP32 firmware in a desktop window so you can check layout and navigation without flashing the board.

## Prerequisites

On macOS with Homebrew:

```bash
brew install cmake sdl2
```

## Build and run

From the `v1` folder:

```bash
cmake -B sim/build -S sim
cmake --build sim/build --target kirby_sim
./sim/build/kirby_sim
```

The window is an integer nearest-neighbor scale of the 320×240 panel (sharp pixels, same RGB565 banding as the ST7789).

## Controls

- **Drag** — same swipe rules as the device (left/right changes app, up/down opens the in-app page)
- **Left / Right** — previous / next carousel page
- **Up / Down** — in-app swipe (alarm, forecast, timer)
- **1–4** — jump to clock, weather, stopwatch, game
- **Esc** or **Q** — quit

Weather uses canned Royal Oak data. Idle backlight and live OpenWeatherMap stay on-device only. The sim plays the same I2S sine tones through SDL audio (hops, clicks, Star Catcher music, alarm).
