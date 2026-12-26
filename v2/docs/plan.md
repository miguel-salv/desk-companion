# v2 plan

Written 2026-12-23. Steps 1 to 4b are built and run in the simulator. Nothing has run on a real board yet. Update this file as decisions are made and steps are finished.

## The idea

One Kirby desk clock that works fully on its own: time, weather, alarm, timer, games and moods. Losing Wi-Fi must never stop the time, the alarm or the timer.

**Changed on 2026-12-24:** v2 was going to be two clocks linked over Wi-Fi. The owner chose one, because the two people live together. The linked features are built and tested, but switched off by `TWO_CLOCKS` in `firmware/main/src/core/two_clocks.h`. Set it to 1 to bring them back.

## Ground rules

- **Never commit.** The owner makes every commit. Leave changes uncommitted and suggest a short message.
- **Leave `v1/` alone** unless asked. Copy what v2 needs into `v2/`.
- **Keys never go in Git.** `secrets.h` is ignored everywhere in the repo. The old v1 repo on GitHub (`kirby-companion`) has real keys in its history and must stay private.
- **Look up library docs** before writing code against ESP32, LVGL, MQTT or relay APIs. Don't rely on memory.

### Who makes what

| Part | Who |
| --- | --- |
| Firmware, simulator, circuit board | Claude, with the owner reviewing the board before ordering |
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

### 1. A solid clock (done 2026-12-23)

Run it with [`../sim/README.md`](../sim/README.md). The original brief is below. What was decided along the way:

- After 90 s without a touch, the clock rests at half brightness by day. From 9 PM to 7 AM it shows the dim night clock instead. The hours are in `firmware/main/src/core/display_mode.h`.
- Until the time is known, the clock shows dashes, never a made-up time. If the board's clock chip has a battery, the time comes from there first.
- Weather keeps showing when it can't be updated, with its age once it is over 45 minutes old.
- The alarm tune is new. v1's was dropped because it sounded like Nintendo music.
- Settings are saved on the device, never compiled in. They can also be typed over USB. See "Settings" in the simulator README.
- The board code in `firmware/main/src/device/` compiles but has never run. Sound on the board was added in step 4b, and has not run either.


- Build for the 480 × 320 screen chosen in step 0. Keep its size in one place, not scattered through the layouts.
- Set up `v2/firmware/` and `v2/sim/`. Keep logic (time, weather, messages, moods) in plain C++ with no Arduino or LVGL calls, so it can be unit tested on the Mac.
- Fix every problem in the table above.
- Replace the black idle screen with a dim night clock.
- Give the simulator controls for no Wi-Fi, late Wi-Fi, a failed time sync, stale weather and a fast-forwarded clock.

**Done when:** all four v1 apps work, tests cover each v1 problem, and the clock recovers by itself from every simulated failure.

### 2. The linked pair (built 2026-12-23, switched off 2026-12-24)

Not part of the one-clock version.

Run it with `./sim/pair.sh`. See [`../sim/README.md`](../sim/README.md). The original brief is below. What was decided along the way:

- **Reliability is in the clocks, not the relay.** Messages are numbered and saved before sending. They are kept until the other clock confirms it has saved them. The format is described at the top of `firmware/main/src/core/link.h`.
- **Encryption** is ChaCha20-Poly1305, from libsodium on the board and OpenSSL on the Mac. The key comes from a 28-character pairing code that one clock makes and the other is told. The relay can see when messages are sent and how big they are, but not what they say.
- **Each clock holds up to 20 messages each way.** After that it says so and refuses more, rather than dropping any.
- **Quiet hours** are the night clock's hours, 9 PM to 7 AM. Messages arrive silently and show in the morning. They can be opened early from the Friend page.
- **Notes and doodles** open by themselves when nobody is using the clock, and stay until closed. A hi or a visit shows as a banner.
- **Visits** last 10 minutes. If the other clock can't be reached, Kirby comes home by himself after 30 minutes.
- **If one clock's storage is wiped**, pair both again with a new code. Until then its messages show as waiting.


- Two simulator windows, each acting as one clock, talking through a relay running on the Mac.
- Features in this order: tap to say hi, short notes, doodles, visits, then the other person's local time and weather.
- Queue messages while a clock is offline. Never show one twice, and never lose one silently.
- Quiet hours: nothing lights up or makes a sound at night, but messages wait for morning.
- Encrypt messages end to end, so the relay can't read them. The two clocks share a key when they are paired.

