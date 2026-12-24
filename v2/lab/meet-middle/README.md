# Halfway

A slow word game for two. You each hide a word. When both are in, they open together, and each of you looks for a word that lies between the two. Round after round the words lean closer, until you both write the same one. Tag: `middle`.

The basic idea, saying words until two people say the same one, is an old party game. The name, look, words, sounds and flow here are our own.

![Between](shots/1-between.png) ![You met](shots/4-you-met.png)

## Try it

From `v2/lab/`: `tools/build.sh meet-middle`, then `tools/duo.sh meet-middle` for two linked windows. MORE, then HALFWAY. `build/meet-middle/clock_sim` alone plays with Kirby.

In scripts: `feat middle lock WORD`, `they WORD` (pretends the other clock sent it), `klock WORD` (with Kirby), `rest`, `count`, `ideas`, `met` (fills the album with seven). None of them prints a word that is still hidden.

## How it behaves

- **Secret until both are in.** The other word shows as a closed note. No screen, idea, refusal, script or relay gives it away, and the clock page only says A WORD IS IN or OPEN IT. A hidden word can't be changed. Someone reading a clock's storage over USB could still find it.
- **Same word?** Capitals, spaces, plurals (BERRY, BERRIES, FOOT, FEET) and British or American spelling don't matter, and the screen says which it was. One slip apart, such as SANDWHICH, is asked, not decided: NEARLY! IS IT ONE WORD? One IT IS! from either person is enough. PEACH and BEACH are asked too, so that is for the two of you.
- **No repeats** of a word already open in this game, or the quickest way to meet would be to copy.
- **Ideas** offers three words from Kirby's list. Both clocks offer the same three, so two people who are stuck can meet there.
- **The meeting:** both words are spelled out together, slide into each other while two voices close in on one note, and burst into one big word. Then the way you came is drawn as stars. It plays once on each clock, and starts again if the alarm or a power cut interrupts.
- **Sky:** the latest 24 meetings, and 12 with Kirby. The star pattern comes from the words, and the other clock shows its mirror image. No scores, counts or times.
- **Rest** puts a game down for both. NOBODY LOSES.
- **With Kirby:** he picks from 254 everyday words, saved before you type, and never sees yours. If he doesn't know a word, the screen says so.

| Hide a word | Both are in | Where you met | One meeting |
| --- | --- | --- | --- |
| ![](shots/2-hiding-a-word.png) | ![](shots/3-both-are-in.png) | ![](shots/5-where-you-met.png) | ![](shots/6-one-meeting.png) |

## Why both clocks always agree

Every message holds the whole game and how the last one ended. Each clock only adds to its own words, and joins the two copies by the same rules.

| At the same moment | Result |
| --- | --- |
| Both start a new game | Those are the two words of round one |
| One rests it, the other hides a word | It rests. If that word turns out to match, you met |
| One says IT IS!, the other hides a word | You met |
| The game changes while you type | Nothing is sent, the draft is kept, and the screen says so |

A clock that is behind is told again after 20 seconds, and an unanswered word is repeated once a day, so a round can take a week.

## Changes to existing files

| File | Change |
| --- | --- |
| `ui/page_clock.cpp` | The include, one call to create, two lines for the corner words |
| `ui/letters.h`, `.cpp` | The note keyboard's look moved into `letter_keys()`, so this screen can use it |
| `core/all_features.cpp`, `ui/all_screens.cpp` | Lists this feature instead of the example |
| `tests/check.h`, `tests.cpp`, `feature_tests.cpp` | Lists the new tests. Those that used the example are in `meet_middle_tests.cpp` |

New: `core/meet_middle.*` (rules), `core/word_match.*` (matching, Kirby's words), `ui/meet_middle_screen.*`.

## Cost

| | |
| --- | --- |
| Sent | One message a word, usually under 150 bytes. The longest game (60 rounds) is about 1.6 KB |
| Saved | `f-middle-game` (at most about 3 KB, if two very long games follow each other), `f-middle-solo`, and `f-middle-sky` (usually under 3 KB). Written once or twice a word |
| Screen memory | 3 to 8 KB while open, all back after 50 openings |
| Redraw | Table and typing 0 to 61%, opening and meeting up to 585%. The clock page is unchanged at 589% in calm weather |

## Only the real board can tell

- Typing with a real finger: letter keys are about 44 x 40 pixels, the same as for notes.
- Frame rate of the burst, which draws the big word again 20 times a second, and how the two voices sound on the small speaker.
- It has not been compiled for the board yet.

## Poses to draw

None needed. Nice to have: Kirby with both hands behind his back, hiding a note, and Kirby clapping.

## Known problems

- No word can be longer than 12 letters, and only A to Z.
- Kirby is a much weaker partner than a person. Picking only from IDEAS, a game with him took 4.3 rounds on average and 12 at most. With freely typed words it will take longer, and nobody has measured it.
- NEWS, LENS and a few odd plurals are handled by hand, so some rare plural will be missed. IT IS! only helps if it is one slip away.
- Nobody is told who chose to rest a game or to say IT IS!.
- While a message is on its way, the clock page shows that instead of OPEN IT for a few seconds.
- Pairing afresh clears the shared meetings, as it does everything shared.
- If the other clock doesn't have this feature, its word never comes. Kirby still plays.
