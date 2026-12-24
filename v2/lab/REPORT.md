# v2 lab report

**Later on 2026-12-24:** v2 became one clock, with the linked features switched off. For one clock, the prototypes worth adding are Tomorrow Card, Weather On Its Way and Say It Later. The rest of this report was written for two.

Twelve prototypes were built, out of 76 ideas. The tournament stopped after Round 2 at your request, so this report starts with my recommendations, and you pick.

## What I'd add

| Order | Prototype | Why |
| --- | --- | --- |
| 1 | **Goodnight Light** | A daily habit that takes one second. Small, and uses almost nothing. |
| 2 | **Morning Voice** | The highest-scoring idea, and the best reason to own a pair. |
| 3 | **Slow Catch** | The best game for two. No scores, no hurry, and a throw is a hello. |
| 4 | **It Came Back** | Slow to start, but the one that gets better every month. Needs the fix below first. |
| Then | **Tomorrow Card** | The most useful app. It changes the alarm itself, so add it alone and test it for a week. |

- **If you live in different cities**, put **Two Skies** in the first four, in place of It Came Back.
- **Skip for now:** Next Time (your phones do most of it), Meet in the Middle (good, but takes typing on a small keyboard) and Half a Chime Each (a sound every hour is a risk in a gift).
- **Take one part of Weather On Its Way either way:** its cheaper falling rain and snow.
- **Don't add all 12.** The clock page would get crowded, and several want the same spot.

These picks are mine, from the judges' idea scores, the finished builds and the builders' reports. No independent agent has judged or tried to break the prototypes.

## The 12 prototypes

Tests include every existing v2 test that still applies. I reran them all myself, and all passed. The builders also ran them with memory checks. Flash is the extra app space over the shared lab copy, compiled for the real board.

| Prototype | What it does | Tests | Flash | Weak points |
| --- | --- | --- | --- | --- |
| [Morning Voice](morning-voice/README.md) | A voice note left tonight plays right after they turn off their alarm. | 133 of 133 | +23 KB | Both clocks need the same version. An older one drops the note without a word. The sender is never told it was heard, on purpose. |
| [Goodnight Light](goodnight-light/README.md) | From 8 PM, pull a lantern on the moon. Your clock dims and a light hangs in their night sky until morning. | 130 of 130 | +8 KB | Little explains the lantern the first time. "1 WAITING" can stay up after a goodnight has expired. |
| [Say It Later](say-it-later/README.md) | Say something now, up to 10 seconds. Hear it back at a set time, or send it as a parcel that opens at its time. | 133 of 133 | +46 KB | The time picker is busy. 16 fixed phrases, no typing. |
| [Half a Chime Each](chime-halves/README.md) | The hourly chime has four notes, two chosen by each person. | 135 of 135 | +12 KB | On by default from 9 AM to 6 PM, weekends too. People can pick the opening notes of a known tune. |
| [Next Time](next-time/README.md) | Agree on the next call, visit or trip. Kirby stands a little closer to the star each day. | 130 of 130 | +50 KB | Does little a phone calendar can't, beyond the glance and the asking. One date of each kind. |
| [It Came Back](it-came-back/README.md) | Keep a message you love, and weeks later it returns on both clocks. | 137 of 137 | +30 KB | Nothing comes back for three weeks. Keeping a 10-second voice makes 10 saves in one go, and the screen and alarm wait for them. |
| [Slow Catch](slow-catch/README.md) | Hold a comet and flick it. Later it lands on their clock the way you threw it. | 123 of 123 | +21 KB | The hold-then-flick hint is on another screen. The comet can't be called back from a clock that is off. |
| [Two Skies](two-skies/README.md) | The sky follows the real sun. At rest it splits into your sky and theirs. | 127 of 127 | +25 KB | Says much less if you live in the same city. Uses about 300 KB of the slower memory. |
| [Meet in the Middle (Halfway on screen)](meet-middle/README.md) | You each hide a word, they open together, and you look for the word between them until you match. | 129 of 129 | +45 KB | Kirby is a weak partner, so it is really for two. A to Z only, 12 letters. |
| [The Odd Star](odd-star/README.md) | One star a day behaves strangely. Hold empty sky to hide one, with words, on the other clock. | 127 of 127 | +46 KB | Only its page in More explains hiding. A star is about 1.5 mm across. |
| [Weather On Its Way](weather-way/README.md) | Clouds drift toward Kirby hours before the rain, with the hours marked. | 126 of 126 | +21 KB | Three-hour steps, so a cloud beside him can mean now or in three hours. Never tried with a real forecast. |
| [Tomorrow Card](tomorrow-card/README.md) | One evening card sets tomorrow's alarm: usual, later, day off or your own time. | 133 of 133 | +24 KB | Rewrites part of the alarm, the one thing that must never fail. Sets the next morning only. |

