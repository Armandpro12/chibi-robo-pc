# Hidden and unused content

What is still on the disc or in the program of *Chibi-Robo!* but is not shown in normal play, as far as we know. The
list grows as the decompilation goes on. It describes what we found; no file of the game is included here.

**How to read it**
- `[verified]`: read on both discs (US `GGTE01` and PAL `GGTP01`), or seen in the running game.
- `[hypothesis]`: likely, not proven yet.
- "No script leads there" means that no event script of the game contains a stage change to that number. The program
  itself can also change stage, so this alone does not prove that a stage is unreachable. One script (stage 13) changes
  to a stage held in a variable; it is not counted here.
- Stage numbers and object names follow [unplug](https://github.com/adierking/unplug) (MIT License, Copyright (c) 2022
  Derpky), which was also used to read the scripts and the stage files.

## Can be seen today

### The developers' debug scene (stage 0)
A large green floor with the characters lined up. Talking to one of them opens a menu of story points
`[verified: runs and screenshots, US and PAL]`. According to its script, each choice starts the matching stage; we tried
one. To open it in this port, see
[Starting in a chosen stage](building.md#starting-in-a-chosen-stage-testing) (`--stage debug`).

Two branches in the script of the foyer (stage 2) and one in the shared script lead to it `[verified]`. Whether a
player can ever trigger them is not known.

## On the disc, not reachable as far as we know

### Nine developer stages
After the 30 normal stages, the program has a second list of nine stages, numbered from 100: `shun`, `hori`, `ahk`,
`junko`, `sayoko`, `mory`, `ryosuke`, `takanabe` and `mariko` `[verified]`. They look like the private test rooms of
members of the team `[hypothesis]`.
- All nine still have their stage file and event script on both discs; `shun`, `hori` and `ahk` also have their own code
  module `[verified]`.
- They are not empty: `takanabe` places 157 objects, `shun` 144, `ahk` 110, `mory` 82; `ryosuke` only 2. `junko` has 17
  objects in the US version and 20 in PAL `[verified]`.
- No script of the normal stages leads there. The only script that leads to one of them is
  `takanabe`'s own, to itself `[verified]`.
- Not tried yet in this port: `tools/run.py --stage` accepts normal stages only.

### Spare normal stages

| Stage | What is in it | Scripts that lead there |
|---|---|---|
| 8 | A small test room with 5 objects; its boxes lead to stages 1, 2, 3, 4, 6, 7 and 9 | none |
| 12, 15, 20, 21 | One object and an empty script | none |
| 23 to 27 | One object and a few lines of script | none |
| 28 | Same object layout as the Chibi-House (stage 5) | stage 29 only |
| 29 | Same objects as the living room (stage 7), with a few different settings | stage 28 only |

All `[verified]`, US and PAL. Stages 28 and 29 lead to each other, and no other script leads to them.

### Test models
The folder `test/` of the game archive holds 30 models `[verified]`. Many are ordinary parts of the finished game that
kept their early file name. The following are placed only in the developer stage `ahk`: a lift, a rope, a ladder, a
wardrobe (as two objects) and two dust objects `[verified]`. In all, 24 kinds of objects are placed only in the
developer stages or in stage 8 `[verified]`.

### A second copy of the program
Both discs have a `/tmp` folder with `cbr.dol`, whose code and data are identical to the program that starts the game,
and `cbr.ddf`, a settings file of the tool that prepared the disc `[verified]`. The program is not a different or older
version.

## In the program, switched off

### The developers' settings file, `/qp.ini`
At start-up the game looks for `/qp.ini`. The file is on neither disc, so the normal settings apply `[verified]`. The
program still knows its 34 setting names, the same in both versions `[verified]`. What each one does is deduced from its
name, and none has been tried `[hypothesis]`:
- **Starting point**: `STAGE_NO`.
- **Drawing aids**: grid, world axes, lights, safe frame, collisions, camera collisions, object information, debug text,
  frame and memory meters, play time (`DRAW_...`).
- **Parts of the game to turn on or off**: logo, title, game over, time limit, day and night, the helicopter, blaster and
  radar items, debug controls, screenshots (`ENABLE_...`).

### A stage selection menu
A piece of the program looks like a stage picker: up and down change the stage by 1, left and right by 20, A starts it, B
closes it `[hypothesis: US code read, not seen running]`. How to open it is not known.

## To look into
- **277 of the 1,198 known objects** are placed in no stage and named in no script `[verified]`. This does not make them
  unused: the program creates many objects by itself (items, effects, costumes). Each one has to be checked.
- Functions that nothing in the program calls. The decompilation will list them. A function that our test runs never
  reach is not enough: it may belong to a part of the game we have not played. Batches 12 and 13 brought none: of their 155
  functions, 94 are called directly and the address of the other 61 is in the program's data `[verified]`, which does not
  prove that those 61 are ever used.
- Textures, sounds, music and texts that are never used: they need the extraction tool planned for the
  [mods stage](../ROADMAP.md).
- Starting the nine developer stages and trying the `/qp.ini` settings in this port.

Found something else? [Open an issue](https://github.com/Armandpro12/chibi-robo-pc/issues) with the version (US or PAL)
and how to see it. Please do not attach files from the game.
