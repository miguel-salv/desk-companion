# Your job as a prototype builder

1. Read `../BRIEF.md`, `../HOWTO.md` and your entry in `../ideas/top12.json` (by `folder`), including its `also` ideas and what the judges said. Then read the code your feature touches in `../_base/`.
2. Decide the smallest version that would still be used after a month, and build that well. Drop anything that rests on hardware nobody has tried. You make the design decisions: don't stop to ask.
3. Copy `_base` to your folder, remove the example feature and its tests, and build yours with the `tag` you were given. Keep the feature-layer tests by moving them to your own feature.
4. **It will be merged with other features later.** Name your files after your feature (`core/slow_catch.cpp`, `ui/slow_catch_screen.cpp`, `tests/slow_catch_tests.cpp`), keep everything `static` or in your class, and keep changes to existing files few and small. `diff -r _base NAME` should be easy to read.
5. Everything is original: our own names, rules, words, tunes and pictures. Kirby appears only through the six existing sprites, unchanged. Other pictures are simple shapes drawn in code, such as stars, clouds, lanterns and hills, and don't copy anything from a Nintendo game.
6. Check facts about libraries in their current docs before using something new. Load the Context7 tools with ToolSearch if you need them.
7. Try to break it before you call it done. Look at your screenshots as a designer would: compare them with the clock, Star Lines and Friend pages, and fix what looks unfinished.
8. Meet every point under "Done means" in `HOWTO.md`.

Other agents are building at the same time, so work only in your own folder and `build/YOUR-FOLDER*`. If you have to stop early, leave notes in your README on what is left.

Reply in under 250 words: what works, tests passed, memory and redraw cost, what you changed in existing files, what can only be checked on hardware, and any bug you found in `_base` or v2 itself. Be honest about what is weak.