## Screenshots

More are in each `shots/` folder.

| Morning Voice | Goodnight Light | Say It Later |
| --- | --- | --- |
| ![Morning Voice](morning-voice/shots/3-playing.png) | ![Goodnight Light](goodnight-light/shots/2-pulling.png) | ![Say It Later](say-it-later/shots/2-pick-a-time.png) |

| Half a Chime Each | Next Time | It Came Back |
| --- | --- | --- |
| ![Half a Chime Each](chime-halves/shots/5-on-the-hour.png) | ![Next Time](next-time/shots/5-on-the-path.png) | ![It Came Back](it-came-back/shots/3-back.png) |

| Slow Catch | Two Skies | Meet in the Middle |
| --- | --- | --- |
| ![Slow Catch](slow-catch/shots/4-arriving.png) | ![Two Skies](two-skies/shots/2-two-skies.png) | ![Meet in the Middle (Halfway on screen)](meet-middle/shots/4-you-met.png) |

| The Odd Star | Weather On Its Way | Tomorrow Card |
| --- | --- | --- |
| ![The Odd Star](odd-star/shots/1-odd-star.png) | ![Weather On Its Way](weather-way/shots/1-rain-coming.png) | ![Tomorrow Card](tomorrow-card/shots/2-the-card.png) |

## How to try them

From `v2/lab/`, with any folder name from the table:

```bash
tools/build.sh goodnight-light
```

```bash
tools/duo.sh goodnight-light
```

The first builds it. The second opens two linked clocks. For one clock, run `build/goodnight-light/clock_sim`. Press 6 for the new More room. The feature has a tile there.

| Prototype | Quickest way to see it |
| --- | --- |
| Morning Voice | Open the other clock's room, record, and tap **Morning**. Its README has a script that skips to the alarm. |
| Goodnight Light | Press H until evening, then pull the lantern. Allow a minute after skipping hours. |
| Say It Later | More, Say it later, hold **Hold to talk**, drag to a time, **Keep it**. |
| Half a Chime Each | Press 6, then Chime. Use F to speed up to the next hour. H skips it. |
| Next Time | More, Next time, pick a kind and a day, **Ask**. |
| It Came Back | Its README has a script that adds old memories and drops a star. |
| Slow Catch | Hold the comet until it follows the mouse, then flick. |
| Two Skies | Press N to leave it alone and H to skip an hour. |
| Meet in the Middle (Halfway on screen) | More, Halfway, and type a word in both windows. |
| The Odd Star | Look for it, or hold an empty patch of sky for a second. |
| Weather On Its Way | Run it alone and press H to watch the clouds move. |
| Tomorrow Card | Turn the alarm on, press H until 8 PM, and tap the card. |

## Does it fit the board?

- **App space:** the limit is 3,145,728 bytes. v2 uses 2,189,974 (69%), and the lab copy 2,200,726 (70%). The largest prototype is 2,251,710 (72%). My five picks together should be near 2,310,166 (73%). That is a sum, not a compile.
- **Fast memory:** each compile leaves about 262 KB or more of the 328 KB free before the program starts.
- **Screen memory:** v2 uses about 133 KB of the board's 192 KB in the simulator. Each pick adds 1 to 3 KB, and up to 10 KB while its own page is open.
- **Frame rate:** not measured, because it needs the board. The simulator counts how much of the screen is redrawn, where 100% is one full screen a second. By calculation the board can send about 3,200%. The clock page uses 600 to 1,000%, and none of the picks adds more than about 400%, for a few seconds.

## What wasn't tested

