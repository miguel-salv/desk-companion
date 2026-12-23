# v2 plan

Written 2026-12-23. Nothing in v2 is built yet. Update this file as decisions are made and steps are finished.

## The idea

Two Kirby desk clocks that talk to each other over Wi-Fi, one on each person's desk. v1 was a gift for the owner's girlfriend, so the second clock would be for her. Tap one and the other reacts. Send a note or a doodle and it appears on the other desk. Kirby can walk off one screen and onto the other.

Each clock must also work fully on its own. Losing Wi-Fi, the relay or the other clock must never stop the time, the alarm or the timer.

## Ground rules

- **Never commit.** The owner makes every commit. Leave changes uncommitted and suggest a short message.
- **Leave `v1/` alone** unless asked. Copy what v2 needs into `v2/`.
- **Keys never go in Git.** `secrets.h` is ignored everywhere in the repo. The old v1 repo on GitHub (`kirby-companion`) has real keys in its history and must stay private.
- **Look up library docs** before writing code against ESP32, LVGL, MQTT or relay APIs. Don't rely on memory.

### Who makes what

| Part | Who |
| --- | --- |
| Firmware, simulator, relay, circuit board | Claude, with the owner reviewing the board before ordering |
| Kirby sprites | Carried over unchanged from v1 |
| New Kirby poses or animations | The owner draws them. Claude builds the import script and the code that plays them |
| Case | The owner keeps the Kirby shape. Claude can adapt the existing files to new parts |
| Games and sounds | Claude makes original ones, with no Nintendo characters, levels or music |
| Buying, soldering, printing, testing on hardware | The owner |

Claude won't draw, model or animate new Kirby art. That was agreed on 2026-12-23.

## What v1 gets wrong

Found by reading v1's code. Fix all of these in step 1.

| Problem | Where |
| --- | --- |
| Weather stops updating after the first success. It shows power-up weather forever | `_wth_poll_cb` in `v1/firmware/main/apps/app_weather.h` returns once data is valid, and `weather_handle_refresh` is empty |
| A failed forecast is never retried | Same function |
| If Wi-Fi or time sync fails at power-up, the clock starts at 12:00 on 20 April 2026 and stays wrong until a restart | `time_service_init` in `v1/firmware/main/services/time_service.h` only tries once |
| Startup blocks for up to 20 s waiting for Wi-Fi | `setup()` in `v1/firmware/main/main.ino` |
| The screen goes fully black after 90 s, so it is no use as a night clock | `enter_idle_mode()` in `main.ino` |
| Wi-Fi switches off when idle, so a linked clock could not receive anything | Same function |
| Wi-Fi login, city and time zone are compiled in | `secrets.h` and `main.ino` |
| The weather key is sent over plain HTTP | `v1/firmware/main/services/weather_service.h` connects on port 80 |

## Build order

Do step 0 before any code, because the screen decides every layout. Do steps 1 to 4 in the simulator. Stop after each step so the owner can look at it.

### 0. Pick the main hardware (done 2026-12-23)

The owner picked the Waveshare ESP32-S3-Touch-LCD-3.5, a 480 × 320 screen board. See [`hardware.md`](hardware.md) for pins, cost, case sizes and what to test first. The original brief is below.

Compare two or three complete setups, with current prices and stock from the sellers' own pages, and recommend one. The owner picks. Prices are for two clocks. The budget is under $150 in total for both clocks, set by the owner on 2026-12-23. Say what that includes, such as shipping, spare parts and the custom board from step 6, and what it leaves out.

- **Screen:** size, resolution, touch type, viewing angle, and how dim it goes at night. Compare it with v1's 2-inch 320 × 240 panel for reading across a desk, doodling and typing notes.
- **Processor board:** the ESP32-S3 is the default. Check that it can drive the chosen screen smoothly, with enough PSRAM and flash. Prefer a ready-made board that includes the screen, so steps 1 to 5 don't wait for a custom one.
- **Sound:** speakers and amplifier, and whether to include a microphone.
- **Extras:** light sensor, motion sensor, vibration, LEDs, battery. Include one only if a planned feature uses it.
- **Fit:** outside dimensions and screen opening, checked against the owner's v1 case files.
- **Carry-over cost:** v1's sprites and backgrounds were made for 320 × 240. Say what each screen would do to them.

Small parts for the custom board, such as the clock chip and connectors, wait until step 6. Don't order anything. The owner does that.

**Done when:** the owner has picked a setup, and its screen size, pins, cost and links are written in `v2/docs/hardware.md`.

### 1. A solid clock

- Build for the 480 × 320 screen chosen in step 0. Keep its size in one place, not scattered through the layouts.
- Set up `v2/firmware/` and `v2/sim/`. Keep logic (time, weather, messages, moods) in plain C++ with no Arduino or LVGL calls, so it can be unit tested on the Mac.
- Fix every problem in the table above.
- Replace the black idle screen with a dim night clock.
- Give the simulator controls for no Wi-Fi, late Wi-Fi, a failed time sync, stale weather and a fast-forwarded clock.

