<p align="center">
  <img src="guide/images/logo.png" width="96" height="96" alt="Project icon: a simple robot pictogram">
</p>

<h1 align="center">Chibi-Robo! PC</h1>

<p align="center">
  <img src="guide/images/decomp-progress.svg" width="760" alt="Decompilation progress: share of the functions rewritten, verified and identical to the original"><br>
  <a href="https://armandpro12.github.io/chibi-robo-pc/guide/progress-map/"><img src="guide/images/decomp-map.svg" width="760" alt="Map of the game code: one rectangle per function, colored by the state of its decompilation"></a><br>
  <a href="https://armandpro12.github.io/chibi-robo-pc/guide/progress-map/">Interactive map</a> ·
  <a href="guide/status-and-testing.md#decompilation-progress-explained">What these numbers mean</a>
</p>

<p align="center">
  <b>A native Windows port of <i>Chibi-Robo!</i> (GameCube), with no emulated hardware.</b><br>
  <a href="https://github.com/Armandpro12/chibi-robo-pc/releases/latest">Download</a> ·
  <a href="guide/installation.md">Install guide</a> ·
  <a href="ROADMAP.md">Roadmap</a> ·
  <a href="https://github.com/Armandpro12/chibi-robo-pc/issues">Issues</a>
</p>

- **Made by static recompilation**, and now being rewritten as readable C++ (in the development version, not yet in
  release 0.1.1).
- **US and PAL** versions, native saves, configurable keyboard and gamepads.
- **You provide your own disc image.** No disc image, disc file or asset (textures, sounds, models, levels) is in this
  repository or in the installer; the decompiled source may contain the program's own strings and constant tables.
- **Next**: finish the C++ version and port it to PS Vita and Android. That faithful version is then kept as it is;
  multiplayer, a technical remaster (unlimited frame rate, widescreen), mods, and remastered models and textures are
  built separately on top of it, then ported too.

> **Early beta (0.1.x).** The beginning of the game runs and was compared with Dolphin, but nobody has played the whole
> game on it yet. [What works, known problems and how to help](guide/status-and-testing.md)

## Install

You need 64-bit Windows (tested on Windows 11), a graphics driver with Direct3D 12 or Vulkan, 1.6 GB of free disk space
and your own US or PAL disc image (uncompressed `.iso` or `.gcm`).

1. Download the installer from the [latest release](https://github.com/Armandpro12/chibi-robo-pc/releases/latest).
2. Run it, then choose your disc image and an empty folder.
3. Start the game from the Start menu.

Checking the download, updating and uninstalling: [installation guide](guide/installation.md).

## Learn more

| Page | What is in it |
|---|---|
| [Status and testing](guide/status-and-testing.md) | What works, known problems, how to test and report |
| [Installation](guide/installation.md) | Installer, updating, uninstalling, saves |
| [Settings and controls](guide/settings-and-controls.md) | Setup menu, graphics, keyboard and gamepad |
| [Crash reports](guide/reporting-crashes.md) | What to share, and what not |
| [Building from source](guide/building.md) | Build, installer, test tools |
| [Technical notes](guide/technical.md) | How the port works |
| [Roadmap](ROADMAP.md) | Stages, milestones and decompilation batches |
| [Research](games/chibi-robo/RESEARCH.md) | What we learned about the game |
| [Hidden content](guide/hidden-content.md) | Unused stages, test rooms and developer settings |
| [Licenses and credits](guide/distribution-and-license.md) | Licenses, credits, distribution |

## License

The project's own code is **GPL-3.0** ([LICENSE](LICENSE)), with
[exceptions](guide/distribution-and-license.md#license). The recompiled and decompiled game code is derived from the
original game and is not licensed by this project. Built on
[DolRecomp](https://github.com/ExpansionPak/DolRecomp), [Aurora](https://github.com/encounter/aurora),
[Dolphin](https://github.com/dolphin-emu/dolphin) and
[other projects](guide/distribution-and-license.md#credits-and-third-party-software). Most of the code is written with
AI coding agents (Claude) under the direction of the project owner.

*Chibi-Robo!* is a trademark of its respective owners. This is an unofficial fan project, not affiliated with or
endorsed by Nintendo or skip Ltd. Playing requires a legally obtained copy of the game.