- **No outside testing.** Each builder tested its own work: lost messages, the other clock being offline, power cuts and late messages. Nobody else tried to break it.
- **Never together.** Every prototype is in its own copy of the firmware.
- **No long real runs.** Weeks were simulated by skipping time.
- **Nothing has run on hardware.** Compiling proves that it fits, not that it works.

**Only the board can tell:** how clear and loud a voice is from the 1 W speaker, whether a finger can flick, hold and drag as well as a mouse, the real frame rate, how long saves hold up the screen, whether the lantern shows at 4% brightness, and whether small stars are noticed from a chair.

## What went wrong

- **Usage limits** stopped the builders twice. No work was lost.
- **No phone feature** reached the top 12. Photo Through the Post came closest, at 14th.
- **My Sky Today** (11th) was passed over for Tomorrow Card (16th), because the top 12 had only two apps.
- **Three ideas were flagged** as too close to existing games or apps: Chime Rain, Comet Hop and Hand on the Glass. None was built.
- **`v2/.DS_Store`** changed during the work. It is Finder's own file and Git ignores it. Every other v2 file still matches its checksum from before the start.

## Problems found in v2 itself

| Problem | How sure | Fix |
| --- | --- | --- |
| The bars don't move properly while you record a voice note. `voice_screen.cpp` line 186 reads the level twice, and reading resets it | Seen in the code | Read it into a variable first. Done in `say-it-later` |
| A restart loses a running timer | Seen in the code | Done in `_base` |
| A message type from newer firmware blocks the queue for good | Seen in the code | Done in `_base`. **Do this before giving the clock away** |
| A crash just after a message arrives can lose it | A builder's report | Mark it done after it has been handled |
| Alarm changes wait 1.5 seconds before saving, so a power cut then loses them | Delay seen in the code | Save alarm changes at once |
| Moving the time zone back past an alarm that rang rings it again | A builder's report | Test it, then decide |
| Two status updates within a second: the second can be dropped for up to 10 minutes | A builder's report | Test it, then fix |
| The forecast page never says its data is old | A builder's report | Show its age, as `weather-way` does |
| A failed touch reading counts as letting go, which could cut drags short | A builder's report. Needs the board | Ignore gaps under about 120 ms |
| OpenWeatherMap calls looking up a city by name deprecated, though it works | From their docs, read by a builder | Store coordinates instead |

## Adding your picks to v2

1. **Commit your v2 work first**, so there is something to go back to. Everything there is still uncommitted.
2. **Fix the v2 problems** above that are marked as seen in the code. Run the tests.
3. **Add the shared part** from `_base`: `core/feature.*`, `core/all_features.cpp`, `ui/more.*`, `ui/page_more.cpp`, `ui/all_screens.cpp`, and its small edits to `brain`, `link`, `platform`, `timers`, `sound`, `esp_platform`, `kirby`, `sprites.cpp`, `pages.h` and `ui`. Leave out `core/example.*`. This gives you the More room, saving and crash protection. Run the tests and compile for the board.
4. **Put v2 on the real board** before adding features. Check the screen, touch, speaker, microphone and alarm. Several picks depend on them.
5. **Add one feature at a time**, in the order at the top. Copy its new files, add it to `all_features.cpp` and `all_screens.cpp`, and redo the edits its README lists. Bring its tests too.
6. **After each one:** run all tests, open two linked clocks, check that the alarm and timer still ring, compile, and use it for a few days.
7. **Update both clocks together.** An older one drops messages it doesn't know.

**Where the picks meet**

| Features | What to do |
| --- | --- |
| Goodnight Light, Slow Catch | Both take touches in `ui.cpp`. Offer them to the lantern first, then the comet |
| Slow Catch, The Odd Star | Both take touches on the clock page. The comet goes first |
| Goodnight Light, Weather On Its Way | The lantern and clouds share a patch of sky. Move one |
| Tomorrow Card, Morning Voice | Anything reading `alarm.hour` or `alarm.on` must use `alarm.next()` or `alarm.at(day)` |
| Tomorrow Card, any | Check that its `alarm.*` replaces v2's completely, and run every alarm test |
| Two Skies, Weather On Its Way, It Came Back, Morning Voice | All change `friend.*`. Merge by hand |
| It Came Back, Meet in the Middle | Both change `letters.*` |