**Done when:** all four v1 apps work, tests cover each v1 problem, and the clock recovers by itself from every simulated failure.

### 2. The linked pair

- Two simulator windows, each acting as one clock, talking through a relay running on the Mac.
- Features in this order: tap to say hi, short notes, doodles, visits, then the other person's local time and weather.
- Queue messages while a clock is offline. Never show one twice, and never lose one silently.
- Quiet hours: nothing lights up or makes a sound at night, but messages wait for morning.
- Encrypt messages end to end, so the relay can't read them. The two clocks share a key when they are paired.

**Done when:** messages survive either window being closed, the relay restarting, and duplicated or reordered delivery, with tests for each.

### 3. Phone setup

- On first start, the clock makes its own Wi-Fi network with a setup page: Wi-Fi login, city, time zone, weather key and pairing.
- Settings are saved on the device, with a way to reset them. No personal details are compiled in.

### 4. Moods and games

- Moods driven by time of day, weather, touch and being ignored. Start with v1's six Kirby sprites plus movement, timing, sound and brightness.
- A folder where the owner drops new PNG poses, and a script that converts them and shows them in the simulator.
- At least one new original game, including one the two clocks can play together.

### 5. Try it on real hardware

- Run it on the board chosen in step 0 before designing a custom one. Measure frame rate, free memory and Wi-Fi reliability over at least a day.
- The pair needs two boards. One board and one simulator window is enough to start.

### 6. Custom board (`v2/hardware/`)

- KiCad 10 is installed. Wanted: ESP32-S3 with PSRAM, a clock chip with battery backup, a light sensor, better audio, USB-C, and test points.
- Keep the screen and processor from step 0 unless step 5 found a problem.
- Check current parts, prices and stock before choosing any.
- Run the electrical and design rule checks. The owner reviews everything before ordering.

### 7. Case (`v2/case/`)

- Adapt the owner's existing case files to the new board, screen, speakers, light sensor and USB-C port. The front has to grow by about 22% to fit the 3.5-inch board. Sizes are in [`hardware.md`](hardware.md).

## Still to decide

- **Relay:** a hosted MQTT broker or a small serverless service. Compare current free tiers, how each handles offline messages, and what happens if it shuts down. Step 2 can start with a local relay.
- **Framework:** stay on Arduino and LVGL 8.4 like v1, or move to ESP-IDF. Staying is the default, because the v1 screens and simulator carry over.
- **Typing notes:** on the 3.5-inch screen, from a phone page, or preset phrases plus doodles.

## v1 facts worth knowing

**Hardware:** Waveshare ESP32-S3-Touch-LCD-2, 320 × 240 landscape, MAX98357 amplifier.

| Signal | GPIO |
| --- | --- |
| Screen SCLK, MOSI, MISO, DC, CS | 39, 38, 40, 42, 45 |
| Backlight | 1 |
| Touch SDA, SCL (CST816) | 48, 47 |
| Audio BCLK, WS, DOUT | 6, 8, 4 |
| SD card CS | 41 |
| Battery voltage | 5 |

The last two come from Waveshare's demo code in `v1/vendor/`. v1 doesn't use them. The board also has a QMI8658 motion sensor that v1 doesn't use.

**Limits:** the firmware uses 2.66 MB of a 3.1 MB app slot (84%), mostly the background image in `phos_sky.h`. New art will need a bigger partition, compression or the SD card.

**Sprites:** idle, blink, wave, wave2, inhale and squash, in `v1/firmware/main/ui/kirby_sprite.h`. `kirby_actor.h` plays them.

**Design notes:** `v1/docs/design.md` and `v1/docs/product.md`.

### Build v1's simulator

From `v1/`:

```bash
cmake -B sim/build -S sim && cmake --build sim/build --target kirby_sim -j8
```

```bash
./sim/build/kirby_sim
```

Save a screenshot and exit, with no window:

```bash
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy KIRBY_SIM_SHOT=/tmp/shot.ppm KIRBY_SIM_SHOT_EXIT=1 ./sim/build/kirby_sim
```

`KIRBY_SIM_PAGE`, `KIRBY_SIM_SWIPE`, `KIRBY_SIM_CLICK` and `KIRBY_SIM_PRESS` drive it to other screens. See `v1/sim/main.cpp`.

### Compile v1's firmware

Build the simulator first, because this uses the LVGL 8.4 copy it downloads. The LVGL installed in the Arduino libraries folder is 9.6, which v1 can't use. From `v1/`:

```bash
arduino-cli compile --fqbn "esp32:esp32:esp32s3:FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi" --library sim/build/_deps/lvgl-src --library firmware/main/libraries/bsp_cst816 firmware/main
```

This compiled on 2026-12-23 with ESP32 core 3.3.8. The board options are a working guess, not the owner's recorded settings, so check them before uploading.
