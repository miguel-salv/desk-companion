# How the ideas are judged

Read `../BRIEF.md`, then `merged.json` (76 ideas, numbered `n`). Skim the v2 code named in the brief far enough to judge what the board can do. Don't read the other judges' files.

Score every idea from 1 to 10 on each of these. Use the whole range: about a third should land at 4 or below, and few should reach 9.

| Key | Question |
| --- | --- |
| `useful` | Would it do something for someone on an ordinary Tuesday? |
| `delight` | Would it make either of them smile, more than once? |
| `linked` | How well does it use two linked clocks? 1 if it doesn't at all |
| `original` | Is it our own? Low for something every phone or gadget has. Set `not_ours` to a reason if it leans on a commercial game, or on another company's characters, levels or music |
| `feasible` | Can this hardware really do it, and can one builder make a good version? Low if it rests on something unproven, such as knock sensing or a relay reachable from outside |
| `month` | Would two people still use it after a month? One clock is a gift for the owner's girlfriend, so this counts double |

Write `judge-N.json`: an array of `{"n": 1, "useful": 0, "delight": 0, "linked": 0, "original": 0, "feasible": 0, "month": 0, "not_ours": "", "why": "one honest sentence"}` with all 76 in it. Check that it parses and that every `n` from 1 to 76 is there once.
