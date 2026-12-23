# v1

An ESP32-S3 touchscreen clock in a 3D-printed case, built in April 2026.

| Breadboard | Inside the case |
| --- | --- |
| ![Screen board, amplifier and speaker on a breadboard](docs/images/breadboard.jpg) | ![Electronics wired inside the open case](docs/images/inside.jpg) |

## Folders

| Folder | Contents |
| --- | --- |
| `firmware/main/` | The Arduino sketch |
| `firmware/alarm_test/` | A small sketch that tests only the sound |
| `sim/` | The same screens in a Mac window. See [its README](sim/README.md) |
| `tools/` | Scripts that generate the sprites and fonts |
| `case/` | 3D models (`.3mf`) and sliced print files (`.gcode`) |
| `docs/` | Product notes, design system and flyer |
| `media/` | Original photos and video. Not in Git |
| `vendor/` | Waveshare's demo code for the screen board. Not in Git |

## Hardware

- Waveshare ESP32-S3-Touch-LCD-2 (320 × 240 ST7789 screen, CST816 touch)
- MAX98357 I2S amplifier: BCLK on GPIO 6, WS on GPIO 8, DIN on GPIO 4

## Firmware setup

The firmware needs LVGL 8.4, not 9. It also needs GFX Library for Arduino, and the touch driver in `firmware/main/libraries/`.

Copy the example settings, then fill in your Wi-Fi login and [OpenWeather](https://openweathermap.org/api) key:

```bash
cp firmware/main/secrets.example.h firmware/main/secrets.h
```

Git ignores `secrets.h`.