**Before It Came Back goes in:** spread its 10 saves out, one per loop, so the alarm never waits for them.

**Poses to draw, all optional:** Kirby looking up and to the side (Slow Catch), calling through cupped hands (Say It Later), walking in two frames and cheering with both arms up (Next Time).

## Every idea, ranked

Scores are the average of three judges, out of 10. "Month" is whether two people would still use it after a month.

| Place | Idea | Kind | Score | Month | In short |
| --- | --- | --- | --- | --- | --- |
| 1 | **Morning Voice** | two-clock | 8.48 | 9.0 | A voice note left tonight plays on the other clock right after they turn off their morning alarm. |
| 2 | **Goodnight Moon and Lantern** | two-clock | 8.10 | 9.0 | One pull or tap at bedtime puts a small light in the other person's night sky until morning. |
| 3 | **Say It Later** | app | 7.48 | 7.7 | Record or write something now and choose when it is heard or opened: a reminder to yourself, or a parcel for the other clock that arrives early and opens on time, even at their next moonrise. |
| 4 | **Half a Chime Each** | sound | 7.33 | 7.3 | The hourly chime has four notes: two are yours, two are theirs, and either of you can change your half at any time. |
| 5 | **Next Time** | app | 7.29 | 7.7 | The next date that matters, for one or for both, with Kirby walking a little closer each day. Shared dates show in both time zones. |
| 6 | **It Came Back** | two-clock | 7.29 | 8.3 | Keep the messages you love, and weeks later one quietly turns up again on both clocks. |
| 7 | **Slow Catch** | two-clock game | 7.29 | 8.0 | The slowest game of catch in the world: flick a comet off your screen, and it lands on theirs a while later, thrown just the way you threw it. |
| 8 | **True Sky, Two Skies** | ambient | 6.95 | 7.3 | The painted sky follows the real sun, and the resting clock shows both people's skies over one landscape. |
| 9 | **Meet In The Middle** | two-clock game | 6.95 | 7.7 | You each think of a word in secret, then keep looking for the word that lies between them until you both write the same one. |
| 10 | **The Odd Star** | game | 6.90 | 7.0 | Once a day one star somewhere on the clock's ordinary screens behaves strangely, and you find it by chance or by looking. |
| 11 | My Sky Today | two-clock | 6.81 | 6.3 | Set the weather over your own little house to show how you are, without having to explain. |
| 12 | **Weather On Its Way** | ambient | 6.81 | 8.0 | Clouds creep in from the right hours before the rain does, so their position is the forecast. |
| 13 | Pocket Finds | mood | 6.76 | 7.0 | Kirby turns up with small found things, and carries them between the two shelves, where their travels are remembered. |
| 14 | Photo Through The Post | phone | 6.71 | 7.3 | Pick a photo on your phone and it turns up on the other desk as a glowing pixel picture in a gold frame. |
| 15 | Same Shooting Star | ambient | 6.62 | 6.7 | A few times each evening one shooting star crosses both clocks at the same second, and if you both catch it, you both find out. |
| 16 | **Tomorrow Card** | app | 6.57 | 8.7 | One card each evening sets up tomorrow's alarm with one tap, so the alarm always fits the day. |
| 17 | One Note a Day | sound | 6.48 | 6.0 | You write a tune together by taking turns, adding or moving just one note each time, and it can take weeks. |
| 18 | Fridge Door | two-clock | 6.43 | 6.3 | One shared list in your own handwriting. A finger writes it, one tap crosses it off. |
| 19 | Day Ribbon | ambient | 6.29 | 6.0 | A thin band along the bottom shows your whole day of light and dark, with theirs beneath it, so you can see at a glance when you are both up. |
| 20 | Rare Sightings | mood | 6.24 | 7.0 | A few things happen so seldom that seeing one is worth telling the other person about. |
| 21 | Campfire | two-clock | 6.19 | 5.7 | Light a small fire and sit quietly together while you each work, read or eat, with nothing to say. |
| 22 | Last Time | app | 6.05 | 6.3 | Tiles that answer 'when did I last do that?' for plants, sheets, filters and calling mum, with no due dates and no red. |
| 23 | Letter Paper | phone | 6.05 | 5.7 | Write a proper letter with your phone's keyboard, and it is read on the other clock a page at a time. |
| 24 | By Lantern Light | two-clock game | 6.05 | 6.0 | One big dark country, explored by both of you a few steps a day, from opposite ends, until you meet. |
| 25 | Hand on the Glass | two-clock | 6.00 | 5.7 | Rest your finger on your screen and a warm glow appears in the same place on theirs, waiting for a finger to meet it. |
| 26 | One Tree | ambient | 5.95 | 7.0 | One tree lives through the real year on both desks, and grows from what you send each other. It never wilts. |
| 27 | Talk Lamp | two-clock | 5.95 | 5.3 | Light a lamp to say you're free to talk for the next hour, and it glows on their clock until it burns down. |
| 28 | Habits That Rub Off | mood | 5.95 | 5.7 | The two of them start out different, and each visit brings one small habit home from the other desk. |
| 29 | Slow Sunrise | ambient | 5.90 | 8.0 | For 10 to 20 minutes before the alarm the screen warms like a sunrise and a few notes gather into the alarm tune. |
| 30 | Minute Maths | game | 5.90 | 5.7 | The time itself is the puzzle: when the digits on the clock can make a true sum, a star twinkles beside them until the minute ends. |
| 31 | The Long Drawing | two-clock | 5.86 | 5.3 | One endless picture you draw together, each new piece starting from the edge of the last one. |
| 32 | One Question | two-clock | 5.81 | 5.3 | Both clocks hold the same small question, and you see their answer once you've given yours. |
| 33 | Heads Down | app | 5.76 | 5.7 | One tap starts a focus session, and the sky quietly fills with a star for every minute you stay with it. |
| 34 | Same Dream | mood | 5.76 | 6.0 | At night he dreams, both clocks sometimes have the same dream, and in the morning you can see what it was. |
| 35 | Half The Clues | two-clock game | 5.76 | 4.7 | A small daily mystery where each clock has only half the clues, so it takes both of you to solve it. |
| 36 | Dinner Match | app | 5.62 | 4.7 | Both people flick through the same dinners, and the first one you both say yes to wins. |
| 37 | Secret Knock | two-clock | 5.52 | 4.7 | Tap or knock a rhythm and it is knocked out on their desk, exactly as you played it. |
| 38 | Word Stairs | game | 5.43 | 6.0 | Turn today's first word into the last by changing one letter at a time, with a real word on every step. |
| 39 | Favourite Spots | mood | 5.43 | 6.0 | Put him where you like him on the clock page, and over a couple of weeks he works out his own places and goes there by himself. |
| 40 | Where Did He Go | two-clock game | 5.43 | 4.7 | Hide Kirby somewhere in a dark little town, and the other person finds him by lantern light. |
| 41 | Sketch In The Dark | game | 5.38 | 6.0 | A daily picture-logic puzzle (a nonogram, a public-domain type) whose hidden picture can also be a doodle one of you drew. |
| 42 | Window Glass | ambient | 5.38 | 5.0 | The screen becomes a window: rain beads and runs down it, cold fogs it, and you can wipe or write in the fog with a finger. |
| 43 | Room Light | ambient | 5.38 | 8.7 | The clock goes by the light in the room, so it darkens seconds after the lamp goes off and is never a glare or a dim blur. |
| 44 | Sowing Stars | two-clock game | 5.38 | 5.7 | The ancient sowing game, played with a sky full of stars, where a whole turn is one tap. |
| 45 | Wake To Anything | phone | 5.33 | 5.7 | Choose any sound file on your phone, trim it to the best ten seconds, and make it your alarm or send it to theirs. |
| 46 | One Scene Each | two-clock game | 5.33 | 3.7 | A tiny puppet theatre where you act out one ten-second scene with Kirby, and the other person makes what happens next. |
| 47 | A Star a Night | app | 5.29 | 5.3 | Before bed, tap one colour for how the day was, and a year slowly becomes your own night sky. |
| 48 | Shoo | mood | 5.29 | 6.0 | Flick him off the screen when you need to work, and he learns how much company you want. |
| 49 | Stardust Clock | game | 5.24 | 6.0 | The current time is written in thousands of grains of glowing dust that you can smear, pile up and pour, and that slowly drift back into the time. |
| 50 | Night Light | ambient | 5.19 | 7.0 | Hold the dark clock and a warm amber light grows from under your finger, enough to find your glasses without waking anyone. |
| 51 | Free Hours | app | 5.14 | 4.3 | Paint the hours you're free tomorrow with a finger, and the hours you share light up gold. |
| 52 | Three Star Putt | game | 4.90 | 5.0 | One small golf-like hole in the sky each day, three goes, and today's real wind blows across it. |
| 53 | Ten-Minute Jar | app | 4.86 | 3.3 | A jar of small jobs you wrote yourself, and when you have ten minutes it hands you one. |
| 54 | Moon Patience | game | 4.76 | 6.3 | A quiet solitaire with small celestial cards, dealt so that it can always be won. |
| 55 | Fridge Week | app | 4.67 | 4.0 | The week on one screen as seven columns of picture stamps, like the calendar on a fridge door. |
| 56 | The Real Night Sky | ambient | 4.62 | 4.3 | Tonight's real moon, stars and planets, worked out on the clock, with what you can both see at once. |
| 57 | Missing Pieces | two-clock game | 4.62 | 3.7 | A jigsaw made from a photo or doodle one of you picked, with half of the pieces on each clock. |
| 58 | Cook Along | phone | 4.57 | 4.0 | Paste a recipe on your phone and the clock shows it one big step at a time, with a timer ready wherever the recipe names a time. |
| 59 | The Shoebox | phone | 4.57 | 4.3 | Take home everything you two have kept: every saved note, doodle and voice message, as one page you can keep on your phone for good. |
| 60 | Clock In Your Pocket | phone | 4.52 | 6.0 | Scan a code on the clock once, and from then on your phone can set its alarm and start its timers from the sofa or the kitchen. |
| 61 | Knows Your Mornings | mood | 4.48 | 5.0 | He learns when you usually sit down, and is up and waiting a few minutes before. |
| 62 | Loose Thread | game | 4.38 | 4.3 | Trace a whole constellation in one unbroken line, using every thread exactly once. |
| 63 | Clear The Sky | game | 4.38 | 4.7 | Puff away clouds without touching the storm ones, on a board that never needs a guess. |
| 64 | Runway | app | 4.29 | 3.7 | Tell the clock when you need to walk out of the door, and it shows what you should be doing right now. |
| 65 | Sing One Note | sound | 4.24 | 2.7 | Say 'la' into the clock once and your voice becomes an instrument with eight notes. |
| 66 | The Long Second | game | 4.19 | 3.0 | Hold your finger down, count in your head and let go at exactly the right moment. |
| 67 | Their Sky, Playing | sound | 4.19 | 3.0 | Tap their weather and the clock makes quiet music from the sky over their city, never the same twice. |
| 68 | Next Up | app | 4.14 | 5.7 | Your real calendar's next event, with the time left before it, always in view and never a list to scroll. |
| 69 | Wind Down | ambient | 4.14 | 4.7 | One tap at bedtime starts a 15-minute sunset with soft rain sounds that fades into the night clock by itself. |
| 70 | Knock on the Desk | app | 3.95 | 3.3 | Knock twice on the desk and the clock does the one thing you chose, and Kirby knocks back. |
| 71 | Chime Rain | game | 3.86 | 3.0 | Draw a few lines in the sky and falling drops bounce off them, each bounce ringing a note, until you have made a little music machine. |
| 72 | Breathing Cloud | ambient | 3.71 | 2.7 | Rest a finger on the cloud and it swells and sinks at a slow breathing pace, for one minute or for as long as you like. |
| 73 | Shh | game | 3.62 | 2.7 | Kirby is asleep, and you have one minute to flick away whatever is about to wake him. |
| 74 | Table For Two | phone | 3.33 | 2.7 | When you are finally in the same room, the clock becomes a card table and your two phones hold your secret hands. |
| 75 | Comet Hop | game | 3.29 | 3.0 | One-tap arcade: a comet circles a planet, and a tap lets it go in a straight line towards the next. |
| 76 | Hum | game | 3.05 | 2.0 | Hold a button and hum: your pitch lifts and lowers a ribbon of light through gaps in the clouds. |

Bold means it was built. The judges' reasons are in `ideas/ranking.json`.
