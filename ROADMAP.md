# Roadmap

Where the project stands, what has been done and what remains. Updated at every milestone.

**Last update: 2026-12-29.**

Legend: ✅ done · 🟡 in progress or partly done · ⬜ not started

## The plan at a glance

The project moves through eight stages, **strictly one after the other**. A stage starts only once the previous
one has been validated.

| # | Stage | Goal | State |
|---|---|---|---|
| 1 | Faithful native port | The original game running natively on PC, with no emulated hardware | 🟡 in progress |
| 2 | Full decompilation (D1–D5) | The whole game rewritten as readable C++; first release of the C++ version | 🟡 in progress |
| 3 | PS Vita port | A faithful port of the decompiled game ([tracking issue](https://github.com/Armandpro12/chibi-robo-pc/issues/43)) | ⬜ |
| 4 | Android port | A faithful port of the decompiled game, with touch controls and gamepad support | ⬜ |
| 5 | Multiplayer | Several players: over a virtual private network (Tailscale first, other clients as widely as possible), over the Internet without one, on a local network, or on the same screen | ⬜ |
| 6 | Technical remaster | Unlimited frame rate, widescreen (16:9 and beyond), resolution, PC-style controls and saves, separate audio volumes | ⬜ |
| 7 | Modding platform (M1–M8) | Every game file replaceable; levels, C++ plugins and Lua scripts | ⬜ |
| 8 | Models and textures remaster | Remastered 3D models and textures, optional HD pack, built on the modding platform | ⬜ |

The stages are numbered in the order they are done (project owner's decision, 2026-12-29: the ports come first). Some GitHub issues and milestones still carry older numbers; the rows above are the reference.

**The fully decompiled game is kept intact.** Once stage 2 is finished, that version is preserved for good: afterwards it only receives fidelity fixes and what the faithful ports need. Multiplayer, the remaster and mods (stages 5 to 8) are planned in a second repository, started from a full copy of this one after the ports, where the game code can be changed. Bugs of the original game are fixed here and merged there. The result is then ported to PS Vita and Android as far as each platform allows.

From stage 5 onwards, every stage must keep multiplayer working (automated two-instance test).

**Release policy.** The player installer of milestone 11 (decision of the project owner, 2026-10-19) is
published as a GitHub release (the first one, 0.1.0, before the clean-Windows test): it contains the
recompiled executable and its libraries but no game data, asks for the player's own disc image, and compiles
nothing on the player's machine. The first release (0.1.0) and the second (0.1.1) are published on GitHub. The fully decompiled C++ version (stage 2,
milestone D3) will later replace the recompiled executable in that installer. The game can also be built locally
(see [Building from source](guide/building.md)).

## Stage 1 — Faithful native port, with no emulated hardware 🟡

The PowerPC code is statically recompiled to C with [DolRecomp](https://github.com/ExpansionPak/DolRecomp).
Instead of simulating the console's hardware (registers, interrupts, a cycle-driven scheduler), every SDK function
that touches the hardware is replaced, identified by signature, with a native implementation. Both the PAL
(GGTP01) and the US (GGTE01) versions are validated at every step.

| # | Milestone | State | Notes |
|---|---|---|---|
| 1 | Environment | ✅ | `tools/doctor.py` checks every tool. Existing projects surveyed. |
| 2 | Loading | ✅ | DOL and the 16 REL modules extracted, loaded into DolRecomp and Ghidra. |
| 3 | Recompilation | ✅ | Whole game recompiled to C, builds without errors. |
| 4 | Minimal runtime | ✅ | Window, main loop, keyboard and gamepads. |
| 5 | Rendering | ✅ | PAL: the five boot screens, from the 50/60 Hz prompt to the title screen, match Dolphin captures above the documented SSIM threshold. US: the health and safety warning was compared first; the logos, title screen, file menus, loading screen, party, living room and backyard were compared later (milestone 9). |
| 6 | Audio | 🟡 | Music and effects work. On the title screen, the party and the living room (PAL and US) the music has the same content as in Dolphin at a constant offset (matched block by block, many blocks identical to the sample) and it loops with the same period; the differences that remain are listed under "Known differences with Dolphin". The credits video has the same duration and the same sound in 99.8 to 99.9 % of the 5 ms blocks. Still to do: the second basement video cutscene (not reached yet) and a listening test. |
| 7 | Saves | ✅ | Native PC saves: card always inserted, crash-safe writes (temporary file, then rename). |
| 8 | Playable game | 🟡 | Scripted play sessions of up to 50 minutes from late saves run without a crash; the prologue (new game through the birthday party), the first save, and the first load and unload of a REL module (`stage07.rel`, Chibi-House to living room and back) are replayed with scripted inputs on both US and PAL, three identical replays per version; open issues from player reports are listed under "Known issues". |
| 9 | Comparison with Dolphin | 🟡 | Images of the key scenes (boot screens, title, menus, loading, party, living room, backyard) compared with Dolphin in PAL and US: above the SSIM threshold except for the cases explained under "Known differences with Dolphin". The credits video is compared (PAL: SSIM 0.937 to 0.95 because Dolphin dumps it at another height); the basement video is compared in US and PAL (see the video entries below); the second basement video is not compared yet. |
| 10 | No emulated hardware | ✅ | See below. |
| 11 | Player installer | 🟡 | Inno Setup installer (`tools/installer/`): the player picks their own disc image, checked by SHA-1 against `game.toml` and refused with a clear message otherwise; per-user install without administrator rights, progress bar, shortcut, uninstall that keeps saves and settings, reinstall to update; free disk space checked first; a failed or cancelled reinstall puts the previous installation back (disc image files, executable and DLLs, so a failed switch to the other region is expected to keep a consistent installation), and a failed first install leaves nothing behind; all of this was tested with simulated failures only (not with a real cancel, a locked file or a power loss). Installed and run to the title screen on US and PAL from a developer machine with no development tools in `PATH`. `dxcompiler.dll` and `dxil.dll` are not needed (Direct3D 12 compiles shaders with FXC, identical captures on the development machine); a PC without `d3dcompiler_47.dll` is untested; without a usable GPU, the game falls back to Microsoft's software renderer (WARP, slow), checked only by hiding the GPU with a test switch. The setup menu lets the player choose the graphics backend (Auto, Direct3D 12 or Vulkan; same picture up to tiny rounding differences). A damaged installation (missing or unreadable disc image or manifest, missing game files, or a disc image or game files of the other version) gives a clear message box and exit code 1 instead of a black window; automated runs get the message on stderr only. The dialog was only tested on a hidden desktop (not with a real double-click), and non-Windows builds have never been compiled (stderr only). A run interrupted by a power loss or a crash is repaired by the next run (a progress file tells it whether the interrupted run had completed; tested by simulating the files such an interruption leaves). The final installer (31.5 MB) is built from the release-candidate executables (PGO, clean build of the current `main`) and passed the automated installer checks on US and PAL (installs, refusals, simulated failures, reinstalls, uninstall). The first release (0.1.0) was published before the clean-Windows test and the human installation test, which are still pending. Installer 0.1.1 (second release): the game has its own original icon (executable, game window and taskbar, shortcuts, installer and uninstaller), and the uninstaller deletes the saves and settings only if the player ticks a box (unticked by default) and confirms; checked automatically (icon read back from the executable and from the running game's window; the uninstall dialog driven on a hidden desktop), not yet looked at by a person. |

### Milestone 10 — no emulated hardware ✅

| Step | Subsystems replaced natively | State |
|---|---|---|
| 10a | Disc (DVD), gamepads (PAD/SI → SDL, configurable), audio RAM (AR/ARQ), video and frame pacing (VI), cache operations | ✅ |
| — | Saves (CARD → files), done right after 10a as milestone 7 | ✅ |
| 10b | OS threads and priority scheduling, alarms and time, interrupts, boot without the apploader or exception vectors | ✅ |
| 10c | Drawing: GX command stream → Aurora; vertex writes to the write-gather pipe are only accepted inside a draw | ✅ |
| 10d | Audio: DSP and AI native, AX voice processing ported from Dolphin | ✅ |
| — | Performance: inline RAM fast paths, optional local PGO | ✅ |

Result, checked automatically for both versions:
- the executable no longer contains the hardware layer, the cycle scheduler or the PowerPC interpreter;
- a counter of accesses to hardware addresses (`0xCC00xxxx`) stays at zero, except vertex writes during draws;
- against the last build that still emulated the hardware: the 3D intro is identical to the pixel; on the boot
  sequence, 4 of the 5 checkpoints are identical and the title screen appears one frame later (the native memory
  card is mounted during boot). The audio is the same signal,
  but in the two boot scenarios it now starts one video field earlier (20 ms in PAL, 16.7 ms in US), because the
  game no longer runs the disc's apploader;
- from step 10c on, every step has produced the same images, audio and saves as the step before, byte for byte,
  except for that one-field audio start, which appeared when the last alignment with the emulated build was
  removed (2026-10-13), and for a rare one-pixel difference of the US version near a loading screen, which came
  from the rendering race below (fixed). The save scenarios were recorded again at step 10b, because save dates now come
  from the console clock.
- the last two alignments with the emulated build were removed on 2026-10-19: the audio events are plain native
  timers in time base ticks, and interrupts due at the same moment are delivered in the order of the SDK priority
  table, like the console. Images, audio and saves of the five bench scenarios stayed the same, byte for byte, in
  both versions.
- what is left of the cycle clock: guest time still advances with the executed cycles in normal play (default
  pacing `GCRT_PACING=throttle`, paced on real time) as on the bench (`--clock cycles`). It is not hardware (no
  register, interrupt or dated event); it goes away with the virtual CPU at D3. Since stage 2 the decompiled functions
  add their original's guest cost to that counter, which extends this coupling until D3 (see "Guest time of decompiled
  functions" below). To remove at D3 with the cycle clock: the `guest_cost_256ths` field of a registration,
  `games/chibi-robo/decomp/guest_cost.tsv`, `charge_guest_cost` and the guest cost state of the gateway, the `cost`
  command of `tools/decomp_oracle.py` and the build check that refuses an enabled function without a cost, and the
  save/restore of `downcount` around nested guest calls if nothing else needs it.

Performance in the heaviest scene measured so far (the birthday party), as frame time:

| | Without PGO | With PGO | Budget |
|---|---|---|---|
| PAL (50 Hz) | 27.8 ms | 22.4 ms | 40 ms |
| US (60 Hz) | 27.9 ms | 21.9 ms | 33.3 ms |

### Remaining work before stage 1 is complete

1. **Close milestone 6.** Compare the intro audio with a Dolphin capture, measure the US version, and get a
   listening test.
2. **Rendering race: fixed.** Aurora's command thread used to read game memory (vertex arrays, textures,
   palettes) when it processed a command, not when the game issued it, so the same commands could give different
   frames (backyard flicker, issue 2). The GX bridge now hands that thread copies taken at issue time, and the
   batched wake-ups are back on (party scene: about 5 to 6 % less host time, about 20 % less CPU time). Checked
   against Dolphin on the backyard (US and PAL): the new frames match it, while the old ones sometimes lost a house-wall
   shadow that Dolphin always shows. The same race explains the intermittent one-pixel difference of the US
   `overwrite-save` scenario (issue 10): that pixel shows a palette-textured plant behind the wall through a
   one-pixel gap, and late reads probably gave it other colors. Since the fix, 30 to 32 runs with three output-path
   lengths gave the same frames byte for byte; the native references, recorded before the fix, hold a different
   color for that pixel (the bench does not compare these neighbouring frames).
3. **Milestone 8**: input scenarios that play through the first level, real REL loading paths.
4. **Milestone 9**: key-scene comparison with Dolphin.
5. **Milestone 11**: the player installer (clean-Windows test, review, then GitHub release).
6. Phase review, then validation by the project owner.

### Optional tooling (outside the milestones)

- **Reverse engineering with REA** (`tools/rea.py`, `tools/dol2elf.py`): REA over Ghidra on the main executable and
  the REL modules of both versions, from the command line or as an MCP server, in a container with no network that runs as a non-root
  user. One `decompile-all` exports the pseudo-C of a batch or of the whole executable in a single import. Not needed
  to build or play; see [Technical notes](guide/technical.md#optional-reverse-engineering-with-rea).

## Stage 2 — Full decompilation 🟡

Rewrite every function of the game (DOL and 16 REL modules) as readable C++ with meaningful names, verified
against the recompiled build by an automated oracle. The decompiled code may contain data that belongs to the
program itself (strings, constant tables, initializers), today only to check it with the original compiler; it never
contains assets (models, textures, sounds, levels) or a file of the disc. The game still reads all of these data from
the player's files.

| # | Milestone | State | Notes |
|---|---|---|---|
| D1 | Tooling | ✅ | Validated 2026-10-28. Mixed executable (decompiled and recompiled functions side by side), oracle, progress tracking; 12 leaf functions replace their recompiled versions and are verified in US and PAL. Follow-ups below. |
| D2 | Batches | 🟡 | Started 2026-10-28. Decompile batch by batch (by unit or REL), each one checked by the oracle in US and PAL. First batch (sysdolphin leaf functions): 23 without game globals, then 27 that read or write them (per-version globals table); floating-point unit off handled by the gateway; oracle for functions that call others. Second batch (`tev.c`, merged 2026-12-13): 10 functions, including the first ones that call guest code in production. Third batch (`lobj.c`, lights, merged 2026-12-14), the first one planned unit by unit for the matching (one original unit per batch, 25 to 45 functions, one compiler option set per zone of the executable, fixed by probes before the unit is compiled): 30 of its 35 functions give the original machine code in US and PAL; of the 29 new ones, 14 replace their recompiled versions (2 verified, `HSD_LObjSetup` and `HSD_Index2LightID`; the 12 others not yet: branches no scenario reaches, or too few distinct cases) and 15 stay disabled (7 because no scenario calls them, 8 because a callback they call is not proved yet). `HSD_SetupChannelAll`, left over from P1, is now verified. Two gateway fixes found by the oracle: a decompiled function now claims the floating-point unit before it touches a floating-point register, as the original's lazy-FPU exception does (a write with the unit off, reached from an interrupt, in US), and the oracle's call hook charges the cost group of a call instruction that heads it. Calls through class tables and through stored function pointers are now proved; the progress tool counts twins apart and refuses readability faults (`goto`, opaque blocks, raw guest offsets, automatic names). Matching pilot P2 (merged 2026-12-13): `cfile.cpp`, a unit with C++ classes and virtual functions, written once for both compilers (real classes for the original compiler; for clang, guest views that call through the game's own virtual tables in guest memory, so no table is copied); 14 of its 15 functions give the original machine code in US and PAL, the 15th (`CFile::ReadAsync`) differs only in register choice; the compiler lays out the unit's tables in another order than the original, so 21 of its 54 data objects match by content at another place. 3 of the 15 replace their recompiled versions: `CFile::ReadCheck` was verified (no difference on about 4 million comparisons in US and PAL; disabled again in the fourth batch and enabled again by the fiber milestone, see below), the 2 others are not yet (too few distinct cases, or a branch no scenario reaches); 10 stay disabled because a guest function they call can wait for another thread, directly, through a virtual call or through a function pointer, and 2 (`CFileA::Alloc`, `CFileA::Free`) because no scenario calls them. The build now refuses any decompiled function whose calls reach an indirect call it cannot resolve; a virtual call is resolved to that slot in the virtual tables of the declared class and of every class derived from it. Matching pilot P1 (merged 2026-12-13): `tev.c` rewritten as one source that the console's original compiler (local check only, never in CI) and clang both compile; 21 of its 22 functions give the original machine code in US and PAL, checked instruction by instruction with every relocation compared by target address plus addend (what the linker writes), and the unit's own data compared with the game's executable; the 22nd, `HSD_SetupChannel`, does not match yet and stays a functional rewrite. The 15 verified ones keep their oracle checks, and four more replace their recompiled versions: two are verified, two are not yet (`hsd_setup_tev_stage`, whose `flags == 0` path no scenario reaches, and `hsd_render_init_alloc_data`, called once per run). Fourth batch (`mobj.c`, materials, merged 2026-12-14): all 31 functions written once for both compilers, 28 of them give the original machine code in US and PAL; no difference from the originals in the oracle so far. Only 4 new ones replace their recompiled versions for now (`MObjSetupTev` added once a per-thread census showed it runs only on the main thread; no difference on about 3.3 million comparisons in US and 3.5 million in PAL): the oracle found that the game also allocates materials on a lower-priority loader thread, which the main thread can preempt in the middle of the call; decompiled code cannot yet yield in the middle of a call into recompiled code, so the functions that make such calls stayed disabled until threads got their own host stacks (fiber milestone, below). A per-thread census showed that `CFile::ReadCheck` also runs on that loader thread, so it is disabled again for the same reason. Fiber milestone (merged 2026-12-14): guest threads now get their own host stacks when they need one. The game runs on a fiber; when a thread switch falls due while decompiled code is calling recompiled code, the outgoing thread keeps its host stack (its fiber) and the switch is made where the original makes it; the thread resumes there when it is selected again. In a test build with `HSD_MObjAlloc` enabled, the loader thread is preempted once in the middle of `hsdNew` in the US `new-game` run (not in PAL, where no switch falls in such a call), and the run goes on to the end; in both versions images, audio, saves and the cycle count are identical to the reference, and two runs give the same trace. The nine functions held back by this (eight of `mobj.c` and `CFile::ReadCheck`) are enabled again. In the oracle, the original that serves as reference may now be preempted in the middle of a compared call too; such a call is compared like any other and counted apart (one in US, under `HSD_MObjAlloc`; none in PAL). Over the five reference scenarios, the oracle finds no difference from the originals and the game never stops on a thread switch, in US and PAL; images, audio, saves and cycle counts are unchanged. Seven of the nine are verified in US and PAL; `HSD_MObjAlloc` (one block no scenario reaches) and `MObjInfoInit` (no scenario calls it) replace their recompiled versions but are not verified yet. The build still refuses decompiled functions whose calls can make a thread wait (for a message, or asleep); lifting that needs its own test and is left for a later batch. Fifth batch (`aobj.c`, animation objects, and `dobj.c`, display objects, merged 2026-12-15): the 35 functions of the two units are written once for both compilers, and 34 of them give the original machine code in US and PAL (all 19 of `aobj.c`, 15 of the 16 of `dobj.c`; `DObjInfoInit` differs in how it refers to the unit's class data). The original units save registers through the runtime's save and restore helpers, never with one multiple-store instruction: the sources now tell the original compiler so with a pragma (in `mobj.c` too, which gains one more matching function), rather than changing the option set of the zone. 19 of the new functions replace their recompiled versions, with no difference from the originals in the oracle, in US and PAL; 10 are verified (`HSD_AObjReqAnim`, `HSD_AObjSetRate`, `HSD_AObjSetRewindFrame`, `HSD_AObjSetEndFrame`, `HSD_AObjFree`, `HSD_DObjRemoveAnimAllByFlags`, `HSD_DObjReqAnimAllByFlags`, `HSD_DObjRemoveAll`, `HSD_DObjResolveRefsAll`, `DObjRelease`), the 9 others not yet (blocks no scenario reaches, too few distinct cases, or never called); 14 stay disabled, most of them because a call they make is not proved yet. The call through the end-of-animation callback list is proved never to run (nothing in the program ever writes the list head). `HSD_ForeachAnim` stays recompiled: it takes a variable argument list, which the gateway cannot pass yet. Images, audio, saves and cycle counts of the reference scenarios are unchanged. Sixth batch (HSD group H06: `texp.c`, `texpdag.c`, `debug.c`, `class.c`, `hash.c`, `bytecode.c`, tested 2026-12-15 on the final code): 51 more functions written once for both compilers; at the end of the batch 164 of 189 gave the original machine code in US and PAL (this batch: texp.c 19 of 22, texpdag.c 2 of 11, debug.c 3 of 3, class.c 11 of 13, hash.c 1 of 1, bytecode.c 0 of 1; over all units, 22 relocations to data cannot be resolved to an address and are counted as differences). 6 new functions are verified in US and PAL (`hsd_alloc_mem_piece`, `hsd_free_mem_piece`, `hsd_class_destroy`, `hsd_new`, `hsd_texp_free_tev_desc`, `texpdag_simplify_extra`), no difference from the originals in the oracle (for example `hsd_new`: 25,737 comparisons in US, 25,736 in PAL, every block reached); the 7 re-written ones (`hsd_class_init`, `hsd_class_release` and others) are proved again; the other enabled functions of the batch stay `unverified` (blocks no scenario reaches, or never called). With the five `HSD_ForeachAnim` functions of the previous branch, an oracle executable that enables all 154 functions runs out of replacement slots (4,096) at start-up, so the oracle ran on executables that enable 149 each (two, with different functions switched off so that a decompiled caller does not hide its callees). The production bench (five scenarios, US and PAL) is 10 of 10, images, audio and saves identical; the cycle count equals the reference in every scenario but the US `load-game` one, which ends 96 cycles after it (cause not found; disabling `texpdag_simplify_by_merge` does not change it). Mutation trial: 3,230 mutants of the batch, 20 of its 27 functions judged, 1,716 survivors, not sorted one by one (most are in unproved branches of `SimplifyThis`, `SimplifyByMerge`, `TExpAssignReg`); the non-leaf functions (`hsd_alloc_mem_piece`, `hsd_free_mem_piece`, `hsd_class_destroy`, `hsd_texp_free_tev_desc`) cannot be mutated offline, so their tests are only the in-game oracle. 102 functions verified at the end of the batch. Seventh batch (tested 2026-12-28 on the final code): the data of the program (strings, tables, initializers) written in the units for the original compiler only, 6 functions its linker had removed rebuilt for the same reason, and a new unit, `wobj.c` (world objects, 16 of 16). 168 functions are enabled (154 before). The oracle ran on the main executable and on 11 others, each with some callers switched off so that a decompiled caller does not hide its callees: 0 differences over 1,202 million (US) and 1,280 million (PAL) comparisons. `hsd_class_alloc` and `hsd_texp_setup_tev` are newly verified; the 64 other enabled functions stay `unverified` (blocks no scenario reaches, or too few distinct cases), and three of them are never called by a scenario (`cobj_foreach_anim`, `lobj_foreach_anim`, `mobj_info_init`). `HSD_TExpCompile` stayed disabled in this batch: the oracle reported differences on it, which came from the replay of its callees (issue #88); with the oracle corrected it has none (12,493 comparisons in US, 12,507 in PAL) and is the 169th enabled function, not yet `verified`. 51 function bodies of nine units were then written again from the disassembly; 190 of 205 functions now give the original machine code in US and PAL. The full oracle ran again on this code, with the corrected replay (five scenarios on the main executable, `new-game` and `load-game` on the 11 others): 0 differences over 1,194 million (US) and 1,272 million (PAL) comparisons, 169 functions enabled. Eight of the new bodies have never been compared by a scenario (`HSD_LObjAddAnim`, `MObjMakeTExp`, `HSD_MObjCompileTev`, `HSD_MObjSetup`, `HSD_TExpColorIn`, `HSD_TExpAlphaIn`, `SimplifySrc`, `make_full_dependancy_mtx`): the game still runs their recompiled versions. `HSD_LObjSetupInit` and its helpers stay disabled because they reach indirect calls whose targets are not known, which a production build refuses; the false difference the oracle reported on the first one (issue #91) is corrected: 0 differences over the five scenarios, US and PAL, in an executable built for them. The production bench (five scenarios, US and PAL) is 10 of 10, images, audio and saves identical. 104 functions verified at the end of the batch. Eighth batch (the other small and middle units of the HSD base library, `objalloc.c` to `jobj.c`, tested 2026-12-29 on the final code): 135 functions in 20 units, written from the disassembly for both compilers; 127 of them give the original machine code in US and PAL. 109 more functions run in the game, 278 in all. The full oracle ran once on the final code, on the main executable (five scenarios) and on 15 others (`load-game`), each with some callers switched off so that a decompiled caller does not hide its callees: 0 differences over 1,969 million (US) and 2,057 million (PAL) comparisons. With the functions of the batch switched off, the same code compares exactly as many calls of each of the 169 earlier functions as before. 23 functions are newly verified (`tobj.c` 4, `pobj.c` 4, `memory.c` 3, `mtx.c` 3, `fobj.c` 2, and one each in `cobj.c`, `initialize.c`, `jobj.c`, `quatlib.c`, `random.c`, `robj.c`, `video.c`); the 151 other enabled functions stay `unverified` (100 have blocks no scenario reaches, 46 too few distinct cases, 4 are never called: `cobj_foreach_anim`, `lobj_foreach_anim`, `mobj_info_init`, `obj_info_init`; `hsd_archive_parse` runs more blocks than the oracle can follow). The one difference found on the way, on `HSD_MtxSRTQuat`, came from the oracle: `PSMTXConcat` saves its floating-point registers without their second halves, and the replay now gives those halves back as the original call left them. The production bench (five scenarios, US and PAL) is 10 of 10, images, audio and saves identical. 127 functions verified in all (3.36 % of 3,772), on both US and PAL. Ninth batch (render state, shadows, particles, pads and sound of the HSD library, and the first C++ classes of the game, `game.cpp` and `xobjs.cpp`; written 2026-12-29): 189 functions in 25 units; 175 of them give the original machine code in US and PAL. 187 more functions run in the development version, 465 in all; the two others stay out because their ninth argument is on the stack. Tenth batch (the game's own classes: the base of every object and of the characters, items, coins and dust, effects, cameras, the cursor and the global values; written 2026-12-29): 263 functions in 34 units, all enabled in the development version, 728 in all; 242 of them give the original machine code in US and PAL. The game's own code is now compared with CodeWarrior GC/2.7 instead of GC/1.3.2 (23 more functions match there, none less; GC/2.5, 2.6 and 2.7 give the same code, so the exact version stays unknown); the HSD library is compared with GC/2.7 too (one more function matches, none less). Eleventh batch (the game's geometry and joint helpers, cameras, lights, shadows, graphics state, textures, heaps, memory card, menus, messages and events, and the HSD functions that carry them: joints, textures, fog, rumble and sound mix; written 2026-12-29): 148 functions in 34 units, 146 of them enabled in the development version, 873 in all; 117 of them give the original machine code in US and PAL. No function of this batch calls one of the tenth, nor the reverse. The full oracle ran once on the code of batches 9, 10 and 11 together, on the main executable (five scenarios, plus the birthday party and the first exit from the house) and on 16 others (`load-game`) that switch off the callers of 116 functions: 3,027 million (US) and 3,082 million (PAL) comparisons, a first `new-game` run included. 245 functions are newly verified (five of them from the eighth batch), and the 127 earlier ones are proved again. Three functions of these batches stay disabled: `c_vec_scale` (one false difference per version, made by the oracle), `draw_shape_anim` (the oracle is too slow on it for now) and `hsd_pad_renew_raw_status` (one padding byte per controller, never set by the original, is copied from another place of the stack; no other difference). 873 functions run in the development version. Of the 501 not verified, 173 are compared in full but on too few distinct cases, 267 have blocks no scenario reaches, 59 are never called and 2 cannot be compared by the oracle. Twelfth batch, first part, and thirteenth batch (sprites, tiles, drawing contexts, the game's menus and their cursor, messages, event commands, camera actions, saves, movement of the characters; written 2026-12-31 and 2027-01-01): 155 functions in 51 units; 116 of them give the original machine code in US and PAL, and `FbSubwin_Update` in US only. 135 of them are enabled in the development version; 3 are built but switched off, because they depend on indirect calls that no scenario reaches, so nothing shows whether their targets wait; `c_scrn_wipe_tile_draw` is switched off because of a false difference (below); the 16 others are written but not built, most of them because the address of something they use is not proved yet in the PAL version. The three functions the batches before had left disabled are enabled too, after corrections of the oracle and of one source: 1,011 functions run in the development version. The full oracle ran once on this code, on the main executable (five scenarios, plus the birthday party and the first exit from the house) and on 14 others (`load-game`) that switch off the callers of 128 functions: 2,725 million (US) and 2,803 million (PAL) comparisons. 45 functions are newly verified (44 of these batches, and `c_vec_scale`) and 368 of the 372 earlier ones are proved again. The four others (`c_camera_action_area_get_global_distance`, `c_interpolation_ease_out_divide_update`, `wire_set_end`, `wire_place_in_circle`) show no difference but are no longer counted as verified: newly enabled callers now reach them directly, so the oracle compares them in too few states. One difference was found, in US only, on one call out of 214,834 of `c_scrn_wipe_tile_draw`: the oracle makes it, not the decompiled code (when an interrupt takes the floating-point unit in one callee and the next callee takes it back, the oracle copies f14 to f31 as the original held them in the middle of its run; issue 95). The recompiled version of that function runs until the oracle is fixed. Of the 598 enabled functions that are not verified, 200 are compared in full but on too few distinct cases, 307 have blocks no scenario reaches, 89 are never compared in at least one version (never called, or called only inside another comparison) and 2 cannot be compared by the oracle. |
| D3 | No recompiled code, no virtual CPU | ⬜ | 100 % decompiled; DolRecomp no longer needed; the game runs on the PC clock (until then, normal play runs on a guest cycle clock paced on real time, see "Guest time of decompiled functions" below). **First release of the C++ version**: the installer ships the decompiled executable instead of the recompiled one. The decompiled code is meant to handle both US and PAL, so the US version stays playable. |
| D4 | Native memory | ⬜ | Native types, pointers and byte order; the 24 MB guest RAM disappears. |
| D5 | No GameCube GPU commands | ⬜ | Models converted to native geometry; no GX command stream decoded at run time. |

Progress: 413 functions decompiled and verified by the oracle, on both US and PAL ("verified" as defined below), 38,792
bytes of code (10.94 % of the 3,772 functions). Among
them: 23 leaf functions of the sysdolphin (HSD) library (flags and fields of materials, polygons, cameras, lights,
joints and world objects, reference-object lookup, TEV expression nodes and particle helpers, with shared structure
headers); 27 HSD leaf functions that read or write game globals through the per-version globals table (below): the
current camera, joint, display object, material and rendering pass, TEV state resets, light masks and active lights,
texture lookup by coordinate source, the identifier table, colour product, constant-to-register assignment of TEV
expressions (their lookup tables are read from the game's memory, never copied), animation end counters, reset-switch
request, sound-stream and particle state; and two that use the floating-point unit (`hsd_hermite_interpolate` and
`hsd_mtx_get_translation`, enabled again once the gateway handled a call made while the unit is off; see "Follow-ups
from D1" below). The particle allocation (`ps_alloc_particle`) is written but stays disabled (the original runs): one
block (no free particle) depends only on a global that synthetic oracle cases cannot set yet. `HSD_Index2LightID` was left
out then, as a jump-table `switch`; the tools now follow those tables ("Jump tables" below), and it is verified since the
third batch (`lobj.c`).

- **Memory type layer** (D1 started 2026-10-27): `runtime/core/decomp/gc_mem.h` (big-endian scalars, 32-bit guest
  pointers, bit-fields, per-version globals, native-memory switch), checked by unit and compile-refusal tests in the
  three memory modes (local tests, not in the repository).
- **Gateway** between recompiled and decompiled functions (`runtime/core/decomp/gc_abi.h`: PowerPC EABI arguments and
  results, nested calls back into recompiled code) and per-version table `games/chibi-robo/decomp/functions.tsv`
  (addresses, and a size per version where it differs),
  checked against each version's code by `tools/build.py`. Twelve decompiled leaf functions replace their recompiled
  versions in US and PAL builds; the first four (three of them are called during the boot, through both paths a call can
  take: a direct call within the same block of generated code, and a call through the dispatcher). A source file whose
  functions are all disabled is not built. A store of decompiled code reaches the CPU layer exactly as a store of
  recompiled code does (the write journal used by the idle detection, and the clearing of a `lwarx` reservation),
  through a store hook of the type layer; checked by a local test against the real idle detection and by the oracle.
- **Single-precision arithmetic** (`runtime/core/decomp/gc_float.h`): one helper per instruction (`fadds`, `fsubs`,
  `fmuls`, `fmadds`, `fneg`) that gives the recompiled code's results bit for bit where plain host `float` arithmetic
  does not: the 25-bit rounding of the multiplier, the fused multiply-add with its half-way correction, the NaN
  rules, and the flush of tiny results in the non-IEEE mode (FPSCR[NI], which the SDK's `OSInit` sets and which is on
  in every state the oracle captured). The mode is passed explicitly by the caller. The native GX replacements of the
  runtime do not flush; a diagnostic build found no tiny result in them on the reference scenarios (issue 48).
  Adapted from DolRecomp's CPU runtime (`src/cpu/cpu.c`, GPL-3.0-or-later),
  whose helpers follow Dolphin's interpreter (`Interpreter_FPUtils.h`, Copyright 2009 Dolphin Emulator Project,
  GPL-2.0-or-later); it stays under GPL-3.0. Checked by a local differential test against DolRecomp's helpers with
  the non-IEEE mode off and on (no difference on 2.66 million cases per mode, at two optimization levels). Equal to
  DolRecomp is what the oracle needs; that every result equals the console is not proven (DolRecomp's `fmadds`, for
  example, does not flush tiny results in the non-IEEE mode, while Dolphin's interpreter does).
- **Jump tables** (`tools/decomp_functions.py` `jump_analysis`, `tools/decomp_path_cost.py`; 18 enabled functions have such a
  table, 3 of them verified): a dense `switch` ends in a `bctr` through a table in the data. The tools follow it only on a proof made on the
  code (unsigned bound on the very value that indexes the table, no other way in, exact entry count read from the
  image, every target inside the function); anything else is refused with its reason, and a function holding a refused
  table cannot be enabled. In both versions: 178 such sites, 174 tables proved, all 145 tables of functions to
  decompile among them; the 4 refused are in libraries that are not decompiled. Ghidra's decompiler
  (`tools/ghidra/scripts/ExportJumpTables.java`) agrees on all 174 (on 3 of them it keeps a sub-range, the entries it
  leaves out holding the default target), and each table shifted by one entry is refused. Basic blocks, oracle block
  hooks and path graphs now see the cases; a table read at tool run time is never written to Git.
- **Oracle** (`tools/build.py --oracle`, `tools/decomp_oracle.py`, `runtime/core/decomp/gc_oracle.cpp`; not in the
  normal build): on every call of a decompiled function, an oracle build runs the recompiled original and then the
  decompiled version from the same state and compares the result registers, the registers the PowerPC EABI preserves
  and the bytes written, keeping the original's results. It also records which basic blocks of the recompiled
  original ran, and runs hand-written synthetic cases (`games/chibi-robo/decomp/oracle_cases/`, invented values) to
  reach branches the scenarios do not. A function is **verified** when, in every version, it showed no difference on
  every compared call and synthetic case, every basic block of the original reachable from its entry was exercised
  (a block reached only by falling through after a call to a function that never returns, such as a failed
  assertion, counts as unreachable: the oracle ends a case at that call, so no run reaches it; it is not required,
  the report counts these blocks per function, and a run that reached one would be refused),
  and enough distinct real starting states were seen (and every call was compared). This is basic-block coverage (not
  edge or path coverage), not a proof on states that were never compared. Results from a run that did not finish,
  from a failing bench run, from other sources than the current ones, or from an oracle whose settings are not the
  defaults are refused, as are accidental copies of a run (forged evidence is out of scope: results are not signed).
  `tools/decomp_oracle.py run --jobs N` (and `tools/ab.py check --jobs N`) runs the versions and scenarios at the same
  time, with the same results and one log per launch; the default `--jobs 1` is unchanged.
- **Carried results** (`tools/decomp_carry.py`, `report --carry-from`; never in a build): oracle results are tied to a hash
  of the source text, so a changed comment used to ask for a full run again. They are now read against the current
  sources when only comments and spacing changed and when a twin of each oracle executable, built from the current
  sources with the two texts of the old one (hash and commit name), equals it byte for byte, linker time stamps apart.
  Any doubt refuses, with its reason. Red controls, built for real in US and PAL: a branch mark reversed, a constant, a
  string only the original compiler sees, a compiled string, an assertion line shifted by one (one byte differs) and a
  changed synthetic case are all refused. Measured on the results of the last full run (12 executables by version, a
  comment changed in one unit): 24 twins of 24 identical, the same verdict on every line of the report, in 13 minutes
  instead of 56.
- **Mutants** (`tools/decomp_oracle.py mutate`, `tools/decomp_mutants.py`; experimental, blocks nothing, never in
  a build): small deliberate errors in the decompiled sources (a branch, a bound, a constant, a store, a type, a
  store moved above a load) are replayed offline on the captured cases, under `build/`, to measure whether the
  cases tell them from the right code. Current run, on the 64 verified functions in US and PAL, with the cases of
  one oracle run over the five reference scenarios: 865 mutants, of which 382 killed, 170 detected without a proven
  difference, 67 survivors, 102 with the same machine code as the source and 144 that do not compile. They judge 48 of
  the 64 functions, in each version; the others have no mutant the offline cases can judge. The survivors
  are all sorted (`games/chibi-robo/decomp/oracle_mutants/triage.tsv`). It found test gaps, not code errors: 13
  synthetic cases closed 16 survivors, with no difference from the originals. Of the 67 survivors, 43 are equivalent
  and 24 stay open. Five on three functions need a state held in a global, which synthetic cases cannot set, and the
  five scenarios never reach it. Nineteen are unproven: objects assumed not to overlap, or an index assumed valid by
  callers that are not decompiled.
  Run of 2027-01-01 on the 413 verified functions, with the cases of the full oracle of batches 12 and 13: 4,816 mutants
  on 310 functions. They judge 198 functions in US and 196 in PAL. Not judged: 112 in US (88 whose cases all make a
  call, which the offline replay skips, or have none; 20 whose mutants all give the same machine code or do not compile;
  4 whose mutants all fail to compile) and 114 in PAL (88, 18, 3, and 5 whose code or structures differ in PAL, while
  this replay is compiled as the US version). The other 103, constructors among them, have no mutant. 1,498 killed,
  288 detected without a proven difference, 875 survivors, 1,316 with no case, 600 with the same machine code and 239
  that do not compile. Of the survivors, 157 are sorted (61 equivalent, 2 seen by the in-game oracle, 13 test gaps, 81
  unproven) and 718 are not; all those of the verified functions that do not give the original machine code are sorted,
  and the 12 gaps among the new ones were read in the original code of both versions: no error found.
  **Correction (2027-01-01)**: until that day the tool could not compile the mutants of a source that includes a header
  of another folder, and reported them as "do not compile" without a warning. The run of batches 9 to 11, on 372
  functions, had therefore judged 99 of them only, in each version. The earlier runs still at hand, nearly all on the
  graphics library, show no such file. "Verified" never rested on the mutants: it is the in-game oracle's word.
  The tool is on trial, not validated. Its first prediction failed: it expected swapped stores to reproduce a real
  bug, and that bug was a read after a write, which the oracle's final bytes do not show as an order of stores. The
  operator for that shape was defined after the failure, so its results on that bug prove nothing. Each batch of the
  trial writes a figure before the run; two batches in a row with no real gap and the tool is dropped.
- **Value grids** (`tools/decomp_oracle.py cases --grid`, `tools/decomp_grid.py`; never in a build, generated under
  `build/`, never tracked): the machine code of each original gives the shape of a leaf function, and the shape gives
  the kinds of case it requires: null for a pointer tested first, N-1, N and N+1 for a compare with N, plus or minus
  zero, denormals, infinities and quiet and signaling NaNs for a float, and overlap before and after for two pointers
  with a store. The values are invented or come from the compare instructions, on top of the hand-written cases. The
  grid applies to 35 of the 64 verified functions, with the same 7,741 cases in US and PAL. No difference from the
  originals on any value a single-precision load can give, nor on any overlap, bound or null. The only 36 differences
  are NaNs that only a double can hold, in one function whose three direct callers load those arguments with single
  precision: an impossible state, listed apart with its evidence (`games/chibi-robo/decomp/grid_triage.tsv`). A line of
  that table names what may differ (here two registers and their low 29 bits, on a NaN in both versions, nothing
  written), so anything else on the same case is reported as a real difference; a difference planted in a real
  executable on those cases was. The report also counts the real calls left uncompared, not only the cases. With the
  hand-written overlap cases removed, the grid alone kills the 12 mutants those cases killed, chosen without reading
  the list of mutants; with them, it kills none of the 67 survivors: 43 are equivalent, and the 24 open ones are not
  proven out of its reach. The prediction written before the measure was wrong on two figures: about 2,000 cases and
  4 survivors killed were expected, 7,741 and 0 were measured. `report` warns about a required kind that no case
  shows: 3 functions today, for states a generated case does not reach (earlier registers already taken). A warning
  only: refusing a promotion for that would change what "verified" means, and that is the owner's call. A grid run
  takes no time that can be told from the noise of one scenario (about 90 s in US), and adds about 30 MB of local
  results per scenario. Grids run under their own label, so they never change the hash of the cases and never promote,
  but a grid given to `report` can refuse: an open difference refuses a promotion of that function, and only that one,
  and the exit code is non-zero; a sorted difference refuses nothing. It blocks a new promotion but does not demote a
  function already verified. A grid is not required, so a report without one
  checks none of this: making it mandatory is the owner's call too. Paired singles have a shape, but no paired-single
  function has run on a grid yet. `tools/decomp_grid.py gates` extends the grids to the basic blocks that no compared
  call ever ran: a search without a solver, on a PowerPC model of the original's machine code, writes cases that take
  their branches, after a safety walk that runs before each write, and `gate-report` gives the result gate by gate. These
  cases are marked as generated and recorded in the manifest of generated cases, so a copy in the hand-written cases is
  refused; they stay under `build/` and never promote. Measured (US = PAL): 216 gates, 105 cases, 79 of them reaching
  their block, with no difference from the originals; a fault planted in a separate executable showed up only in the
  grid. The prediction written before the measure was refuted on one figure: at least 50 of the 80 targeted gates were
  expected, 38 got a case.
  On the 169 functions enabled before the eighth batch (US = PAL): 288 gates in 45 functions, 125 cases, 102 of them reaching their block without
  a difference (over four executables); 162 of the 1,454 blocks never compared were reached, and 15 of the 45 functions had every block compared,
  which leaves them unverified all the same. These counts leave out two kinds of cases a first run showed to be wrong,
  now refused: a function whose frame is larger than the stack a synthetic case leaves out (11 false differences), and a
  case whose run does not end.
  On the 278 functions enabled since the eighth batch (US = PAL): 418 gates in 101 functions, 231 cases, 185 of them reaching
  their block (over eight executables), 32 of the 101 functions with every block compared and no difference. Two
  functions show differences that come from the cases (`HSD_MtxGetRotationMtx`, `HSD_MtxSRTQuat`: a simulated callee
  writes no memory, so the local it should fill keeps what the stack held, which is not the same in the two versions).
  In a third (`HSD_TObjSetupVolatileTev`), the oracle measures the original one cycle short when two simulated calls
  follow each other directly (issue #94). None of the three is counted.
- **Results** (at D1): over the five reference scenarios, the twelve verified functions were compared 7,402,837 times in US
  and 7,774,037 in PAL (every call compared), without a difference, together with their synthetic cases; all their
  blocks were covered (some branches only by the synthetic cases). The oracle also checks that every byte stored by
  the decompiled version reached the write journal and that the `lwarx` reservation ends in the same state; with the
  store hook removed (test mode), every compared call of each storing function is reported, and no read-only one.
  Every reference scenario stays identical to the bench references with the oracle on, and a deliberately wrong
  variant of each function is reported on every compared call in both versions (except a variant of the Hermite
  interpolation written with plain host float arithmetic, which differs on 12 % (US) and 14 % (PAL) of its calls:
  the share of calls where the console's single-precision rounding and fused multiply-add change the result).
- **Floating-point unit off** (start of D2): the game's OS gives the floating-point unit to a thread lazily (its first
  floating-point instruction raises "FPU unavailable", and the OS then loads that thread's floating-point registers).
  The build scans each original for floating-point instructions (the same set of instructions the recompiled code
  guards; checked against every guard of the generated code of both versions, about 97,000 in US and 98,000 in PAL) and flags it
  in the generated table; while the unit is off, the gateway lets such an original run, exception included, and the
  next call reaches the decompiled version again. The oracle counts these calls apart: 3 (US) and 9 (PAL) over the
  reference scenarios of the integrated run, against 6.6 million (US) and 6.2 million (PAL) compared calls of the
  same two functions. Checked by local tests, including
  a gateway without this decline, which they reject.
- **Functions that call others** (start of D2, oracle builds only): every call instruction of the original is hooked;
  while the original runs under comparison, each call it makes is recorded (target, arguments, memory written so far)
  and its callee runs once, as its original; the decompiled version's calls are not run but compared with the recorded
  ones and replayed (callee stores and result registers). Register save/restore helpers run inline. Checked on three
  real functions of the game used as tests only (not counted as progress), in US and PAL over two reference scenarios
  and a progression scenario: a caller and its callee (2,238 and 2,232 comparisons per version, no difference) and a
  function that calls itself and two others in a fixed order (9,100 in US, 9,210 in PAL, every block, up to 10 calls per
  comparison, no difference). These figures come from the final run on the integrated D2 work, with the
  return-address rule below; a run made before that rule had given the same counts. Deliberately wrong callers are reported on every compared call in both versions (missing
  store, wrong argument, extra call, missing call, store before the call, wrong target), and calls in the wrong order on
  every call where the order matters. The return-address save word of the caller's frame is left out of the comparison
  only for a function that has call sites, and only when the original stored there the return address it was entered
  with; any other store there is a difference (a deliberately wrong caller that stores another value there, and a
  leaf that stores there, are both reported on every compared call in US and PAL).
- **Known defect of the oracle executable** (production executables are not concerned: they never run a function
  this way): a callee that waits for another thread or an interrupt never returns from the nested run the oracle
  makes of it (budget of 200 million blocks), and the game stops there instead of the function being set aside as
  not comparable. The same holds for the original of the compared function itself, which also runs nested. A thread
  switch the oracle refuses is only seen once that nested run has returned, so the call in which it happened already
  ran in altered conditions. Seen in US on a test function (left out of the builds); its PAL counterpart was not run.
- **Calls from decompiled code into recompiled code (anomaly A17, issue #65)**: the callee now runs as any guest
  code does: the events that fall due during it are delivered at its block boundaries, with the caller's interrupt
  state, and the interrupt state it leaves is kept. Before, they waited for the end of the call (measured on a test
  function with a long recompiled callee: an interrupt 8 ticks late in PAL, an alarm 110 ticks late in US); with the
  change, both are delivered within one tick of the fully recompiled run in oracle builds, in US and PAL, and the oracle still finds
  no difference on that function (18 calls in PAL, 176 in US). Since the fiber milestone (2026-12-14), a thread switch can happen during such a call: each guest thread that needs
  one gets its own host stack (a fiber), the outgoing thread keeps its stack with the decompiled caller on it, and it
  resumes inside the call when it is selected again. Without fibers (`GCRT_GUEST_FIBERS=0`, or a platform without a
  fiber backend), or when a level of the call cannot be parked, the switch is refused as before: it is counted and the
  game stops with a clear message (none in the reference runs). A switch only falls due when the console would make it: a ready thread of the same priority
  as the running one is not one (issue #69; before the fix, the PAL `new-game` run of that test function stopped on
  such a case; it now finishes with the same thread switches, at the same ticks, as the fully recompiled run; in US it
  finishes too, with the same thread switch and tick counts; production counters unchanged in US and PAL). The build
  refuses a decompiled function whose calls lead to an SDK function that can
  switch threads (list in `runtime/core/hle/thread_switching_natives.txt`; proven jump tables
  are followed, and so are the indirect calls whose targets are proven, `games/chibi-robo/decomp/indirect_calls.tsv`).
  A function that leads to any other indirect call is refused too, unless the build has guest fibers and the oracle saw a
  target of each such call run without a wait (`games/chibi-robo/decomp/observed_calls.tsv`: 77 call
  sites in 47 functions, in each version, seen during batches 12 and 13). A
  nested call that keeps an interrupt waiting for more than one guest second stops with a message (the limit is set
  in production builds too). Batch 2 enables the first functions that call recompiled code (four `tev.c` state setters calling the GX library and `memcpy`): its
  production title-boot run makes 485,714 (US) and 283,963 (PAL) nested calls, with no failure, no deferred or refused
  thread switch, and ends at the reference's exact cycle and tick counts in both versions.
- **Cycles charged before a call into recompiled code (issue #68)**: the recompiled game charges a function's cycles
  before a call when the callee reaches its first block boundary; a decompiled function was charged after its body, so
  during a recompiled callee the guest clock was a few cycles behind (5 on the test function: events up to one tick
  early). Before each such call the gateway now charges the cycles still pending in the generated block that reached
  the decompiled function, and, for each decompiled function on the C++ stack, its original's cycles from its entry up
  to the call instruction along the path taken (call sites added to the path graph by `tools/decomp_path_cost.py`);
  the end of the call charges only the rest, so the total is unchanged. On the test function (US and PAL) the oracle
  build gives the recompiled run's timeline exactly, and so does the production path of that function (a test switch
  of oracle builds, compared with the same build without it, on three scenarios); the oracle now also checks each
  call's prefix against the original's cycles (0 different on 18 and 176 calls). A production build refuses a
  function whose original makes calls without the graph that gives these prefixes. With batch 2, whose functions make
  such calls, the production title-boot run still ends at the reference's exact
  cycle and tick counts in US and PAL. Removed with the cycle clock at D3. Since batch 2 (part one), a call site is found by the edge of the
  original's branch graph the walk is on, not only by the next branch (two calls to one function on two edges that
  join the same branch have different prefixes); local tests show the difference, the test function's prefixes are
  unchanged (0 different, US and PAL).
- **Batch 2, part one (`decomp-hsd-tev`, merged 2026-12-13)**: decompiled code can now name the guest functions it calls
  (GX library, `memcpy`) by identifier: rows of kind `function` in `games/chibi-robo/symbols/globals.tsv`, checked
  in both versions against the original's branches. Four `tev.c` functions that call the GX library or `memcpy`
  (`HSD_StateSetNumChans`, `HSD_StateSetNumTexGens`, `HSD_StateSetNumTevStages`,
  `_HSD_StateInvalidateColorChannel`) match their originals in the oracle (no difference in values, path costs or
  call prefixes, about 20 million calls each for three of them, US and PAL), but were first kept disabled: in 3 of 14 oracle
  runs a thread switch became due while `HSD_StateSetNumTexGens` was calling the GX library, and the game stops
  there by design (the switch cannot be made inside a host call). Frequent calls from decompiled code into guest code
  seemed to need a different thread model before they could be enabled. Until the measurement (decision of 2026-12-11, issue #69: measure, then fibers), only functions that run no guest code are enabled. Part two, then the resumed batch (2026-12-12): with the thread switch fix of issue #69 and the rule for blocks after a call that never returns, all ten `tev.c` functions are verified in US and PAL: the four above, four conversions (`HSD_Channel2Num`, `HSD_TevStage2Index`, `HSD_TevStage2Num`, `HSD_TexCoordID2Num`), `HSD_StateRegisterTexGen` and `HSD_StateAssignTev`. 28 oracle runs with every nested call traced: no stop, no refused switch. `HSD_TexCoordID2Num` is only called by `HSD_StateRegisterTexGen`, and a decompiled caller calls it directly (never compared), so a second oracle executable keeps that caller recompiled: its 19 million calls per version are compared there, on the same scenarios. Mutants (first batch of the trial): 182, on 10 functions of which 5 are judged; 88 killed, 43 survivors, all sorted: 15 equivalent, 28 visible only to the in-game oracle (a failed assertion's line or input, or the calling path of `HSD_StateSetNumChans`: the offline replay skips cases that make a call), each reached by an existing case; no missing case found.
- **False "block without progress" stop**: that charge left the chassis's stuck-block check blind. A block entered at
  the return address of a call, which loops back to the same call inside its recompiled range, ends in the compiled
  hook of the decompiled function: same `pc` as on entry, and a `downcount` of 0 because the gateway has charged the
  cycles itself. The chassis took it for a block that ran nothing and stopped the game. The 64 enabled functions never
  reached that shape on the bench's scenarios; a test function on `HSD_Index2LightID` did (its second call in a light
  loop), with or without the oracle, and without any jump table running. The check now reads the cycle counter, which sees both ways of counting
  (test on hand-written blocks: the old check stops, the new one does not, and a block that really ran nothing still
  stops). A block that counts cycles without moving `pc` is no longer reported: like a `b .` loop, only the run limits
  or closing the window stop it. With the fix, the production path of that test function ends title-boot at the reference's exact cycle and
  tick counts in US and PAL.
- **Known limits of the call comparison**: only the argument registers of the decompiled call's C++ type are compared
  (an argument the decompiled version leaves out is not reported); calls with arguments on the stack cannot be written
  yet (refused at compile time); the address of a local variable passed to a callee (an output parameter) would show
  as an argument difference, which no test exercises yet; a function whose first instruction is a call or a branch
  (a thunk) makes the oracle build fail with a hook conflict. Never exercised on the game's code under comparison:
  conditional calls (`bcl`), tail calls, indirect calls (`bctrl`), the refusal of a thread switch, and a tail branch
  to a register restore helper (none of the last kind in the US or PAL main executable). How the oracle reads these
  instructions is checked by local tests on hand-written instruction words, not in the game. A `bcctr` without link
  is always taken as a tail branch to another function: the jump table of a `switch` would be recorded as a call,
  which shows as a noisy "missing call" difference, never as a false pass; to be handled before a function with a
  `switch` is enabled. Lifted since, in US and PAL: a `bcctr` to an address inside the function is read as a case of its
  jump table, arguments on the stack are passed and compared (see below), and indirect calls are compared in the game
  (`observed_calls.tsv`). The blocks that only lead to a failed assertion are not yet covered by synthetic cases.
- **Game globals by version** (start of D2): decompiled code names a global by an identifier; its address in each
  version comes from `games/chibi-robo/symbols/globals.tsv`, which the build checks in both DOLs (right section, same
  contents where initialized, and the original code of each listed user references it at the same instruction
  offsets) before writing the identifiers and the version's address table; a wrong PAL address refuses the PAL build.
  First use: three HSD functions that write globals, verified by the oracle in US and PAL (8.5 to 27.6 million
  comparisons each in the integrated run, no difference).
- **Guest time of decompiled functions** (D2): the game runs on a clock where guest time is the cycles the
  recompiled code is charged for: the bench runs it free (deterministic), and normal play runs the same clock paced
  on real time (default pacing, `GCRT_PACING=throttle`; only `GCRT_PACING=host` keeps the real-time clock). A
  decompiled function cost nothing on that clock, so the integrated work ran slightly faster in guest time; in PAL
  the end of a load then came one frame earlier, and four of the five
  reference scenarios differed from the references by that one frame (same images one frame apart, audio shifted),
  although every function gave the original's results. Shown by an oracle executable that keeps the originals'
  results but leaves their cycles uncharged (test switch): same difference, to the figure. The oracle now measures
  the EXCLUSIVE cycles of each original over its game calls (its own cycles, without those of the calls it makes,
  which are charged where they run); `tools/decomp_oracle.py cost` writes their mean per version into
  `games/chibi-robo/decomp/guest_cost.tsv`, and the gateway charges it on each call, in 1/256 cycle with the
  remainder carried from call to call (no per-call rounding loss; a mean cost, quantized to 1/256 cycle, is off by at
  most 1/512 cycle per call), and only on that cycle clock. The cost, measured on the five reference scenarios and a
  progression scenario, was exact for 34 of
  the first 40 functions, whose original always costs the same, and a mean for the other 6 (with batch 1B: exact for
  52 of the 65 measured functions, a mean for 13). A production build refuses an
  enabled function without a measured cost. `tools/cycle_parity.py` compares the final cycle counter of each bench
  scenario with the reference: at that time, with the costs charged, the ten bench runs (five scenarios, US and PAL) ended 1,750 to 6,310
  cycles below it, well inside the 50,000-cycle tolerance but not at zero; the cause is not established (a hypothesis is
  the six mean costs). On that bench the images, the sound and the saves of the production executables match the
  references exactly in all five scenarios, in US and PAL. Normal play uses that cycle clock by default, so the
  guest cost is charged there too (checked by one default-mode launch per version); it has no effect only with
  `GCRT_PACING=host`.
  Any uncharged guest time is a risk on this bench: on the PAL scenario that shifted, the functions already
  decompiled before ran about 12 million cycles uncharged without a visible shift, while the integrated work ran
  about 65.3 million (65,290,576 for the 40 functions; two new batches: 19.5 and 34 million) and shifted a load by
  a frame; which amount tips a scenario is not known, so there is no safe threshold. The coupling goes away with the cycle clock at D3.
- **Cycle group charged twice after "FPU unavailable"** (D2, issue 63): the recompiled code charges the cycles of a
  group of instructions at its first instruction. When that instruction is a floating-point one and the unit is off,
  the exception leaves it unexecuted and execution resumes there, so the group was charged before the exception and
  again on resumption (a fault inside a group charged nothing more). A new DolRecomp patch tests the unit before
  charging such a group (12,435 groups in US, 12,486 in PAL; costs unchanged). With it, the 34 exact-cost functions
  leave the cycle counter equal to the build without decompiled functions at every host wait of the five scenarios,
  in US and PAL (it differed by -132 to +60 cycles), and images, sound and saves are unchanged; checked by a local
  test that fails without the patch. The guest time of the recompiled code itself changes slightly (-528 to +684
  cycles at the end of a scenario), so the bench references were recorded again (2026-10-30, from a build without
  decompiled functions): the production build with the 64 decompiled functions now ends every bench scenario at exactly
  the reference's cycle and tick counts, in US and PAL.
- **Cost by path** (D2, issue 59): the six functions whose original's cost depends on the path it takes are now
  charged, call by call, the exact cycles of that path instead of a mean. The build reads a graph of the original's
  conditional branches, with the cycles charged along each edge, from its instructions and from the code DolRecomp
  generated (`tools/decomp_path_cost.py`, never written by hand); the decompiled code marks the outcome of each of the
  original's branches (`gc::path::taken` / `falls_through`, `runtime/core/decomp/gc_path.h`), and the gateway walks the
  graph. The oracle checks the path cost against the original's cycles on every measured call (0 different on the five
  scenarios, US and PAL, 170,000 to 900,000 calls per run), and a production run charges the same cycles as the
  original on each call. With it, the 40 functions leave the cycle counter equal to the build without decompiled
  functions at every host wait of the five scenarios, in US and PAL (except an open 4-tick scheduling offset at four
  waits of the US intro, with equal cycles, issue 66), and images, sound and saves match the references. The tool
  also showed 14 more originals whose cost depends on their path but that took a single path in the scenarios (mostly
  null-pointer tests): they are marked too, so all 20 path-dependent functions are charged their original's exact
  cycles on every path, including the paths no scenario takes. The oracle now also checks the path cost on its
  hand-written synthetic cases, which force those paths: every feasible path of the 18 loop-free originals, and every
  branch outcome of the two with a loop, is covered by a case, with 0 different in US and PAL (a test switch that
  skews the cost by one cycle makes every check fail by exactly one). With batch 1B, 26 of the 64 enabled functions
  are charged by path, checked the same way. Removed with the cycle clock at D3.
- **Overlapping structure copies** (D2, issue 67): a structure copy in the decompiled code copied field by field
  (load, store, load, store), while four originals load a whole block before storing it (camera scissor box, camera
  viewport, light colour, world object position). When the source starts before the destination and overlaps it,
  the results differed; no call reached by the reference scenarios does that (their sources are copies on the
  caller's stack), but hand-written oracle cases did. The four functions now follow the original's load/store
  order: 0 difference on their real calls and on every synthetic case, overlapping ones included, with the cost by
  path unchanged, on the full oracle run (five reference scenarios and two play sessions) in US and PAL. Reading the
  US and PAL disassembly of the 40 decompiled functions found no other copy with a different order: the matrix
  translation getter alternates loads and stores like its original (checked with overlapping cases). Every enabled
  function that copies a structure by pointer now has an overlapping synthetic case.
- **Return slots of nested calls** (D2, 2026-12-15): each call the runtime prepares from host code into guest code
  (decompiled code calling recompiled code, the oracle running an original, module linking) holds one of a fixed set
  of "magic" return addresses until it returns. There were 64; a test build of the oracle with the five display-object
  functions that load a list recursively ran out of them in `new-game` and `load-game` and crashed. Measured in
  `new-game` with that test build: at most 77 in use at the same time in the oracle, in US and in PAL (two per element
  of a 37-element list: the oracle runs each level's original), and 5 on the production path of the same build (the
  recursion there is a plain C++ call). The set now holds 512 (the most that fits below the runtime's other magic
  addresses), the peak can be written at exit (`GCRT_HLE_RETURN_SLOTS=<file>`, with the chain of calls that reached
  it), and running out stops the game with a clear message instead of a crash. The five functions stay disabled: their
  calls still reach indirect calls whose targets are not proved.
- **Variable arguments through the gateway** (D2, 2026-12-15): a decompiled function can now take `...` when
  recompiled code calls it. It receives the eight integer and eight float argument registers, the condition bit that
  says whether floats were passed (CR bit 6), and the address of the caller's stack arguments; the same source compiles
  with the original compiler as real `va_list` code, and under the PC compiler builds the original's register save area
  and `va_list` record on the guest stack and reads them with the game's own `__va_arg`, so the calls and costs stay
  those of the original. A local whose address is passed to guest code can be placed on the guest stack. The oracle
  now compares, by content, a pointer into the caller's frame that differs only because the frames differ. In the
  other direction, a call from decompiled into recompiled code sets or clears CR bit 6 as the PowerPC ABI requires.
  `HSD_ForeachAnim` (animation walker) uses it and still matches the original in US and PAL; in a measurement build it
  passed the oracle on all its 242 calls of `new-game` in US and in PAL, every one with a float argument. It stays
  disabled: the callback it calls is one of its own arguments, which the build cannot yet prove (the next point lifts this).
  Since batch 12, arguments past the last register (stack arguments) are passed and compared too: 9 enabled functions read
  some, 4 of them verified. The layouts that no function of the game shows are refused at compile time.
- **Callbacks passed as constant arguments** (D2, 2026-12-15): a call through a function pointer that a function
  receives as an argument is now proved when every call of that function in the whole program (main executable and
  modules) passes a constant function, or passes on an argument its own caller received, followed the same way; none
  of the functions on the way may have its address taken. A call from a module, whose function bounds are not known,
  is read in the straight run of instructions just before it, which nothing else enters. `HSD_ForeachAnim` and its
  four helpers (camera, light, display and joint objects) only ever call `HSD_AObjSetRate` or `HSD_AObjSetFlags`
  (8 callers, 2 of them in modules, in US and PAL), so the five now replace their recompiled versions in US and PAL.
  Full oracle (all five scenarios, US and PAL, tested 2026-12-15): `HSD_ForeachAnim` was called 979 times per version
  with no difference from the original (286 distinct cases in PAL, 291 in US); the four helpers are not called by any
  scenario. None of the five is verified (14 of 266 blocks reached for `HSD_ForeachAnim`; the helpers never ran). The
  96 verified functions are unchanged and all re-proved on the final code in US and PAL; 134 functions are enabled.
  The five rows now have a guest cost, so a production build accepts them in US and PAL: `HSD_ForeachAnim` costs
  74 cycles per call (measured on every call of the full oracle); the helpers, never called, are charged by their
  original's path graph, with the shortest entry-to-return path as the fallback of a path error.
- **Calls at a boundary of the generated code** (D2, 2026-12-15, issue #79): the recompiler writes its output in files
  of fixed size, and a function cut between two files starts a new cost group at the first instruction of the second
  file. The oracle's call hook decided group heads from the instructions alone, so a call at such a boundary was
  measured one cycle short (in PAL, the indirect call of `HSD_ForeachAnim` at 801BF8A0; never reached by a reference
  scenario). The build now reads these boundaries in the generated code and gives them to the oracle: the rule agrees
  with the generated code at all 622 call sites of the 154 enabled functions, in US and in PAL. Full oracle on the
  final code (one executable per version with all 154 rows, plus four with callers disabled for the 14 functions only
  decompiled code calls): 0 differences and 0 calls not compared over 787 million (US) and 833 million (PAL)
  comparisons; the 102 verified rows are all proven and fresh in both versions.
- **Replacement table of the runtime** (D2, 2026-12-15, issue #80): an oracle build registers a hook at every block and
  call site of each enabled function, next to the runtime's own SDK replacements. With the 154 functions enabled that
  is 4146 entries in US and 4145 in PAL, more than the 4096 slots of the table: the executable stopped at start-up, and
  the oracle had to be split across several builds. The table now holds 8192 (160 KiB of zero-initialized memory, also
  in a production build; the file size does not change), and running out stops the game with a clear message, for
  oracle hooks too, whose refusal was ignored before. At the current density (about 25 entries per function) that
  leaves room for about 160 more functions in one oracle build. Checked: the 154-row executable starts with 4146 (US)
  and 4145 (PAL) active replacements and runs the four oracle scenarios of each version without any split; the
  production executables gain exactly 163,840 bytes of zero-initialized data (same file size in US, +512 bytes of
  alignment in PAL) and the production bench stays 10/10 in both versions.
- **Shared SDK signatures** (D2): a small accessor such as `ARGetSize` (`lwz r3,d(r13); blr`) has 20 copies with the
  same instruction pattern in each DOL (the register offsets differ), and the runtime replaces only the copy it anchors (after `ARInit`). The build now treats the
  copies the runtime cannot replace as plain hook points, so a decompiled game function there is accepted (eight
  HSD accessors planned for the next batch were refused before), and the runtime refuses a second, different replacement at
  one address instead of silently overwriting the first. Checked in US and PAL against the runtime's own choice.
  When the runtime picks one copy, it now examines every copy: a limit of 64 used to drop the later ones without a
  message (five SDK names have 108 copies per DOL). The build also refuses a decompiled function at an entry that the
  test scenarios force with `GCRT_FORCE_ARG` (`[run.force]`, `[stage.start]` in `game.toml`), which the runtime would
  otherwise refuse at startup; a refused forced item is reported as not active.
- **Batch tooling** (local, deterministic; each reproduces in US and PAL what batches 5 and 6 wrote by hand, and marks TODO what it cannot derive instead of guessing): `tools/mwcc_match.py unit` (the `[[unit]]` entry of `matching.toml`: bounds, function addresses, externals, sections), `probe-pragma` (with/without `use_lmw_stmw` before a unit) and `globals-rows` (candidate rows of `globals.tsv`); `tools/mwcc_match.py split` and `diff` now also handle REL units (bounds in `matching.toml`: `module`, per-section offsets, `rel_dir`): the reference object is split in a second dtk run, every relocation of it is checked against the module's relocation table, and a call into the DOL is resolved through that table (never through the raw branch to `_unresolved`); all 16 modules are readable in US and PAL (a module's bss is the section with a size and no offset in the file, as the runtime's OSLink handling places it; each dtk section name is checked against its section's kind; a unit's relocations to `.bss` are checked against the module's table), and no REL unit is listed yet. A REL unit that holds a function listed in `.ctors`/`.dtors` is refused (exit 2) for now. `--record` and `--check-recorded` accept a REL unit: its row in `matching.tsv` has `<module>:<offset>` as its address (one row per symbol and module), which `tools/decomp_progress.py` counts in that module apart from the DOL figures and refuses when malformed (exit 2); `unit` refuses a REL unit (exit 2), as does `stripped` when the unit declares stripped functions (with none it reports nothing to check, exit 0); `globals-rows` gives candidate rows for a REL unit on the standard output only (a module global written `<module>:<offset>` in its section, read by the DOL scanner on a relocated image of the module; a target not confirmed by the REL's relocation table or an original branch is a TODO (exit 1), never a row, and a relocation the scan cannot apply is refused (exit 2)); the globals table and the build accept a REL row (`<module>:<offset>`), and none is listed yet; for a DOL unit, a row is given only when the original confirms it in every version: each S + A of our code's relocations to the target is a relocated access of the unit's original code, a branch target, or a relocated word of its own data, or the target is own data whose bytes (at least 8, not all zero) sit at the proposed address and occur nowhere else in their section; otherwise a TODO (exit 1) instead of a row (#85). Known limit (#85 stays open): the S + A is tested against the accesses of the whole unit, not those of the target, so a data external shifted by +4 or +8 in `externals` whose neighbour the unit also reaches by a relocated access still gives a row at the neighbour's address, and the output is read before it is copied into the globals table; own data of a REL unit relocated in its module is compared by `diff` with the module's relocation table (each relocated word through its table entry, S + A equal to the entry's target, the other bytes equal; an entry or a relocation with no counterpart, or a target in another module, is a difference), a table entry of another type than R_PPC_ADDR32 in a data section the unit places, or to a section the module does not have, is refused (exit 2), and `diff` refuses (exit 2) own data, of a REL unit or of the DOL, that runs past its section or whose relocated word runs past the object's end, never counting it as equal; and the skeleton does not support REL units; `tools/decomp_companion.py` (size and offset asserts and callee lists of a unit's clang companion); `tools/decomp_oracle.py cost --merge` (only the named rows of `guest_cost.tsv`); `tools/decomp_checks.py` (the light checks of a batch, chained, every version, including `matching.tsv` against a new measure with the original compiler and the reconstructed stripped functions (`tools/mwcc_match.py stripped`: marked in the source and in `matching.toml`, absent from the original, the unit's data all at their place in US and PAL); refuses `stale-shared` and `unknown` rows too; and `tools/decomp_skeleton.py` (the skeleton of a new DOL unit, US and PAL: source with the nearest unit's prelude, clang companion, `functions.tsv` rows, `matching.toml` entry, drafts from a matched sister or m2c; externals and sections stay TODO with `[hypothesis]` candidates in their comments (lowest referenced address per data section; referenced addresses with no map name), derived by `--derive` through `tools/mwcc_match.py` once every body is written (refused while a stub is left; it writes an entry to paste, never `matching.toml`), REL units are not supported), whose stubs, drafts, `[hypothesis]` candidates and TODOs all carry a marker (`SKELETON_TODO` for the TODOs) that the `skeleton` check of `tools/decomp_checks.py` refuses in any tracked decompiled source and in the game's `matching.toml`, while a TODO written by hand passes); `tools/decomp_progress.py --roadmap` / `--check-roadmap` (the figures quoted here). None of them is hashed by the oracle. `tools/mwcc_match.py` exits 1 only for a measured difference and 2 when nothing valid was measured (compiler failure, an object with no `.text` section, or another reported tool error; `tools/decomp_skeleton.py --derive` exits 2 the same way), so a failed compilation is never read as a non-matching function.
- **Measure**: `tools/decomp_progress.py` (per version and per module; partition in the `[decomp]` section of
  `games/chibi-robo/game.toml`) counts 3,772 functions to decompile (DOL 3,297 and 16 RELs 475; 1,910,996 bytes of
  code): 413 verified (10.94 %; 38,792 bytes, 2.02 %; DOL 413 of 3,297, 12.52 %, as the tool prints them), on both US and PAL, of which 65 are strict twins of another function (`tools/decomp_twins.py`, counted apart); 980 of 1,102 matchable functions match the original compiler's output in US and in PAL (`dobj.c` 16 of 16, `tev.c` 21 of 22, `cfile.cpp` 14 of 15, `lobj.c` 32 of 35, `mobj.c` 31 of 31, `aobj.c` 19 of 19, `texp.c` 19 of 22, `texpdag.c` 4 of 11, `debug.c` 3 of 3, `bytecode.c` 1 of 1, `class.c` 13 of 13, `hash.c` 1 of 1, `wobj.c` 16 of 16, `objalloc.c` 5 of 6, `list.c` 4 of 4, `memory.c` 5 of 5, `video.c` 8 of 8, `controller.c` 6 of 8, `initialize.c` 16 of 16, `mtx.c` 12 of 12, `util.c` 2 of 2, `quatlib.c` 2 of 2, `robj.c` 8 of 9, `cobj.c` 24 of 25, `tobj.c` 14 of 15, `fobj.c` 6 of 6, `shadow.c` 9 of 9, `displayfunc.c` 8 of 8, `object.c` 1 of 1, `random.c` 2 of 2, `archive.c` 3 of 3, `pobj.c` 13 of 15, `jobj.c` 27 of 33, `state.c` 15 of 15, `psdisp.c` 2 of 3, `psdisptev.c` 2 of 3, `rumble.c` 2 of 2, `id.c` 5 of 5, `particle.c` 6 of 8, `generator.c` 2 of 2, `psappsrt.c` 3 of 3, `pslist.c` 4 of 5, `axdriver.c` 8 of 10, `dvdsche.c` 2 of 2, `synth.c` 16 of 18, `game.cpp` 83 of 90, `xobjs.cpp` 35 of 36, `xobjmap.cpp` 1 of 1, `cscrnwipe.cpp` 14 of 16, `cptcldust.cpp` 3 of 3, `xobj.cpp` 8 of 10, `xobjcamera.cpp` 1 of 1, `xobjlight.cpp` 1 of 1, `xobjactor.cpp` 3 of 5, `xobjactor3.cpp` 6 of 8, `xobjactortoy.cpp` 6 of 7, `xobjactorjenny.cpp` 3 of 3, `xobjactormama.cpp` 3 of 3, `xobjactorpapa.cpp` 3 of 3, `xobjactortao.cpp` 4 of 4, `xobjattachment.cpp` 3 of 3, `xobjwireeff.cpp` 5 of 5, `xobjeffect.cpp` 6 of 7, `xobjsound.cpp` 2 of 2, `xobjitem.cpp` 7 of 8, `xobjleticker.cpp` 2 of 2, `xobjarmy.cpp` 2 of 2, `xobjspider.cpp` 3 of 4, `xobjspidersmall.cpp` 2 of 3, `xobjchr.cpp` 90 of 96, `xobjspiderboss.cpp` 1 of 2, `cxobj.cpp` 12 of 14, `sound.cpp` 3 of 3, `xobjdemo.cpp` 1 of 4, `cinterpolation.cpp` 4 of 4, `caminfo.cpp` 2 of 7, `ccameraactionmap2.cpp` 10 of 14, `globals.cpp` 30 of 33, `xobjchrmove.cpp` 17 of 19, `cpad.cpp` 3 of 3, `ctpl.cpp` 3 of 4, `cparticle.cpp` 1 of 1, `cmodelutil.cpp` 1 of 3, `ctrigon.cpp` 2 of 2, `cprimitive.cpp` 6 of 6, `ccircle.cpp` 3 of 3, `cutil.cpp` 18 of 25, `cheap.cpp` 6 of 6, `cobj.cpp` 16 of 24, `clight.cpp` 4 of 4, `ccamera.cpp` 8 of 9, `cgxstate.cpp` 16 of 17, `loadedmodule.cpp` 0 of 1, `cmemcard.cpp` 16 of 16, `fog.c` 0 of 1, `cdraw.cpp` 5 of 7, `menu.cpp` 10 of 13, `cmenu.cpp` 5 of 5, `menucursor.cpp` 6 of 13, `evt.cpp` 10 of 10, `msg.cpp` 1 of 2, `msg2.cpp` 8 of 10, `menustatus.cpp` 1 of 1, `menuitem.cpp` 1 of 1, `csprite.cpp` 1 of 1, `ctile.cpp` 1 of 1, `screentex.cpp` 1 of 1, `screentex8.cpp` 2 of 2, `screentex16.cpp` 1 of 1, `msgdraw.cpp` 1 of 1, `ccameraactionmap.cpp` 1 of 1, `ccameraactionchase.cpp` 3 of 3, `ccameraactionevt.cpp` 2 of 2, `ccameraactionscroll2.cpp` 2 of 2, `ccameraactioneye.cpp` 1 of 1, `ccameraactionanim.cpp` 2 of 2, `ccameraactionarea.cpp` 1 of 1, `cmotioncontrolcamera.cpp` 3 of 3), counted apart; 6 reconstructed stripped functions (removed by the original linker, rebuilt for the original compiler only so that a unit's data match; counted apart, checked by `tools/mwcc_match.py stripped`). Left out: 1,209 DOL functions (14 of the
  `.init` start-up section and 1,195 of the libraries: native replacement, or decision pending for THP) and 20 REL
  functions (the Metrowerks runtime's global destructor chain, in 10 modules).
  `--parity` (`tools/decomp_proof.py`, also `tools/decomp_functions.py check --parity`) says, per batch, whether each
  row's code is the same in US and PAL once addresses are masked, and warns on a difference with no version condition and
  no stated reason; every row is the same today, because the batches were chosen that way, so that 0 % says nothing of the
  game. Over the 3,708 functions still to decompile, 449 differ between US and PAL (12.1 %, and 42.4 % of their code
  bytes: 809,236 of 1,907,608), 3,249 are the same and 10 cannot be compared; game code 438 of 2,549, HSD 0 of 684, RELs
  11 of 475. Both shares are a floor: `same` ignores callees and taken addresses, writable data, indexed accesses, values
  reached through a `lis` on any path, and a field offset folded into the low half of an address, and a wrong address on a function
  with the same compared code reads `same` too. 42 of the 449 differ in size, which the table of functions cannot state
  with its single size column: enabling them takes a change of format as well as version conditions. The decision on
  keeping the US version at D3 rests on these figures. `--proof` tells a verified row
  whose code changed since its promotion: each promotion records a digest of the function's source unit in a local file,
  and a row with no digest (a fresh clone has none) reads as unknown, never as fresh. `fresh` does not cover callees in
  other units or the oracle's cases: the oracle report stays the gate. `check --parity --strict` refuses an enabled row
  that differs with no stated reason, and `--proof --require-fresh` refuses a row whose code changed since its promotion.
  Two planning views come with it, on both US and PAL: `--routes` gives, for each function no test run reached, the
  shortest static path from a reached function, the call site to take and whether the search was exhaustive, on static
  evidence only: it cannot see code outside a version's inventory or addresses computed in another way (1,208 DOL
  functions are reached in neither version; the 475 REL functions are not measured, which is not the same as not
  reached; a coverage file cut by under about 1 % goes unnoticed); `--closure` gives the share of functions with every
  transitive callee decompiled or native (an upper bound: 30.40 % US, 30.32 % PAL, mostly functions with no call at
  all) and what to decompile next.
- **PAL addresses**: 97 of the functions to decompile have no established PAL address yet, so they cannot count as
  decompiled in PAL: in the DOL, 22 placed by position only and 65 whose PAL size comes only from the code partition
  (both enabled per version, once the oracle has passed on PAL), and 1 ambiguous match; 9 in the RELs. The other PAL
  addresses come from the transposition of the US symbols and from the gap filling of
  `games/chibi-robo/symbols/GGTP01-gaps.tsv` (levels strong and graph); `tools/build.py` refuses to enable a function
  whose address and size are not established that way in each version.
- **HAL library (sysdolphin) names** (#46): 67 of the 757 functions of the HSD range are now named in the symbol maps,
  in US and PAL. Before, only 2 were named: the cbr_decomp names `THPSimpleAudioStop__Fv` and
  `THPSimpleAudioResume__Fv` (US `0x801B66EC` / `0x801B6700`), which sit in the middle of `dobj.c` in the Melee
  decompilation and are doubtful. 64 of the 65 new names come from the Melee decompilation (names only, with its
  maintainers' permission), checked against xd-decomp (CC0), plus `HSD_AudioInit` (named by one of the game's own
  error messages). A name is kept only when this game's code confirms it: an assertion found only in that function, or two calls to functions
  already named; 15 of them were read by hand in the US and PAL disassembly. 382 more matches are recorded as
  hypotheses in `games/chibi-robo/symbols/supplement.tsv`, outside the maps.
- A function counts as decompiled only once it is `verified`; one that already replaces its recompiled version but is
  not verified yet (`unverified`) is shown in a separate column.
  Counted apart and never added to the verified figure, 200 more functions have every reachable block compared with the
  original and no difference, in both US and PAL, but from too few distinct game states or, for some of their blocks,
  only from generated ones (`tools/decomp_oracle.py report --record-covered`). This shows no known difference; it does
  not verify them. The 200 were counted on the code of the thirteenth batch.
- **Oracle triage** (`tools/decomp_triage.py`, local, read-only): groups the oracle's stored differences of a label
  into classes (function, sort of difference, location with its field name, shape) without concluding on a cause;
  on the stored negative witnesses and the anomalies of batch 6 it finds the classes written by hand, in US and PAL.
- **Oracle extras plan** (`tools/decomp_extras.py`, local, read-only): from the build's static call closure, chooses
  the fewest extra oracle executables that expose every decompiled function hidden by a decompiled caller, writes one
  functions table per extra (`--write-tables`), and checks stored results (`--check-label`). Not hashed by the oracle;
  the over-approximation of virtual calls and the hiding rule are `[hypothesis]` until an extra measures them.
  A hidden function whose every way in passes through a function it calls directly (a cycle kept enabled) is
  reported as `UNCOVERABLE` (exit code 1): no extra executable can expose it, and the main executable does not compare
  it.
- **Class and exception-table scanners** (`tools/rtti_scan.py`, `tools/extab_scan.py`,
  [#42](https://github.com/Armandpro12/chibi-robo-pc/issues/42) points 3 and 4; see [Technical
  notes](guide/technical.md#optional-class-and-exception-table-scanners)): in both US and PAL, 241 vtables (203 in the
  DOL, 38 in 11 of the 16 REL modules), 227 classes with their inheritance, and about 1,040 virtual functions, each
  attached to the class that defines it (proposed names stay hypotheses, outside the symbol maps); 187 of the DOL's
  virtual functions per version are missing from Ghidra's function list. The exception tables give the exact bounds of
  380 (US) and 382 (PAL) functions, and none disagrees with the dtk symbols (US), the transposition (PAL) or Ghidra's
  function list. That confirms the reading of the index, not the bounds themselves: the checks are only partly
  independent (the symbol maps cover 3 entries; dtk names all the entries, which suggests it reads the same index;
  the PAL gap filler is fed with the index; only Ghidra's list is potentially independent, and whether its analysis
  uses the tables is not shown). 14 functions have cleanup actions. The REL modules have no exception tables.

### Follow-ups from D1

D1 is validated; these items are carried over to the start of D2.

1. **Floating-point unit off**: done (see "Floating-point unit off" above). Still open: a plain C++ call from one
   decompiled function to another does not go through the gateway, so once callers are decompiled the unit must be
   claimed the way the OS does it, before the first floating-point operation.
2. Measure what the replacement and write hooks cost per call, before the batches multiply them.

## Stage 3 — PS Vita port ⬜

A faithful port to the console (same behavior as the PC version), started once the game is decompiled. Multiplayer, the
technical remaster and mods come later and are ported to it in turn (C++ plugins probably cannot run there, to be checked).
Tracking: [#43](https://github.com/Armandpro12/chibi-robo-pc/issues/43). Free tools only, nothing from the game in the
package, and no protection is bypassed.

1. Feasibility note: CPU and memory budget, size of the extracted game, storage, which graphics API to use (GXM or vitaGL) and the
   estimated effort. Every figure is sourced or marked as a hypothesis (the console's specifications are not yet verified here).
2. Keep the core portable during the decompilation: platform, rendering, audio, input and saves are separate, with no dependency on
   Dawn, SDL or Windows outside their own backends.
3. A graphics backend of its own for the console (the PC one, Aurora on Dawn, does not exist there), prototyped on the title screen.
4. Build chain and a guided installation with the player's own disc image.
5. The game itself: input, audio, saves, rendering, loading, and native memory on the console's 512 MB.
6. Validation: reference scenarios, frame rate measured on the console, and a real test on a PS Vita.

## Stage 4 — Android port ⬜

A faithful port (same behavior as the PC version), right after the PS Vita port. Multiplayer, the technical remaster and mods are
ported to it in turn. Free and redistributable tools only, nothing from the game in the package, no protection bypassed, and the player
picks their own disc image on the device. Anything published (package, store, download page) needs the project owner's approval.

1. Feasibility note: target devices and versions, graphics API (Aurora on Dawn probably has a Vulkan backend, to be checked), CPU and
   memory budget, storage, file access and distribution rules, estimated effort. Every figure is sourced or marked as a hypothesis.
2. Core audit: platform, rendering, audio, input and saves stay separate (shared with the PS Vita audit).
3. Prototype of rendering and audio on the title screen.
4. Build chain: Android toolchain, packaging, signing (keys never in this repository), guided installation with the player's image.
5. The game itself: touch controls and gamepads, audio, safe saves, pause and resume, rendering, loading, native memory.
6. Validation: reference scenarios, frame rate and heat measured on real devices, and a real test on a device.

## Stage 5 — Multiplayer ⬜

Built in the second repository, so that this one stays faithful. Four ways to play: over a virtual private network (Tailscale first, other clients as widely as possible), over the Internet without
one, on a local network, and on the same screen. The milestones go from the broadest to the most specific:

1. Study what must be synchronized (player, objects, NPCs, scene state, area loading) and settle the open design questions.
2. Groundwork: in-game menu mechanism with a "Multiplayer" entry, automated two-instance test, reusable hooks and events.
3. A second player in the world (no network yet), the biggest unknown, so it comes first.
4. Generic network layer by IP address or machine name, tolerant of packet loss and latency, with a version check. It already covers
   any virtual private network and a local network with manual entry.
5. First real test between two PCs (messages only), to find firewall, packet size and Wi-Fi issues early.
6. A remote player mirrored from the network (position and animation).
7. Interactions: picked-up objects, actions, area changes, separate saves, disconnections.
8. Local-network discovery, and compatibility tests client by client for virtual private networks.
9. Same-screen play: separate inputs per player, shared or split camera.
10. Internet play without a private network (any hosted server needs the project owner's approval first).
11. Multiplayer balancing.
12. Full real tests on each mode.

## Stage 6 — Technical remaster ⬜

Right after multiplayer, in the same repository. Every improvement can be switched off to get the faithful
behaviour back.

- **Display**: free resolution and window, widescreen (16:9 and beyond) without stretching the image, and an unlimited frame
  rate by drawing between two steps of the game logic while the logic itself keeps its original pace. Whether the game allows
  this, and whether US and PAL share the same original rate, is to be checked in the decompiled code.
- **PC-style controls**: an in-game controls menu, actions named by what they do, mouse camera, button icons
  matching the device in use.
- **PC-style saves**: no more memory card wording or screens, several save slots, backup copies.
- **Separate audio volumes**: master, music, effects (and voices if possible).

## Stage 7 — Modding platform ⬜

After the technical remaster. The loader and file replacement stay portable, so that the PS Vita and Android versions can use them,
and the models and textures remaster reuses M1 to M3 for its extractor, its replacements and its HD pack.

| # | Milestone |
|---|---|
| M1 | Mod loader and mod manifests |
| M2 | Extractor: every game file to open formats |
| M3 | Replace any game file (textures, models, sounds, music, fonts, UI) |
| M4 | Text and translations, including new languages |
| M5 | Levels and event scripts |
| M6 | C++ plugins with a stable, versioned C API |
| M7 | Lua scripts in a sandbox |
| M8 | Documentation and example mods for modders |

## Stage 8 — Models and textures remaster ⬜

The last stage, built on the modding platform.

- **Remastered 3D models**: format documented, glTF export and import, replacement models loaded by the runtime.
- **Textures**: replacement textures through the modding platform.
- **Optional HD pack**: distributed separately (never in this repository), installed and verified by the installer; it is a mod of
  the modding platform.

## Known differences with Dolphin

Measured on the native build against Dolphin 5.0 (same inputs, scenes aligned by content). None of them is a
rendering or sound defect of the port that we know of; most come from the game's own random numbers or from the
timing of the simulated disc.

- **Disc timing.** The native disc model has no seek time. Verified: the silence the game leaves at the loop point of
  the title music follows the simulated disc speed, and it is 60 to 85 ms shorter than in Dolphin, which simulates a
  seek. Loading is also 2 to 3.6 times faster in the port, probably for the same reason. Which model is closer to the
  real console is unknown; a seek-time model could be added as an option.
- **Random sounds and animations.** Verified: the background of the title screen depends on the game's random
  generator (with the same seed on both sides the title scores 0.990 to 0.996 in SSIM), and so do the backyard
  ambient sounds, which depend on what happened before the scene. With the same generator state on both sides the US
  backyard plays the same sounds at the same instants (72 of 118 anchors identical to the sample, one periodic sound
  5 ms off); in PAL the gap is strongly reduced but only partly analysed. The ambient sounds of the living room still
  differ in small ways whose cause is not established. For the first seconds of the party, the random generator state
  was forced to the same value on both sides when the party module is loaded (US and PAL): the captured images and
  the audio did not change, so the random generator is not the cause there. The cause is not established; the
  remaining candidates are the game clock and the moment the loading ends.
- **Menus.** The scrolling background and the bouncing letters of the file menus are not in the same phase as in
  Dolphin; text and frames are identical. The cause is not established (probably an animation tied to the time since
  start-up).
- **Stretched viewport.** In the default `stretch` window mode the 3D image scores about 0.015 lower in SSIM than
  with `fit`; probably resampling, since Dolphin's frames are resized to compare them.
- **Video (credits).** Compared in both versions: same duration, and the sound is bit-identical in 99.8 to 99.9 % of
  the 5 ms blocks; both sides insert a few very short runs of zero samples (at most 1.2 ms) at different moments.
  In PAL the picture scores 0.937 to 0.95 in SSIM with the same picture and geometry; the gap is probably resampling
  (Dolphin dumps it at 640x468 instead of 640x528).
- **Video (basement, US and PAL).** Reached from a new game (scenario `basement-movie`): every frame of the silent movie
  is shown (PAL: 1150 frames in 46.0 s), picture SSIM 0.96 to 1.0 in the body of the movie against Dolphin (the fade-in pairs are unreliable). In Dolphin the movie repeats frames
  during its first ~23 s, and the music over it is close to, not identical with, the native one. Second movie: not yet.

## Known issues

- Player reports with late saves (US version):
  - **crashes** after a few minutes to 45 minutes of play (access violations). Not reproduced yet in scripted
    sessions of up to 50 minutes. In the first full crash report, the checks of `tools/crash_inspect.py` find no
    cause in the faulting instruction (a valid write that had succeeded at the same address four instructions
    earlier). This suggests, as a hypothesis only, a fault outside the program; more reports are needed before
    drawing any conclusion. Crash reports now identify the exact executable (file name, SHA-1, build commit), the
    processor and the faulting code bytes, without any local path, and `tools/crash_inspect.py` checks whether a
    fault is explained by its instruction. They also give the microcode and firmware versions, the graphics driver,
    the memory regions, the call stacks of every thread at the time of the fault, the last native events and log
    lines, and whether the same crash already happened on that computer; a watchdog writes a report when the game
    freezes. Its minidump is written from a snapshot of the process, so no thread stays suspended while it is
    written, which removes the lock deadlock found in tests (issue 36). A second report, from the same kind of
    machine, faulted at the same instruction: no software cause
    was found, and the crashing build was our current code. Two tools help players and testers tell an unstable
    machine from a bug: `tools/collect_diagnostics.cmd` (read-only, anonymized: hardware error events, BIOS,
    microcode, drivers, overlays, recent crash reports; nothing is sent) and `tools/cpustress/` (runs the
    recompiled-code instruction patterns on every core and checks every result; a PASS does not prove the
    processor is sound);
  - **large translucent shapes on the living-room floor**: checked, not a bug. They are the carpet texture plus a
    floor reflection the game draws on purpose; Dolphin shows the same in a matched view (US checked, PAL draw
    parameters confirmed but not compared);
  - **missing music**: in the places checked so far (the Chibi-House, the living room at night) the port plays
    exactly what Dolphin plays.
- An intermittent crash at the start of 3D rendering was seen early on; it has not been reproduced in 2,400
  launches of the release executables (1,200 per version), which does not prove it fixed.
- A few TEV color registers get other values than in Dolphin, because the game builds them partly from
  uninitialized stack memory and the native SDK functions do not leave the same bytes on the stack (issue 9). Checked:
  the values are the same from one run to the next, and frames do not change at all when that stack memory is
  filled with other bytes (US: menus, loading and 3D scenes; US and PAL: backyard), so these channels are not used
  there. Left as is.
- First-launch pause to compile graphics pipelines (issue 47): with an empty pipeline cache, about 37 s (US) or
  72 s (PAL) into a new or loaded game, the game asks for 143 new pipelines before one EFB-to-texture copy and waits
  for all of them, so that no draw is skipped. Aurora patch `0012` compiles them on several threads at high
  priority: on the 20-thread development machine the wait went from about 10 s to about 1.8 s (US and PAL), and
  under an artificial CPU load on 16 of the 20 threads from about 16 s to about 2 s (US and PAL, one run each);
  frames, sound and saves unchanged. A kept cache (later launches) avoids the wait, as before. Not measured on a
  machine with few cores or with the Vulkan backend. That Dawn is safe for concurrent pipeline creation under
  `ImplicitDeviceSynchronization` is assumed, not checked against its documentation (no crash in the measurement
  runs).
- The comparison with Dolphin is partial: images of the key scenes and sound of the title screen, party, living room
  and backyard in both versions, with the differences listed in "Known differences with Dolphin"; only the credits
  video and the basement video are compared, and the rest of the game is not.

## How changes are validated

Every code change goes through an automated A/B bench (images, audio and saves compared with native reference runs,
in PAL and US), a check that no hardware access remains and save round-trip tests. Reviews: a separate AI review agent
before each merge into `main`, and the project owner's validation at the end of each stage. The bench references and
the regression tests live in the project's local `tests/` folder, which is not published (it holds output of the
game).
