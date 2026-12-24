# Lab brief

Shared by everyone working in `v2/lab/`. Read it first.

## What this is

Two Kirby desk clocks that talk to each other over Wi-Fi. One is a gift for the owner's girlfriend, the other sits on the owner's desk. We are running a tournament to find the best new features. **The question behind every decision: would two people still use this after a month?**

## Rules nobody may break

1. **Only add or change files under `v2/lab/`.** Everything else in the repo is the owner's uncommitted work. Don't edit, move, delete, stash, reset or reformat it. Don't write build output outside `v2/lab/` or the scratch folder.
2. **Never commit or push**, and never run a git command that changes anything. Reading (`git status`, `git diff`) is fine.
3. **Never order, buy or install anything.** Use what is on this Mac.
4. **Use the existing Kirby sprites unchanged:** idle, blink, wave, wave2, inhale, squash. Move them, time them and place them, but don't draw, edit, model, recolour or generate any Kirby art. If an idea needs a new pose, describe it in words under "Poses to draw" for the owner.
5. **No Nintendo levels, music, sound effects or other characters**, and nothing that imitates them. Games, tunes and other pictures are original. Don't copy another company's game either, including its name, look or levels. Classic public-domain games are fine if the look is our own.
6. **The time, the alarm and the timer always keep working**, even if a feature fails, storage is full, the Wi-Fi is off or the other clock is gone.
7. **Messages between the clocks stay encrypted**, by going through `Link`. Never print or log a pairing code, a key or anything from a `secrets.h`. Don't open those files.
8. **Look up current docs** for LVGL 8.4, ESP32 (Arduino core 3.3.8) and other library APIs before using something the existing code doesn't already use.
9. Stop only programs you started, by process id.

## What v2 already does

Don't propose or rebuild these.

- **Rooms, side by side, swipe left and right:** clock, weather, stopwatch, game, friend. Swipe up in each for: alarm, forecast, timer, Star Lines, settings.
- **Clock:** time, date, weather, Kirby floating about. Rests at half brightness after 90 s. From 9 PM to 7 AM it becomes a very dim night clock.
- **Alarm** (one, daily), **countdown timer**, **stopwatch**.
- **Games:** Star Catcher (drag Kirby to catch falling stars, alone) and Star Lines (claim spots in the sky, three in a row scores, against Kirby or between the clocks, a turn can take a week).
- **Between the clocks:** tap Kirby to say hi, short typed notes with ready-made phrases, doodles, voice notes up to 10 s, Kirby visiting the other clock for 10 minutes, their local time and weather, "here now / seen 3 hr ago".
- **Moods (11):** calm, sunny, windy, wet, cold, drowsy, sleepy, lonely, happy, excited, puffed. From the time, weather, touch and being ignored.
- **Phone:** the clock makes its own Wi-Fi network with a web page for setup.
- **Quiet hours:** messages arrive silently at night and show in the morning.

## The hardware (Waveshare ESP32-S3-Touch-LCD-3.5)

Nothing has run on a real board yet, so anything that can only be checked there must be called that.

| Part | What it can do |
| --- | --- |
| Processor | ESP32-S3, two cores, 240 MHz. 8 MB PSRAM (slow), about 268 KB of fast memory free before Wi-Fi starts, 16 MB flash. The app slot is 3.1 MB for now |
| Screen | 480 x 320, 16-bit colour, 220 cd/m2. A full redraw takes about 31 ms (32 frames a second at best). Changing fewer rows is faster, since only changed rows are sent |
| Touch | One finger (two at most), capacitive. Good for tapping, dragging and doodling |
| Sound | One small 1 W speaker, one microphone. Both work in the code. It makes simple sine notes, or plays 11 kHz voice |
| Motion sensor | QMI8658, on the board but unused so far. The clock sits on a desk in a plastic case. It can feel a knock, a lift or a tilt |
| Light sensor | BH1750, on the buying list, unused so far |
| Also there | microSD slot, clock chip with battery backup, two buttons that will be hard to reach inside the case |
| Not there | Vibration, extra LEDs, main battery (it stays plugged in), camera, Bluetooth audio |
| Link | Messages of up to 8,000 bytes, delivered once and in order through a relay, after seconds or after days. Up to 20 wait each way. A "status" slot is replaced instead of queued. There is no hosted relay yet, and it isn't a live video or audio call |
| Internet | OpenWeatherMap and internet time. Another service means a new key, a privacy question and one more thing that can break |

## How it should feel

- **Look:** a dark night sky with stars and clouds, gold and cream pixel lettering, pink accents, square 2-pixel gold borders. Read `v1/docs/design.md`, and look at the screens in the simulator.
- **Wording:** short, plain, warm, in capitals for labels because the pixel font reads best that way. Honest about failures ("2 WAITING", not a spinner).
- **Kind:** nobody is made to feel guilty. No streaks that break, no scores for who replied fastest, no tracking of one person by the other beyond what they chose to send.
- **Quiet at night:** nothing lights up or makes a sound from 9 PM to 7 AM unless its owner asked for it on that clock.
- **Useful alone:** a feature should still make sense when the other clock is off for a week.