**Done when:** messages survive either window being closed, the relay restarting, and duplicated or reordered delivery, with tests for each.

### 3. Phone setup (built 2026-12-23, waiting for the owner to try it)

Try it with `./sim/build/clock_sim --new`. See [`../sim/README.md`](../sim/README.md). The original brief is below. What was decided along the way:

- **The page** is `web/setup.html`. `tools/gen_page.py` packs it into the firmware, along with every time zone. Run that after changing it.
- **The clock's own Wi-Fi** gets a new name and password each time, shown only on its screen with a code to scan. The page can't be opened from the home Wi-Fi, and it never shows the saved Wi-Fi password or weather key.
- **It opens by itself** on a clock with no Wi-Fi set, and from the Settings room. On a clock that is already set up, it closes after 5 minutes without a phone.
- **One radio does both jobs**, so a phone can drop off while the clock joins the home Wi-Fi. The clock starts its network on the strongest network's channel to make that less likely, and its screen shows the result too.
- **Settings are saved even if the Wi-Fi can't be joined.** So a clock can be filled in and linked before it is given away, leaving only the Wi-Fi for its new owner.
- **Erase everything** is on the settings page. It forgets all settings, scores, messages and the link, then starts as new.


- On first start, the clock makes its own Wi-Fi network with a setup page: Wi-Fi login, city, time zone, weather key and pairing.
- Settings are saved on the device, with a way to reset them. No personal details are compiled in.

### 4. Moods and games (built 2026-12-23, waiting for the owner to look)

- Moods driven by time of day, weather, touch and being ignored. Start with v1's six Kirby sprites plus movement, timing, sound and brightness.
- A folder where the owner drops new PNG poses, and a script that converts them and shows them in the simulator.
- At least one new original game, including one the two clocks can play together.

Decisions made while building it:

- **Moods:** there are 11, listed in [`poses/README.md`](../poses/README.md). `core/mood.cpp` picks one and `ui/kirby.cpp` acts it out with the six v1 sprites. Lonely takes 4 daytime hours without a touch, and nights don't count.
- **Brightness:** waking the clock at night gives 30%, not 80%. An alarm still gets 80%. It also dims a little further when he is lonely.
- **Sound:** moods only make a sound when someone touches the clock.
- **New poses:** PNGs go in `poses/`, and `tools/gen_poses.py --show` converts and shows them.
- **New game:** Star Lines, above Star Catcher (swipe up). Take turns claiming spots, and three in a row scores. It is played against Kirby. (With two clocks, also against each other.) Kirby is tuned so that a careful player wins about 4 games in 10.
- **Taking turns, not racing:** a turn can wait hours for the other person, and nothing depends on both being there. Each message carries the whole game, so the two clocks always settle on the same board. "Nudge" reminds the other person, at most once a minute.
- **Screen updates:** until now, every small change would have sent the whole screen to the panel. Only the changed rows are sent now, which matters because a full screen takes about 31 ms.

### 4b. Voice notes (built 2026-12-23, switched off 2026-12-24)

Voice notes went to the other clock, so they are off too. The board sound code is still used for the alarm and the games.

The owner chose this for the microphone, over voice commands and Kirby reacting to noise. What was decided along the way:

- **To send one:** hold "Hold to talk" on the Friend page and talk for up to 10 seconds. Then listen back, delete or send it. It takes a real hold, so a swipe that starts on the button doesn't turn the microphone on.
- **When one arrives** it opens like any other note and plays once by itself in the daytime. At night it is silent, and opening it early only plays it when asked.
- **The clock only listens while the button is held**, with "LISTENING" and a red dot on the screen. All other sound stops meanwhile, so it can't record its own speaker.
- **Sound format:** 11,025 Hz packed as IMA ADPCM, about 55 KB for 10 seconds. It needs no library. Opus would be smaller but isn't in the board's toolkit.
- **Sending:** a note goes as up to 7 messages of 8,000 bytes, saved all together or not at all. Nothing shows on the other clock until every part has arrived. About 8 long ones can wait at once.
- **Board sound** is now written, in `firmware/main/src/device/board_audio.cpp`, for the speaker and the microphone. It has never run.

### 4c. One look for every screen (built 2026-12-24, waiting for the owner to look)

