# Desk Companion simulator

Runs the v2 clock in a window on the Mac. It uses the same screens and logic as the board. Only the Wi-Fi, time server and weather are pretend, so they can be broken on purpose.

## Build it

Needs `brew install cmake sdl2 openssl@3`. From the `v2` folder:

```bash
cmake -B sim/build -S sim && cmake --build sim/build -j6
```

## Open it

```bash
./sim/build/clock_sim
```

## Set up a new clock from a phone

```bash
./sim/build/clock_sim --new
```

This starts a clock that knows nothing, as if fresh out of the box. Press P to open its setup page in the Mac's browser. A Mac can't join a pretend clock's Wi-Fi, so that part has to wait for the real board.

To use the page on a real phone, add `--phone`, then scan the code on the clock with a phone that is on the same Wi-Fi as the Mac. macOS may ask to allow it. While that clock is in setup, anyone on that Wi-Fi can open the page, so use made-up details.

| Enter this | What should happen |
| --- | --- |
| Simulated Wi-Fi, password `password` | It connects |
| Simulated Wi-Fi, any other password | The page and the clock both say the password is wrong |
| Another network, any name | It can't be found |
| City `Nowhere` | The page says there is no weather for it |
| Weather key `wrong` | The page says the key was refused. Any other key works |

To set up or erase a clock that is already running, open Settings.

## Try Kirby's moods

Press M to step through all 11 moods, then back to how he really feels. The button shows the mood he is in. To reach them for real:

| Do this | Mood |
| --- | --- |
| Tap Kirby once | Happy |
| Tap him 5 times quickly | Puffed up |
| Press H about 5 times in the daytime | Lonely, then excited when you touch the clock |
| Press H until it is past 9 PM, then touch the clock | Sleepy |

The pretend weather changes every hour between clear, cloudy, rain and snow, so H also changes that. To use your own drawings, see [`../poses/README.md`](../poses/README.md).

## Use the clock

Drag with the mouse like a finger, or use the keyboard.

| Do this | To |
| --- | --- |
| Drag or press left / right | Change app |
| Drag or press up / down, or tap the top right corner | Open the alarm, forecast, timer or Star Lines, and come back |
| 1 to 5 | Jump to clock, weather, stopwatch, game, settings |
| Q or Esc | Quit |

## Break things

Click the buttons under the clock, or press the key shown on each.

| Key | What it does | What should happen |
| --- | --- | --- |
| W | Wi-Fi on or off | Time keeps going. It reconnects within about 75 s of Wi-Fi coming back |
| T | Time server working or down | Press T, then R. The clock shows dashes, then sets itself within 5 minutes of the server coming back |
| X | Weather service working or down | Old weather stays, and shows its age after 45 minutes. It updates within 5 minutes of coming back |
| H | Skip ahead an hour | For reaching night or morning quickly. Only this clock skips |
| F | Speed: ×1, ×60, ×600 | Hours pass in seconds, for testing alarms and old weather |
| B | Battery in the clock chip | With it, the time survives a power cut without Wi-Fi |
| N | Pretend nobody touched it for 90 s | It dims by day. From 9 PM to 7 AM it becomes the night clock |
| R | Power cut | The program restarts. The alarm, high score and settings are kept |
| M | Next mood | See above |
| P | Open the setup page, or start setup if it is closed | See above |
| L | Power cut, with Wi-Fi 30 s late | The clock works straight away and fills in the time later |

Those waits are clock time, so they pass faster at ×60. Changes are saved 1.5 s after the last tap.

The night clock is drawn brighter here than its real 4%, so it can be seen on a Mac.

Saved values are in `sim/build/saved.txt`. Delete it to start fresh.

## Tests

```bash
./sim/build/one_clock_tests
```

```bash
./sim/build/clock_tests
```

The first checks that the second clock is really switched off. The second has everything else, and runs with it switched on.

The tests named `v1_...` each cover a problem listed in [`../docs/plan.md`](../docs/plan.md). The ones in `tests/link_tests.cpp` cover the two clocks, and `tests/play_tests.cpp` covers moods and games. `tests/voice_tests.cpp` covers voice notes. This tries many more random mixes of lost messages, power cuts and relay restarts:

```bash
SEEDS=200 ./sim/build/clock_tests
```

```bash
python3 relay/test_relay.py
```

This checks the script that converts your poses:

```bash
python3 tests/test_poses.py
```

This checks that the screen is sent everything that changed, and that rain and snow stay cheap:

```bash
python3 tests/test_redraw.py
```

This treats the setup page's web server badly:

```bash
python3 tests/test_setup_page.py
```

## Screenshots without a window

`--script` runs commands and exits. For example:

```bash
./sim/build/clock_sim --script "wait 4000; go 1; shot /tmp/weather.ppm"
```

The commands are in `run_script` in [`main.cpp`](main.cpp).

## Compile for the board

Build the simulator first, because this uses the LVGL 8.4 it downloads. From `v2`:

```bash
arduino-cli compile --fqbn "esp32:esp32:esp32s3:FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi,CDCOnBoot=cdc" --library sim/build/_deps/lvgl-src firmware/main
```

This has compiled but has not run on a board. The board options are from the specs in [`../docs/hardware.md`](../docs/hardware.md), so check them on the first upload.

### Settings

Use the phone setup page, or type settings into the serial monitor at 115200 baud. Send `help` for the list. They are saved on the board and never go in Git.

## The old two-clock version

v2 is one clock now. The linked pair still works here, but it is switched off on the real clock by `TWO_CLOCKS` in `firmware/main/src/core/two_clocks.h`.

```bash
./sim/pair.sh
```

This opens clock a on the left and clock b on the right, already paired, with the relay running behind them. Clock b is set to another city. Closing both windows stops the relay.

| Try this | What should happen |
| --- | --- |
| Tap Kirby on one clock | "HI!" and a wave on the other |
| Friend page, Note or Doodle | It opens on the other clock once nobody has touched that one for 10 seconds |
| Friend page, hold "Hold to talk", then Send | It plays on the other clock once nobody has touched that one for 10 seconds |
| Friend page, Visit | Kirby hops off this screen and onto the other. He comes home after 10 minutes |
| Game page, swipe up, Vs them, then tap a spot | It is their turn on the other clock, with a banner |
| Close one window, then send to it from the other | It is delivered when you run `pair.sh` again |
| Press K on one clock | It can't reach the relay. Messages wait, then arrive after you press K again |
| Press H until it is past 9 PM, then send to that clock | Nothing shows or sounds until 7 AM, or until you open it from the Friend page |

To make the relay lose, repeat and shuffle messages, run this instead. Everything should still arrive once and in order, but some may take a minute or two.

```bash
./sim/pair.sh --trouble
```

Everything the two clocks save is in `sim/build/`: `saved-a.txt`, `saved-b.txt`, a folder of messages for each, `pair-code.txt` and `relay-mail.db`.

### The microphone

"Hold to talk" uses the Mac's microphone, and only while the button is held. The first time, macOS asks whether to allow it for the app you started the simulator from. If the clock says "NOTHING WAS HEARD", allow that app in System Settings, Privacy & Security, Microphone, then start it again. Use headphones if both clocks are on one Mac.

To use a recording instead, add `--voice FILE.wav` (22,050 Hz, 16-bit, one channel). This makes one:

```bash
say -o /tmp/hello.wav --data-format=LEI16@22050 "Good morning"
```

To link a real clock with a simulator, compile it with `TWO_CLOCKS` set to 1, run `python3 relay/relay.py --host 0.0.0.0` on the Mac, set `relay` on the clock to the Mac's address and port 7707, and pair them. Only do that on a home network.
