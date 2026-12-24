# v2 hardware

Chosen by the owner on 2026-12-23: the **Waveshare ESP32-S3-Touch-LCD-3.5**. Nothing has been ordered or tested yet.

It costs the same as the 2.8-inch board that was also considered. The owner chose the bigger screen for notes and doodles, and accepts a bigger case.

## What to buy

Prices are from the sellers' own pages on 2026-12-23.

| Part | Price |
| --- | --- |
| [ESP32-S3-Touch-LCD-3.5](https://www.waveshare.com/esp32-s3-touch-lcd-3.5.htm?sku=30733), SKU 30733, without case | $25.99 |
| [BH1750 light sensor](https://www.adafruit.com/product/4681), Adafruit 4681, optional: nothing uses it yet | $4.50 |
| **Total** | **$30.49** |

- **One clock:** v2 was planned as two until 2026-12-24. The budget then was under $150 for both.
- **Not included:** shipping, import duty, spares, cables, filament, clock backup batteries and the custom board from step 6.
- **Also needed**, not priced yet:
  - M2 screws: six 8 mm, four 6 mm and four 5 mm.
  - A STEMMA QT to female header cable for the light sensor.
  - A speaker extension lead, or a speaker with a longer lead. The supplied one looks about 25 mm long in Waveshare's photo, too short to reach the side wall. Measure it first.
- **Stock:** both could be ordered. Waveshare doesn't show a quantity.
- **Get the right version:** SKU 30733 lists a 6 Ω 1 W speaker in the box. The -C version (SKU 30934) adds a case and camera, and doesn't list a separate speaker.
- **Run the checks** at the end of this page as soon as the board arrives.

## The board

| | |
| --- | --- |
| Processor | ESP32-S3R8, 240 MHz, 8 MB PSRAM, 16 MB flash |
| Screen | 3.5-inch IPS LCD, 480 × 320 in landscape, ST7796 driver over SPI |
| Brightness | 220 cd/m², dimmed with PWM. No minimum is published |
| Touch | Capacitive, FT6336 |
| Sound | ES8311 audio chip, NS4150B amplifier, speaker connector, one microphone |
| Also on board | PCF85063 clock chip, QMI8658 motion sensor, AXP2101 power chip, microSD slot, USB-C |

- **Microphone:** not used by the one-clock version. It records through the ES8311 on GPIO 14, and it will also hear Kirby's own speaker, so handle that in the firmware.
- **Left out:** vibration, LEDs and a main battery. No planned feature needs them.
- **Clock chip:** it needs a small rechargeable battery on the `RTC_BKP` connector to keep time while unplugged.

## Pins

These come from the Rev 2.0 schematic and match Waveshare's example code. **They are all different from v1's.**

| Signal | GPIO |
| --- | --- |
| Screen SCLK, MOSI, MISO, DC | 5, 1, 2, 3 |
| Screen CS | Not connected to the processor |
| Backlight | 6 |
| I2C SDA, SCL (shared by touch and every chip below) | 8, 7 |
| Audio MCLK, BCLK, LRCK | 12, 13, 15 |
| Audio out to speaker, in from microphone | 16, 14 |
| microSD CLK, CMD, D0 | 11, 10, 9 |
| I/O expander interrupt | 4 |
| BOOT button | 0 |
| USB D−, D+ | 19, 20 |
| Serial TX, RX | 43, 44 |

Some signals go through a TCA9554 I/O expander at I2C address `0x20`:

| Expander pin | Signal |
| --- | --- |
| 0 | Camera power-down (unused) |
| 1 | Screen and touch reset |
| 2 | Touch interrupt |
| 3 | microSD card detect, or motion sensor interrupt |
| 4 | Clock chip interrupt |
| 5 | Power chip interrupt |
| 6 | PWR button, high when pressed |
| 7 | Speaker amplifier on/off, high for on |

**Free on the 32-pin header**, as long as no camera is fitted: 17, 18, 21, 38, 39, 40, 41, 42, 45, 46, 47 and 48. GPIO 45 and 46 also affect how the chip starts up, so use them last.

**Light sensor:** connect it to 3V3, GND, SDA (8) and SCL (7) on the same header.

## Firmware notes

- **Reset the screen through the expander** before starting the display. A normal reset pin won't work.
- **Rotate the picture and touch by 180°.** The case holds the board upside down, with BOOT and RESET facing the floor and USB-C on the left as you face the clock.
- **Set the audio chip up over I2C.** v1's MAX98357 needed no setup, so v1's audio code won't work as it is. Turn the amplifier on with expander pin 7.
- **Set the screen's SPI speed to 80 MHz.** Waveshare's own firmware uses 80 MHz. The Arduino graphics library defaults to 40 MHz, which would halve the frame rate.
- **Low-brightness flicker:** Waveshare fixes this by forcing the power chip's DCDC1 output into PWM mode. The night clock will need the same fix.
- **Library versions:** Waveshare's examples use LVGL 8.4.0 and GFX Library for Arduino 1.5.5. The Mac has GFX 1.6.9 installed, which hasn't been tried with this board.

### Frame rate

At 80 MHz, a full-screen redraw can't go faster than about 32 frames per second. This is calculated, not measured. v1 has half the pixels but runs at the library's default 40 MHz, so it has the same limit. Small movements only redraw part of the screen and can be faster.

If full-screen slides look rough, use a quick cut or have Kirby wipe the screen.

## What happens to v1's art

| | v1 | v2 |
| --- | --- | --- |
| Pixels | 320 × 240 | 480 × 320 |
| Picture size | about 41 × 31 mm | 73.4 × 49.0 mm |
| Kirby sprite (64 px) at original size | about 8 mm | about 10 mm |

- **Sprites:** unchanged. Show them at 1× or 2×. Stretching by 1.5× makes pixel art uneven.
- **Backgrounds:** `v1/tools/gen_sprites.py` draws the sky, so a copy in `v2/` can draw a wider one. At four rooms by two rows it grows from 1.2 MB to about 2.5 MB.
- **App size:** v1's 3.1 MB app slot is too small for that. The 16 MB flash has room for a bigger one.
- **Layouts:** every screen needs rearranging, because the shape changes from 4:3 to 3:2.

## Case

| | Size |
| --- | --- |
| Glass | 92.4 × 61.0 mm, corner radius 6 mm |
| Visible picture | 73.4 × 49.0 mm, centred in the glass |
| Depth, glass to standoffs | 11.5 mm |
| Mounting holes | M2, 72.0 × 48.5 mm apart |
| v1 case, front | 80 × 90 mm outside, 76 × 86 mm inside |
| v1 screen opening | about 41 × 31 mm |

- **It doesn't fit v1's case.** Scaling the front up by about 22%, to roughly 98 × 110 mm, keeps Kirby's proportions and leaves 2 mm walls.
- **USB-C is on the short side**, so in landscape it points at the case's side wall. Plan for the plug, or power the board through the header's 5V pin.
- **Speaker:** the supplied one is smaller than v1's two, so the side holes need to change.

## Check on the first board

1. Swipe between two full screens. Is it smooth enough?
2. Dim the screen in a dark room. Is it dim enough, with no flicker?
3. Play the alarm at full volume. Is a 1 W speaker loud enough?
4. Play both games and set the alarm. Is touch accurate enough?

## Sources

- [Product page](https://www.waveshare.com/esp32-s3-touch-lcd-3.5.htm?sku=30733)
- [Waveshare documentation](https://docs.waveshare.com/ESP32-S3-Touch-LCD-3.5)
- [Rev 2.0 schematic](https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-3.5/ESP32-S3-Touch-LCD-3.5_Rev2.0.pdf)
- [Example code](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-3.5/tree/c7dc9f7877ae7533a2a2d71d1ad37fb1d87d01e6), at the version checked