- **Sizes:** nearly everything you tap is at least 9 mm (`TAP` in `ui/widgets.h`), counting a margin around some buttons. Star Lines spots are 8 mm, because bigger ones don't fit beside Kirby.
- **Button colours:** pink does the main thing or is on, gold stops something, bronze is everything else, red only erases.
- **The corner hint** (arrow and pink text) says which way to swipe for the page above or below. A tap works too, but it is deliberately not drawn as a button.
- **Spacing:** 12 pixels from what you see to the left and right edges, and about the same at the top and bottom. 16 between buttons. The fonts leave a gap after each letter, so use `centred` and `to_right`, which allow for it.
- **A running timer** shows its time left on the clock and the night clock.
- **Softer changes** use the backlight, which costs no drawing. See `Brain::glide`.
- **Weather messages** are also looked up by name in `web/setup.html`. Change both, then run `tools/gen_page.py`.
- **Moods** rest in different sprites. Closed eyes have no smile, so lonely, cold and drowsy use them.

### 5. Try it on real hardware

- Run it on the board chosen in step 0 before designing a custom one. Measure frame rate, free memory and Wi-Fi reliability over at least a day. Watch memory: the firmware leaves about 268 KB of fast memory before Wi-Fi starts, since the screen's own memory moved to the PSRAM in step 3. Check that this didn't slow the screen.
- Try phone setup with an iPhone and an Android phone: does the page open by itself, does the phone stay joined, and is a wrong Wi-Fi password reported as one?
- Check the sound chip: does the speaker play, and is there a click when the amplifier switches on? Saving to flash briefly pauses the processor, so listen for gaps in the sound. The volumes are in `board_audio.cpp`.
- One board is enough.

### 6. Custom board (`v2/hardware/`)

- KiCad 10 is installed. Wanted: ESP32-S3 with PSRAM, a clock chip with battery backup, a light sensor, better audio, USB-C, and test points.
- Keep the screen and processor from step 0 unless step 5 found a problem.
- Check current parts, prices and stock before choosing any.
- Run the electrical and design rule checks. The owner reviews everything before ordering.

### 7. Case (`v2/case/`)

- Adapt the owner's existing case files to the new board, screen, speakers, light sensor and USB-C port. The front has to grow by about 22% to fit the 3.5-inch board. Sizes are in [`hardware.md`](hardware.md).

## Known problems

Found on 2026-12-24 while trying out new features. None of those features were kept. They are in Git, in `v2/lab` at commit `ee81377`.

None are open for the one-clock version.

Fixed on 2026-12-26. The first and last still need checking on the board:

- **Touch:** a failed touch reading no longer counts as letting go, unless the readings keep failing for 120 ms. Really letting go still counts at once. See `core/touch_filter.h`.
- **Weather:** it is asked for by position, because OpenWeatherMap calls asking by city name deprecated. The position is looked up once for each city, then saved. No real reply has been read yet, only ones written from their docs.
- **Rain and snow:** they now send about 620% of the screen a second, the same as a dry day. It was 908% for rain and 971% for snow, measured in the simulator.
- **Every screen** is now sent as separate bands of changed rows, not everything between the first and last. Check on the board that this doesn't tear. If it does, send first to last again in `main.ino`.

Fixed on 2026-12-24: alarm changes are saved at once (on and off) or 0.3 seconds after the wheels stop, and an old forecast shows its age after 3 hours.

**Not a bug:** after the time zone is moved back, an alarm that already rang can ring again that day. That is on purpose. If the zone was wrong and it rang an hour early, it still has to ring at the right time.

Only if the second clock comes back:

- A message type from newer firmware blocks the queue for good. Fixed in `v2/lab/_base` in that commit.
- The level bars don't move properly while recording. `voice_screen.cpp` reads the level twice, and reading resets it.
- Reported, not checked: a crash just after a message arrives can lose it.
- Fixed on 2026-12-26: the second of two status updates within a second was dropped for up to 10 minutes.

## Still to decide

- **Relay (only if the second clock comes back):** a hosted MQTT broker or a small serverless service. Compare current free tiers, how each handles offline messages, and what happens if it shuts down. Step 2 uses a small Python relay on the Mac, `relay/relay.py`. The clocks connect to it by number (such as `192.168.1.5:7707`) and without TLS. A hosted one needs both name lookup and TLS adding to `firmware/main/src/device/relay_socket.cpp`.
- **Framework:** stay on Arduino and LVGL 8.4 like v1, or move to ESP-IDF. Staying is the default, because the v1 screens and simulator carry over.
- **Typing notes (only if the second clock comes back):** step 2 has an on-screen keyboard and ready-made phrases. Decide after trying it on the real screen whether a phone page is needed too.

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
