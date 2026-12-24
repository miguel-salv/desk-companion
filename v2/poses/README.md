# Your own Kirby poses

Drop PNG drawings here, named after a mood. Then, from the `v2` folder:

```bash
python3 tools/gen_poses.py --show
```

This converts them, rebuilds the simulator and opens it with Kirby in the first mood you drew. Press **M** there to step through all the moods.

To go back to the original sprite for a mood, delete its PNG and run the command again.

## Names

| File | When he feels this way |
| --- | --- |
| `calm.png` | An ordinary, cloudy day |
| `sunny.png` | Clear weather |
| `windy.png` | Windy weather |
| `wet.png` | Rain |
| `cold.png` | Snow |
| `drowsy.png` | 7 to 8 AM and 8 to 9 PM |
| `sleepy.png` | 9 PM to 7 AM, when someone wakes the screen |
| `lonely.png` | Nobody has touched the clock for 4 daytime hours |
| `happy.png` | Just petted, just got a hi or a note, or just won a game |
| `excited.png` | Someone came back after he was lonely |
| `puffed.png` | Poked 5 times in 3 seconds |

You don't need them all. Any mood without a drawing keeps the original sprites and still moves in its own way.

**To animate one**, number the pictures: `happy-1.png`, `happy-2.png` and so on, up to 8. They play in order and repeat, a quarter of a second each. To change the speed, put the milliseconds in the first name: `happy-1@120ms.png`.

## Drawing them

- **Size:** 64 × 64 pixels, like the originals. They are shown at double size. A clean enlargement, such as 512 × 512, is shrunk back for you.
- **More detail:** 128 × 128 is shown exactly as drawn, but takes four times the space.
- **Background:** transparent.
- **Position:** he should stand on the same spot as in the original sprites, or he will jump when his mood changes. His feet end 4 pixels above the bottom edge (of 64), and he is centred.
- **Movement:** floating, hopping, swaying and shivering are added by the clock, so draw him level.
- **Waving:** he still waves with the original sprites.

A 64 × 64 picture adds 12 KB to the app, and there is room for about 60.
