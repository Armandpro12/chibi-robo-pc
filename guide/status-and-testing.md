# Status, known problems and testing

[Back to the README](../README.md)

- [What works today](#what-works-today)
- [Decompilation progress explained](#decompilation-progress-explained)
- [Known problems](#known-problems)
- [Help test it](#help-test-it)

## What works today

**Early beta (0.1.x).** It runs, and it has been compared automatically with Dolphin on the key scenes, but nobody has
played the whole game on it yet.

- Runs on Windows, in real time with music and sound effects, from boot through the title screen, a new game, the
  prologue up to and including the birthday party, the first save, and the first exit from the Chibi-House with the
  first module load and unload, on both versions. Scripted game sessions run without a crash: 50 game minutes from a
  late save (US) and 30 minutes from a new-game save started in the backyard (PAL).
- Native saves, like a PC game: a memory card is always inserted; save files (`.gci`, Dolphin-compatible) live in
  `%USERPROFILE%\Saved Games\Chibi Robo PC\Chibi Robo\`.
- Configurable keyboard and gamepads (`controls.ini`, see [settings-and-controls.md](settings-and-controls.md#controls)).
- Validated automatically by the project against native reference runs (images, audio, saves), for both the PAL
  and the US versions. The bench references and the regression tests live in a local `tests/` folder that is not
  published (it holds output of the game), so these checks cannot be rerun as is from this repository;
  `tools/ab.py record` records references from your own build.
- Compared with Dolphin on the key scenes, in both versions: images of the boot screens, title screen, menus,
  loading screen, birthday party, living room and backyard, and the sound of the title screen, party, living room and
  backyard (music loops checked). Known differences are listed in the ROADMAP
  ([Known differences with Dolphin](../ROADMAP.md#known-differences-with-dolphin)). Of the video cutscenes, the
  credits video and the basement video are compared so far; the others, including the second basement video, are not.
- Not yet verified: playing through the whole game (milestone 8 of the roadmap), the other video cutscenes,
  listening and playing by a human, and a clean Windows (milestone 11).
- Not tested on Windows 10, on other graphics hardware, or on a PC without a GPU (only simulated).

## Decompilation progress explained

The recompiled code is being rewritten as readable C++, function by function, for the US and PAL versions together.
This work is in the development version (branch `dev`), not yet in release 0.1.1.

<p align="center">
  <img src="images/decomp-progress.svg" width="760" alt="Decompilation progress: share of the functions rewritten, verified and identical to the original">
</p>

- **Rewritten**: the C++ function replaces the recompiled one in the development version.
- **Verified**: it was compared with the recompiled function on real calls of the game, in both versions, without any
  difference, and on enough cases.
- **Same machine code**: built with the original compiler, it gives exactly the original's instructions. Some of these
  are not running in the game yet. That compiler (CodeWarrior for GameCube) is proprietary: this project neither
  includes it nor links to it, and you do not need it to build or play the game.

<p align="center">
  <a href="https://armandpro12.github.io/chibi-robo-pc/guide/progress-map/"><img src="images/decomp-map.svg" width="760" alt="Map of the game code: one rectangle per function, colored by the state of its decompilation"></a>
</p>

The map shows every function of the game code as a rectangle, larger when the function is longer. "Identical" means the same
machine code in both versions. "Rewritten, not identical" also holds functions that are verified: they behave the same,
with different machine code. The map also counts C++ that is written but not running in the game yet, so it shows more
rewritten functions than the "Rewritten" bar above. The [interactive map](https://armandpro12.github.io/chibi-robo-pc/guide/progress-map/)
shows the name, source file, size and addresses of each function. It contains no code and no file of the game.

The bars count functions; the share of the code is written beside them. It is lower because the functions done first
are smaller than the average. The images are updated with each batch of functions. Batch by batch:
[ROADMAP.md](../ROADMAP.md).

## Known problems

- An intermittent crash at the start of 3D rendering ([#11](https://github.com/Armandpro12/chibi-robo-pc/issues/11)):
  a race in the graphics library was reduced, but the fix is not proven.
- Repeated crashes at the same instruction on one player's machine, cause unknown
  ([#28](https://github.com/Armandpro12/chibi-robo-pc/issues/28)).
- Only part of the game is compared with the original; most video cutscenes are not yet
  ([#34](https://github.com/Armandpro12/chibi-robo-pc/issues/34)).
- On first launch, about 37 seconds (US) or 72 seconds (PAL) into a new or loaded game, the game stops for a while to
  compile graphics pipelines: about 10 seconds on the test machine, much more on a heavily loaded PC; later
  launches reuse the compiled pipelines. The development version compiles them on several threads, which brings
  that stop down to about 2 seconds on the test machine
  ([#47](https://github.com/Armandpro12/chibi-robo-pc/issues/47)).
- The installer does not accept compressed images (`.rvz`, `.ciso`, ZIP...).

All open issues: [github.com/Armandpro12/chibi-robo-pc/issues](https://github.com/Armandpro12/chibi-robo-pc/issues).
If the game crashes or freezes, share only the `crash-*.txt` or `hang-*.txt` report, after reading it
([reporting-crashes.md](reporting-crashes.md)).

## Help test it

You do not need to be a developer. The most useful reports, in this order:

1. **Play, and tell us where it differs from the original** (or from Dolphin): wrong or missing graphics, sound that
   cuts or loops, a cutscene that does not play, a quest that gets stuck, a save that does not load. Say which
   version (US or PAL), where in the game, and what you expected.
2. **Try it on your machine.** Does it install and start on Windows 10, on a clean Windows, with AMD or Intel
   graphics, on a laptop, with a gamepad? "It works for me" is a useful report too.
3. **Listen.** Music, effects and the intro, compared with the original.
4. **Crashes and freezes.** Share only the `crash-*.txt` or `hang-*.txt` report, after reading it
   ([reporting-crashes.md](reporting-crashes.md)).

To report, [open an issue](https://github.com/Armandpro12/chibi-robo-pc/issues/new) with: the version (from the
installer's file name, or the release you downloaded), US or PAL, your Windows version, your graphics card and
driver, what you did and what happened. One problem per issue. A screenshot of a visual problem is welcome (crop it
to the problem); attach a save only if asked. **Never attach your disc image, files extracted from it, or memory
dumps.**
