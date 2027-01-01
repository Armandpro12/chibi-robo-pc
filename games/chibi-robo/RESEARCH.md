# Chibi-Robo! (GameCube): research notes

Verified facts about the PAL and US executables of *Chibi-Robo!*, for anyone who decompiles, ports or analyses the game.

This document is dedicated to the public domain under CC0 1.0 (see `/LICENSES/CC0-1.0.txt`); it contains no game code or data.

Date: 2026-10-28.

## Contents

1. [Conventions and provenance](#1-conventions-and-provenance)
2. [Disc images and versions](#2-disc-images-and-versions)
3. [Main executable (DOL)](#3-main-executable-dol)
4. [REL modules](#4-rel-modules)
5. [Differences between PAL and US](#5-differences-between-pal-and-us)
6. [Nintendo SDK and other libraries](#6-nintendo-sdk-and-other-libraries)
7. [How SDK functions were identified](#7-how-sdk-functions-were-identified)
8. [Boot sequence and main loop](#8-boot-sequence-and-main-loop)
9. [Threads, alarms, interrupts and busy-waits](#9-threads-alarms-interrupts-and-busy-waits)
10. [Audio](#10-audio)
11. [Drawing (GX)](#11-drawing-gx)
12. [Memory card](#12-memory-card)
13. [Disc file formats](#13-disc-file-formats)
14. [Pitfalls for reimplementations](#14-pitfalls-for-reimplementations)
15. [Sources and credits](#15-sources-and-credits)
- [Appendix A. SDK functions unnamed in cbr_decomp](#appendix-a-sdk-functions-unnamed-in-cbr_decomp)
- [Appendix B. Game and HAL library functions](#appendix-b-game-and-hal-library-functions)
- [Appendix C. GX functions verified on 2026-10-19](#appendix-c-gx-functions-verified-on-2026-10-19)
- [Appendix D. Audio SDK functions verified on 2026-10-19](#appendix-d-audio-sdk-functions-verified-on-2026-10-19)

---

## 1. Conventions and provenance

**Versions**: `GGTE01` revision 0 (US) and `GGTP01` revision 0 (PAL). The Japanese and Wii releases were not studied.

**Addresses**: virtual, hexadecimal. Tables give the US address first, because `eavpsp/cbr_decomp` targets the US version. "US / PAL" in running text gives both.

**Every entry is verified.** Unconfirmed findings were left out. The tag says how each entry was checked:

| tag | meaning |
|---|---|
| `[verified: file]` | read directly from the disc image, the DOL or REL headers |
| `[verified: Ghidra]` | disassembly read in Ghidra |
| `[verified: ref]` | same function order, sizes and calls as the CC0 reference SDK sources in `cbr_decomp/decomp_dtk_main`, cross-checked in Ghidra (call graph and hardware register accesses) |
| `[verified: trace]` | observed at run time in our static recompilation, which executes the game's own code translated instruction by instruction, on US and PAL |
| `[verified: Dolphin]` | observed in the Dolphin emulator, or read in its source |
| `[verified: signatures]` | masked-code signatures (section 7) compared between the US and PAL DOLs |
| `[verified: REL relocations]` | read from the relocation tables of the 16 REL files |
| `[verified: scan]` | read from the DOL and REL files by `tools/rtti_scan.py` or `tools/extab_scan.py`, with the cross-check stated in the entry, on US and PAL unless the entry says that a check was made on one version only |

**Provenance**:
- Names from `cbr_decomp/decomp_dtk_main/config/GGTE01/symbols.txt` (CC0) are cited as such. The appendices list only functions that this file leaves as `fn_XXXXXXXX`.
- The unlicensed parts of `cbr_decomp` (repository root, `ChibiRobo_Dol_Inject/` and its Ghidra map) are not a source of this document; every name here was confirmed independently.
- Nothing in this document comes from the Melee decompilation (`doldecomp/melee`, no license file). Its maintainers allow reusing its function names (not its code or comments, https://github.com/doldecomp/melee/issues/3681#issuecomment-6375433261); such names appear only in the symbol maps (`games/chibi-robo/symbols/`, credited there). Here, HAL library functions are described by role, unless the game binary itself names them.
- No game data is reproduced: no code bytes, no tables, no text and no file contents from the game. Only names (including source file names and save file names), addresses, sizes and hashes, with layouts and behaviour described in our own words.

---

## 2. Disc images and versions

| | US (`GGTE01`) | PAL (`GGTP01`) |
|---|---|---|
| Revision | 0 | 0 |
| SHA-1 of the `.iso` | `9052f186411b49845323eaaeb014755bcf96321b` | `f321aa7fb1ae5101ec60f1bbca8184898142135a` |
| Files in the FST | 144 | 147 |
| SHA-1 of `sys/main.dol` | `103c68e107b691d905306ecb6bbc43ea44893157` | `d823451aab3e022eedde5bd0a9fac04aa7d51e2e` |
| Size of `main.dol` | 2,483,872 bytes | 2,512,000 bytes |
| Files in `qp.bin` (U8 archive) | 1,153 | 1,321 |
| Language folders in `qp.bin/bin/` | `e` | `e f g i s` |
| 50/60 Hz prompt at boot | no | yes |

All `[verified: file]`, except the 50/60 Hz prompt `[verified: Dolphin, trace]`.

---

## 3. Main executable (DOL)

Entry point `0x80005240` (`__start`) in both versions `[verified: file]`.

| segment | US address | US size | PAL address | PAL size |
|---|---|---|---|---|
| text0 (`.init`) | `0x80003100` | `0x2500` | `0x80003100` | `0x2500` |
| text1 (`.text`) | `0x80007880` | `0x1F5DE0` | `0x800078A0` | `0x1F87C0` |
| data0 | `0x80005600` | `0x1080` | `0x80005600` | `0x1080` |
| data1 | `0x80006680` | `0x1200` | `0x80006680` | `0x1220` |
| data2 | `0x801FD660` | `0x60` | `0x80200060` | `0x60` |
| data3 | `0x801FD6C0` | `0x20` | `0x802000C0` | `0x20` |
| data4 | `0x801FD6E0` | `0x124E0` | `0x802000E0` | `0x161E0` |
| data5 | `0x8020FBC0` | `0x4C640` | `0x802162C0` | `0x4CA60` |
| data6 (`.sdata`) | `0x80659EC0` | `0x1280` | `0x80660D40` | `0x12A0` |
| data7 (`.sdata2`) | `0x8065BD40` | `0x4220` | `0x80662BE0` | `0x44C0` |
| BSS (whole range) | `0x8025C200` | `0x4040F0` | `0x80262E00` | `0x404638` |

All `[verified: file]`.

**Register bases** set by `__init_registers` `[verified: Ghidra]`:

| | US | PAL |
|---|---|---|
| r1, initial stack top (end of BSS + 64 KiB) | `0x806702F0` | `0x80677438` |
| r2, `_SDA2_BASE_` (data7 + `0x8000`) | `0x80663D40` | `0x8066ABE0` |
| r13, `_SDA_BASE_` (data6 + `0x8000`) | `0x80661EC0` | `0x80668D40` |

**BSS zones** cleared by `__init_data` `[verified: Ghidra]`:
- US: `0x8025C200`+`0x3FDCB0`, `0x8065B140`+`0xBF8`, `0x8065FF60`+`0x390`;
- PAL: `0x80262E00`+`0x3FDF30`, `0x80661FE0`+`0xBF8`, `0x806670A0`+`0x398`.

**Inside text0** `[verified: Ghidra]`:
- `0x80003154`–`0x80005088` holds the TRK debugger's interrupt vector table, mostly zero padding. It is copied onto the exception vectors only if `InitMetroTRK` runs, which never happens on a retail console.
- `_rom_copy_info` at `0x80005544` has 10 entries, all with source = destination: `__init_data` copies nothing. `_bss_init_info` at `0x800055C8` lists the 3 BSS zones.

**OS tables in low memory** `[verified: Ghidra]`: exception handlers at `0x80003000` (15 pointers), interrupt handlers at `0x80003040` (32 pointers), linked-module list at `0x800030C8` (head, tail; name table at `0x800030D0`).

**Global game object** `[verified: Ghidra]`: `CGame` (constructor `__ct__5CGameFv`, named in `cbr_decomp`) is at US `0x8025C400` / PAL `0x80263000` (start of BSS + `0x200`). Its vtable pointer is at +`0x3334` (US) / +`0x333C` (PAL) and points to US `0x8020FC80` / PAL `0x8021638C`.


**Exception tables** `[verified: scan]` (`tools/extab_scan.py`; extab layout as decoded by cwextab, MIT OR Apache-2.0):

| | US | PAL |
|---|---|---|
| `extab` | `0x80005600`-`0x80006680` | `0x80005600`-`0x80006680` |
| `extabindex` (12-byte entries) | `0x80006680`-`0x80007850`, 380 entries | `0x80006680`-`0x80007868`, 382 entries |
| `_eti_init_info` (one record, then 0) | `0x80007850` | `0x80007868` |
| code range of the record | `0x80150E78` + `0x66B10` | `0x80153728` + `0x66B5C` |

- The bounds (start and size) of every indexed function are identical to Ghidra's function list (both versions), to the `cbr_decomp` symbols (US) and, in PAL, to the US functions transposed to PAL (380 of the 382 entries; the other two are not placed by the transposition). The symbol maps (`games/chibi-robo/symbols/<ID>.map`, named functions only) cover 3 of the 380 / 382 entries and agree on those 3; the other entries are absent from them. Zero disagreement.
- How independent these checks are: the agreement with `cbr_decomp` and with the transposition confirms that the index is read correctly, not that the bounds are right in some absolute sense. `cbr_decomp` names all 380 US entries (`@etb_` and `@eti_` symbols), which suggests that it takes its bounds from the same index (not verified: the source of decomp-toolkit was not available). In PAL, 349 of the 382 entries are placed by the transposition proper and 31 by gap rows, whose gap filler is given the exception index of both DOLs (`tools/symbols.py`): for those 31 the agreement is partly circular. Ghidra's function list is the only potentially independent source: the Ghidra project was imported with an earlier symbol map of 398 (US) / 397 (PAL) functions, of which only 3 have an entry, and our import scripts do not read the exception tables; whether Ghidra's own analysis uses them is not shown.
- The saved-register counts of each entry's flags (bits 11-15: GPRs, bits 6-10: FPRs) equal what the function's prologue stores, for every entry (`stmw`, `stw` or `stfd` relative to r1, or a call to a `_savefpr_N` / `_savegpr_N` ladder through r11). Every indexed function opens a stack frame.
- 14 functions have cleanup actions (US `0x80150E78`, `0x80150EEC` (`__dl__FPv`), `0x80150FBC` (`__construct_array`), `0x80151EAC`, `0x801522BC`, `0x801524CC`, `0x8018D43C` (53 PC ranges), `0x801950C8`, `0x801968BC`, `0x801A0304`, `0x801A211C`, `0x801A4428`, `0x801A50B8`, `0x801A57C0`; PAL `0x80153728`, `0x8015379C`, `0x8015386C`, `0x8015475C`, `0x80154B6C`, `0x80154D7C`, `0x8018FCA4`, `0x80197930`, `0x80199124`, `0x801A2B7C`, `0x801A4994`, `0x801A6CA0`, `0x801A7930`, `0x801A8038`). Every destructor their actions name is a function start.
- The two PAL-only entries, `0x801AA6D4` and `0x801AB0EC`, are functions that the US-to-PAL transposition does not place.
- Inside the code range, 601 (US) / 598 (PAL) functions with a stack frame have no entry: tables exist for only part of the functions of that range; why was not established.
- No REL module has an exception table: no `_eti_init_info` record and no index-shaped data in any module after relocation.

**C++ classes (RTTI) and vtables** `[verified: scan]` (`tools/rtti_scan.py`):
- Layout, as measured. A vtable is a word holding the address of an RTTI object, a word that is 0 in all 241 vtables, then one word per slot: a code address, or 0 (6 slots; further zero words at the end of 10 vtables in US / 26 in PAL, 83 / 102 words, cannot be told apart from padding and are left out of the 4,033 slots). An RTTI object is 8 bytes: the address of the class name (a plain C string) and 0 or the address of a list of pairs of words ended by a 0 word. The first word of a pair is the address of another RTTI object; the second word is 0 in all 500 pairs of the 258 lists (none is non-zero). Every list contains the list of each of its entries (282 / 282 links in the DOL, 286 / 286 with the RELs, both versions): the lists hold every ancestor, not only the direct parent. What these words mean (a `this` adjustment, a pure virtual function, the offset of a base) is not established; the tool documentation states those readings as hypotheses.
- DOL: 203 vtables (US `0x8020FC80`-`0x80258A3C`, PAL `0x8021638C`-`0x8025F55C`), all referenced by code; 353 RTTI objects reached from them, 220 class names (19 names have more than one RTTI object; 17 classes have no vtable of their own), inheritance depth up to 5, no template names. The REL modules add 38 vtables (11 modules) and 7 class names. Same classes and same vtable lengths in both versions (4,033 slots, trailing zero words left out).
- Every function in a vtable slot is a function start of the `cbr_decomp` symbols (US: 1,038 / 1,038). 187 of them (in the DOL, each version) are absent from Ghidra's function list: functions reached only through a vtable, which Ghidra's analysis does not create (e.g. US `0x8000A4B8`, a `blr`-ended leaf in `CGame`'s vtable).
- Slot 0: in 202 (US) / 209 (PAL) of the 241 vtables, the slot-0 function is the only one of the vtable's slot functions whose code forms the address of its own vtable (39 vtables in US / 29 in PAL have no such function; 3 in PAL have slot 0 and one other). That is what a destructor does (it stores the vtable pointer into the object), but it is confirmed as a destructor only for `__dt__5CGameFv` (US `0x80007880` / PAL `0x800078A0`), which stores `CGame`'s vtable (US `0x8020FC80` / PAL `0x8021638C`) into the object `[verified: Ghidra]` (disassembly), and for the functions that already have a destructor name in our symbol maps (4 in US, 3 in PAL), all of which are in slot 0. For the other vtables, that slot 0 is a destructor is not established.
- One PAL difference: `XObjSpider` has its own function in slot 30 of its vtable; in US it inherits `XObj`'s.
---

## 4. REL modules

The 16 modules are stored in `qp.bin` under `rel/` `[verified: file]`:
- REL version 3, one code section (section 1), four or five data sections.
- Each module imports only from itself and from the DOL (module 0): no module depends on another.
- Names, ids and BSS sizes are the same in both versions, but all 16 files differ.
- In every module, `_unresolved`, `_epilog` and `_prolog` are contiguous: epilog = prolog − `0x48`, unresolved = prolog − `0x100`.

| file | id | code size US / PAL | BSS | `_prolog` offset in section 1, US / PAL | relocations against (self, DOL), US / PAL |
|---|---|---|---|---|---|
| `ahk.rel` | 1 | `0x5CC` / `0x5CC` | `0xDD4` | `0x514` / `0x514` | 60, 16 / 60, 16 |
| `hori.rel` | 2 | `0x748` / `0x748` | `0x11C` | `0x690` / `0x690` | 127, 20 / 127, 20 |
| `shun.rel` | 3 | `0x3604` / `0x3618` | `0x8CC` | `0x1F00` / `0x1F14` | 536, 210 / 536, 212 |
| `stage01.rel` | 4 | `0x5DD0` / `0x5D44` | `0x708` | `0x48E4` / `0x48E4` | 790, 235 / 778, 230 |
| `stage02.rel` | 5 | `0x8944` / `0x8870` | `0x19EC` | `0x888C` / `0x87B8` | 1597, 528 / 1577, 520 |
| `stage03.rel` | 6 | `0x1878` / `0x1900` | `0x109C` | `0x17C0` / `0x1848` | 253, 99 / 263, 103 |
| `stage04.rel` | 7 | `0x2968` / `0x28DC` | `0x3C8` | `0x1F0` / `0x1F0` | 532, 102 / 520, 97 |
| `stage06.rel` | 8 | `0x808` / `0x808` | `0x3B0` | `0x414` / `0x414` | 109, 28 / 109, 28 |
| `stage07.rel` | 9 | `0x4F78` / `0x4F78` | `0x70` | `0x2748` / `0x2748` | 948, 296 / 948, 296 |
| `stage08.rel` | 10 | `0x1C0` / `0x1C0` | `0x0` | `0x108` / `0x108` | 17, 5 / 17, 5 |
| `stage09.rel` | 11 | `0x23A8` / `0x231C` | `0x408` | `0xD5C` / `0xD5C` | 370, 84 / 358, 79 |
| `stage11.rel` | 12 | `0x27C` / `0x27C` | `0x0` | `0x1C4` / `0x1C4` | 24, 7 / 24, 7 |
| `stage16.rel` | 13 | `0x2E4` / `0x2E4` | `0x4` | `0x22C` / `0x22C` | 29, 10 / 29, 10 |
| `stage17.rel` | 14 | `0x27C` / `0x27C` | `0x0` | `0x1C4` / `0x1C4` | 24, 7 / 24, 7 |
| `stage18.rel` | 15 | `0x600` / `0x600` | `0x368` | `0x20C` / `0x20C` | 83, 17 / 83, 17 |
| `stage20.rel` | 16 | `0x2DC` / `0x2DC` | `0x4` | `0x224` / `0x224` | 32, 9 / 32, 9 |

**How the game loads a module** `[verified: Ghidra, US and PAL]`:
- The **scene loader** (US `0x8006EE24` / PAL `0x80070C70`) is a state machine run from the `CGame` update method (vtable +`0x14`). For a scene it builds the path of a data file in the language folder (`bin<lang>/<scene>.bin`) and the path of the module (`rel/<module>.rel`). The language comes from a byte of `CGame` (PAL +`0x3320`).
- Module names come from a scene table (PAL `0x8022AE44`, 16-byte entries). Scenes 28 and 29 use the module of scene 7.
- The **module loader** (US `0x801A92C4` / PAL `0x801ABBC0`) is the only caller of `OSLink`:
  1. it reads the whole `.rel` file into a heap buffer through the game's file object;
  2. if the header's `bssSize` (+`0x20`) is not zero, it allocates the BSS separately, rounded up to 32 bytes;
  3. it calls `OSLink(module, bss)` (never `OSLinkFixed`: relocation tables are kept) and stores both pointers;
  4. it calls the prolog (header +`0x34`) with r3 = −1, r4 = 0, r5 = 0.
- The **unloader** (US `0x801A923C` / PAL `0x801ABB38`) calls the epilog (header +`0x38`), then `OSUnlink`, then frees the BSS and the module.
- Modules therefore live at heap addresses chosen at run time, not at fixed addresses.
- Only `stage02`, `stage03` and `stage09` call sound code, and always through the HAL sound library, never AX, AI or DSP directly `[verified: REL relocations]`.

---

## 5. Differences between PAL and US

**Address shifts** (PAL address = US address + shift). Code from `0x80003100` to the start of text1 is at the same address in both versions `[verified: Ghidra + identical masked code]`.

| area | shift |
|---|---|
| start of text1 | +`0x20` |
| `CGame` constructor | +`0x2C0` |
| `main` | +`0x2D4` |
| scene loader | +`0x1E4C` |
| save manager | +`0x1F5C` to +`0x1F9C` |
| object-loader threads | +`0x280C` |
| TRK, MSL, OS, EXI, SI, DVD, VI | +`0x28B0` |
| PAD, start of AI | +`0x2874` |
| rest of AI, AR, ARQ, AX, AXFX, DSP, CARD, GX | +`0x2868` |
| game C++ drawing framework around US `0x801A0000` | +`0x2878` |
| HAL graphics, module loader, memory-card wrappers, THPSimple | +`0x28FC` |
| HAL sound, microphone driver, `THPInit` | +`0x29F4` |

**Version-only functions** `[verified: Ghidra]`. They explain the shifts inside the SDK:
- US only:
  - `VIGetDTVStatus` (US `0x80172AF4`, `0x3C` bytes, called by the game at US `0x8001C2C4`). It moves the shift from +`0x28B0` (VI) to +`0x2874` (PAD).
  - `AIReset` (US `0x80174C90`, `0xC` bytes). It moves the shift from +`0x2874` to +`0x2868`.
  - `OSGetProgressiveMode` / `OSSetProgressiveMode` (US `0x80169808` / `0x80169878`).
- PAL only: `OSSetEuRgb60Mode` (PAL `0x8016C194`, `0xA4` bytes) and the `0x70`-byte function just before it (PAL `0x8016C124`). Same total size as the US progressive-mode pair, so no shift.

**SDK code is identical** in both versions once address-dependent fields are masked: the 390 SDK function signatures computed on both DOLs are equal `[verified: signatures]`.

**Transposing `cbr_decomp` names to PAL** (by masked code, neighbourhood and call graph) `[verified: Ghidra]`:
- 375 of the 376 named DOL functions were found in PAL (five more dtk entries are placeholders, `fn_0x<address>` or `fn_<address>` plus a mangled suffix, and are not counted as names); 486 of 495 REL functions.
- The 15,720 `bl` calls between transposed functions all point to the expected function in PAL.
- The resulting PAL maps are in `games/chibi-robo/symbols/` (names and addresses only).

**PAL addresses of the functions the transposition did not find** (`tools/symbols.py chibi-robo gaps`, output `games/chibi-robo/symbols/GGTP01-gaps.tsv`) `[verified: checks on the PAL call graph and data words, recomputed by an independent script with its own DOL parser]`:
- Method: the DOL functions keep their order between versions, so each function left without a PAL address is placed between its two found neighbours, by dynamic programming over candidate starts with masked-code similarity. A placed range may not hold a Ghidra function entry or an exception-index entry strictly inside it. Each placed function is then checked: same callers, same callees, same number of references from data words, same instruction before its start and at its end.
- All 357 functions left by the transposition (344 without a candidate, 13 with several) are resolved: 294 pass every check with a masked similarity of at least 0.80, 36 pass every check with a lower similarity, 22 keep their callers, data references and boundaries but call a different set of functions in PAL (code changed between versions).
- Five US functions have no PAL counterpart (no byte left for them between their neighbours): the four SDK functions listed above (`VIGetDTVStatus`, `AIReset`, `OSGetProgressiveMode`, `OSSetProgressiveMode`) and a 4-byte empty function at US `0x80058760`; the next function (US `0x80058764`, PAL `0x8005A260`) is 4 bytes longer in PAL.
- The placed functions do not cover all the PAL code: seven PAL code ranges (address+size) have no US counterpart: `0x8001DDA0`+0x38, `0x800869E8`+0xF4, `0x800EC9B4`+0x3C, `0x8016C124`+0x114, `0x801AA6D4`+0x7C, `0x801AB0EC`+0x7C, `0x801E8CC0`+0xF8. The other gaps between placed functions are zero padding, or exist in both versions: a lone `blr` after `InitMetroTRK` (US `0x8014F5C4`, PAL `0x80151E74`) and the two `.init` data ranges.
- The same layout gives a PAL size for the 65 functions found by the transposition whose code differs. For 58 of them every check above passes. For 7 (US `0x8001F97C`, `0x800902A4`, `0x801070A4`, `0x801361C4`, `0x80136A54`, `0x80137EB8`, `0x8013801C`) the callees or the data references differ between the versions, so their PAL size is not established.

**Exception index** `[verified: parsed from both DOLs, compared with symbols.txt]`: the CodeWarrior table `extabindex` ({function, size, extab entry} triples) lists 380 functions in US, every size equal to the one in `symbols.txt`, and 382 in PAL: the 380 counterparts plus the PAL-only functions at `0x801AA6D4` and `0x801AB0EC` (0x7C bytes each).

**Layout facts of the compiled code** (same code in both versions; class and function names from cbr_decomp `decomp_dtk_main`, CC0):
- The 16-byte `CVec` holds three floats at 0, 4 and 8 and its vtable pointer at 0xC: the function at US `0x800A2C48` / PAL `0x800A5078` (named `fn_800A2C48` in cbr_decomp) loads three floats from the object passed in `r4` and stores them at 0, 4 and 8, and the vtable address at 0xC `[verified: disassembly of both versions]`. The `CVec` vtable (US `0x80210314`, PAL `0x80216A20`, 0xC bytes) holds the type descriptor, a zero offset and the destructor.
- The function at US `0x800A2E2C` / PAL `0x800A525C` (named `fn_800A2E2C` in cbr_decomp) takes a `CVec` pointer and copies the three float members with integer word loads and stores (`lwz`/`stw`), not float ones, then stores the vtable address at 0xC `[verified: disassembly of both versions]`.
- The HSD code reads these fields of a `GXRenderModeObj`: `aa` at offset 0x19, `sample_pattern` at 0x1A and `vfilter` at 0x32, and passes them to `GXSetCopyFilter` (US 0x801CB8D8 / PAL 0x801CE1D4) `[verified: disassembly of both versions]`. The offsets are what was measured; the size of the enumeration types is not.

**Behaviour** `[verified: Ghidra]`:
- PAL asks for 50 or 60 Hz at boot. Choosing 60 Hz switches the video mode to EuRGB60, 59.94 Hz `[verified: trace]`.
- The frame limiter divides by a variable in PAL (initial value 50) and by the constant 60 in US (section 8).

---

## 6. Nintendo SDK and other libraries

**Dolphin SDK `0x2301`** `[verified: file]`. Each library's init function registers a release banner with `OSRegisterVersion`. Banner build dates: OS and GX, 10 November 2004; EXI, SI, DVD, VI, PAD, AI, AR, ARQ, AX, DSP and CARD, April 2004; THP, January 2004.

**Library init functions**, named from their banner `[verified: Ghidra]`:

| function | US | PAL |
|---|---|---|
| `EXIInit` | `0x8015EC0C` | `0x801614BC` |
| `SIInit` | `0x8016024C` | `0x80162AFC` |
| `OSInit` | `0x801614DC` | `0x80163D8C` |
| `DVDInit` | `0x8016DC60` | `0x80170510` |
| `VIInit` | `0x80171180` | `0x80173A30` |
| `PADInit` | `0x80173848` | `0x801760BC` |
| `AIInit` | `0x80174B24` | `0x80177398` |
| `ARInit` | `0x8017524C` | `0x80177AB4` |
| `ARQInit` | `0x80176D84` | `0x801795EC` |
| `AXInitEx` | `0x80176F74` | `0x801797DC` |
| `DSPInit` | `0x8017CDCC` | `0x8017F634` |
| `CARDInit` | `0x8017E97C` | `0x801811E4` |
| `GXInit` | `0x801848D0` | `0x80187138` |
| `THPInit` | `0x801FD144` | `0x801FFB38` |

**Other libraries in the DOL**:
- AXFX: HAL calls `AXFXSetHooks` `[verified: Ghidra]`.
- The THP sample player (`THPSimple`), linked into the game `[verified: Ghidra]`.
- Movies are started by the `movie` command of the stage event scripts. The credits stage (10) plays its movie as
  soon as it starts, with no condition; the basement stage (3) plays its silent movie inside the event of the socket
  on the big robot, the first time Chibi-Robo plugs into it (a story flag that a new game has not set yet)
  `[verified: US scripts read with unplug, both movies reached by test in US; the basement movie also reached by test
  in PAL, where it is the 25 fps file: 1150 frames shown in 46.0 s at 50 Hz]`.
- No SDK function is in the REL modules `[verified: REL relocations]`.

**Other code** `[verified: file]`:
- **Metrowerks CodeWarrior runtime**, MSL C library, and the TRK debug kernel (inactive on a retail console).
- **HAL Laboratory's sysdolphin library (HSD)**. Its strings name it and its source files, for example `displayfunc.c`, `initialize.c`, `objalloc.c`, `memory.c`, `particle.c`, `psdisp.c`, `pobj.c`, `shadow.c`, `axdriver.c`, `devcom.c` and `dvdsche.c`.
- **Game code in C++**, with source names such as `game.cpp`, `sound.cpp`, `xobjs.cpp`, `cfont.cpp`, `cfile.cpp`, `cobj.cpp` and `cparticle.cpp`.
- **A GameCube Microphone driver** that is not part of the reference SDK sources (section 9).

**Empty debug output in this release build** `[verified: Ghidra]`. `OSReport` (US `0x8001580C` / PAL `0x80015ACC`), `DBPrintf`, `MWTRACE` and the DSP library's debug printf (US `0x8017D010` / PAL `0x8017F878`) only save their argument registers and return. All four have the same code. `OSPanic` (US `0x80163F80` / PAL `0x80166830`) is real: it prints through MSL's `vprintf` and halts.

**SDK functions not linked into this DOL** (useful when splitting translation units) `[verified: Ghidra + ref]`:
- OS:
  - `OSJoinThread`, `OSDetachThread`, `OSSetThreadPriority`, `OSGetThreadPriority`, `OSSetSwitchThreadCallback`;
  - all of `OSMutex.c` except `__OSUnlockAllMutex`;
  - `OSJamMessage` and the condition-variable functions.

  `OSLinkFixed` is never called.
- CARD:
  - `CARDProbe`, `CARDGetResultCode`, `CARDGetEncoding`, `CARDGetMemSize`, `CARDGetSerialNo`;
  - `CARDFastOpen`, `CARDFastDelete*`, `CARDRename*`, `CARDGetAttributes`/`SetAttributes`, `CARDCancel`;
  - `CARDFormatAsync` (`CARDFormat` calls the region formatter directly), `CARDGetStatusEx`/`SetStatusEx`, `CARDGetXferredBytes`.
- GX:
  - `GXSetDrawSync`, `GXReadDrawSync`, `GXPeek*`, `GXPokeARGB`, `GXPokeZ`;
  - `GXGetFifoPtrs`, `GXGetFifoStatus`, `GXSaveCPUFifo`, `GXPreLoadEntireTexture`;
  - the `GXRead*Metric` functions.

  There is also no callable `GXPosition*`, `GXColor*`, `GXTexCoord*`, `GXNormal*`, `GXMatrixIndex*` or `GXEnd` (section 11).

---

## 7. How SDK functions were identified

1. **Starting point**: the dtk symbols of `cbr_decomp` (US, CC0): 4,506 function bounds, about 376 non-automatic names.
2. **Library inits**: named from their `OSRegisterVersion` banner (section 6).
3. **Rest of the SDK**: matched against the CC0 reference sources in `cbr_decomp/decomp_dtk_main/src/Dolphin/`. The linker keeps the order of the functions of each source file, so each file was aligned with the DOL by function order and size. Each match was then confirmed by the call graph, by the hardware registers the function touches, and often by reading the disassembly.
   - Static functions are written `name@file`, for example `AlarmHandler@dvdlow`.
   - All 427 function sizes we measured agree with the `cbr_decomp` bounds.
4. **AX** has no reference source in `cbr_decomp`. Only the AX names confirmed by behaviour are listed in appendix A: callbacks seen in the call chain, and the 16 `AXSetVoice*` functions, identified by the voice-parameter-block field and sync bit each one writes.
5. **Signatures** find the same functions in another version or another game. A signature is the function size plus a CRC-32 of its 32-bit words after masking every address-dependent field:
   - the displacement of `b`/`bl`, and of `bc` when it leaves the function;
   - the immediate of `lis`;
   - offsets relative to r2, r13 or a register loaded by `lis`, including `ori`/`oris` on such a register;
   - the displacement of `psq_l`/`psq_st`.
6. **Ambiguous signatures**: small functions often have identical masked code `[verified: signatures]`. The known groups are:
   - `OSGetArenaHi`, `OSGetArenaLo`, `VIGetRetraceCount` and `ARGetSize`;
   - `OSGetCurrentThread`, `OSGetCurrentContext` and `OSGetPhysicalMemSize`;
   - the callback setters `VISetPreRetraceCallback`, `VISetPostRetraceCallback`, `AIRegisterDMACallback`, `ARRegisterDMACallback`, `AXRegisterCallback`, `GXSetBreakPtCallback`, `GXSetDrawSyncCallback` and `GXSetDrawDoneCallback`;
   - `ExternalInterruptHandler` and `DecrementerExceptionHandler`;
   - `Config24MB` and `Config48MB` (they differ only by masked constants);
   - `OSReport` and the three other empty printf functions;
   - `__init_user`, `_ExitProcess` and `OSGetResetSwitchState`.

   Resolve them by anchoring on a unique neighbour from the same source file. For example, `VIGetRetraceCount` directly follows `VISetBlack`.

---

## 8. Boot sequence and main loop

**From `__start` to `main`** `[verified: Ghidra; identical in both versions]`:
1. `__init_registers`: r1, r2, r13 (section 3).
2. `__init_hardware`: enables floating point, then `__OSPSInit`, `__OSFPRInit`, `__OSCacheInit`.
3. `__init_data`: the no-op ROM copies and the 3 BSS zones.
4. Debugger check through BI2 (`0x800000F4`): `InitMetroTRK` runs only on development hardware.
5. Argument relocation if BI2 provides arguments (otherwise argc = argv = 0), then `DBInit`.
6. `OSInit` (US `0x801614DC` / PAL `0x80163D8C`), in this order:
   1. exception vectors (`OSExceptionInit`), system call vector;
   2. alarms, module list, interrupts, reset-button handler (interrupt 22);
   3. contexts, caches, `EXIInit`, `SIInit`, SRAM, threads;
   4. DSP bootstrap (`__OSInitAudioSystem`), memory protection, OS banner;
   5. `DVDInit`, `DVDInquiryAsync`.
7. `__init_user` → `__init_cpp`: static constructors, including the global `CGame`.
8. `main(argc, argv)`. `main` never returns.

`OSExceptionInit` is the only self-modifying code in the DOL `[verified: Ghidra]`. It writes the exception number into an instruction of its vector template inside the DOL, copies the template to `0x80000x00`, then restores the instruction.

**`CGame` vtable slots used by `main`** `[verified: Ghidra]`:

| slot | US | PAL | what `main` does with it |
|---|---|---|---|
| +`0x0C` | `0x80013580` | `0x8001375C` | `ParseStageData__5CGameFiPc` (`cbr_decomp`), called with (argc, argv) |
| +`0x10` | `0x80012A8C` | `0x80012C08` | called once: initialises every subsystem (below) |
| +`0x14` | `0x80011BD8` | `0x80011D00` | called every frame; runs the scene loader |
| +`0x18` | `0x8000FACC` | `0x8000FB30` | called every frame with the number of elapsed video fields |
| +`0x1C` | `0x8000DFA8` | `0x8000DFE4` | called every frame, after +`0x18` |
| +`0x28` | `0x8000A4B8` | `0x8000A4D8` | frame interval (below) |

**Initialisation** (vtable +`0x10`), in order `[verified: Ghidra]`:
1. System init (US `0x8001D8C0` / PAL `0x8001DCA4`):
   - sets the paired-single quantisation registers GQR2 to GQR5;
   - calls `srand(OSGetTick())`;
   - sets up the arena;
   - calls the HAL system init (US `0x801CA87C` / PAL `0x801CD178`). That function calls `DVDInit`, `GXInit`, the HAL video init (US `0x801CBE78` / PAL `0x801CE774`, which calls `VIInit` and `VIGetTvFormat`), then `VIWaitForRetrace`.
2. `ARInit`, `ARQInit`.
3. The HAL pad init (US `0x801CD714` / PAL `0x801D0010`), which calls `PADInit`.
4. Three OS stopwatches, used by `main`.
5. `AIInit`, then the HAL sound path to `AXInit`.
6. The save manager init (US `0x8008A2A8` / PAL `0x8008C244`): `CARDInit`, then a CARD library setting call (US `0x8017EE40` / PAL `0x801816A8`) with `TRUE`.
7. Many game inits: the microphone driver init, the game's AI DMA callback and `AIStartDMA`, and at the end the THP player init (`THPInit`).

`srand` and `rand` (MSL) are at US `0x80158A0C` / `0x80158A14` and PAL `0x8015B2BC` / `0x8015B2C4`. `rand` is the classic ANSI linear congruential generator returning 15 bits `[verified: Ghidra]`. The seed comes from the time base, so the random parts of the title screen depend on boot timing. Fix the seed at `srand` to get reproducible runs `[verified: trace]`.

**`main`** (US `0x80015644` / PAL `0x80015918`) `[verified: Ghidra, both versions]`:
1. Calls vtable +`0x0C`, then +`0x10`, then a HAL video function with 0.
2. Loop head (US `0x800156C8` / PAL `0x80015994`): `VIWaitForRetrace`.
3. Elapsed fields = `VIGetRetraceCount()` − the value saved at the previous frame (`CGame`+`0x1B08` US / +`0x1B0C` PAL), capped at 4.
4. Resets and starts the three stopwatches. Calls the HAL end-of-frame function (US `0x801CBAFC` / PAL `0x801CE3F8`), then reads stopwatch 1. Calls a game function with (`CGame`+`0x1904`, elapsed fields).
5. Calls vtable +`0x14` and +`0x18`, then reads stopwatch 2. Calls +`0x1C`, then reads stopwatch 3.
6. **Frame limiter, a busy-wait.** With interval = vtable +`0x28`, it spins on `VIGetRetraceCount()` until `count − start ≥ interval × 60 / divisor − 1` (unsigned).
   - US: the divisor is the constant 60. Loop at `0x800157F4`–`0x80015804`.
   - PAL: the divisor is the word at r13 − `0x7FF4` (PAL `0x80660D4C`), whose initial value is 50 `[verified: file]`. Loop at `0x80015AA8`–`0x80015AC4`.

**Frame interval**, vtable +`0x28` `[verified: Ghidra, both versions]`. It returns 1 if the word at `CGame`+`0x472C` is between 1 and 14, or if the word at `CGame`+`0x4930` is between 1 and 22; otherwise 2. The game runs at 30 frames per second, and at 60 while one of these fields is in range. Dolphin's "60 FPS" patch replaces the last instruction before the return (US `0x8000A518` / PAL `0x8000A538`) so that the function always returns 1 `[verified: Ghidra + Dolphin's GameSettings files]`.


### Stages and save restore

PAL addresses were found by masked instruction matching against US, then confirmed by runs.
- A stage N loads `bin/e/stageNN.bin` from `qp.bin` and, when it exists, `rel/stageNN.rel` `[verified: DVD trace
  matched against qp.bin, US and PAL]`. Normal stages are numbered 0 to 29 (numbering as in
  [unplug](https://github.com/adierking/unplug), MIT). Stage 0 is a developers' scene where each character opens a
  menu of story points that warps to the matching stage; stage 9 is the backyard; stage 14 is the living room during
  the birthday party `[verified: runs and screenshots, US and PAL, for stages 0, 9 and 14]`.
- **Stage change**, US `0x8000B394` `(game object, int stage, int mode)` `[verified: Ghidra + runs, US]`. `stage` is
  a stage number, or a code: 10000 = start stage, 20000 = the stage stored in the save (it also requests the save
  restore), negative = next stage. It writes the current stage at game object `+0x3444` and the previous one at
  `+0x3448`. PAL: `0x8000B3B4` (60 of its first 64 instructions match), current stage at `+0x344C`; the codes were
  not observed at run time on PAL.
- **Loading a save** calls the stage change with 20000 from US `0x80030C48` / PAL `0x8003158C` `[verified: GCRT_WATCH
  counters (US), runs (PAL)]`.
- **Save restore**, US `0x80087CC0` / PAL `0x80089C1C`, called only from US `0x80012704` / PAL `0x80012864`
  `[verified: Ghidra (US), runs (US and PAL)]`. It reads the stage stored at save offset `+0xC408` (same offset on
  both versions), copies the current stage into the previous one, writes the stored stage as the current one, then
  restores the counters, the battery and other blocks of the save.
- Right after that call, the caller sets bit `0x2000` in a flags word of the game object (US `+0x1B14`, PAL
  `+0x1B1C`). While it is set, the stage being entered places Chibi-Robo at the spot where the save was made; with
  the bit cleared, Chibi-Robo appears at the stage's own starting point `[verified: runs, US and PAL]`. Which code
  reads the bit is not established.
- The game object is a single instance at US `0x8025C400` / PAL `0x80263000` (`CGame` above).

---

## 9. Threads, alarms, interrupts and busy-waits

**Threads** (all detached) `[verified: trace, US and PAL]`:

| thread object US / PAL | created by | entry US / PAL | priority | stack | role |
|---|---|---|---|---|---|
| `0x805CA7D0` / `0x805D1650` | `__OSThreadInit` | `main` | 16 | 64 KiB above BSS | main loop; sleeps in `VIWaitForRetrace` |
| `0x80380748` / `0x80387548` | US `0x80132504` / PAL `0x80134D10` | `0x801320F4` / `0x80134900` | 16 | 8 KiB | object loader |
| `0x803803A8` / `0x803871A8` | same | `0x80132358` / `0x80134B64` | 16 | 8 KiB | object loader |
| `0x80380008` / `0x80386E08` | same | `0x801323DC` / `0x80134BE8` | 17 | 8 KiB | object loader |
| `0x8036AC10` / `0x80371A10` | save manager | one entry per operation | 16 | 4 KiB | one memory-card operation, then returns into `OSExitThread` |

- The three object-loader threads start after the title screen. Each one loops on a blocking `OSReceiveMessage` (queue of 8 messages), then calls a virtual method of the request. Requests are posted with a blocking `OSSendMessage` `[verified: Ghidra + trace]`.
- `main` polls `OSIsThreadTerminated` on the save thread every frame `[verified: Ghidra]`.
- The game uses no mutex and no condition variable `[verified: Ghidra]`.
- The scheduler is the SDK's: priorities 0–31, no time slicing, no pre-emption at equal priority. Threads switch only on explicit calls and at the end of interrupt and alarm handlers `[verified: Ghidra + ref]`.

**Alarms**: one periodic alarm of 5 ms (202,500 ticks), set by the microphone driver init `[verified: trace]`. Alarm object: US `0x80659AA0` / PAL `0x80660920`; handler: US `0x801F452C` / PAL `0x801F6F20`.

**Time base**: 40.5 MHz. The game never writes it: `mttb` appears only in TRK `[verified: Ghidra]`. Save dates come from `OSGetTime` through `OSTicksToCalendarTime` `[verified: Ghidra]`.

**Interrupt handlers** installed during initialisation `[verified: Ghidra + trace]`:

| number | handler (US / PAL when not in `cbr_decomp`) |
|---|---|
| 0–4 | `MEMIntrruptHandler` |
| 5 | `__AIDHandler` (US `0x80174D18` / PAL `0x80177580`) |
| 6 | `__ARHandler` (US `0x80175318` / PAL `0x80177B80`) |
| 7 | `__DSPHandler` (US `0x8017D060` / PAL `0x8017F8C8`) |
| 8 | AI library handler (US `0x80174C9C` / PAL `0x80177504`) |
| 9, 12, 15 | `EXIIntrruptHandler` |
| 10, 13, 16 | `TCIntrruptHandler` |
| 11, 14 | `EXTIntrruptHandler` |
| 17 | `GXCPInterruptHandler` (US `0x80185808` / PAL `0x80188070`) |
| 18 | `GXTokenInterruptHandler` (US `0x80187B34` / PAL `0x8018A39C`) |
| 19 | `GXFinishInterruptHandler` (US `0x80187C00` / PAL `0x8018A468`) |
| 20 | `SIInterruptHandler` |
| 21 | `__DVDInterruptHandler` |
| 22 | `__OSResetSWInterruptHandler` |
| 24 | `__VIRetraceHandler` (US `0x80170BD8` / PAL `0x80173488`) |

Exceptions: 4 → `ExternalInterruptHandler`, 7 → `OSSwitchFPUContext` (lazy FPU switch), 8 → `DecrementerExceptionHandler`, all others → `OSDefaultExceptionHandler`.

**Busy-waits and idle loops** `[verified: Ghidra + trace]`:

| loop US / PAL | where | exits when |
|---|---|---|
| `0x8016A40C` / `0x8016CCBC` | `SelectThread` idle loop (SDK) | an interrupt or alarm handler makes a thread ready |
| `0x800157F4` / `0x80015AA8` | `main` frame limiter | enough video fields have elapsed |
| in US `0x80131FAC`, `0x801321FC` / PAL `0x801347B8`, `0x80134A08` | `OSYieldThread` loop on a virtual method of the object (vtable +`0xA0` or +`0x9C`) | an object-loader thread has finished the object |
| `0x801A4090` / `0x801A6908` | US `0x801A3F18` / PAL `0x801A6790`, after a HAL `devcom.c` request | a state field leaves the value 2 |
| `0x801784E4` / `0x8017AD4C` | AX output init, waiting for the DSP | DSP interrupt (boot only) |
| several in `__OSInitAudioSystem` | DSP bootstrap, polling DSP registers | boot only |

During the introduction, the `OSYieldThread` loops run hundreds of thousands of times, each time saving and reloading the same thread `[verified: trace]`. `VIWaitForRetrace`, `GXDrawDone` and `OSReceiveMessage` sleep with `OSSleepThread` and are not busy-waits.

**Microphone driver** `[verified: Ghidra]`. Function names are unknown.
- The probe (US `0x801F2EFC` / PAL `0x801F58F0`) accepts EXI channel 0 or 1, otherwise returns −128. It calls `EXIProbeEx` (no device → −3, busy → −1), `EXIGetState`, then `EXIGetID`.
- It returns 0 only for EXI device ID `0x0A000000`, the ID that Dolphin gives its emulated GameCube Microphone `[verified: Dolphin source]`; any other device gives −2.
- A game state machine (US `0x8000A6D8` / PAL `0x8000A6F8`) probes channel 1 (memory-card slot B) every frame during gameplay `[verified: Ghidra + trace]`.
- The game's audio DMA callback also polls this driver (section 10).

---

## 10. Audio

**Layers** `[verified: Ghidra + trace]`:

```
game sound code (DOL; REL stage02, stage03, stage09)
  -> HAL sound library (axdriver.c, synthesizer, .hps streams, .ssm/.sem banks, devcom.c, dvdsche.c)
       -> AX: voices, frame callback, AUX ; AXFX hooks
       -> ARQ/AR: samples to ARAM ; DVD
            -> DSP (AX microcode) and AI (audio DMA)
THPSimple and the game each add their own AI DMA callback in front of AX's.
```

- The game talks only to the HAL sound library, never to AX.
- `HSD_AudioInit` (US `0x801F29A8` / PAL `0x801F539C`, named by its own assertion strings) calls `AXInit`, `AISetDSPSampleRate(0)` (32 kHz), `ARAlloc`, the devcom init, `AXRegisterCallback`, and sets stream volumes.
- **Microcode**: one standard AX microcode, `0x1F00` bytes, identical in both versions `[verified: file]`. Its hash with Dolphin's microcode hash function (`HashEctor`) is `0x3daf59b9`. It is stored at US `0x80233B40` / PAL `0x8023A660`. No other DSP microcode exists in the DOL or the RELs, apart from the `0x80`-byte init microcode of `__OSInitAudioSystem` (PAL `0x80236AF0`).
- **Cadence**: 32 kHz output, one AI DMA interrupt every 5 ms (`0x280` bytes, 160 stereo 16-bit frames), 200 per second `[verified: trace]`. The DSP receives one AX command list per 5 ms frame.

**AI DMA callback chain** `[verified: Ghidra + trace]`. AX registers its callback first, then the game, then THPSimple. On each AI DMA interrupt:
1. THPSimple's callback (US `0x801B5B1C` / PAL `0x801B8418`) calls the previous callback. It then mixes 160 frames into **its own** double buffer and restarts DMA from that buffer:
   - without a movie, it copies AX's output unchanged;
   - with a movie, it adds THP audio × volume, with saturation, and averages to mono when the OS sound mode is mono.

   The buffer actually played is always THPSimple's.
2. The game's callback (US `0x8000A678` / PAL `0x8000A698`) calls the previous callback, then polls the microphone driver into a buffer of its own. It never touches the output.
3. `__AXOutAiCallback` → `__AXOutNewFrame` → the HAL frame callback (US `0x801F07D8` / PAL `0x801F31CC`). The HAL callback frees finished voices, runs the synthesizer envelopes, and services `.hps` streams by re-chaining the ADPCM loop and end addresses of stream voices.

**Music by place** `[verified: native DVD trace + Dolphin audio dump, US, a 47-minute save, night]`:
- Inside the Chibi-House no `.hps` stream is read: the output is a mono low-frequency loop (main energy near 42 Hz, left = right), the same in Dolphin and in the native port.
- In the living room at night the game streams `qp/streaming/bgm_night.hps` (envelope correlation 0.80 native, 0.86 Dolphin, with sound effects mixed in).

**Pitch modulation of the basement music** `[verified: native AX voice trace (GCRT_TRACE=axvoice) + Dolphin audio dump, US, basement-movie scenario]`:
- The basement music is a stereo `.hps` stream (two ADPCM voices, polyphase resampling) at a nominal ratio of `0x160CC` (44.1 kHz into 32 kHz). From about 91 s into the scenario, game or HAL code (neither the code nor its trigger identified) changes the ratio of both voices in steps of about `0x34` (11 distinct values), from `0x15FC8` to `0x161D2` and back (about +/-0.29 %), in a periodic pattern of exactly 6.0 s.
- The modulation keeps running when the music changes: the next stream starts with the ratio the pattern has at that instant, not at the start of a cycle.
- No AUX effect is involved: the AUX A and B callbacks are null during this music (RAM dump), in line with the effect setup above.
- Consequence for comparisons: when one side starts the new stream later (here Dolphin: a measured step of 65 ms, i.e. 13 AX frames, the best fit of the model; the cause of this step is not established), it starts at another phase of the same modulation. The two outputs then drift apart and back with the 6 s period (+/-4.5 samples, SNR 14-34 dB), although both apply the same modulation. A model fed only with the native ratio sequence and a 13-frame later start predicts the measured lag curve to 0.34 samples RMS. The model predicts that, without the modulation on the Dolphin side, the swing would be about 210 samples peak to peak (a prediction, not a measurement).
- When the stream starts depends on the disc read time: with a slower native drive (`--dvd-rate 1500000`) the new stream starts at another phase of the modulation.

**AUX effects**: the HAL effect setup (US `0x801E8D84` / PAL `0x801EB778`) takes an effect type from 0 to 4 and a bus (A or B); type 0 installs no effect. Its only caller passes type 0, and no pointer to it exists in the DOL or the RELs `[verified: Ghidra, REL relocations]`.

---

## 11. Drawing (GX)

**Library** `[verified: Ghidra + ref]`:
- 173 functions, starting at US `0x8018447C` / PAL `0x80186CE4`. The US library is the PAL one shifted by −`0x2868`, with identical sizes.
- `GXInit` is called once by HAL, with a 256 KiB FIFO allocated by HAL. The CPU and GP FIFOs are the same object (linked mode).

**Vertex data is written inline** `[verified: Ghidra + trace]`:
- There is no callable `GXPosition*`, `GXColor*`, `GXTexCoord*`, `GXNormal*`, `GXMatrixIndex*` or `GXEnd` in the DOL or the RELs. These are `static inline` functions of the SDK headers: the drawing code writes to the write-gather pipe (`0xCC008000`) itself.
- Every command header in the stream is written by the GX library: BP, CP and XF loads, `CALL_DL`, `INVL_VC`, draw headers and padding.
- Code outside the library writes only vertex data, and always after a call to `GXBegin` (US `0x80187D74` / PAL `0x8018A5DC`). Appendix B lists these 26 functions; three helper functions inside the GX library also do it (US `0x8018B22C`, `0x8018B8F8`, `0x8018BE8C` / PAL `0x8018DA94`, `0x8018E160`, `0x8018E6F4`).
- The heaviest inline writer is the game's textured sprite (US `0x801A00E0` / PAL `0x801A2958`): strips of 4 vertices with a float position, a 32-bit colour and 8-bit texture coordinates.
- HAL's `pobj.c` (US `0x801AD29C` / PAL `0x801AFB98`) reads a model's display list back and re-emits every vertex inline. Positions and normals come from arrays transformed by the CPU (skinning); the other attributes are copied from the list.
- The REL modules never form an address in `0xCC00xxxx`, `0xCC01xxxx` or the EFB (`0xC8xxxxxx`).

**Display lists** from model files, run by `GXCallDisplayList` from HAL's PObj code (PAL `0x801AE8F4`), contained only draw commands and padding in every scene we traced (boot, title, introduction, new game, load game) `[verified: trace]`. These are quads, triangles and triangle strips, with no BP, CP or XF loads, no nested call and no indexed load.

**Copies** `[verified: Ghidra + trace]`:
- One display copy per frame, made by HAL (US `0x801CB8A4` / PAL `0x801CE1A0`): copy setup, `GXSetDispCopyYScale`, `GXSetCopyClear`, `GXSetCopyFilter`, gamma, then `GXCopyDisp` with clear. On PAL the source is the full 640×528 EFB, pixel format RGBA6_Z24, gamma 1.0, with a vertical copy filter.
- EFB-to-texture copies (`GXCopyTex`) come from HAL's `shadow.c` and from the game function US `0x801A66A4` / PAL `0x801A8F1C`. There are none on the title screen.
- In 3D gameplay (US, living room at night, frame dump of the GX stream), each frame has two EFB-to-texture copies `[verified: trace]`:
  - at the start of the frame, a few fan and strip draws, then a copy of the red channel (`GX_CTF_R8`, source 640x480, with clear); later draws of the same frame sample that destination as an `I8` 640x480 texture (22 loads in the traced frame);
  - at the end of the frame, a copy of the alpha channel (`GX_CTF_A8`, 640x448, without clear), sampled as `I8` right after.
  The source of the red-channel copy (480 lines) is taller than the display copy (448 lines on US). This red-channel
  copy is the shadow map: an orthographic pass in a 640x480 viewport, sampled by the floors in their own draw. A
  renderer whose EFB is only as tall as the US display copy (448 lines) cuts and stretches it, which moves the
  shadows; the EFB must keep the console's 528 lines `[verified: GX stream, shadow positions predicted from the
  stream's matrices and measured, comparison with Dolphin]`. On PAL the display copy already reads the full
  640x528 EFB.
- The CPU never reads or writes the EFB `[verified: Ghidra]`.

**Synchronisation** `[verified: Ghidra + trace]`:
- HAL calls `GXSetDrawDone` once per frame, in its end-of-frame function (US `0x801CBAFC` / PAL `0x801CE3F8`).
- `GXSetDrawDoneCallback` installs a HAL callback (US `0x801CB850` / PAL `0x801CE14C`) that clears a HAL flag and calls an optional user callback.
- No draw-sync token is ever sent: `GXSetDrawSync` is not linked, and `GXSetDrawSyncCallback` is called only by `__GXShutdown`.

**Hardware accesses outside the pipe** `[verified: Ghidra + trace]`:
- During gameplay, the only GX register access (CP, PE, PI FIFO, MI) is `GXFinishInterruptHandler` acknowledging the PE finish interrupt, once per frame.
- All other accesses happen inside `GXInit` and its helpers.

**Immediate and deferred state** `[verified: Ghidra + ref]`:
- `GXSetArray` writes the CP array registers immediately.
- The vertex descriptor, vertex format, texgen, channel, TEV-stage and cull setters only update `__GXData` and its dirty bits. These are flushed at the next `GXBegin`, `GXCallDisplayList`, `GXFlush` or `GXSetDrawDone`.

---

## 12. Memory card

**CARD functions called by the game**, all synchronous `[verified: Ghidra]`: `CARDInit`, a CARD library setting call with `TRUE` (US `0x8017EE40` / PAL `0x801816A8`, unnamed), `CARDProbeEx`, `CARDMount`, `CARDCheck`, `CARDFormat`, `CARDUnmount`, `CARDOpen`, `CARDClose`, `CARDCreate`, `CARDRead`, `CARDWrite`, `CARDDelete`, `CARDGetStatus`, `CARDSetStatus`, `CARDFreeBlocks`, `CARDGetSectorSize`. The asynchronous versions are called only from inside the library.

**Wrapper class** (US `0x801A93C8`–`0x801A9AD4` / PAL `0x801ABCC4`–`0x801AC3D0`) `[verified: Ghidra]`:
- Layout: +`0x00` channel, +`0x04` `CARDFileInfo`, +`0x18` last result, +`0x20` work area (`0xA000` bytes).
- **Every wrapper retries for as long as the result is −1 (BUSY)**, except the per-frame probe (US `0x801A99F8` / PAL `0x801AC2F4`) and the `CARDInit` wrapper.
- The read wrapper calls `DCInvalidateRange` after `CARDRead`.

**Save manager** (global object at PAL `0x8034B400`; PAL code `0x80088E80`–`0x8008C2B0`) `[verified: Ghidra]`:
- Each operation runs in its own thread (section 9). The object's +`0x00` holds the current step and +`0x38` the last CARD result; the menus read both.
- Every operation thread starts with `CARDProbeEx`, then `CARDMount`, then `CARDCheck`. A sector size other than 8 KiB is treated as a wrong device. The thread then runs its operation and ends with `CARDUnmount`.
- Operations: delete slot *n*; check, and format only after −6 (BROKEN) or −13 (ENCODING); find whether any save exists; list slots 0–9; load slot *n*; save slot *n*, creating the file if needed.
- On the title screen and in the in-game menus, `CARDProbeEx(0)` is called every frame without retry. The first time a card is seen, the menu starts the "find any save" thread; a positive answer adds the load option to the title screen `[verified: Ghidra + Dolphin]`.

**Save files** `[verified: Ghidra + Dolphin]`:
- Name `CHIBIROBO(n)`; the code looks for n = 0 to 9. The menus offer three files `[verified: Dolphin]`.
- Size `0xC000` (6 blocks of 8 KiB). As a Dolphin GCI file: `0x40` + 6 × `0x2000` = 49,216 bytes, named `01-GGTP-CHIBIROBO(0).gci` for PAL slot 0.
- The game creates the file as soon as a new game is started, with no confirmation `[verified: Dolphin]`.
- Expected `CARDStat` values:

  | field | value |
  |---|---|
  | `length` | `0xC000` |
  | `bannerFormat` | 2 (RGB5A3) |
  | `iconAddr` | `0x40` |
  | `iconFormat` | 2 |
  | `iconSpeed` | 3 |
  | `commentAddr` | 0 |
  | `offsetBanner` | `0x40` |
  | `offsetIcon[0]` | `0x1840` |
  | `offsetData` | `0x2040` |

  The game calls `CARDSetStatus` only when one of these differs, that is right after creation.
- **Two copies** of `0x6000` bytes (file offsets 0 and `0x6000`) are written one after the other.
- On load (US `0x80087190` / PAL `0x800890EC`), the first valid copy is kept. A copy is valid when:
  1. a 32-bit magic word at +`0x2200` matches;
  2. the byte sum of the `0x2CF0` bytes from +`0x2200` equals the word at +`0x2040`;
  3. several header fields pass range checks.

  If both copies fail, the result is −128.

---

## 13. Disc file formats

What the disc contains `[verified: file]`. For the formats themselves, see `unplug` (section 15).
- `qp.bin`: a U8 archive (magic `0x55AA382D`) with:
  - models and scenes (`.dat`, HAL HSD archives);
  - textures (`.tpl`);
  - data under `bin/<lang>/`;
  - the 16 REL modules under `rel/`.
- `qp/*.hps`: music streams in HAL's DSP-ADPCM format (109 files in PAL).
- `qp/*.ssm`: sound-effect banks (26 files in PAL); `qp/sfx_sample.sem`: effect metadata.
- `qp/movie/*.thp`: THP movies. PAL also has `.thp25` variants.
- `opening.bnr`: the GameCube menu banner.
- `tmp/cbr.dol`: a byte-identical copy of `main.dol` in both versions (same SHA-1).

---

## 14. Pitfalls for reimplementations

- **Uninitialised stack read in TEV colours** `[verified: Ghidra]`. A HAL TEV-expression function (US `0x801D8F48` / PAL `0x801DB844`, called by US `0x801D9444` / PAL `0x801DBD40`) has a local array of 7 `GXColor` at sp+`0x14`, never cleared.
  - It walks a linked list of TEV constants. For each entry it fills only some channels of one element; in one case it reads back the element's old alpha byte and merges it.
  - At the end it passes elements 0–3 to `GXSetTevKColor` and elements 4–6 to `GXSetTevColor`, for every element the list touched.
  - Channels that no entry wrote, often alpha, keep whatever earlier calls left on the stack. A decompilation or native replacement that changes the stack contents of the preceding calls changes these register values.
  - Which channels, and whether they matter `[verified: native runs and Dolphin]`. Method: the port's diagnostic `GCRT_HLE_STACK_FILL` writes a fixed byte into the free stack below r1 before every replaced SDK call, and `GCRT_GX_TEV_COLOR_TRACE` logs every `GXSetTevColor` / `GXSetTevKColor` call. On the title boot (US and PAL), runs with the bytes `0x00` and `0xFF` differ only in the alpha of KColor 0 and 1 and TevColor 2, and in the whole of KColor 2 and TevColor 1 on a few calls; every other channel and every call order are identical. In Dolphin, a frame patch that logs the same calls through an HLE-logged stub (no guest stack use) shows other values for those channels than the port, identical over two runs. With fill bytes `0x00`, `0xFF` and no fill, the GX command streams differ in those registers (and in the high bits of the TLUT load address register, BP `0x64`, above the address field; the port ignores them), but every captured frame is identical to the pixel: US `overwrite-save` with 3D scenes (135 frames), US and PAL backyard (100 frames each). So in the scenes checked, these channels are not used by the TEV stages that read the registers.
- **The game runs with the CPU's non-IEEE floating-point bit set, and the SDK sets it** `[verified: disassembly of both versions, DolRecomp listing and Ghidra; Dolphin source]`. `__start` (both versions `0x80005240`) calls `__init_hardware`, whose `__OSFPRInit` loads FPSCR with `mtfsf 0xFF`, and later `OSInit` (US `0x801614DC` / PAL `0x80163D8C`). On its first call `OSInit` calls `PPCSetFpNonIEEEMode` (US `0x8016125C` / PAL `0x80163B0C`, a single `mtfsb1 29`) with no condition: FPSCR[NI] = 1 from then on. Dolphin's interpreter (`mtfsb1x`) sets the bit like the hardware. Two other SDK paths also put NI = 1 into thread contexts once a floating-point error handler is installed: `OSCreateThread` (US `0x8016A554` / PAL `0x8016CE04`) writes `(__OSFpscrEnableBits & 0xF8) | 4` into the new context, and `OSSetErrorHandler` (US `0x801640AC` / PAL `0x8016695C`) for the floating-point error writes 4 into the contexts of active threads that have no saved FPU state. Its mask `0x6005F8FF` keeps NI. The port's native `OSCreateThread` does the same. An instruction scan (not part of the disassembly checked above) finds no write to FPSCR in the game's own code, only in the SDK libraries (see `decomp/functions.tsv`). That nothing clears the bit later is `[hypothesis]`, but it agrees with every state the decompilation oracle captured at the entry of a decompiled function: 7,088 cases over the five reference scenarios, US and PAL, each with FPSCR at entry and after the original. All have NI = 1, round-to-nearest, and no floating-point exception enabled.
  - Under NI = 1, `fadds`, `fsubs` and `fmuls` in Dolphin's interpreter and in DolRecomp's CPU runtime turn a single-precision result smaller than 2^-126 in magnitude into a zero. So a reimplementation that uses plain IEEE `float` arithmetic can differ on tiny values. DolRecomp's `fmadds` does not do this flush, while Dolphin's does `[verified: reading both sources]`.
  - The port's native GX replacements that compute in host `float` (`GXSetViewport`, `GXSetViewportJitter`, `__GXSetViewport`, `GXSetFog`, `GXSetDispCopyYScale`) do not flush. That has no effect on the reference scenarios `[verified: throwaway diagnostic build, not in the repository, which instrumented each helper (NI read from the state, magnitude of the result, operands, NaN); title-boot, new-game and load-game, US and PAL]`. Over 906,378 (US) and 1,056,693 (PAL) single-precision operations, all ran with NI = 1. None had a result below 2^-126 in magnitude: the smallest non-zero result was about 0.028. Every operand, and every value stored by the viewport setters (487,002 / 567,852 stores), was a single-precision value, and there was no NaN. The orthographic branch of `GXSetFog` and the even-field subtraction of `GXSetViewportJitter` never ran, so the absence of a difference there is `[hypothesis]`. Sums, differences and `256 / y` cannot reach such a result (an operand below 2^-103 is needed, and `256 / y` stays above 2^-126 for a finite single `y`); products and the other quotients (viewport and fog fields) are covered only by the measurement. That no scenario of the whole game reaches such a result is `[hypothesis]`: it is not shown beyond the three scenarios.
- **CARD must never return −1 from a synchronous call**: the game's wrappers would retry forever (section 12).
- **The frame limiter is a busy-wait** on the retrace counter (section 8). The object-loading waits are `OSYieldThread` loops (section 9).
- **The audio buffer that reaches the AI is THPSimple's**, not AX's: THPSimple copies AX's output into its own buffer every 5 ms (section 10).
- **Vertex data reaches the pipe without any function call** (section 11): replacing the GX functions is not enough to capture geometry.
- **A colour-indexed texture drawn without its palette (PAL only)** `[verified: GX trace + Dolphin frame dump]`. On the first frame of the health-and-safety screen's fade-in, the game draws that screen (a full-screen 608x448 `C8` texture, vertex alpha 10/255, alpha test "greater than 0") while the texture's TLUT register is still 0: TMEM offset 0, format `IA8`, where no TLUT was ever loaded. From the next frame on, the register points to the palette actually loaded (offset `0x200`, `RGB565`) and the fade goes on by 10/255 per frame. Dolphin, whose TMEM reads zeros there, draws nothing on that frame: the dump shows a black frame, then the same first fade step as the native port (luma maximum 20, same mean). The US version never draws a colour-indexed texture without a loaded TLUT in the title-boot sequence.

- **A thread can lose the floating-point unit in the middle of a function** `[verified on the port's native runtime: decompilation oracle, US and PAL, and a local test of the gateway]`. The SDK switches the unit lazily: a floating-point instruction run while MSR[FP] is 0 raises exception 7 (`OSSwitchFPUContext`, section 9), which loads the current thread's saved floating-point registers. When an interrupt handler uses the unit while a function runs, MSR[FP] can be 0 when that function goes on: the recompiled original of the function below was seen to take that exception (block of `__OSLoadFPUContext`) in the middle of its body. A native or decompiled replacement that writes floating-point argument registers for a call into original code while the unit is off has them overwritten by that reload, and the callee runs on stale values. Seen once in US on the reference scenarios, in `HSD_LObjSetupSpecularInit` (US `0x801BD680`) before its call to `GXInitLightDir`; PAL never reached that state. The port's decompiled code now claims the unit, as the exception would, before it reads or writes a floating-point register.

- **The sysdolphin C units save registers through the runtime helpers, never with `stmw`/`lmw`** `[verified: matching with the original compiler (CodeWarrior GC/1.3.2, local check), US and PAL]`. In `aobj.c`, `dobj.c` and `mobj.c`, functions that keep many non-volatile registers call `_savegpr_NN`/`_restgpr_NN`. Compiled with the option set that fits the rest of the zone, the same sources give `stmw`/`lmw` instead; adding `#pragma use_lmw_stmw off` to these units makes 8 more functions match and none less (114 of 123 instead of 106 over the HSD C units of the probe, the same in both versions). A matching decompilation of this library needs the pragma per unit, not another option set.
- **The game's own C++ code comes from a later compiler than GC/1.3.2** `[verified: matching with the original compilers (local check), US and PAL]`. With the same sources and options, GC/2.7 gives the original code of 23 more functions of the game's own units (`game.cpp`, `xobj.cpp`, `xobjchr.cpp` and others) than GC/1.3.2, and of none less. GC/2.5, 2.6 and 2.7 give the same machine code on every unit compared, so they cannot be told apart this way. The sysdolphin library matches about equally with both: only `HSD_SetMaterialColor` needs the later one.
- **`HSD_ForeachAnim` only ever applies two functions** `[verified: static proof over the whole program, tools/decomp_functions.py kind constant_argument, US and PAL]`. Its 8 direct calls (6 in `main.dol`, 1 in `shun.rel`, 1 in `stage07.rel`) pass `HSD_AObjSetRate` (7 calls, US `0x801BD010`, PAL `0x801BF90C`) or `HSD_AObjSetFlags` (1 call, US `0x801BA810`, PAL `0x801BD10C`) as the function to apply; its four helpers (camera, light, display and joint objects) receive that function only from it or from themselves, and the address of none of the five is ever taken. `[verified: decompilation oracle, five reference scenarios, US and PAL]` The decompiled `HSD_ForeachAnim` showed no difference from the original on 979 calls per version; its four helpers are never called by these scenarios, so none of the five is verified.

---

## 15. Sources and credits

- **eavpsp/cbr_decomp** — https://github.com/eavpsp/cbr_decomp. Only `decomp_dtk_main/` is licensed (CC0 1.0). We used:
  - `config/GGTE01/symbols.txt` and `splits.txt` (function bounds and names, cited as such);
  - the reference SDK sources and headers under `src/Dolphin/` and `include/Dolphin/` (function order, sizes, prototypes).

  The unlicensed parts were not used as a source.
- **Other CC0 GameCube decompilations, configuration files only** (appendix G). From each we read only `config/<ID>/symbols.txt` and `splits.txt`, for function names, sizes and object order. We read the licence in each repository's `LICENSE` file on 2026-10-19 (CC0 1.0), and nothing was copied:
  - roeming/SA2B (https://github.com/roeming/SA2B, `GSNE8P`, commit `874a480379`);
  - zcanann/FFCC-Decomp (https://github.com/zcanann/FFCC-Decomp, `GCCE01`, commit `14adbb5e37`);
  - bfbbdecomp/tssm (https://github.com/bfbbdecomp/tssm, `GGVE78`, commit `50ea01767e`);
  - dbalatoni13/nfsmw (https://github.com/dbalatoni13/nfsmw, `GOWE69`, commit `80993f3522`);
  - zeldaret/tww (https://github.com/zeldaret/tww, `GZLE01`, commit `7af0acd67b`);
  - TeamOrre/xd-decomp (https://github.com/TeamOrre/xd-decomp, `GXXE01`, commit `4989794e6c`). We also read the order of the function definitions in its `src/dolphin/card/CARDBios.c`, which its `configure.py` marks as matching, for `CARDSetFastMode` only; no code was copied.

  Each of these names is used only where our own code shows the same role at the same place (appendix G).
- **adierking/unplug** (MIT) — https://github.com/adierking/unplug. The *Chibi-Robo!* modding toolkit, and the reference for the disc, U8, HSD, HPS, SSM, SEM and stage formats.
- **Dolphin** (GPL-2.0-or-later) — https://github.com/dolphin-emu/dolphin, commit `e6f3ae17`. Behavioural reference, read only: the microcode hash function, the GCI format, the microphone's EXI ID, the `GameSettings` 60 FPS patch, and the meaning of the bits of the GX BP and CP registers (`BPMemory.h`, `CPMemory.h`; used only to read which register field a function writes, nothing copied), and the AX HLE command numbers and parameter-block field names (`AX.h`, `AXStructs.h`; read only for their meaning, nothing copied) and what its AX command handlers do with the AUX buffer addresses (`AX.cpp`; read only to learn which address the DSP writes and which it reads, nothing copied), the memory-card command numbers (`EXI_DeviceMemoryCard.h`; read only for their meaning, nothing copied), and the signature database `Data/Sys/totaldb.dsy` (function names with a size and an opcode checksum; read only to cross-check names whose code we had read, appendices E and F; nothing copied), and the way that database computes its opcode checksum (read in Dolphin's signature-database code only to understand the method, which we then re-implemented in our own words and code; nothing copied), and its frame-patch and HLE debug-print mechanism (`Core/PatchEngine.cpp`, `Core/GeckoCode.cpp`, the general debug print HLE function and the symbol database; read only to understand how a patch can write to the guest memory once per frame and how a fake `OSReport` is intercepted without touching the guest stack, section 14; nothing copied). No code copied.
- **EverydaySimpleDev/ChibiRobo-GBA-Link** (MIT) — its US hook on the `VIWaitForRetrace` call in `main` (US `0x800156C8`) agrees with our analysis.
- **Ghidra** (Apache 2.0), with Cuyler36's GameCube loader extension.
- **ExpansionPak/DolRecomp** (GPL-3.0) — the static recompiler used to run and trace the original code.

---

## Appendix A. SDK functions unnamed in cbr_decomp

Functions of the Nintendo SDK and the Metrowerks libraries that `cbr_decomp`'s `symbols.txt` leaves as `fn_XXXXXXXX`, or that exist only in PAL (marked "—" for US).
- All entries are `[verified: Ghidra + ref]`: same order and size as the reference source, plus at least one of call graph, hardware register accesses, runtime trace or disassembly read.
- Functions that the reference source lacks (for example `CARDGetSectorSize`, the `CARDDelete` family, `VIGetDTVStatus`) and the libraries without a reference source in `cbr_decomp` (AX, AXFX, THP, MSL) are listed only when their code and callers were read in Ghidra (section 7).
- Names are the SDK's public names; `name@file` is a `static` function of that SDK source file.
- Prototypes are those of the public SDK headers (see the CC0 headers in `cbr_decomp`).
- Sizes are the `cbr_decomp` function bounds at the US address.

### OS (64)

| US | PAL | size | name |
|---|---|---|---|
| `0x80161168` | `0x80163A18` | `0x8` | `PPCMthid0` |
| `0x80161188` | `0x80163A38` | `0x8` | `PPCSync` |
| `0x80161478` | `0x80163D28` | `0x28` | `OSGetConsoleType` |
| `0x80161DDC` | `0x8016468C` | `0x14` | `__OSGetDIConfig` |
| `0x8016213C` | `0x801649EC` | `0x7C` | `OSSetPeriodicAlarm` |
| `0x801621B8` | `0x80164A68` | `0x11C` | `OSCancelAlarm` |
| `0x80162554` | `0x80164E04` | `0xA0` | `OnReset@OSAlarm` |
| `0x80163864` | `0x80166114` | `0xC` | `OSGetCurrentContext` |
| `0x80163870` | `0x80166120` | `0x80` | `OSSaveContext` |
| `0x801639C8` | `0x80166278` | `0x8` | `OSGetStackPointer` |
| `0x801639D0` | `0x80166280` | `0x30` | `OSSwitchFiber` |
| `0x80163A24` | `0x801662D4` | `0xBC` | `OSInitContext` |
| `0x80163E54` | `0x80166704` | `0x12C` | `OSFillFPUContext` |
| `0x80163F80` | `0x80166830` | `0x12C` | `OSPanic` |
| `0x80165E84` | `0x80168734` | `0x64` | `OSGetFontEncode` |
| `0x80166EB8` | `0x80169768` | `0x14` | `__OSGetInterruptHandler` |
| `0x80166F40` | `0x801697F0` | `0x2D8` | `SetInterruptMask@OSInterrupt` |
| `0x80167328` | `0x80169BD8` | `0x344` | `__OSDispatchInterrupt` |
| `0x80167C60` | `0x8016A510` | `0x24` | `OSLink` |
| `0x80167EBC` | `0x8016A76C` | `0x1D4` | `OSUnlink` |
| `0x801680A8` | `0x8016A958` | `0x60` | `OSInitMessageQueue` |
| `0x80168108` | `0x8016A9B8` | `0xC8` | `OSSendMessage` |
| `0x801681D0` | `0x8016AA80` | `0xDC` | `OSReceiveMessage` |
| `0x801682AC` | `0x8016AB5C` | `0xC` | `OSGetPhysicalMemSize` |
| `0x801682B8` | `0x8016AB68` | `0x3C` | `OnReset@OSMemory` |
| `0x80168590` | `0x8016AE40` | `0x70` | `__OSUnlockAllMutex` |
| `0x80168670` | `0x8016AF20` | `0xC` | `OSSetSaveRegion` |
| `0x8016867C` | `0x8016AF2C` | `0x14` | `OSGetSaveRegion` |
| `0x80168894` | `0x8016B144` | `0x48` | `__OSDoHotReset` |
| `0x80168C08` | `0x8016B4B8` | `0x298` | `OSGetResetButtonState` |
| `0x80168EA0` | `0x8016B750` | `0x20` | `OSGetResetSwitchState` |
| `0x80168EC0` | `0x8016B770` | `0x60` | `WriteSramCallback@OSRtc` |
| `0x80168F20` | `0x8016B7D0` | `0x118` | `WriteSram@OSRtc` |
| `0x8016922C` | `0x8016BADC` | `0x33C` | `UnlockSram@OSRtc` |
| `0x801695C0` | `0x8016BE70` | `0x124` | `__OSReadROM` |
| `0x801696E4` | `0x8016BF94` | `0x80` | `OSGetSoundMode` |
| `0x80169764` | `0x8016C014` | `0xA4` | `OSSetSoundMode` |
| `0x80169808` | — | `0x70` | `OSGetProgressiveMode` |
| `0x80169878` | — | `0xA4` | `OSSetProgressiveMode` |
| `0x80169988` | `0x8016C238` | `0x84` | `OSGetWirelessID` |
| `0x80169A0C` | `0x8016C2BC` | `0xAC` | `OSSetWirelessID` |
| `0x80169BE0` | `0x8016C490` | `0x2C` | `OSInitStopwatch` |
| `0x80169C0C` | `0x8016C4BC` | `0x3C` | `OSStartStopwatch` |
| `0x80169C48` | `0x8016C4F8` | `0xCC` | `OSStopStopwatch` |
| `0x80169D14` | `0x8016C5C4` | `0x70` | `OSCheckStopwatch` |
| `0x80169D84` | `0x8016C634` | `0x28` | `OSResetStopwatch` |
| `0x80169F9C` | `0x8016C84C` | `0xC` | `OSGetCurrentThread` |
| `0x80169FA8` | `0x8016C858` | `0x34` | `OSIsThreadTerminated` |
| `0x8016A05C` | `0x8016C90C` | `0x68` | `UnsetRun@OSThread` |
| `0x8016A0C4` | `0x8016C974` | `0x3C` | `__OSGetEffectivePriority` |
| `0x8016A100` | `0x8016C9B0` | `0x1C0` | `SetEffectivePriority@OSThread` |
| `0x8016A518` | `0x8016CDC8` | `0x3C` | `OSYieldThread` |
| `0x8016A554` | `0x8016CE04` | `0x1E8` | `OSCreateThread` |
| `0x8016A73C` | `0x8016CFEC` | `0xE4` | `OSExitThread` |
| `0x8016A820` | `0x8016D0D0` | `0x1BC` | `OSCancelThread` |
| `0x8016A9DC` | `0x8016D28C` | `0x288` | `OSResumeThread` |
| `0x8016AC64` | `0x8016D514` | `0x170` | `OSSuspendThread` |
| `0x8016ADD4` | `0x8016D684` | `0xEC` | `OSSleepThread` |
| `0x8016AEC0` | `0x8016D770` | `0x104` | `OSWakeupThread` |
| `0x8016B0F4` | `0x8016D9A4` | `0x58` | `__OSTimeToSystemTime` |
| `0x8016B14C` | `0x8016D9FC` | `0x19C` | `GetDates@OSTime` |
| `0x8016B2E8` | `0x8016DB98` | `0x204` | `OSTicksToCalendarTime` |
| `0x8016B4EC` | `0x8016DD9C` | `0x2E0` | `OSCalendarTimeToTicks` |
| — | `0x8016C194` | `0xA4` | `OSSetEuRgb60Mode` |

### Cache (7)

| US | PAL | size | name |
|---|---|---|---|
| `0x80162FD8` | `0x80165888` | `0x30` | `DCStoreRange` |
| `0x80163034` | `0x801658E4` | `0x2C` | `DCZeroRange` |
| `0x801630B8` | `0x80165968` | `0xCC` | `__LCEnable` |
| `0x80163184` | `0x80165A34` | `0x38` | `LCEnable` |
| `0x801631E4` | `0x80165A94` | `0x24` | `LCStoreBlocks` |
| `0x80163208` | `0x80165AB8` | `0xAC` | `LCStoreData` |
| `0x801632B4` | `0x80165B64` | `0x14` | `LCQueueWait` |

### EXI (9)

| US | PAL | size | name |
|---|---|---|---|
| `0x8015DD14` | `0x801605C4` | `0xA0` | `EXIImmEx` |
| `0x8015E134` | `0x801609E4` | `0x7C` | `EXISetExiCallback` |
| `0x8015E324` | `0x80160BD4` | `0x80` | `EXIProbe` |
| `0x8015E3A4` | `0x80160C54` | `0xB4` | `EXIProbeEx` |
| `0x8015E458` | `0x80160D08` | `0x10C` | `EXIAttach` |
| `0x8015E564` | `0x80160E14` | `0xBC` | `EXIDetach` |
| `0x8015EFB0` | `0x80161860` | `0x18` | `EXIGetState` |
| `0x8015F3A0` | `0x80161C50` | `0x18C` | `ProbeBarnacle@EXIUart` |
| `0x8015F6E8` | `0x80161F98` | `0x70` | `InitializeUART` |

### SI / PAD (35)

| US | PAL | size | name |
|---|---|---|---|
| `0x8015F958` | `0x80162208` | `0x20` | `SIBusy` |
| `0x8015F978` | `0x80162228` | `0x3C` | `SIIsChanBusy` |
| `0x8015F9B4` | `0x80162264` | `0x2FC` | `CompleteTransfer@SIBios` |
| `0x8015FFF4` | `0x801628A4` | `0x98` | `SIEnablePollingInterrupt` |
| `0x8016008C` | `0x8016293C` | `0xCC` | `SIRegisterPollingHandler` |
| `0x80160158` | `0x80162A08` | `0xF4` | `SIUnregisterPollingHandler` |
| `0x80160300` | `0x80162BB0` | `0x20C` | `__SITransfer` |
| `0x8016050C` | `0x80162DBC` | `0x7C` | `SIGetStatus` |
| `0x80160588` | `0x80162E38` | `0x14` | `SISetCommand` |
| `0x8016059C` | `0x80162E4C` | `0x10` | `SITransferCommands` |
| `0x80160618` | `0x80162EC8` | `0x9C` | `SIEnablePolling` |
| `0x801606B4` | `0x80162F64` | `0x6C` | `SIDisablePolling` |
| `0x80160720` | `0x80162FD0` | `0xD4` | `SIGetResponseRaw@SIBios` |
| `0x801607F4` | `0x801630A4` | `0xC4` | `SIGetResponse` |
| `0x801608B8` | `0x80163168` | `0x8C` | `AlarmHandler@SIBios` |
| `0x80160F0C` | `0x801637BC` | `0x13C` | `SIGetTypeAsync` |
| `0x8016112C` | `0x801639DC` | `0x24` | `SIRefreshSamplingRate` |
| `0x80172DAC` | `0x80175620` | `0x1A4` | `UpdateOrigin@Pad` |
| `0x80172F50` | `0x801757C4` | `0xC4` | `PADOriginCallback@Pad` |
| `0x80173014` | `0x80175888` | `0xCC` | `PADOriginUpdateCallback@Pad` |
| `0x801730E0` | `0x80175954` | `0xD8` | `PADProbeCallback@Pad` |
| `0x801731B8` | `0x80175A2C` | `0x32C` | `PADTypeAndStatusCallback@Pad` |
| `0x801734E4` | `0x80175D58` | `0x140` | `PADReceiveCheckCallback@Pad` |
| `0x80173624` | `0x80175E98` | `0x110` | `PADReset` |
| `0x80173734` | `0x80175FA8` | `0x114` | `PADRecalibrate` |
| `0x80173848` | `0x801760BC` | `0x150` | `PADInit` |
| `0x80173998` | `0x8017620C` | `0x300` | `PADRead` |
| `0x80173C98` | `0x8017650C` | `0xB8` | `PADControlMotor` |
| `0x80173D50` | `0x801765C4` | `0x60` | `PADSetSpec` |
| `0x80173DB0` | `0x80176624` | `0x174` | `SPEC0_MakeStatus@Pad` |
| `0x80173F24` | `0x80176798` | `0x174` | `SPEC1_MakeStatus@Pad` |
| `0x80174098` | `0x8017690C` | `0x470` | `SPEC2_MakeStatus@Pad` |
| `0x80174508` | `0x80176D7C` | `0xBC` | `OnReset@Pad` |
| `0x801745C4` | `0x80176E38` | `0x60` | `SamplingHandler@Pad` |
| `0x80174624` | `0x80176E98` | `0x54` | `PADSetSamplingCallback` |

### VI (21)

| US | PAL | size | name |
|---|---|---|---|
| `0x80170BD8` | `0x80173488` | `0x274` | `__VIRetraceHandler` |
| `0x80170E4C` | `0x801736FC` | `0x44` | `VISetPreRetraceCallback` |
| `0x80170E90` | `0x80173740` | `0x44` | `VISetPostRetraceCallback` |
| `0x80170ED4` | `0x80173784` | `0xA8` | `getTiming@vi` |
| `0x80170F7C` | `0x8017382C` | `0x204` | `__VIInit@vi` |
| `0x80171180` | `0x80173A30` | `0x4B0` | `VIInit` |
| `0x80171630` | `0x80173EE0` | `0x54` | `VIWaitForRetrace` |
| `0x80171684` | `0x80173F34` | `0x2D4` | `setFbbRegs@vi` |
| `0x80171958` | `0x80174208` | `0x1A0` | `setVerticalRegs@vi` |
| `0x80171AF8` | `0x801743A8` | `0x808` | `VIConfigure` |
| `0x80172300` | `0x80174BB0` | `0x394` | `VIConfigurePan` |
| `0x80172694` | `0x80174F44` | `0x130` | `VIFlush` |
| `0x801727C4` | `0x80175074` | `0x6C` | `VISetNextFrameBuffer` |
| `0x80172830` | `0x801750E0` | `0x7C` | `VISetBlack` |
| `0x801728AC` | `0x8017515C` | `0x8` | `VIGetRetraceCount` |
| `0x801728B4` | `0x80175164` | `0x3C` | `GetCurrentDisplayPosition@vi` |
| `0x801728F0` | `0x801751A0` | `0x68` | `getCurrentFieldEvenOdd@vi` |
| `0x801729F4` | `0x801752A4` | `0x98` | `VIGetCurrentLine` |
| `0x80172AF4` | — | `0x3C` | `VIGetDTVStatus` |
| `0x80172B30` | `0x801753A4` | `0x21C` | `__VIDisplayPositionToXY` |
| `0x80172D4C` | `0x801755C0` | `0x60` | `__VIGetCurrentPosition` |

### DVD (61)

| US | PAL | size | name |
|---|---|---|---|
| `0x8016CBEC` | `0x8016F49C` | `0x84` | `AlarmHandler@dvdlow` |
| `0x8016CCE0` | `0x8016F590` | `0x110` | `Read@dvdlow` |
| `0x8016CDF0` | `0x8016F6A0` | `0x80` | `SeekTwiceBeforeRead@dvdlow` |
| `0x8016CE70` | `0x8016F720` | `0x298` | `DVDLowRead` |
| `0x8016D108` | `0x8016F9B8` | `0x94` | `DVDLowSeek` |
| `0x8016D1C8` | `0x8016FA78` | `0xA4` | `DVDLowReadDiskID` |
| `0x8016D2F8` | `0x8016FBA8` | `0x8C` | `DVDLowRequestError` |
| `0x8016D384` | `0x8016FC34` | `0x9C` | `DVDLowInquiry` |
| `0x8016D420` | `0x8016FCD0` | `0x98` | `DVDLowAudioStream` |
| `0x8016D4B8` | `0x8016FD68` | `0x8C` | `DVDLowRequestAudioStatus` |
| `0x8016D544` | `0x8016FDF4` | `0x9C` | `DVDLowAudioBufferConfig` |
| `0x8016D69C` | `0x8016FF4C` | `0x14` | `DVDLowBreak` |
| `0x8016D6B0` | `0x8016FF60` | `0x1C` | `DVDLowClearCallback` |
| `0x8016D710` | `0x8016FFC0` | `0x38` | `__DVDLowTestAlarm` |
| `0x8016D780` | `0x80170030` | `0x2F4` | `DVDConvertPathToEntrynum` |
| `0x8016DA74` | `0x80170324` | `0x74` | `DVDFastOpen` |
| `0x8016DAE8` | `0x80170398` | `0x24` | `DVDClose` |
| `0x8016DB0C` | `0x801703BC` | `0x60` | `DVDChangeDir` |
| `0x8016DB6C` | `0x8017041C` | `0xC0` | `DVDReadAsyncPrio` |
| `0x8016DC2C` | `0x801704DC` | `0x30` | `cbForReadAsync@dvdfs` |
| `0x8016DD38` | `0x801705E8` | `0x94` | `stateReadingFST@dvd` |
| `0x8016DDCC` | `0x8017067C` | `0x80` | `cbForStateReadingFST@dvd` |
| `0x8016DEF8` | `0x801707A8` | `0x34` | `stateTimeout@dvd` |
| `0x8016DF2C` | `0x801707DC` | `0x28` | `stateGettingError@dvd` |
| `0x8016DF54` | `0x80170804` | `0xB4` | `CategorizeError@dvd` |
| `0x8016E008` | `0x801708B8` | `0x264` | `cbForStateGettingError@dvd` |
| `0x8016E26C` | `0x80170B1C` | `0x5C` | `cbForUnrecoveredError@dvd` |
| `0x8016E2C8` | `0x80170B78` | `0x80` | `cbForUnrecoveredErrorRetry@dvd` |
| `0x8016E348` | `0x80170BF8` | `0x28` | `stateGoToRetry@dvd` |
| `0x8016E370` | `0x80170C20` | `0x140` | `cbForStateGoToRetry@dvd` |
| `0x8016E4B0` | `0x80170D60` | `0xE0` | `stateCheckID@dvd` |
| `0x8016E590` | `0x80170E40` | `0x34` | `stateCheckID3@dvd` |
| `0x8016E5C4` | `0x80170E74` | `0x34` | `stateCheckID2a@dvd` |
| `0x8016E5F8` | `0x80170EA8` | `0x68` | `cbForStateCheckID2a@dvd` |
| `0x8016E660` | `0x80170F10` | `0x38` | `stateCheckID2@dvd` |
| `0x8016E698` | `0x80170F48` | `0xFC` | `cbForStateCheckID1@dvd` |
| `0x8016E794` | `0x80171044` | `0xD8` | `cbForStateCheckID2@dvd` |
| `0x8016E86C` | `0x8017111C` | `0xF0` | `cbForStateCheckID3@dvd` |
| `0x8016E9A0` | `0x80171250` | `0xD4` | `stateCoverClosed@dvd` |
| `0x8016EA74` | `0x80171324` | `0x30` | `stateCoverClosed_CMD@dvd` |
| `0x8016EAA4` | `0x80171354` | `0x64` | `cbForStateCoverClosed@dvd` |
| `0x8016EB08` | `0x801713B8` | `0x28` | `stateMotorStopped@dvd` |
| `0x8016F244` | `0x80171AF4` | `0x658` | `cbForStateBusy@dvd` |
| `0x8016F89C` | `0x8017214C` | `0xDC` | `DVDReadAbsAsyncPrio` |
| `0x8016F978` | `0x80172228` | `0xD0` | `DVDReadAbsAsyncForBS` |
| `0x8016FB1C` | `0x801723CC` | `0xBC` | `DVDCancelStreamAsync` |
| `0x8016FCEC` | `0x8017259C` | `0x4C` | `DVDGetCommandBlockStatus` |
| `0x8016FDE4` | `0x80172694` | `0x10` | `DVDSetAutoInvalidation` |
| `0x8016FDF4` | `0x801726A4` | `0x50` | `DVDResume` |
| `0x8016FE44` | `0x801726F4` | `0x27C` | `DVDCancelAsync` |
| `0x801700C0` | `0x80172970` | `0xAC` | `DVDCancel` |
| `0x8017016C` | `0x80172A1C` | `0x24` | `cbForCancelSync@dvd` |
| `0x80170190` | `0x80172A40` | `0x8` | `DVDGetCurrentDiskID` |
| `0x80170198` | `0x80172A48` | `0xF8` | `DVDCheckDisk` |
| `0x80170290` | `0x80172B40` | `0x11C` | `__DVDPrepareResetAsync` |
| `0x801703AC` | `0x80172C5C` | `0x38` | `__DVDTestAlarm` |
| `0x8017057C` | `0x80172E2C` | `0x60` | `__DVDDequeueWaitingQueue` |
| `0x80170774` | `0x80173024` | `0xF8` | `DVDCompareDiskID` |
| `0x8017086C` | `0x8017311C` | `0x8C` | `__DVDShowFatalMessage` |
| `0x801708F8` | `0x801731A8` | `0x70` | `DVDSetAutoFatalMessaging` |
| `0x80170968` | `0x80173218` | `0x30` | `__DVDPrintFatalMessage` |

### AR / ARQ (16)

| US | PAL | size | name |
|---|---|---|---|
| `0x80175000` | `0x80177868` | `0x44` | `ARRegisterDMACallback` |
| `0x80175044` | `0x801778AC` | `0x3C` | `ARGetDMAStatus` |
| `0x80175080` | `0x801778E8` | `0xF0` | `ARStartDMA` |
| `0x80175170` | `0x801779D8` | `0x68` | `ARAlloc` |
| `0x801751D8` | `0x80177A40` | `0x74` | `ARFree` |
| `0x8017524C` | `0x80177AB4` | `0xC4` | `ARInit` |
| `0x80175310` | `0x80177B78` | `0x8` | `ARGetSize` |
| `0x80175318` | `0x80177B80` | `0x78` | `__ARHandler` |
| `0x80175390` | `0x80177BF8` | `0x20` | `__ARClearInterrupt` |
| `0x801753B0` | `0x80177C18` | `0x10` | `__ARGetInterruptStatus` |
| `0x801753C0` | `0x80177C28` | `0x17F4` | `__ARChecksize` |
| `0x80176BB4` | `0x8017941C` | `0x100` | `__ARQServiceQueueLo` |
| `0x80176CB4` | `0x8017951C` | `0x4` | `__ARQCallbackHack` |
| `0x80176CB8` | `0x80179520` | `0xCC` | `__ARQInterruptServiceRoutine` |
| `0x80176D84` | `0x801795EC` | `0x70` | `ARQInit` |
| `0x80176DF4` | `0x8017965C` | `0x15C` | `ARQPostRequest` |

### AI (11)

| US | PAL | size | name |
|---|---|---|---|
| `0x801746F4` | `0x80176F68` | `0x44` | `AIRegisterDMACallback` |
| `0x80174738` | `0x80176FAC` | `0x88` | `AIInitDMA` |
| `0x801747C0` | `0x80177034` | `0x18` | `AIStartDMA` |
| `0x801747D8` | `0x8017704C` | `0x18` | `AIStopDMA` |
| `0x801747F0` | `0x80177064` | `0x1C` | `AIGetDMAStartAddr` |
| `0x801748F4` | `0x80177168` | `0xE0` | `AISetDSPSampleRate` |
| `0x80174ACC` | `0x80177340` | `0x1C` | `AISetStreamVolLeft` |
| `0x80174AF8` | `0x8017736C` | `0x1C` | `AISetStreamVolRight` |
| `0x80174B24` | `0x80177398` | `0x16C` | `AIInit` |
| `0x80174C90` | — | `0xC` | `AIReset` |
| `0x80174D18` | `0x80177580` | `0xAC` | `__AIDHandler` |

### DSP (10)

| US | PAL | size | name |
|---|---|---|---|
| `0x8017CD80` | `0x8017F5E8` | `0x10` | `DSPCheckMailToDSP` |
| `0x8017CD90` | `0x8017F5F8` | `0x10` | `DSPCheckMailFromDSP` |
| `0x8017CDA0` | `0x8017F608` | `0x18` | `DSPReadMailFromDSP` |
| `0x8017CDB8` | `0x8017F620` | `0x14` | `DSPSendMailToDSP` |
| `0x8017CDCC` | `0x8017F634` | `0xC4` | `DSPInit` |
| `0x8017CE98` | `0x8017F700` | `0x70` | `DSPAddTask` |
| `0x8017CF48` | `0x8017F7B0` | `0xC8` | `DSPAssertTask` |
| `0x8017D060` | `0x8017F8C8` | `0x424` | `__DSPHandler` |
| `0x8017D484` | `0x8017FCEC` | `0x1A0` | `__DSP_exec_task` |
| `0x8017D624` | `0x8017FE8C` | `0x18C` | `__DSP_boot_task` |

### AX (26)

| US | PAL | size | name |
|---|---|---|---|
| `0x80176F50` | `0x801797B8` | `0x24` | `AXInit` |
| `0x80176F74` | `0x801797DC` | `0x4C` | `AXInitEx` |
| `0x80178134` | `0x8017A99C` | `0x1B8` | `__AXOutNewFrame` |
| `0x801782EC` | `0x8017AB54` | `0xBC` | `__AXOutAiCallback` |
| `0x801783A8` | `0x8017AC10` | `0xC` | `__AXDSPInitCallback` |
| `0x801783B4` | `0x8017AC1C` | `0x58` | `__AXDSPResumeCallback` |
| `0x8017840C` | `0x8017AC74` | `0x2C` | `__AXDSPDoneCallback` |
| `0x80178438` | `0x8017ACA0` | `0xCC` | `__AXOutInitDSP` |
| `0x80178504` | `0x8017AD6C` | `0x3A0` | `__AXOutInit` |
| `0x801788FC` | `0x8017B164` | `0x44` | `AXRegisterCallback` |
| `0x80179A2C` | `0x8017C294` | `0xC4` | `AXSetVoiceSrcType` |
| `0x80179AF0` | `0x8017C358` | `0x5C` | `AXSetVoiceState` |
| `0x80179B4C` | `0x8017C3B4` | `0x254` | `AXSetVoiceMix` |
| `0x80179DA0` | `0x8017C608` | `0x64` | `AXSetVoiceItdOn` |
| `0x80179E04` | `0x8017C66C` | `0x5C` | `AXSetVoiceItdTarget` |
| `0x80179E60` | `0x8017C6C8` | `0x58` | `AXSetVoiceVe` |
| `0x80179EB8` | `0x8017C720` | `0x4C` | `AXSetVoiceVeDelta` |
| `0x80179F04` | `0x8017C76C` | `0x110` | `AXSetVoiceAddr` |
| `0x8017A014` | `0x8017C87C` | `0x4C` | `AXSetVoiceLoop` |
| `0x8017A060` | `0x8017C8C8` | `0x54` | `AXSetVoiceLoopAddr` |
| `0x8017A0B4` | `0x8017C91C` | `0x54` | `AXSetVoiceEndAddr` |
| `0x8017A108` | `0x8017C970` | `0x54` | `AXSetVoiceCurrentAddr` |
| `0x8017A15C` | `0x8017C9C4` | `0xA4` | `AXSetVoiceAdpcm` |
| `0x8017A200` | `0x8017CA68` | `0x98` | `AXSetVoiceSrc` |
| `0x8017A298` | `0x8017CB00` | `0x98` | `AXSetVoiceSrcRatio` |
| `0x8017A330` | `0x8017CB98` | `0x6C` | `AXSetVoiceAdpcmLoop` |

### AXFX (1)

| US | PAL | size | name |
|---|---|---|---|
| `0x8017CD74` | `0x8017F5DC` | `0xC` | `AXFXSetHooks` |

The other verified AXFX functions are in appendix F (`__AXFXAllocFunction`, `__AXFXFreeFunction`, `do_src1`, `do_src2` and the two `HandleReverb`) and appendix G (the four effects).

### GX (113)

| US | PAL | size | name |
|---|---|---|---|
| `0x8018447C` | `0x80186CE4` | `0xFC` | `__GXDefaultTexRegionCallback` |
| `0x80184578` | `0x80186DE0` | `0x24` | `__GXDefaultTlutRegionCallback` |
| `0x8018459C` | `0x80186E04` | `0x190` | `__GXShutdown` |
| `0x80185808` | `0x80188070` | `0x134` | `GXCPInterruptHandler` |
| `0x80185CEC` | `0x80188554` | `0x44` | `GXSetBreakPtCallback` |
| `0x80185D7C` | `0x801885E4` | `0x24` | `__GXFifoReadEnable` |
| `0x80185DA0` | `0x80188608` | `0x24` | `__GXFifoReadDisable` |
| `0x80185DC4` | `0x8018862C` | `0x34` | `__GXFifoLink` |
| `0x80185DF8` | `0x80188660` | `0x30` | `__GXWriteFifoIntEnable` |
| `0x80185E28` | `0x80188690` | `0x30` | `__GXWriteFifoIntReset` |
| `0x80185E58` | `0x801886C0` | `0x100` | `__GXCleanGPFifo` |
| `0x80185F58` | `0x801887C0` | `0x8` | `GXGetCPUFifo` |
| `0x80185F60` | `0x801887C8` | `0x8` | `GXGetGPFifo` |
| `0x8018645C` | `0x80188CC4` | `0xBC` | `__GXSetVCD` |
| `0x80186D94` | `0x801895FC` | `0x88` | `__GXSetVAT` |
| `0x80187110` | `0x80189978` | `0x44` | `GXSetArray` |
| `0x80187154` | `0x801899BC` | `0x10` | `GXInvalidateVtxCache` |
| `0x80187164` | `0x801899CC` | `0x280` | `GXSetTexCoordGen2` |
| `0x801873E4` | `0x80189C4C` | `0x3C` | `GXSetNumTexGens` |
| `0x801874B4` | `0x80189D1C` | `0x5C` | `GXFlush` |
| `0x80187510` | `0x80189D78` | `0x16C` | `__GXAbort` |
| `0x8018767C` | `0x80189EE4` | `0x1C8` | `GXAbortFrame` |
| `0x80187844` | `0x8018A0AC` | `0x98` | `GXSetDrawDone` |
| `0x801878DC` | `0x8018A144` | `0x4C` | `GXWaitDrawDone` |
| `0x80187928` | `0x8018A190` | `0x80` | `GXDrawDone` |
| `0x801879A8` | `0x8018A210` | `0x24` | `GXPixModeSync` |
| `0x801879CC` | `0x8018A234` | `0x14` | `GXPokeAlphaMode` |
| `0x801879E0` | `0x8018A248` | `0x20` | `GXPokeAlphaRead` |
| `0x80187A00` | `0x8018A268` | `0x18` | `GXPokeAlphaUpdate` |
| `0x80187A18` | `0x8018A280` | `0x64` | `GXPokeBlendMode` |
| `0x80187A7C` | `0x8018A2E4` | `0x18` | `GXPokeColorUpdate` |
| `0x80187A94` | `0x8018A2FC` | `0x24` | `GXPokeDstAlpha` |
| `0x80187AB8` | `0x8018A320` | `0x18` | `GXPokeDither` |
| `0x80187AD0` | `0x8018A338` | `0x20` | `GXPokeZMode` |
| `0x80187AF0` | `0x8018A358` | `0x44` | `GXSetDrawSyncCallback` |
| `0x80187B34` | `0x8018A39C` | `0x88` | `GXTokenInterruptHandler` |
| `0x80187BBC` | `0x8018A424` | `0x44` | `GXSetDrawDoneCallback` |
| `0x80187C00` | `0x8018A468` | `0x80` | `GXFinishInterruptHandler` |
| `0x80187CF4` | `0x8018A55C` | `0x80` | `__GXSetDirtyState` |
| `0x80187D74` | `0x8018A5DC` | `0xD0` | `GXBegin` |
| `0x80187ECC` | `0x8018A734` | `0x40` | `GXSetLineWidth` |
| `0x80187F0C` | `0x8018A774` | `0x40` | `GXSetPointSize` |
| `0x80187F4C` | `0x8018A7B4` | `0x48` | `GXEnableTexOffsets` |
| `0x80187F94` | `0x8018A7FC` | `0x28` | `GXSetCullMode` |
| `0x80187FBC` | `0x8018A824` | `0x34` | `GXSetCoPlanar` |
| `0x80187FF0` | `0x8018A858` | `0x24` | `__GXSetGenMode` |
| `0x80188430` | `0x8018AC98` | `0xCC` | `GXSetDispCopyYScale` |
| `0x801884FC` | `0x8018AD64` | `0x78` | `GXSetCopyClear` |
| `0x80188574` | `0x8018ADDC` | `0x208` | `GXSetCopyFilter` |
| `0x8018877C` | `0x8018AFE4` | `0x14` | `GXSetDispCopyGamma` |
| `0x80188790` | `0x8018AFF8` | `0x168` | `GXCopyDisp` |
| `0x801888F8` | `0x8018B160` | `0x18C` | `GXCopyTex` |
| `0x80188A84` | `0x8018B2EC` | `0x38` | `GXClearBoundingBox` |
| `0x80188ABC` | `0x8018B324` | `0x1C` | `GXInitLightAttn` |
| `0x80188D38` | `0x8018B5A0` | `0x10` | `GXInitLightPos` |
| `0x80188D48` | `0x8018B5B0` | `0x1C` | `GXInitLightDir` |
| `0x80188D64` | `0x8018B5CC` | `0xC` | `GXInitLightColor` |
| `0x80188D70` | `0x8018B5D8` | `0x7C` | `GXLoadLightObjImm` |
| `0x80188DEC` | `0x8018B654` | `0xE8` | `GXSetChanAmbColor` |
| `0x80188ED4` | `0x8018B73C` | `0xE8` | `GXSetChanMatColor` |
| `0x80188FBC` | `0x8018B824` | `0x3C` | `GXSetNumChans` |
| `0x80188FF8` | `0x8018B860` | `0xB0` | `GXSetChanCtrl` |
| `0x801896E4` | `0x8018BF4C` | `0x8` | `GXGetTexObjFmt` |
| `0x801896EC` | `0x8018BF54` | `0x18` | `GXGetTexObjMipMap` |
| `0x80189704` | `0x8018BF6C` | `0x17C` | `GXLoadTexObjPreLoaded` |
| `0x80189880` | `0x8018C0E8` | `0x54` | `GXLoadTexObj` |
| `0x8018990C` | `0x8018C174` | `0x98` | `GXLoadTlut` |
| `0x80189AD0` | `0x8018C338` | `0x48` | `GXInvalidateTexAll` |
| `0x80189B40` | `0x8018C3A8` | `0xA0` | `__SetSURegs` |
| `0x80189BE0` | `0x8018C448` | `0x17C` | `__GXSetSUTexRegs` |
| `0x8018A0B0` | `0x8018C918` | `0x6C` | `GXSetTevIndirect` |
| `0x8018A11C` | `0x8018C984` | `0x144` | `GXSetIndTexCoordScale` |
| `0x8018A324` | `0x8018CB8C` | `0x8C` | `GXSetTevOp` |
| `0x8018A3B0` | `0x8018CC18` | `0x44` | `GXSetTevColorIn` |
| `0x8018A3F4` | `0x8018CC5C` | `0x44` | `GXSetTevAlphaIn` |
| `0x8018A438` | `0x8018CCA0` | `0x68` | `GXSetTevColorOp` |
| `0x8018A4A0` | `0x8018CD08` | `0x68` | `GXSetTevAlphaOp` |
| `0x8018A508` | `0x8018CD70` | `0x60` | `GXSetTevColor` |
| `0x8018A5CC` | `0x8018CE34` | `0x64` | `GXSetTevKColor` |
| `0x8018A630` | `0x8018CE98` | `0x5C` | `GXSetTevKColorSel` |
| `0x8018A68C` | `0x8018CEF4` | `0x5C` | `GXSetTevKAlphaSel` |
| `0x8018A6E8` | `0x8018CF50` | `0x48` | `GXSetTevSwapMode` |
| `0x8018A730` | `0x8018CF98` | `0x80` | `GXSetTevSwapModeTable` |
| `0x8018A7B0` | `0x8018D018` | `0x44` | `GXSetAlphaCompare` |
| `0x8018A7F4` | `0x8018D05C` | `0x8C` | `GXSetZTexture` |
| `0x8018A880` | `0x8018D0E8` | `0x19C` | `GXSetTevOrder` |
| `0x8018AA44` | `0x8018D2AC` | `0x214` | `GXSetFog` |
| `0x8018AE08` | `0x8018D670` | `0x124` | `GXSetFogRangeAdj` |
| `0x8018AF2C` | `0x8018D794` | `0x54` | `GXSetBlendMode` |
| `0x8018AF80` | `0x8018D7E8` | `0x2C` | `GXSetColorUpdate` |
| `0x8018AFAC` | `0x8018D814` | `0x2C` | `GXSetAlphaUpdate` |
| `0x8018AFD8` | `0x8018D840` | `0x34` | `GXSetZMode` |
| `0x8018B00C` | `0x8018D874` | `0x34` | `GXSetZCompLoc` |
| `0x8018B040` | `0x8018D8A8` | `0xD4` | `GXSetPixelFmt` |
| `0x8018B114` | `0x8018D97C` | `0x2C` | `GXSetDither` |
| `0x8018B140` | `0x8018D9A8` | `0x3C` | `GXSetDstAlpha` |
| `0x8018B17C` | `0x8018D9E4` | `0x38` | `GXSetFieldMask` |
| `0x8018B1B4` | `0x8018DA1C` | `0x78` | `GXSetFieldMode` |
| `0x8018C0DC` | `0x8018E944` | `0x70` | `GXCallDisplayList` |
| `0x8018C2C0` | `0x8018EB28` | `0xA4` | `GXSetProjection` |
| `0x8018C364` | `0x8018EBCC` | `0x8C` | `GXSetProjectionv` |
| `0x8018C438` | `0x8018ECA0` | `0x50` | `GXLoadPosMtxImm` |
| `0x8018C488` | `0x8018ECF0` | `0x50` | `GXLoadNrmMtxImm` |
| `0x8018C4D8` | `0x8018ED40` | `0x34` | `GXSetCurrentMtx` |
| `0x8018C50C` | `0x8018ED74` | `0xB4` | `GXLoadTexMtxImm` |
| `0x8018C5C0` | `0x8018EE28` | `0x90` | `__GXSetViewport` |
| `0x8018C6A8` | `0x8018EF10` | `0x48` | `GXSetViewport` |
| `0x8018C714` | `0x8018EF7C` | `0x78` | `GXSetScissor` |
| `0x8018C78C` | `0x8018EFF4` | `0x40` | `GXSetScissorBoxOffset` |
| `0x8018C7CC` | `0x8018F034` | `0x28` | `GXSetClipMode` |
| `0x8018C7F4` | `0x8018F05C` | `0x84` | `__GXSetMatrixIndex` |
| `0x8018C878` | `0x8018F0E0` | `0x848` | `GXSetGPMetric` |
| `0x8018D0C0` | `0x8018F928` | `0x10` | `GXClearGPMetric` |

### CARD (79)

| US | PAL | size | name |
|---|---|---|---|
| `0x8017D8E8` | `0x80180150` | `0x34` | `__CARDSyncCallback` |
| `0x8017D91C` | `0x80180184` | `0xD8` | `__CARDExtHandler` |
| `0x8017D9F4` | `0x8018025C` | `0x118` | `__CARDExiHandler` |
| `0x8017DB0C` | `0x80180374` | `0xA8` | `__CARDTxHandler` |
| `0x8017DBB4` | `0x8018041C` | `0x84` | `__CARDUnlockedHandler` |
| `0x8017DC38` | `0x801804A0` | `0xC0` | `__CARDEnableInterrupt` |
| `0x8017DCF8` | `0x80180560` | `0xF0` | `__CARDReadStatus` |
| `0x8017DED8` | `0x80180740` | `0xAC` | `__CARDClearStatus` |
| `0x8017DF84` | `0x801807EC` | `0xA4` | `TimeoutHandler@CARDBios` |
| `0x8017E2C8` | `0x80180B30` | `0x110` | `UnlockedCallback@CARDBios` |
| `0x8017E5FC` | `0x80180E64` | `0x134` | `__CARDReadSegment` |
| `0x8017E97C` | `0x801811E4` | `0xAC` | `CARDInit` |
| `0x8017EA28` | `0x80181290` | `0x8` | `__CARDGetFontEncode` |
| `0x8017EA30` | `0x80181298` | `0x38` | `__CARDSetDiskID` |
| `0x8017EA68` | `0x801812D0` | `0xB8` | `__CARDGetControlBlock` |
| `0x8017EB20` | `0x80181388` | `0x64` | `__CARDPutControlBlock` |
| `0x8017EB84` | `0x801813EC` | `0x150` | `CARDFreeBlocks` |
| `0x8017ECD4` | `0x8018153C` | `0x84` | `CARDGetSectorSize` |
| `0x8017ED58` | `0x801815C0` | `0x98` | `__CARDSync` |
| `0x8017EDF0` | `0x80181658` | `0x50` | `OnReset@CARDBios` |
| `0x8017EE90` | `0x801816F8` | `0x16C` | `bitrev@CARDUnlock` |
| `0x8017EFFC` | `0x80181864` | `0x144` | `ReadArrayUnlock@CARDUnlock` |
| `0x8017F140` | `0x801819A8` | `0xC4` | `DummyLen@CARDUnlock` |
| `0x8017F204` | `0x80181A6C` | `0xB58` | `__CARDUnlock` |
| `0x8017FD5C` | `0x801825C4` | `0x70` | `InitCallback@CARDUnlock` |
| `0x8017FDCC` | `0x80182634` | `0x324` | `DoneCallback@CARDUnlock` |
| `0x801800F0` | `0x80182958` | `0xDC` | `BlockReadCallback@CARDRdwr` |
| `0x801801CC` | `0x80182A34` | `0x64` | `__CARDRead` |
| `0x80180380` | `0x80182BE8` | `0x8` | `__CARDGetFatBlock` |
| `0x80180388` | `0x80182BF0` | `0xD4` | `WriteCallback@CARDBlock` |
| `0x8018045C` | `0x80182CC4` | `0xC8` | `EraseCallback@CARDBlock` |
| `0x80180524` | `0x80182D8C` | `0x118` | `__CARDAllocBlock` |
| `0x801806D8` | `0x80182F40` | `0xAC` | `__CARDUpdateFatBlock` |
| `0x80180784` | `0x80182FEC` | `0x8` | `__CARDGetDirBlock` |
| `0x8018078C` | `0x80182FF4` | `0xD0` | `WriteCallback@CARDDir` |
| `0x8018085C` | `0x801830C4` | `0xC8` | `EraseCallback@CARDDir` |
| `0x80180924` | `0x8018318C` | `0xC4` | `__CARDUpdateDir` |
| `0x801809E8` | `0x80183250` | `0x1B0` | `__CARDCheckSum` |
| `0x80180B98` | `0x80183400` | `0x284` | `VerifyID@CARDCheck` |
| `0x80180E1C` | `0x80183684` | `0x240` | `VerifyDir@CARDCheck` |
| `0x8018105C` | `0x801838C4` | `0x284` | `VerifyFAT@CARDCheck` |
| `0x801812E0` | `0x80183B48` | `0x8C` | `__CARDVerify` |
| `0x8018136C` | `0x80183BD4` | `0x590` | `CARDCheckExAsync` |
| `0x801818FC` | `0x80184164` | `0x54` | `CARDCheck` |
| `0x80181950` | `0x801841B8` | `0xCC` | `IsCard@CARDMount` |
| `0x80181A1C` | `0x80184284` | `0x17C` | `CARDProbeEx` |
| `0x80181FEC` | `0x80184854` | `0x138` | `__CARDMountCallback` |
| `0x80182124` | `0x8018498C` | `0x1A0` | `CARDMountAsync` |
| `0x801822C4` | `0x80184B2C` | `0x48` | `CARDMount` |
| `0x8018230C` | `0x80184B74` | `0x9C` | `DoUnmount@CARDMount` |
| `0x801823A8` | `0x80184C10` | `0xAC` | `CARDUnmount` |
| `0x80182454` | `0x80184CBC` | `0x144` | `FormatCallback@CARDFormat` |
| `0x80182598` | `0x80184E00` | `0x658` | `__CARDFormatRegionAsync` |
| `0x80182BF0` | `0x80185458` | `0x54` | `CARDFormat` |
| `0x80182C44` | `0x801854AC` | `0x68` | `__CARDCompareFileName` |
| `0x80182CAC` | `0x80185514` | `0x94` | `__CARDAccess` |
| `0x80182D40` | `0x801855A8` | `0x134` | `__CARDIsWritable` |
| `0x80182E74` | `0x801856DC` | `0xF4` | `__CARDIsReadable` |
| `0x80182F68` | `0x801857D0` | `0x150` | `__CARDGetFileNo` |
| `0x801830B8` | `0x80185920` | `0x11C` | `CARDOpen` |
| `0x801831D4` | `0x80185A3C` | `0x54` | `CARDClose` |
| `0x80183230` | `0x80185A98` | `0x130` | `CreateCallbackFat@CARDCreate` |
| `0x80183360` | `0x80185BC8` | `0x220` | `CARDCreateAsync` |
| `0x80183580` | `0x80185DE8` | `0x48` | `CARDCreate` |
| `0x801835C8` | `0x80185E30` | `0x1B8` | `__CARDSeek` |
| `0x80183780` | `0x80185FE8` | `0x130` | `ReadCallback@CARDRead` |
| `0x801838B0` | `0x80186118` | `0x144` | `CARDReadAsync` |
| `0x801839F4` | `0x8018625C` | `0x48` | `CARDRead` |
| `0x80183A3C` | `0x801862A4` | `0x170` | `WriteCallback@CARDWrite` |
| `0x80183BAC` | `0x80186414` | `0xB0` | `EraseCallback@CARDWrite` |
| `0x80183C5C` | `0x801864C4` | `0x114` | `CARDWriteAsync` |
| `0x80183D70` | `0x801865D8` | `0x48` | `CARDWrite` |
| `0x80183DB8` | `0x80186620` | `0xA4` | `DeleteCallback@CARDDelete` |
| `0x80183E5C` | `0x801866C4` | `0x110` | `CARDDeleteAsync` |
| `0x80183F6C` | `0x801867D4` | `0x48` | `CARDDelete` |
| `0x80183FB4` | `0x8018681C` | `0x1F8` | `UpdateIconOffsets@CARDStat` |
| `0x801841AC` | `0x80186A14` | `0x114` | `CARDGetStatus` |
| `0x801842C0` | `0x80186B28` | `0x174` | `CARDSetStatusAsync` |
| `0x80184434` | `0x80186C9C` | `0x48` | `CARDSetStatus` |

### THP (2)

| US | PAL | size | name |
|---|---|---|---|
| `0x801B70B4` | `0x801B99B0` | `0x114` | `THPSimpleInit` |
| `0x801FD144` | `0x801FFB38` | `0xA0` | `THPInit` |

### MSL (3)

| US | PAL | size | name |
|---|---|---|---|
| `0x801569E0` | `0x80159290` | `0x98` | `vprintf` |
| `0x80158A0C` | `0x8015B2BC` | `0x8` | `srand` |
| `0x80158A14` | `0x8015B2C4` | `0x20` | `rand` |

---

## Appendix B. Game and HAL library functions

Functions outside the SDK whose role was established. All are `cbr_decomp` `fn_XXXXXXXX` symbols. Names are unknown unless stated. US and PAL addresses were each read in the disassembly of their version, or matched by identical code after masking addresses. Sizes are the `cbr_decomp` bounds at the US address.

### Game core

| US | PAL | size | role |
|---|---|---|---|
| `0x8000A4B8` | `0x8000A4D8` | `0x68` | `CGame` vtable +`0x28`: frame interval (section 8) |
| `0x8000A678` | `0x8000A698` | `0x60` | AI DMA callback: calls the previous callback, then polls the microphone driver |
| `0x8000A6D8` | `0x8000A6F8` | `0x180` | microphone state machine: probes slot B every frame during gameplay |
| `0x8000DFA8` | `0x8000DFE4` | `0x194C` | `CGame` vtable +`0x1C`: called every frame after +`0x18` |
| `0x8000FACC` | `0x8000FB30` | `0x1204` | `CGame` vtable +`0x18`: called every frame with the elapsed fields; polls the save thread |
| `0x80011BD8` | `0x80011D00` | `0xE5C` | `CGame` vtable +`0x14`: called every frame; runs the scene loader |
| `0x80012A8C` | `0x80012C08` | `0xAB0` | `CGame` vtable +`0x10`: initialisation of all subsystems |
| `0x8001D8C0` | `0x8001DCA4` | `0xE8` | system init: GQR2–GQR5, `srand(OSGetTick())`, arena, HAL system init |
| `0x8006EE24` | `0x80070C70` | `0x514` | scene loader (state machine; builds the `.bin` and `.rel` paths) |
| `0x801A3F18` | `0x801A6790` | `0x244` | issues a HAL `devcom.c` request, then busy-waits until a state field leaves 2 |
| `0x801A923C` | `0x801ABB38` | `0x88` | REL module unloader: epilog, `OSUnlink`, frees BSS and module |
| `0x801A92C4` | `0x801ABBC0` | `0x104` | REL module loader: reads the file, allocates BSS, `OSLink`, calls the prolog |

All `[verified: Ghidra]`.

### Object-loader threads

| US | PAL | size | role |
|---|---|---|---|
| `0x80131FAC` | `0x801347B8` | `0x94` | waits for a loaded object: `OSYieldThread` loop on a virtual predicate |
| `0x80132040` | `0x8013484C` | `0xB4` | posts a request to a loader thread (one of 8 slots, blocking `OSSendMessage`) |
| `0x801320F4` | `0x80134900` | `0x4C` | loader thread body: `OSReceiveMessage`, then a virtual method |
| `0x801321FC` | `0x80134A08` | `0xA8` | waits for a loaded object (second variant) |
| `0x801322A4` | `0x80134AB0` | `0xB4` | posts a request (second variant) |
| `0x80132358` | `0x80134B64` | `0x4C` | loader thread body |
| `0x801323DC` | `0x80134BE8` | `0x4C` | loader thread body |
| `0x80132504` | `0x80134D10` | `0xC8` | creates a loader thread: queue of 8 messages, 8 KiB stack, `OSCreateThread` (priority 16 or 17, detached), `OSResumeThread` |

All `[verified: Ghidra + trace]`.

The third loader thread (priority 17; US `0x80380008`, PAL `0x80386E08`) also builds HSD materials: in US `new-game`, `HSD_MObjAlloc` (US `0x801BA494`) runs on it and the main thread (priority 16), made ready by an interrupt, preempts it inside `hsdNew` (during its `memset`). A port that runs a decompiled function as one host call cannot switch threads in the middle of it `[verified: nested-switch trace of the runtime, 2026-12-14]`. With one host stack per guest thread, the switch is made there: in US `new-game` the loader thread is preempted once, inside `hsdNew` (not in its `memset`), at guest tick 1,477,701,260, and resumes 675,673 ticks later; in PAL `new-game` it calls `hsdNew` 1,832 times and is never preempted in the middle of one `[verified: thread-switch trace of the fiber runtime, production and oracle builds, 2026-12-14]`.

In `load-game` (up to `new-game`), the third loader thread also runs `CFile::ReadCheck` (US `0x8019F8D8`, PAL `0x801A2150`) 120 times in both versions, which calls `DCInvalidateRange` there; the two loader threads of priority 16 run `CFile::ReadCheck` too, and one of them `CFile::ConvertPathToEntrynum`. The material TEV setup (`MObjSetupTev`, US `0x801BA150`, PAL `0x801BCA4C`) runs only on the main thread in that scenario (1.87 million calls in US, 1.95 million in PAL) `[verified: per-thread census of the runtime's nested-switch trace, 2026-12-14]`.

### Memory card

Wrappers around the CARD API (section 12). All `[verified: Ghidra]`.

| US | PAL | size | wraps |
|---|---|---|---|
| `0x801A93C8` | `0x801ABCC4` | `0x11C` | result code to name (debug output only) |
| `0x801A94E4` | `0x801ABDE0` | `0x54` | `CARDSetStatus` |
| `0x801A9538` | `0x801ABE34` | `0x54` | `CARDGetStatus` |
| `0x801A958C` | `0x801ABE88` | `0xB0` | `CARDFreeBlocks` + `CARDGetSectorSize`; returns free bytes / sector size |
| `0x801A963C` | `0x801ABF38` | `0x70` | `CARDWrite` |
| `0x801A96AC` | `0x801ABFA8` | `0x7C` | `CARDRead` + `DCInvalidateRange` |
| `0x801A9728` | `0x801AC024` | `0x50` | `CARDDelete` |
| `0x801A9778` | `0x801AC074` | `0x38` | `CARDClose` |
| `0x801A97B0` | `0x801AC0AC` | `0x40` | `CARDClose`, keeping the result |
| `0x801A97F0` | `0x801AC0EC` | `0x54` | `CARDOpen` |
| `0x801A9844` | `0x801AC140` | `0x64` | `CARDCreate` |
| `0x801A98A8` | `0x801AC1A4` | `0x40` | `CARDFormat` |
| `0x801A98E8` | `0x801AC1E4` | `0x40` | `CARDCheck` |
| `0x801A9928` | `0x801AC224` | `0x38` | `CARDUnmount` |
| `0x801A9960` | `0x801AC25C` | `0x40` | `CARDUnmount`, keeping the result |
| `0x801A99A0` | `0x801AC29C` | `0x58` | `CARDMount` |
| `0x801A99F8` | `0x801AC2F4` | `0x3C` | `CARDProbeEx`, no retry |
| `0x801A9A34` | `0x801AC330` | `0x6C` | `CARDProbeEx`, with retry |
| `0x801A9AA0` | `0x801AC39C` | `0x34` | `CARDInit` |

Save manager. Each "start" function creates the thread whose entry is listed with it. All `[verified: Ghidra]`.

| US | PAL | size | role |
|---|---|---|---|
| `0x80087190` | `0x800890EC` | `0x378` | reads both copies of a save and keeps the first valid one (section 12) |
| `0x80087854` | `0x800897B0` | `0x1C8` | creates `CHIBIROBO(n)` (`0xC000` bytes) or opens it if it exists, then checks its length |
| `0x80087A1C` | `0x80089978` | `0x24` | per-frame card probe, called by the title and in-game menus |
| `0x80088848` | `0x8008A7E4` | `0x58` | has the save thread finished (`OSIsThreadTerminated`) |
| `0x80088B4C` / `0x800888A0` | `0x8008AAE8` / `0x8008A83C` | `0xAC` / `0x278` | start / thread: delete slot *n* |
| `0x80088E78` / `0x80088BF8` | `0x8008AE14` / `0x8008AB94` | `0xA8` / `0x250` | start / thread: check the card, format only after −6 or −13 |
| `0x80089288` / `0x80088F20` | `0x8008B224` / `0x8008AEBC` | `0xB4` / `0x338` | start / thread: find whether any save exists |
| `0x80089890` / `0x8008933C` | `0x8008B82C` / `0x8008B2D8` | `0xEC` / `0x524` | start / thread: list slots 0–9 and free blocks |
| `0x80089C90` / `0x8008997C` | `0x8008BC2C` / `0x8008B918` | `0xAC` / `0x2E0` | start / thread: load slot *n* |
| `0x8008A1F4` / `0x80089D3C` | `0x8008C190` / `0x8008BCD8` | `0xAC` / `0x484` | start / thread: save slot *n* |
| `0x8008A2A8` | `0x8008C244` | `0x6C` | save manager init: `CARDInit`, a CARD library setting call with `TRUE` (US `0x8017EE40` / PAL `0x801816A8`), clears the manager object |

### HAL graphics

All `[verified: Ghidra + trace]`.

| US | PAL | size | role |
|---|---|---|---|
| `0x801AB6BC` | `0x801ADFB8` | `0x2A0` | `shadow.c`: writes vertex data inline |
| `0x801AD29C` | `0x801AFB98` | `0x31C` | `pobj.c`: re-emits a display list's vertices inline, with CPU-transformed positions and normals |
| `0x801B1C9C` | `0x801B4598` | `0xE78` | `psdisp.c` (particle display): writes vertex data inline |
| `0x801CA87C` | `0x801CD178` | `0x13C` | system init: `DVDInit`, `GXInit`, video init, `VIWaitForRetrace` |
| `0x801CB850` | `0x801CE14C` | `0x44` | draw-done callback: clears a HAL flag, calls an optional user callback |
| `0x801CB8A4` | `0x801CE1A0` | `0x258` | display copy, once per frame (`GXCopyDisp`) |
| `0x801CBAFC` | `0x801CE3F8` | `0x208` | end of frame, called by `main`: `GXSetDrawDone` once per frame |
| `0x801CBE78` | `0x801CE774` | `0x228` | video init: `VIInit`, `VIGetTvFormat`, `GXSetDrawDoneCallback` |
| `0x801CD714` | `0x801D0010` | `0x26C` | pad init: `PADInit` |
| `0x801D8F48` | `0x801DB844` | `0x4FC` | TEV constant colours: `GXSetTevKColor` and `GXSetTevColor` from an uninitialised stack array (section 14) |
| `0x801D9444` | `0x801DBD40` | `0x6C` | caller of the previous function |

### Other inline vertex writers

These functions write vertex data to the pipe after a call to `GXBegin` `[verified: Ghidra]`. With `shadow.c`, `pobj.c` and `psdisp.c` above, they are the 26 writers outside the SDK.

| US | PAL | size | note |
|---|---|---|---|
| `0x801943FC` | `0x80196C64` | `0xBD8` | |
| `0x8019BC60` | `0x8019E4D8` | `0x2A4` | game C++ drawing framework |
| `0x8019BF04` | `0x8019E77C` | `0x1FC` | game C++ drawing framework |
| `0x8019C258` | `0x8019EAD0` | `0x2F4` | game C++ drawing framework |
| `0x8019C54C` | `0x8019EDC4` | `0x200` | game C++ drawing framework |
| `0x8019C8A4` | `0x8019F11C` | `0x294` | game C++ drawing framework |
| `0x8019CB38` | `0x8019F3B0` | `0x284` | game C++ drawing framework |
| `0x8019CDBC` | `0x8019F634` | `0x2A4` | game C++ drawing framework |
| `0x8019D060` | `0x8019F8D8` | `0x29C` | game C++ drawing framework |
| `0x8019D2FC` | `0x8019FB74` | `0x284` | game C++ drawing framework |
| `0x8019D580` | `0x8019FDF8` | `0x264` | game C++ drawing framework |
| `0x8019D7E4` | `0x801A005C` | `0x280` | game C++ drawing framework |
| `0x8019DA64` | `0x801A02DC` | `0x298` | game C++ drawing framework |
| `0x8019DCFC` | `0x801A0574` | `0x260` | game C++ drawing framework |
| `0x8019FF28` | `0x801A27A0` | `0x1B8` | |
| `0x801A00E0` | `0x801A2958` | `0x224` | textured sprite: strips of 4 vertices (float position, 32-bit colour, 8-bit texture coordinates); the heaviest writer |
| `0x801A66A4` | `0x801A8F1C` | `0x159C` | also makes EFB-to-texture copies |
| `0x801A7FC4` | `0x801AA8B8` | `0x32C` | |
| `0x801A839C` | `0x801AAC5C` | `0x404` | |
| `0x801B3218` | `0x801B5B14` | `0xCDC` | |
| `0x801B4934` | `0x801B7230` | `0x464` | |
| `0x801B4D98` | `0x801B7694` | `0x6F4` | |
| `0x801B71D8` | `0x801B9AD4` | `0xD0` | |

### HAL sound, THP sample and microphone driver

| US | PAL | size | role |
|---|---|---|---|
| `0x801B5B1C` | `0x801B8418` | `0x178` | THPSimple AI DMA callback (section 10) `[verified: Ghidra + trace]` |
| `0x801B5D48` | `0x801B8644` | `0x3BC` | THPSimple audio mix: copy, or THP audio added with saturation `[verified: Ghidra]` |
| `0x801E8D84` | `0x801EB778` | `0x30C` | AUX effect setup (section 10) `[verified: Ghidra]` |
| `0x801EA5CC` | `0x801ECFC0` | `0x4D8` | `devcom.c` transfer: `DVDReadAsyncPrio`, then `ARQPostRequest` from the callbacks `[verified: Ghidra + trace]` |
| `0x801EAE54` | `0x801ED848` | `0x2A4` | `devcom.c` transfer (second) `[verified: Ghidra + trace]` |
| `0x801EB3A4` | `0x801EDD98` | `0x270` | `devcom.c` request: disc to RAM to ARAM `[verified: Ghidra]` |
| `0x801EC754` | `0x801EF148` | `0x17C` | loads a sound-effect bank `[verified: Ghidra + trace]` |
| `0x801F07D8` | `0x801F31CC` | `0x1D0` | AX frame callback, every 5 ms: frees voices, synthesizer, stream service `[verified: Ghidra + trace]` |
| `0x801F1078` | `0x801F3A6C` | `0x934` | `.hps` stream service: re-chains ADPCM loop and end addresses `[verified: Ghidra + trace]` |
| `0x801F29A8` | `0x801F539C` | `0x468` | `HSD_AudioInit` (name from its own assertion strings) `[verified: Ghidra]` |
| `0x801F2E10` | `0x801F5804` | `0xEC` | microphone driver init: 2 channels, 3 alarms, one of them periodic (5 ms) `[verified: Ghidra + trace]` |
| `0x801F2EFC` | `0x801F58F0` | `0x10C` | microphone probe (section 9) `[verified: Ghidra]` |
| `0x801F452C` | `0x801F6F20` | `0x120` | microphone periodic alarm handler `[verified: Ghidra + trace]` |

---

## Appendix C. GX functions verified on 2026-10-19

Forty-six GX functions that the step-10c inventory had matched by function order and size, without further proof. They are not in appendix A. Each name is now `[verified: Ghidra]`: we read the PAL disassembly and checked three things against the public SDK API.
- **What the function writes.** These are the fields of the GX state or of the caller's object. We compared them with the hardware register layouts (BP, CP), as described in Dolphin's `BPMemory.h` and `CPMemory.h` (read only, for the meaning of the bits).
- **Who reads those fields.** This is a function already verified in appendix A, for example `GXCopyDisp`, `GXLoadTexObjPreLoaded`, `GXLoadTlut`, `__GXSetVCD`, `__GXSetVAT` or `__GXSetDirtyState`.
- **The callers**, and the arguments they pass.

US addresses: PAL − `0x2868` for the whole library, with the same sizes. Forty-five of the 46 functions have a masked-code signature (section 7) that is unique in both DOLs at these addresses `[verified: signatures]`. `__GXUpdateBPMask` is a lone `blr`: it is anchored on its callers `__GXSetDirtyState` and `GXBegin`, which call it in both versions.

`games/chibi-robo/symbols/supplement.tsv` now lists these 46 names and the 113 GX names of appendix A, each with its evidence. In that file the static function `GXDrawCubeFace@GXDraw` is written `GXDrawCubeFace`.

| US | PAL | size | name |
|---|---|---|---|
| `0x801859A8` | `0x80188210` | `0x70` | `GXInitFifoPtrs` |
| `0x80185A18` | `0x80188280` | `0xC` | `GXInitFifoLimits` |
| `0x80185F68` | `0x801887D0` | `0x26C` | `GXSetVtxDesc` |
| `0x801861D4` | `0x80188A3C` | `0x288` | `GXSetVtxDescv` |
| `0x80186518` | `0x80188D80` | `0x124` | `__GXCalculateVLim` |
| `0x8018663C` | `0x80188EA4` | `0x1B4` | `GXGetVtxDesc` |
| `0x801867F0` | `0x80189058` | `0x90` | `GXGetVtxDescv` |
| `0x80186880` | `0x801890E8` | `0x38` | `GXClearVtxDesc` |
| `0x801868B8` | `0x80189120` | `0x25C` | `GXSetVtxAttrFmt` |
| `0x80186B14` | `0x8018937C` | `0x280` | `GXSetVtxAttrFmtv` |
| `0x80186E1C` | `0x80189684` | `0x280` | `GXGetVtxAttrFmt` |
| `0x8018709C` | `0x80189904` | `0x74` | `GXGetVtxAttrFmtv` |
| `0x80187E44` | `0x8018A6AC` | `0x88` | `__GXSendFlushPrim` |
| `0x80188014` | `0x8018A87C` | `0x144` | `GXAdjustForOverscan` |
| `0x80188158` | `0x8018A9C0` | `0x7C` | `GXSetDispCopySrc` |
| `0x801881D4` | `0x8018AA3C` | `0x7C` | `GXSetTexCopySrc` |
| `0x80188250` | `0x8018AAB8` | `0x34` | `GXSetDispCopyDst` |
| `0x80188284` | `0x8018AAEC` | `0x130` | `GXSetTexCopyDst` |
| `0x801883B4` | `0x8018AC1C` | `0x24` | `GXSetDispCopyFrame2Field` |
| `0x801883D8` | `0x8018AC40` | `0x58` | `GXSetCopyClamp` |
| `0x80188AD8` | `0x8018B340` | `0x190` | `GXInitLightSpot` |
| `0x80188C68` | `0x8018B4D0` | `0xD0` | `GXInitLightDistAttn` |
| `0x801890A8` | `0x8018B910` | `0x15C` | `GXGetTexBufferSize` |
| `0x80189204` | `0x8018BA6C` | `0xC8` | `__GetImageTileCount` |
| `0x801892CC` | `0x8018BB34` | `0x24C` | `GXInitTexObj` |
| `0x80189518` | `0x8018BD80` | `0x48` | `GXInitTexObjCI` |
| `0x80189560` | `0x8018BDC8` | `0x164` | `GXInitTexObjLOD` |
| `0x801896C4` | `0x8018BF2C` | `0x10` | `GXGetTexObjWidth` |
| `0x801896D4` | `0x8018BF3C` | `0x10` | `GXGetTexObjHeight` |
| `0x801898D4` | `0x8018C13C` | `0x38` | `GXInitTlutObj` |
| `0x80189B18` | `0x8018C380` | `0x14` | `GXSetTexRegionCallback` |
| `0x80189B2C` | `0x8018C394` | `0x14` | `GXSetTlutRegionCallback` |
| `0x8018A260` | `0x8018CAC8` | `0x24` | `GXSetNumIndStages` |
| `0x8018A284` | `0x8018CAEC` | `0x48` | `GXSetTevDirect` |
| `0x8018A2CC` | `0x8018CB34` | `0x4` | `__GXUpdateBPMask` |
| `0x8018A568` | `0x8018CDD0` | `0x64` | `GXSetTevColorS10` |
| `0x8018AA1C` | `0x8018D284` | `0x28` | `GXSetNumTevStages` |
| `0x8018AC58` | `0x8018D4C0` | `0x1B0` | `GXInitFogAdjTable` |
| `0x8018B22C` | `0x8018DA94` | `0x6CC` | `GXDrawCylinder` |
| `0x8018B8F8` | `0x8018E160` | `0x37C` | `GXDrawSphere` |
| `0x8018BC74` | `0x8018E4DC` | `0x218` | `GXDrawCubeFace@GXDraw` |
| `0x8018BE8C` | `0x8018E6F4` | `0x250` | `GXDrawCube` |
| `0x8018C14C` | `0x8018E9B4` | `0x174` | `GXProject` |
| `0x8018C3F0` | `0x8018EC58` | `0x48` | `GXGetProjectionv` |
| `0x8018C650` | `0x8018EEB8` | `0x58` | `GXSetViewportJitter` |
| `0x8018C6F0` | `0x8018EF58` | `0x24` | `GXGetViewportv` |

How each family was checked:
- **FIFO objects**:
  - `GXInitFifoPtrs` sets the read pointer, the write pointer and the distance between them, with interrupts disabled;
  - `GXInitFifoLimits` sets the two watermarks;
  - both are called only by `GXInitFifoBase`, with (base, base) and (size − `0x4000`, half the size).
- **Vertex descriptors and formats**:
  - `GXSetVtxDesc` and `GXSetVtxDescv` write the CP VCD_LO and VCD_HI fields: 1-bit matrix indices, 2-bit position, normal, colour and texture-coordinate types. `GXSetVtxAttrFmt` and `GXSetVtxAttrFmtv` write the VAT A, B and C fields of one vertex format (count, type, fraction).
  - Both setters only mark the state dirty. `__GXSetVCD` and `__GXSetVAT` write the registers later.
  - The getters read the same fields back. `GXGetVtxDescv` and `GXGetVtxAttrFmtv` loop over them and end the list with attribute `0xFF`.
  - `GXClearVtxDesc` leaves only the direct position.
  - `__GXCalculateVLim` computes the vertex size from these fields. `__GXSetDirtyState` calls it when the descriptor or the format is dirty.
  - `__GXSendFlushPrim` writes a triangle-strip header followed by zero bytes. It is called by `GXBegin` and `GXCallDisplayList`.
- **Copies**:
  - `GXSetDispCopySrc` and `GXSetTexCopySrc` build the BP `0x49`/`0x4A` words (source corner and size). `GXSetDispCopyDst` and `GXSetTexCopyDst` build BP `0x4D` (destination stride).
  - The display-copy words are the ones `GXCopyDisp` sends, and the texture-copy words the ones `GXCopyTex` sends.
  - `GXSetDispCopyFrame2Field` sets bits 12-13 of the BP `0x52` copy control.
  - `GXSetCopyClamp` sets bits 0-1 (clamp top and bottom) of both copy controls. Step 10c had guessed `__GXGetNumXfbLines` for it, from order and size alone. `__GXInitGX` calls it with 3, both edges.
  - `GXSetTexCopyDst` calls `__GetImageTileCount`, which returns the tile counts of a texture format.
  - `GXAdjustForOverscan` copies a `GXRenderModeObj` and shrinks its sizes by the margins.
- **Textures**:
  - `GXInitTexObj` builds the TX_SETMODE0, TX_SETIMAGE0 and TX_SETIMAGE3 words that `GXLoadTexObjPreLoaded` sends: wrap, filters, width − 1, height − 1, format, address >> 5. `GXInitTexObjLOD` adds the LOD fields of TX_SETMODE0 and TX_SETMODE1.
  - `GXInitTexObjCI` calls `GXInitTexObj`, then stores the TLUT name.
  - `GXGetTexObjWidth` and `GXGetTexObjHeight` return TX_SETIMAGE0 bits 0-9 and 10-19, plus one.
  - `GXGetTexBufferSize` uses the same tile sizes per format, summed over the mipmap levels.
  - `GXInitTlutObj` builds the BP `0x64` word that `GXLoadTlut` sends.
  - `GXSetTexRegionCallback` and `GXSetTlutRegionCallback` swap the callback pointers that `GXLoadTexObj` and `GXLoadTlut` call. `__GXInitGX` passes `__GXDefaultTexRegionCallback` and `__GXDefaultTlutRegionCallback`.
- **TEV and general mode**:
  - `GXSetNumTevStages` writes BP `0x00` bits 10-13 (count − 1), and `GXSetNumIndStages` bits 16-18.
  - `GXSetTevDirect` is a tail call of `GXSetTevIndirect` with all-zero arguments.
  - `GXSetTevColorS10` uses the same BP `0xE0`+2n and `0xE1`+2n write pattern as `GXSetTevColor`, with 11-bit components.
  - `__GXUpdateBPMask` is empty; `__GXSetDirtyState` calls it for dirty bit `0x2`.
- **Lights and fog**:
  - `GXInitLightSpot` stores the angle attenuation (a0-a2) and `GXInitLightDistAttn` the distance attenuation (k0-k2): the same fields as `GXInitLightAttn`.
  - `GXInitFogAdjTable` fills the 10 entries of 12 bits that `GXSetFogRangeAdj` sends.
- **Transform**:
  - `GXGetProjectionv` and `GXGetViewportv` read back what `GXSetProjection` and `GXSetViewport` store.
  - `GXSetViewportJitter` is `GXSetViewport` plus an offset of the top edge when its field argument is 0.
  - `GXProject` transforms a point by a view matrix, a projection array in the `GXGetProjectionv` layout and a viewport.
- **GXDraw**:
  - `GXDrawCylinder`, `GXDrawSphere` and `GXDrawCube` save the vertex state with the getters above, set direct `f32` positions and normals on vertex format 3, write their vertices inline after `GXBegin`, then restore the state. These are the three "helper functions" of section 11.
  - `GXDrawCylinder` makes one triangle strip and two fans, `GXDrawSphere` one strip per band.
  - `GXDrawCube` makes one quad list of 24 vertices, built by six calls of the static `GXDrawCubeFace`.

**Object layouts used by this SDK revision** `[verified: Ghidra]`, for native code that reads the game's own objects:

| object | layout |
|---|---|
| `GXFifoObj` | `+0x00` base, `+0x04` top (last word), `+0x08` size, `+0x0C` high watermark, `+0x10` low watermark, `+0x14` read pointer, `+0x18` write pointer, `+0x1C` distance |
| `GXTexObj` (`0x20` bytes) | `+0x00` TX_SETMODE0 word, `+0x04` TX_SETMODE1 word, `+0x08` TX_SETIMAGE0 word, `+0x0C` image address >> 5, `+0x14` format, `+0x18` TLUT name (CI formats), `+0x1C` load tile count (u16), `+0x1E` load format (u8), `+0x1F` flags (bit 0 = mipmap, bit 1 = not colour-indexed) |
| `GXTlutObj` | `+0x00` TLUT format (bits 10-11), `+0x04` BP `0x64` word (table address >> 5), `+0x08` entry count (u16) |
| `GXLightObj` | `+0x0C` colour, `+0x10` a0-a2, `+0x1C` k0-k2, `+0x28` position, `+0x34` direction (negated) |

## Appendix D. Audio SDK functions verified on 2026-10-19

Fifty-one functions of the AI, DSP and AX libraries that the step-10d inventory had matched by function order, size and call graph, without further proof. They are not in appendix A. Each name is now `[verified: Ghidra]`: we read the PAL disassembly and checked what the function reads and writes, and who calls it.
- **AI and DSP**: the code was compared with the CC0 reference sources `ai.c`, `dsp.c`, `dsp_task.c` and `dsp_debug.c` in `cbr_decomp/decomp_dtk_main` (hardware registers `0xCC006C00`-`0xCC006C08` and `0xCC005000`-`0xCC005036`, task-list links, call order).
- **AX** has no reference source (section 7). Each name was checked against the state it shares with functions already verified in appendix A, and against its place in the init and quit sequences. Dolphin's AX HLE (`AX.h` command numbers, `AXStructs.h` parameter-block layout) was read for the meaning of the command list and of the PB fields only.

US addresses: PAL − `0x2874` up to `AIInit`, then PAL − `0x2868` from `__AISHandler` to the end of the DSP library (the US DOL has the extra 12-byte `AIReset` after `AIInit`). Sizes are equal in both versions. For 36 of the 51 functions the masked-code signature (section 7) is unique in both DOLs at these addresses `[verified: signatures]`. Fourteen others have masked code that also occurs elsewhere, and `__AXGetCurrentProfile` had no signature computed. Each of these fifteen lies between two functions with unique signatures, and every function in between has the same size at the same offset in both DOLs.

`games/chibi-robo/symbols/supplement.tsv` now lists these 51 names, plus the 44 audio names of appendix A that it lacked, each with its evidence.

**Correction.** PAL `0x8017725C` / US `0x801749E8` is the `static` function `__AI_set_stream_sample_rate` of `ai.c`, not `AISetStreamSampleRate`. Its body is the reference body of `__AI_set_stream_sample_rate`, with no `rate == 1` test. Its only caller is `AIInit`, with argument 1, and the reference `AIInit` makes exactly that call. The reference's public `AISetStreamSampleRate` is a separate 16-byte function, which this DOL does not contain.

| US | PAL | size | name |
|---|---|---|---|
| `0x8017480C` | `0x80177080` | `0xD8` | `AISetStreamPlayState` |
| `0x801748E4` | `0x80177158` | `0x10` | `AIGetStreamPlayState` |
| `0x801749D4` | `0x80177248` | `0x14` | `AIGetDSPSampleRate` |
| `0x801749E8` | `0x8017725C` | `0xD4` | `__AI_set_stream_sample_rate` |
| `0x80174ABC` | `0x80177330` | `0x10` | `AIGetStreamSampleRate` |
| `0x80174AE8` | `0x8017735C` | `0x10` | `AIGetStreamVolLeft` |
| `0x80174B14` | `0x80177388` | `0x10` | `AIGetStreamVolRight` |
| `0x80174C9C` | `0x80177504` | `0x7C` | `__AISHandler` |
| `0x80174DC4` | `0x8017762C` | `0x58` | `__AICallbackStackSwitch` |
| `0x80174E1C` | `0x80177684` | `0x1E4` | `__AI_SRC_INIT` |
| `0x8017CE90` | `0x8017F6F8` | `0x8` | `DSPCheckInit` |
| `0x8017CF08` | `0x8017F770` | `0x40` | `DSPCancelTask` |
| `0x8017D010` | `0x8017F878` | `0x50` | `__DSP_debug_printf` |
| `0x8017D7B0` | `0x80180018` | `0xA0` | `__DSP_insert_task` |
| `0x8017D850` | `0x801800B8` | `0x94` | `__DSP_remove_task` |
| `0x80176FC0` | `0x80179828` | `0x34` | `AXQuit` |
| `0x80176FF4` | `0x8017985C` | `0x18` | `__AXGetStackHead` |
| `0x8017700C` | `0x80179874` | `0x74` | `__AXServiceCallbackStack` |
| `0x80177080` | `0x801798E8` | `0xB4` | `__AXAllocInit` |
| `0x80177134` | `0x8017999C` | `0xB4` | `__AXAllocQuit` |
| `0x801771E8` | `0x80179A50` | `0x20` | `__AXPushFreeStack` |
| `0x80177208` | `0x80179A70` | `0x10` | `__AXPushCallbackStack` |
| `0x80177218` | `0x80179A80` | `0x1C` | `__AXPopCallbackStack` |
| `0x80177234` | `0x80179A9C` | `0x94` | `__AXRemoveFromStack` |
| `0x801772C8` | `0x80179B30` | `0x80` | `AXFreeVoice` |
| `0x80177348` | `0x80179BB0` | `0x174` | `AXAcquireVoice` |
| `0x801774BC` | `0x80179D24` | `0xA8` | `AXSetVoicePriority` |
| `0x80177564` | `0x80179DCC` | `0xE4` | `__AXAuxInit` |
| `0x80177648` | `0x80179EB0` | `0x10` | `__AXAuxQuit` |
| `0x801777B0` | `0x8017A018` | `0x23C` | `__AXProcessAux` |
| `0x801779EC` | `0x8017A254` | `0xC` | `AXRegisterAuxACallback` |
| `0x801779F8` | `0x8017A260` | `0xC` | `AXRegisterAuxBCallback` |
| `0x80177A04` | `0x8017A26C` | `0x8` | `__AXGetCommandListCycles` |
| `0x80177A0C` | `0x8017A274` | `0x3C` | `__AXGetCommandListAddress` |
| `0x80177A48` | `0x8017A2B0` | `0x6B0` | `__AXNextFrame` |
| `0x801780F8` | `0x8017A960` | `0x24` | `__AXClInit` |
| `0x8017811C` | `0x8017A984` | `0x4` | `__AXClQuit` |
| `0x80178120` | `0x8017A988` | `0x14` | `AXSetMode` |
| `0x801788A4` | `0x8017B10C` | `0x58` | `__AXOutQuit` |
| `0x80178940` | `0x8017B1A8` | `0xC` | `__AXGetStudio` |
| `0x80178D44` | `0x8017B5AC` | `0x2C` | `__AXSPBInit` |
| `0x80178D70` | `0x8017B5D8` | `0x4` | `__AXSPBQuit` |
| `0x80178D74` | `0x8017B5DC` | `0x94` | `__AXDepopVoice` |
| `0x80178E08` | `0x8017B670` | `0x8` | `__AXGetNumVoices` |
| `0x80178E10` | `0x8017B678` | `0x74C` | `__AXServiceVPB` |
| `0x8017955C` | `0x8017BDC4` | `0x278` | `__AXSyncPBs` |
| `0x801797D4` | `0x8017C03C` | `0xC` | `__AXGetPBs` |
| `0x801797E0` | `0x8017C048` | `0x44` | `__AXSetPBDefault` |
| `0x80179824` | `0x8017C08C` | `0x204` | `__AXVPBInit` |
| `0x80179A28` | `0x8017C290` | `0x4` | `__AXVPBQuit` |
| `0x8017A39C` | `0x8017CC04` | `0x48` | `__AXGetCurrentProfile` |

How each family was checked:
- **AI** (10):
  - `AISetStreamPlayState` follows the reference line for line. It returns early if the state does not change. When the stream rate is 32 kHz and play is requested, it mutes both stream volumes, runs `__AI_SRC_INIT` with interrupts disabled, sets AICR bits 5 and 0, then restores the volumes.
  - The getters read AICR bit 0 (play state), bit 1 (stream rate) and inverted bit 6 (DSP rate), and the two bytes of AIVR (stream volumes).
  - `AIInit` installs `__AISHandler` for interrupt 8 (AI). This handler acknowledges AICR bit 3 and calls the stream callback with the sample counter `0xCC006C08`.
  - `__AICallbackStackSwitch` runs the DMA callback on the stack given to `AIInit`. Only `__AIDHandler` calls it.
  - `__AI_SRC_INIT` busy-waits on sample-counter changes and times them with `OSGetTime`.
- **DSP** (5):
  - `DSPCheckInit` returns the flag that `DSPInit` tests and sets.
  - `DSPCancelTask` sets the cancel flag (`0x2`) of a task with interrupts disabled. `__AXOutQuit` calls it.
  - `__DSP_debug_printf` is an empty variadic function. `DSPInit` and `__DSP_boot_task` call it.
  - `__DSP_insert_task` (priority-ordered insertion) and `__DSP_remove_task` (flags 0, state done, unlink) match the reference.
- **AX voice allocation** (11):
  - Voices sit on 32 doubly linked stacks, one per priority, plus a singly linked callback stack. Stack 0 is the free list.
  - `AXAcquireVoice(priority, callback, context)` takes a free voice, or steals one from a lower priority after calling its callback.
  - `AXFreeVoice` and `AXSetVoicePriority` unlink the voice with `__AXRemoveFromStack` and relink it.
  - `__AXPushFreeStack`, `__AXPushCallbackStack`, `__AXPopCallbackStack` and `__AXGetStackHead` are the stack primitives.
  - `__AXServiceCallbackStack` calls the callback of each voice the DSP dropped, then frees it.
  - `__AXAllocInit` and `__AXAllocQuit` have identical code; their callers tell them apart.
- **AX init and quit**:
  - `AXQuit` calls `__AXAllocQuit`, `__AXVPBQuit`, `__AXSPBQuit`, `__AXAuxQuit`, `__AXClQuit` and `__AXOutQuit`. This is the order of the six init calls of `AXInitEx`.
  - The three empty quit functions each directly follow the init function of the same module.
  - `__AXOutQuit` cancels the AX DSP task, sleeps until the done callback wakes it, and stops AI DMA.
- **AUX buses**:
  - `AXRegisterAuxACallback` and `AXRegisterAuxBCallback` store a callback and a context. The HAL effect setup calls the first for channel 0 and the second for channel 1.
  - `__AXAuxInit` and `__AXAuxQuit` clear these callbacks.
  - `__AXProcessAux` invalidates the bus buffer, calls the callback with it, flushes it and advances the buffer index.
- **Command list**:
  - `__AXNextFrame` writes the next command list. It starts with command 0 and the address returned by `__AXGetStudio`, followed by the PB and AUX buffer addresses. After each command it adds to a DSP-cycle counter, which `__AXGetCommandListCycles` returns to `__AXSyncPBs`.
  - `__AXGetCommandListAddress` swaps between two lists of `0x300` bytes. `__AXClInit` resets that state and the mode that `AXSetMode` stores. The only caller of `AXSetMode` is the HAL sound-mode function, which also calls `OSSetSoundMode`.
- **Voice parameter blocks**:
  - `__AXSyncPBs` walks the voices from priority 31 down within the cycle budget. For each voice it calls `__AXServiceVPB`, which copies the fields whose sync bits are set, or `__AXDepopVoice`, or it moves the voice to the callback stack.
  - `__AXDepopVoice` adds the nine depop values of a PB (`+0x52`) to nine accumulators. `__AXSPBInit` clears those accumulators.
  - `__AXGetNumVoices` returns the count kept by `__AXServiceVPB`.
  - `__AXVPBInit` builds the PB array that `__AXGetPBs` returns.
  - `__AXSetPBDefault` stops the PB and marks it for a full rewrite.
  - `__AXGetCurrentProfile` returns the next entry of an optional profiling ring. Its caller is `__AXOutNewFrame`.

**AX voice layout used by this SDK revision** `[verified: Ghidra]`, for native code that reads the game's voices (`AXVPB`). The offsets and sizes are read from the disassembly; the field names (for example `running`, `ITD`) are taken from Dolphin's `AXStructs.h`, read only for their meaning:

| offset | field |
|---|---|
| `+0x00`, `+0x04` | next and previous voice in its priority stack |
| `+0x08` | next voice in the callback stack |
| `+0x0C` | priority (0 = free) |
| `+0x10`, `+0x14` | callback and its context (from `AXAcquireVoice`) |
| `+0x1C` | sync bits (fields to copy to the DSP PB) |
| `+0x138` | the voice's copy of the PB: `running` at `+0x146` (PB `+0x0E`), ITD at `+0x16E` (PB `+0x36`) |

Kept out of this appendix and verified later (appendix G): `__AXGetAuxAInput` (PAL `0x80179EC0`), the nine AUX buffer getters that follow it, the studio function at PAL `0x8017B1B4` (`__AXPrintStudio`), and the AXFX effect functions not verified in appendix F.

## Appendix E. OS, VI and CARD functions verified on 2026-10-19

Eleven functions of the OS, VI and CARD libraries that the step-10a, step-10b and milestone-7 inventories had named from their position, size and calls only. They are not in appendix A. Each name is now `[verified: Ghidra + ref]`: we read the PAL disassembly and compared it with the CC0 reference sources and headers of `cbr_decomp/decomp_dtk_main` (`vi.c`, `CARDBios.c`, `CARDRdwr.c`, `CARDMount.c`, `OSRtc.c`, `os.h`).
- **Same body as the reference, newer SDK revision.** `__CARDStart`, `__CARDWritePage`, `__CARDEraseSector`, `__CARDWrite`, `Retry@CARDBios`, `BlockWriteCallback@CARDRdwr` and `DoMount@CARDMount` keep the reference's calls, commands and control flow. Their sizes differ because the card page size is read from the control block (`+0x0A`) instead of the constant 128. `__CARDEraseSector` returns at once for pages larger than `0x80`. `DoMount` makes two extra calls after `IsCard`: it reads the card's ID into control block `+0x12`, then queries a fast-mode flag. It picks `0x200`-byte pages when that flag is set and the ID's high byte is `0xEC`, and `0x80`-byte pages otherwise. The memory-card command numbers `0xF1` (sector erase) and `0xF2` (page program) agree with Dolphin's memory-card emulation (`EXI_DeviceMemoryCard.h`, read only).
- **`VIGetNextField`** has the reference body of `vi.c` line for line: the field from the current half line, xored with bit 0 of `HorVer.adjDispPosY`.
- **`OSGetLanguage`** returns byte `+0x12` (`language`) of the SRAM block under the SRAM lock. **`OSGetEuRgb60Mode`** (PAL only) returns bit 6 of byte `+0x11` (`ntd`), the bit that the reference `OSSetEuRgb60Mode` writes. Both prototypes are in `os.h`.
- **`__CARDFreeBlock`** walks a FAT chain up to `0xFFFF`, frees each block, returns `-6` (broken) for a block outside `5`..block count, then calls `__CARDUpdateFatBlock`. Its only caller is `DeleteCallback@CARDDelete`.
- **Cross-check with Dolphin's signature database.** `Data/Sys/totaldb.dsy` holds a name, a size and a 32-bit checksum for each function. For the checksum, each instruction contributes its primary opcode, plus its extended-opcode bits for some opcodes or its two register fields for loads, stores and immediate arithmetic, rotated into an accumulator; immediates and branch offsets are left out. We recomputed it over our functions. It gives the database checksum for 256 of the 279 symbol-map functions that the database lists under the same name and size; most of the 23 others are hand-written assembly. `OSGetLanguage`, `__CARDFreeBlock` and `DeleteCallback@CARDDelete` have the same checksum, size and name in PAL and US. This was used only to confirm names whose code we had read. Tiny functions of the same shape collide in the database, so a match alone proves nothing.

The five `OSStopwatch` functions of appendix A had a stale "hypothesis" status in `supplement.tsv`. They are now `verified` there: the header `OSStopwatch.h` gives their prototypes, and each body matches its prototype (`OSInitStopwatch` stores the name and clears the counters, `OSStartStopwatch` stores the start time, `OSStopStopwatch` adds the interval and updates the minimum and maximum, `OSCheckStopwatch` returns the 64-bit total, `OSResetStopwatch` clears without the name).

US addresses: PAL − `0x28B0` for the EXI, SI, OS, DVD and VI functions of `supplement.tsv`, up to `VIGetTvFormat`. Inside `OSRtc.c` the US DOL has `OSGetProgressiveMode` and `OSSetProgressiveMode` (`0x114` bytes) before `OSGetLanguage`, so `OSGetLanguage` is at PAL − `0x279C`. In the same place, PAL has `OSGetEuRgb60Mode` and `OSSetEuRgb60Mode`. From `__VIDisplayPositionToXY` the offset is PAL − `0x2874`, and it is PAL − `0x2868` from `__AISHandler` through the CARD library. Every address in this appendix has a masked-code signature (section 7) that is unique in both DOLs at these addresses, with equal sizes `[verified: signatures]`.

`games/chibi-robo/symbols/supplement.tsv` now lists these names, plus 113 OS, EXI, SI, PAD, DVD, VI and CARD names of appendix A that it lacked, each with its evidence. Static functions are written without `@file`. The static names `OnReset`, `WriteCallback` and `EraseCallback` are left out of that file because several SDK files define them, so they would not be unique in a symbol map.

| US | PAL | size | name |
|---|---|---|---|
| `0x8016991C` | `0x8016C0B8` | `0x6C` | `OSGetLanguage` |
| — | `0x8016C124` | `0x70` | `OSGetEuRgb60Mode` |
| `0x80172958` | `0x80175208` | `0x9C` | `VIGetNextField` |
| `0x8017E028` | `0x80180890` | `0x2A0` | `Retry@CARDBios` |
| `0x8017E3D8` | `0x80180C40` | `0x224` | `__CARDStart` |
| `0x8017E730` | `0x80180F98` | `0x13C` | `__CARDWritePage` |
| `0x8017E86C` | `0x801810D4` | `0x110` | `__CARDEraseSector` |
| `0x80180230` | `0x80182A98` | `0xE8` | `BlockWriteCallback@CARDRdwr` |
| `0x80180318` | `0x80182B80` | `0x68` | `__CARDWrite` |
| `0x8018063C` | `0x80182EA4` | `0x9C` | `__CARDFreeBlock` |
| `0x80181B98` | `0x80184400` | `0x454` | `DoMount@CARDMount` |

Kept out of this appendix and verified later (appendix G): the `static` functions of `OSLink.c` and the two empty functions next to them, as well as the card-ID reader and the fast-mode setter and getter that `DoMount` uses.

## Appendix F. AXFX functions verified on 2026-10-19

The AXFX library (the four AUX effects of the SDK) sits between the AX library and `DSPInit`. The step-10d inventory named its 24 functions from their order and from the sound library's effect selector (HAL, PAL `0x801EB778` / US `0x801E8D84`). We read the PAL disassembly of all of them. Six names are now verified, each by its own evidence:
- **`__AXFXAllocFunction` and `__AXFXFreeFunction`**: the first calls `OSAllocFromHeap(__OSCurrHeap, size)`, the second `OSFreeToHeap(__OSCurrHeap, ptr)`. The DOL initialises the two hook variables that `AXFXSetHooks` writes (first argument, then second) to these two addresses. Every AXFX function that creates an effect allocates through the first hook, and every function that frees one goes through the second. Dolphin's signature database lists exactly these two names, with `AXFXSetHooks` and `AXFXGetHooks`, in `axfx.a AXFXHooks.o`. Its entries for them have another size (another SDK revision), so they were used only for the names. Our `AXFXSetHooks` has the database's size and checksum in both versions, and no `AXFXGetHooks` follows it in this DOL (the next function is `DSPCheckMailToDSP`).
- **`do_src1` and `do_src2`** (`static`): the two functions that only the chorus effect's AUX callback calls. Each converts one 160-sample frame from a ring buffer, with a fractional read position and 4-tap interpolation (a sample-rate converter).
- **`HandleReverb`** (`static`, defined twice): the per-channel processing of the two reverb effects. One callback calls the first for the left, right and surround buffers. The other callback calls the second once.

For `do_src1`, `do_src2` and both `HandleReverb`, Dolphin's signature database gives the name with the same size and the same opcode checksum (method: appendix E), at the PAL and the US address. This was used only for names whose code we had read. `OSAllocFromHeap` and `OSFreeToHeap` also have the database's checksum, size and name in both versions. The `static` name `HandleReverb` is not added to `supplement.tsv`, because it would not be unique in a symbol map (same rule as `OnReset` in appendix E).

US addresses: PAL − `0x2868`, the same delta as the rest of the AX library. Every function has the same size at that delta in both DOLs, between functions whose masked-code signatures are unique.

| US | PAL | size | name |
|---|---|---|---|
| `0x8017AAFC` | `0x8017D364` | `0x50C` | `HandleReverb` (first reverb) |
| `0x8017B768` | `0x8017DFD0` | `0x3B4` | `HandleReverb` (second reverb) |
| `0x8017BD28` | `0x8017E590` | `0x198` | `do_src1` |
| `0x8017BEC0` | `0x8017E728` | `0x1EC` | `do_src2` |
| `0x8017CD24` | `0x8017F58C` | `0x28` | `__AXFXAllocFunction` |
| `0x8017CD4C` | `0x8017F5B4` | `0x28` | `__AXFXFreeFunction` |

Kept out of this appendix and verified later (appendix G): the public `Init`, `Shutdown`, `Callback` and `Settings` functions of the four effects, their internal create, free and crosstalk functions, the AUX buffer getters of the AX library and the studio frame function called by `__AXOutNewFrame`.

## Appendix G. AXFX, AUX, studio, OSLink and CARD names verified on 2026-10-19

Appendices D to F left 38 SDK functions with a known role but no name source. We now name them from the decomp-toolkit configurations of other CC0 GameCube decompilations (section 15). We read only `config/<ID>/symbols.txt` and `splits.txt`: function names, addresses, sizes and the object each function belongs to. No code, comment or table was copied. Short names below: SA2B (roeming/SA2B), FFCC (zcanann/FFCC-Decomp), TSSM (bfbbdecomp/tssm), NFSMW (dbalatoni13/nfsmw), TWW (zeldaret/tww) and XD (TeamOrre/xd-decomp).

**Method.** A name is `verified` only when all of these hold:
- we read its code in our DOL and its role is known (appendices D to F, `supplement.tsv`);
- in at least two independent decompilations, the same object file holds the same functions in the same order, and the name sits at the same rank;
- our function and its neighbours have the sizes of those sources. When the size differs, a newer or older SDK revision, the function must be the only one of that rank and role in the object;
- the PAL and US functions have the same Ghidra size, with a unique masked-code signature or an anchor between unique signatures.

The names come from these objects:
- **AXFX** (`reverb_hi.c`, `reverb_std.c`, `chorus.c`, `delay.c`, `axfx.c`): SA2B and FFCC. SA2B lists our 26 functions in our order. FFCC lists them in the same order, plus `ReverbHIModify`, `AXFXReverbHiSettings`, `ReverbSTDModify` and `AXFXReverbStdSettings`, which our DOL lacks. Eighteen of the 26 have our size in both sources; the eight others differ by revision.
- **`AXAux.c`**: FFCC, TSSM and NFSMW. Every function they list has our size, in our order (NFSMW lacks `AXRegisterAuxBCallback`).
- **`AXSPB.c`**: the same three. All five functions have our sizes.
- **`OSLink.c`**: TWW and XD. They have our sizes for every function we have. Our DOL lacks `OSLinkFixed`, which both have between `OSLink` and `Undo`, and `OSSetStringTable`, which TWW has after `OSNotifyUnlink`.
- **`CARDBios.c`**: NFSMW and XD. They have our sizes around `__CARDReadVendorID` and `CARDGetFastMode`.

`CARDSetFastMode` is absent from both of those DOLs. XD marks its `CARDBios.c` as matching and defines `CARDSetFastMode` between `OnReset` and `CARDGetFastMode`, its exact place in our DOL. For that one name we compared the order of the definitions in that file, not a size.

Facts this settles:
- **Which reverb is "Hi".** The first reverb object is `ReverbHi`: `ReverbHICreate`, `DoCrossTalk`, `HandleReverb` (called per channel), `ReverbHIFree`, then `AXFXReverbHiInit`, `Shutdown` and `Callback`. It takes the HAL's effect type 1, with a 0x1E0-byte parameter block and 6 float parameters, the last of which is the crosstalk. The second object is `ReverbStd`, effect type 2 with 0x154 bytes and 5 floats; its `HandleReverb` runs once for all channels. The `Create`/`Free` names are spelled `HI` and `STD` in upper case, and `AXFXChorusSettings` has the `AXFX` prefix. This revision has neither `ReverbHIModify` nor `AXFXReverbHiSettings`.
- **The AUX getters**, internal functions called only by `__AXNextFrame`. In order: `__AXGetAuxAInput`, `__AXGetAuxAInputDpl2`, `__AXGetAuxAOutput`, `__AXGetAuxAOutputDpl2R`, `__AXGetAuxAOutputDpl2Ls`, `__AXGetAuxAOutputDpl2Rs`, `__AXGetAuxBInput`, `__AXGetAuxBOutput`, `__AXGetAuxBForDPL2` and `__AXGetAuxBOutputDPL2`.
  - "Input" is the buffer the DSP writes, the first address of AX command 4 or 5. It is returned only when the callback is registered.
  - "Output" is the buffer of the other index, which the DSP reads back.
  - The `Dpl2` getters feed command `0x13`. The two `DPL2` getters of AUX B feed command `0x10`, only in AX mode 2.
- **The studio function** at PAL `0x8017B1B4` is `__AXPrintStudio`: the second function of `AXSPB.c`, which fills the block `__AXGetStudio` returns once per frame.
- **`OSLink.c`**: `OSNotifyLink` and `OSNotifyUnlink` are the two empty functions at the start of the object. `Link` calls the first after linking, and `OSUnlink` calls the second right after `Undo`. `Relocate` and `Undo` are the `static` functions that apply and undo the relocations.

`supplement.tsv` now lists all 38 as `verified`, each with its evidence. The `static` name `HandleReverb` stays out (appendix F).

| US | PAL | size | name |
|---|---|---|---|
| `0x801676BC` | `0x80169F6C` | `0x4` | `OSNotifyLink` |
| `0x801676C0` | `0x80169F70` | `0x4` | `OSNotifyUnlink` |
| `0x801676C4` | `0x80169F74` | `0x2BC` | `Relocate` (`static`) |
| `0x80167980` | `0x8016A230` | `0x2E0` | `Link` (`static`) |
| `0x80167C84` | `0x8016A534` | `0x238` | `Undo` (`static`) |
| `0x80177658` | `0x80179EC0` | `0x34` | `__AXGetAuxAInput` |
| `0x8017768C` | `0x80179EF4` | `0x20` | `__AXGetAuxAInputDpl2` |
| `0x801776AC` | `0x80179F14` | `0x1C` | `__AXGetAuxAOutput` |
| `0x801776C8` | `0x80179F30` | `0x20` | `__AXGetAuxAOutputDpl2R` |
| `0x801776E8` | `0x80179F50` | `0x20` | `__AXGetAuxAOutputDpl2Ls` |
| `0x80177708` | `0x80179F70` | `0x20` | `__AXGetAuxAOutputDpl2Rs` |
| `0x80177728` | `0x80179F90` | `0x34` | `__AXGetAuxBInput` |
| `0x8017775C` | `0x80179FC4` | `0x1C` | `__AXGetAuxBOutput` |
| `0x80177778` | `0x80179FE0` | `0x1C` | `__AXGetAuxBForDPL2` |
| `0x80177794` | `0x80179FFC` | `0x1C` | `__AXGetAuxBOutputDPL2` |
| `0x8017894C` | `0x8017B1B4` | `0x3F8` | `__AXPrintStudio` |
| `0x8017A3E4` | `0x8017CC4C` | `0x588` | `ReverbHICreate` |
| `0x8017A96C` | `0x8017D1D4` | `0x190` | `DoCrossTalk` |
| `0x8017B008` | `0x8017D870` | `0x124` | `ReverbHIFree` |
| `0x8017B12C` | `0x8017D994` | `0x70` | `AXFXReverbHiInit` |
| `0x8017B19C` | `0x8017DA04` | `0x4C` | `AXFXReverbHiShutdown` |
| `0x8017B1E8` | `0x8017DA50` | `0x104` | `AXFXReverbHiCallback` |
| `0x8017B2EC` | `0x8017DB54` | `0x47C` | `ReverbSTDCreate` |
| `0x8017BB1C` | `0x8017E384` | `0x124` | `ReverbSTDFree` |
| `0x8017BC40` | `0x8017E4A8` | `0x6C` | `AXFXReverbStdInit` |
| `0x8017BCAC` | `0x8017E514` | `0x4C` | `AXFXReverbStdShutdown` |
| `0x8017BCF8` | `0x8017E560` | `0x30` | `AXFXReverbStdCallback` |
| `0x8017C0AC` | `0x8017E914` | `0x248` | `AXFXChorusInit` |
| `0x8017C2F4` | `0x8017EB5C` | `0x50` | `AXFXChorusShutdown` |
| `0x8017C344` | `0x8017EBAC` | `0x110` | `AXFXChorusSettings` |
| `0x8017C454` | `0x8017ECBC` | `0x350` | `AXFXChorusCallback` |
| `0x8017C7A4` | `0x8017F00C` | `0x1D0` | `AXFXDelayCallback` |
| `0x8017C974` | `0x8017F1DC` | `0x2C8` | `AXFXDelaySettings` |
| `0x8017CC3C` | `0x8017F4A4` | `0x48` | `AXFXDelayInit` |
| `0x8017CC84` | `0x8017F4EC` | `0xA0` | `AXFXDelayShutdown` |
| `0x8017DDE8` | `0x80180650` | `0xF0` | `__CARDReadVendorID` |
| `0x8017EE40` | `0x801816A8` | `0x34` | `CARDSetFastMode` |
| `0x8017EE74` | `0x801816DC` | `0x1C` | `CARDGetFastMode` |

US addresses: PAL − `0x28B0` for `OSLink.c`, PAL − `0x2868` for AX, AXFX and CARD (appendix E).

## Appendix H. sysdolphin (HSD) leaf functions checked by the decompilation oracle on 2026-10-28

Twenty-three small functions of the game's copy of the HAL sysdolphin library, none of which calls another
function or touches a global, were rewritten in C++ (`decomp/`) and checked by the decompilation oracle in both
versions. **Method:** an oracle build ran the five reference scenarios (`title-boot`, `new-game`, `load-game`,
`overwrite-save`, `intro-no-card`) on US and PAL. On every call it ran the recompiled original and the C++ version
from the same state, and compared result registers, preserved registers and the bytes written. It
also ran hand-written cases with invented values for branches the scenarios do not reach. Result: 0 differences in
13,039,629 (US) and 13,227,795 (PAL) comparisons on real calls, and every basic block of each original compared. The bench verdict of
the oracle executables was `ok` for the 10 runs (screenshots, audio and saves identical to the reference). The
behaviour below is what the oracle checked. The names in the right column are the identifiers of the decompiled
code, taken from cbr_decomp (CC0) and the Melee decompilation (names only); they are labels, not verified facts.

| US | PAL | size | behaviour (pointer argument null: no access, result as given) | code name |
|---|---|---|---|---|
| `0x801AEB70` | `0x801B146C` | `0x18` | clears the bits of r4 in the 16-bit field at +0xC of r3 | `HSD_PObjClearFlags` |
| `0x801AEB88` | `0x801B1484` | `0x18` | sets the bits of r4 in the 16-bit field at +0xC of r3 | `HSD_PObjSetFlags` |
| `0x801B8E5C` | `0x801BB758` | `0x18` | returns the word at +4 of r3 (0 if null) | `HSD_MObjGetFlags` |
| `0x801B8E74` | `0x801BB770` | `0x18` | sets the bits of r4 in the word at +4 of r3 | `HSD_MObjSetFlags` |
| `0x801BA42C` | `0x801BCD28` | `0x18` | returns the word at +8 of r3 (0 if null) | `HSD_MObjGetTObj` |
| `0x801BE984` | `0x801C1280` | `0xC` | copies the word at r4 to +0x10 of r3 (no null test) | `HSD_LObjSetColor` |
| `0x801C15B0` | `0x801C3EAC` | `0x1C` | copies 8 bytes from r4 to +0x1C of r3 | `HSD_CObjSetScissor` |
| `0x801C1674` | `0x801C3F70` | `0x2C` | copies 16 bytes from r4 to +0xC of r3, as integers (float bits kept) | `HSD_CObjSetViewportf` |
| `0x801C16BC` | `0x801C3FB8` | `0x18` | returns the byte at +0x50 of r3 (1 if null) | `HSD_CObjGetProjectionType` |
| `0x801C1734` | `0x801C4030` | `0x18` | sets the bits of r4 in the word at +8 of r3 | `HSD_CObjSetFlags` |
| `0x801C174C` | `0x801C4048` | `0x18` | clears the bits of r4 in the word at +8 of r3 | `HSD_CObjClearFlags` |
| `0x801C4B10` | `0x801C740C` | `0x58` | in the list that starts at +0x14 of r3 (link at +0 of each node), moves the first node whose byte at +0x13 is 12 to the front | `JObjSortAnim` |
| `0x801C7014` | `0x801C9910` | `0x2C` | returns the word at +0x18 of r3 when the word at +0x14 has neither bit 5 nor bit 14 set, else 0 | `HSD_JObjGetDObj` |
| `0x801CAFC0` | `0x801CD8BC` | `0x4` | does nothing | `HSD_EndRender` |
| `0x801D0CC4` | `0x801D35C0` | `0x58` | walks the list at r3 (link at +0); returns the first node whose word at +4 has bit 31 set, bits 28-30 equal to r4 and, unless r5 is 0, bits 0-27 equal to r5; 0 if none | `HSD_RObjGetByType` |
| `0x801D32BC` | `0x801D5BB8` | `0x48` | copies 12 bytes from r4 to +0xC of r3, then sets bit 1 and clears bit 0 of the word at +8 (two separate writes) | `HSD_WObjSetPosition` |
| `0x801D61F8` | `0x801D8AF4` | `0x8` | returns 0 | `_hsdClassInit` |
| `0x801D6200` | `0x801D8AFC` | `0x4` | does nothing | `_hsdClassRelease` |
| `0x801D65E0` | `0x801D8EDC` | `0x3C` | returns 0 for a null r3, 2 for r3 = `0xFFFFFFFF`, 3 for r3 = `0xFFFFFFFE`, else the word at +0 | `HSD_TExpGetType` |
| `0x801D661C` | `0x801D8F18` | `0x88` | same type as above; type 1: adds 1 to the word at +8 if the low byte of r4 is 1, else to the word at +0x14; type 4: adds 1 to the byte at +0x10; other types: nothing | `HSD_TExpRef` |
| `0x801DE698` | `0x801E0F94` | `0x30` | reads a count from the byte stream at r3 into the halfword at r4: one byte, or two when the first has bit 7 set (15-bit big-endian value); returns the position after it | `psReadCount` |
| `0x801E2354` | `0x801E4C50` | `0x8` | returns the word at +0 of r3 | `psGetNextParticle` |
| `0x801E5790` | `0x801E808C` | `0x3C` | if r3 and r4 are not null and the word at +0x90 of r3 is 0: stores r4 there, adds 1 to the halfword at +0x32 of r4 and returns the new value; else returns -1 | `psAttachParticleAppSRT` |

The code of each pair is identical in US and PAL once addresses are masked. Only the layout facts in the table are
checked (offsets and sizes of the fields these functions use); the rest of each structure is not.

## Appendix I. sysdolphin (HSD) leaf functions that use globals, checked by the decompilation oracle on 2026-10-30

Twenty-four more leaf functions of the game's HSD library, each reading or writing a game global (fixed address per
version, below as US / PAL), were rewritten in C++ and checked by the same oracle in both versions. **Method:** as
in appendix H, on seven runs per version (the five reference scenarios plus two longer play scenarios), with
hand-written cases for the branches the runs do not reach (including null pointers and overlapping colours for
`HSD_MulColor`). Result: 0 differences on every compared call (from 1,425 calls of `AssignAlphaKonst` to about 46.9
million of the texture lookup, US) and on every hand-written case, every basic block of each original compared, and
the cycles of each call equal to the original's path. Names in the right column are labels (cbr_decomp, CC0, and the
Melee decompilation, names only, or this project's), not verified facts; "global" below means the word at the address
given.

| US | PAL | size | behaviour | code name |
|---|---|---|---|---|
| `0x801B10A4` | `0x801B39A0` | `0x3C` | from the word at +8 of r3 (or global `0x8065B8F4` / `0x80662794` if r3 is null), follows the links at +8 and returns the first node whose low 4 bits at +0x4C equal r4, else 0 | `HSD_TObjGetCurrentByType` |
| `0x801B7988` | `0x801BA284` | `0x8` | stores r3 in global `0x8065B974` / `0x80662814` | `HSD_DObjSetCurrent` |
| `0x801B8754` | `0x801BB050` | `0x8` | returns global `0x8065B990` / `0x80662830` | `HSD_StateGetNumTevStages` |
| `0x801B8E1C` | `0x801BB718` | `0xC` | clears that same global | `_HSD_StateInvalidateTevStage` |
| `0x801B8E28` | `0x801BB724` | `0x20` | clears the words at +8, +0x14, +0x20, +0x2C of `0x80259320` / `0x8025FE40` | `_HSD_StateInvalidateTevRegister` |
| `0x801B8E48` | `0x801BB744` | `0xC` | clears global `0x8065B978` / `0x80662818` | `_HSD_StateInvalidateTexCoordGen` |
| `0x801BA82C` | `0x801BD128` | `0x10` | clears `0x8065B9B0` then `0x8065B9AC` (PAL `0x80662850`, `0x8066284C`) | `HSD_AObjInitEndCallBack` |
| `0x801BD058`, `0x801BD068`, `0x801BD070`, `0x801BD078` | `0x801BF954`, `0x801BF964`, `0x801BF96C`, `0x801BF974` | `0x8` each | return globals `0x8065B9C4`, `0x8065B9D0`, `0x8065B9C8`, `0x8065B9C0` (PAL `0x80662864`, `0x80662870`, `0x80662868`, `0x80662860`) | `HSD_LObjGetLightMaskDiffuse`, `…Alpha`, `…Specular`, `HSD_LObjGetNbActive` |
| `0x801BD0C8` | `0x801BF9C4` | `0x2C` | for a signed r3 from 0 to 7, returns word r3 of `0x8064AE78` / `0x80651CF8`, else 0 | `HSD_LObjGetActiveByIndex` |
| `0x801C1764` | `0x801C4060` | `0x8` | returns global `0x8065B9DC` / `0x8066287C` | `HSD_CObjGetCurrent` |
| `0x801C79DC` | `0x801CA2D8` | `0x8` | returns global `0x8065B9F4` / `0x80662894` | `HSD_JObjGetCurrent` |
| `0x801CAF18` | `0x801CD814` | `0x8` | returns global `0x8065BA44` / `0x806628E4` | `HSD_GetCurrentRenderPass` |
| `0x801CAFC4` | `0x801CD8C0` | `0x10` | ORs r3 into global `0x8065BA40` / `0x806628E0` | `HSD_RequestGXInvalidate` |
| `0x801CC0DC` | `0x801CE9D8` | `0x1C` | returns 1 if the byte at `0x8064C54B` / `0x806533CB` is not 0, else 0 | `HSD_VIIsResetRequested` |
| `0x801D04B8` | `0x801D2DB4` | `0x6C` | for each of the 4 bytes in order: byte i at r5 = byte i at r3 × byte i at r4 / 255 (rounded down), both read before the write | `HSD_MulColor` |
| `0x801D2E80` | `0x801D577C` | `0x88` | in the table at r3 (or `0x8064C884` / `0x80653704` if null), list number r4 mod 101 (link at +0): returns the word at +8 of the first node whose word at +4 is r4, else 0; if r5 is not null, stores 1 or 0 there | `HSD_IDGetDataFromTable` |
| `0x801D7F74` | `0x801DA870` | `0x178` | constant-to-register assignment of a TEV stage's colour input (registers 4-7; lookup tables at `0x8025AEC4`, `0x8025AED4` / `0x802619E4`, `0x802619F4`) | `AssignColorReg` |
| `0x801D80EC` | `0x801DA9E8` | `0x22C` | same for a constant colour selection (registers 0-3; tables `0x8025AEF4`, `0x8025AF34` / `0x80261A14`, `0x80261A54`); writes the selection byte at +0x20 of the stage | `AssignColorKonst` |
| `0x801D8318` | `0x801DAC14` | `0x164` | same for a constant alpha selection (table `0x8025AF44` / `0x80261A64`); writes the byte at +0x21 of the stage | `AssignAlphaKonst` |
| `0x801E4F30` | `0x801E782C` | `0xC` | stores -1 in global `0x8065BAB8` / `0x80662958` | `psSetupTevInvalidState` |
| `0x801F28FC` | `0x801F52F0` | `0x14` | returns 1 if global `0x8065BBC4` / `0x80662A64` is not 0, else 0 | `HSD_SynthIsStreamStarted` |

Layout facts checked by the oracle on these functions (offsets and sizes verified; the meaning given to each field is
a label): in this game's TEV stage node the constant colour and alpha
selections are the bytes at +0x20 and +0x21, the four colour inputs start at +0x24 and the four alpha inputs at
+0x44, 8 bytes each (kind at +0, GX argument at +2, source node at +4); the constant node holds its component, register
and component index as bytes at +0xC, +0xE and +0xF; the compilation state has two bytes per register (colour
components used, alpha used) from +0xC. The code of each pair is identical in US and PAL once addresses are masked.

## Appendix J. Jump tables of the game's code, checked on 2026-11-02

Every indirect jump without link (`bctr`) of the DOL and of the 16 REL, in GGTE01 and GGTP01, as found in the bytes and
cross-checked with Ghidra 12.1.4's decompiler (`HighFunction.getJumpTables`) and with the disassembly `[verified: both
versions, every function of the symbol maps]`:

- 178 `bctr` in 130 functions, the same in both versions: 174 in the DOL and one in each of `hori`, `stage01`, `stage04` and
  `stage09`. 177 are `switch` tables; the other one, the last instruction of the function at `0x801514A0` / `0x80153D50`,
  jumps to a function pointer, taken directly or read through two indexed loads, and Ghidra finds no table there either.
- A table is compiled as `cmplwi rN, last; bgt default; lis; slwi r, rN, 2; addi; lwzx; mtctr; bctr`, the order of the middle
  instructions varying. In 29 tables the compared register is the switch value plus a constant. In 113 tables some
  entries hold the target of the bound branch. For 3 tables Ghidra's value analysis keeps only a sub-range of the
  entries, the ones left out all holding that target.
- In a REL the code and the table are filled by relocations: the file holds zeroes there.
- DolRecomp's generated code leaves through its dispatcher at a `bctr` and enters the target by its label, with no
  cycle charge for the jump itself; the case costs the charges from the target on (read in the generated code, and
  equal to its `downcount` charges on a function of each version).

## Appendix K. sysdolphin (HSD) light and channel functions checked by the decompilation oracle on 2026-12-14

Three more HSD functions, two of the light unit (`lobj.c`) and one left over from the TEV unit (`tev.c`), rewritten in C++ from one source that the original compiler and the port's compiler both build, and checked by the same oracle in both versions. **Method:** as in appendix H, on the five reference scenarios per version: each call compared with the recompiled original from the same state (return value, preserved registers, every byte written, the sequence of calls with their arguments), every basic block of each original reached, and at least ten distinct cases. Result: 0 differences in US and PAL. Names are labels (cbr_decomp, CC0, and the Melee decompilation, names only), not verified facts.

| US | PAL | size | behaviour | code name |
|---|---|---|---|---|
| `0x801B866C` | `0x801BAF68` | `0x7C` | sets up every colour channel of a list, then gives GX the number of channels used | `HSD_SetupChannelAll` |
| `0x801BD51C` | `0x801BFE18` | `0x164` | gives GX a light's colour and specular shininess when they changed, then loads its out-of-date light objects; a hidden or ambient light is skipped | `HSD_LObjSetup` |
| `0x801BE914` | `0x801C1210` | `0x70` | GX light identifier of a slot of the active-light table (a `switch` through a jump table), none past the last slot | `HSD_Index2LightID` |

Byte matching with the original compiler (local check, every relocation compared by target and addend): 30 of the 35 functions of `lobj.c` give the original machine code in both versions, with the option set already fixed for the HSD library; the five others differ in register choice, operand order or register saving.

## Appendix L. sysdolphin (HSD) memory, class and texture-expression functions checked by the decompilation oracle on 2026-12-15

Six functions of the units `class.c`, `texp.c` and `texpdag.c`, written as C++ source that the original compiler and the port's compiler both build, and checked by the same oracle in both versions. **Method:** as in appendix H, on the five reference scenarios per version: each call compared with the recompiled original from the same state (return value, preserved registers, every byte written, the sequence of calls with their arguments, the cycle cost of the path taken), every basic block of each original reached, and at least ten distinct cases. Result: 0 differences in US and PAL. Names are labels (cbr_decomp, CC0, and the Melee decompilation, names only), not verified facts. Five oracle executables were needed per version (149 functions enabled in each of the first two, 141, 145 and 144 in the other three): a decompiled caller replays the calls of its callees instead of running them, so the second executable keeps the allocator functions and `hsd_new` recompiled to compare the class functions they call, and the other three keep the callers of ten already verified functions of earlier lots recompiled so that their proofs could be renewed.

| US | PAL | size | behaviour | code name |
|---|---|---|---|---|
| `0x801D5F80` | `0x801D887C` | `0x1C8` | piece allocator in whole 32-byte blocks: a free piece of its size class, else the head of a free piece of a larger class (its tail becomes a free piece), else a new block split the same way; null when memory runs out | `hsd_alloc_mem_piece` |
| `0x801D6148` | `0x801D8A44` | `0x58` | gives a piece back to the free list of its size class | `hsd_free_mem_piece` |
| `0x801D6204` | `0x801D8B00` | `0x6C` | class `destroy`: the object's memory goes back to the allocator | `hsd_class_destroy` |
| `0x801D6338` | `0x801D8C34` | `0xC8` | new object of a class: cleared memory, then the class's `init`; null when memory runs out or `init` fails (the object is then destroyed) | `hsd_new` |
| `0x801D9758` | `0x801DC054` | `0x40` | frees a list of compiled texture-environment stages | `hsd_texp_free_tev_desc` |
| `0x801DCC70` | `0x801DF56C` | `0x2B4` | computes the ranges of a stage's colour and alpha results (two helpers, one per channel kind) | `texpdag_simplify_extra` |

Byte matching with the original compiler (local check, every relocation compared by target and addend): of the six units, `texp.c` 19 of 22, `texpdag.c` 1 of 11, `debug.c` 3 of 3, `class.c` 11 of 13, `hash.c` 1 of 1, `bytecode.c` 0 of 1 functions give the original machine code in both versions. A stage's colour range and alpha range are not computed from all their inputs by any scenario: the mutation trial, which judges both range helpers, leaves 107 of their mutants alive, so those two helpers are covered by the reached blocks, not by distinct inputs [not an equivalence proof].

## Appendix M. sysdolphin (HSD) functions of the base library checked by the decompilation oracle on 2026-12-29

Twenty-three functions of twelve units, from `memory.c` to `jobj.c`, written from the disassembly as C source that the original compiler and the port's compiler both build, and checked by the same oracle in both versions. **Method:** as in appendix L, on the five reference scenarios per version for the main executable and `load-game` for 15 others, in which some callers are left recompiled so that the calls of their callees are compared: every basic block of each original reached, and enough distinct cases. Result: 0 differences in US and PAL. Names are labels (names only, from the sources each unit cites, or given from the function's effect), not verified facts.

| US | PAL | size | behaviour | code name |
|---|---|---|---|---|
| `0x801AE0D0` | `0x801B09CC` | `0x2C` | clears the vertex description of GX and forgets the one given last, so that the next polygon object gives its own | `HSD_ClearVtxDesc` |
| `0x801AE554` | `0x801B0E50` | `0x74` | removes each polygon object of a list | `HSD_PObjRemoveAll` |
| `0x801AE9F8` | `0x801B12F4` | `0x74` | starts the animations the flags select at a frame, for each polygon object of a list | `HSD_PObjReqAnimAllByFlags` |
| `0x801AEAFC` | `0x801B13F8` | `0x74` | removes the animations the flags select, for each polygon object of a list | `HSD_PObjRemoveAnimAllByFlags` |
| `0x801AED60` | `0x801B165C` | `0x58` | texture class `init`: the parent class's part, then no animation number; negative if the parent class fails | `TObjInit` |
| `0x801AEEDC` | `0x801B17D8` | `0x74` | removes each texture object of a list | `HSD_TObjRemoveAll` |
| `0x801B1A24` | `0x801B4320` | `0x74` | starts the animations the flags select at a frame, for each texture object of a list | `HSD_TObjReqAnimAllByFlags` |
| `0x801B1C3C` | `0x801B4538` | `0x60` | removes the animation of each texture object of a list | `HSD_TObjRemoveAnimAll` |
| `0x801C1708` | `0x801C4004` | `0x24` | makes a camera orthographic, with the four sides of its viewing volume | `HSD_CObjSetOrtho` |
| `0x801C1E00` | `0x801C46FC` | `0x28` | removes an animation curve, nothing for a null pointer | `HSD_FObjRemove` |
| `0x801C3B20` | `0x801C641C` | `0x2C` | gives an animation curve back to its pool | `HSD_FObjFree` |
| `0x801C8CF4` | `0x801CB5F0` | `0x64` | joint class `init`: the parent class's part, then the matrix marked out of date and a scale of 1; negative if the parent class fails | `JObjInit` |
| `0x801CAE24` | `0x801CD720` | `0x24` | default `get_remain` callback: what `OSCheckHeap` returns for the library's heap | `_HSD_MemGetRemainDefaultCB` |
| `0x801CB894` | `0x801CE190` | `0x10` | whether the library waits for the end of a drawing | `HSD_VIGetDrawDoneWaitingFlag` |
| `0x801CFBF4` | `0x801D24F0` | `0x13C` | matrix of a rotation by x, then y, then z radians | `HSD_MkRotationMtx` |
| `0x801D03A4` | `0x801D2CA0` | `0x34` | gives a vector back to its pool, nothing for a null pointer | `HSD_VecFree` |
| `0x801D0424` | `0x801D2D20` | `0x34` | gives a matrix back to its pool, nothing for a null pointer | `HSD_MtxFree` |
| `0x801D0D60` | `0x801D365C` | `0x68` | advances the animation of each reference object of a list | `HSD_RObjAnimAll` |
| `0x801D3E04` | `0x801D6700` | `0x148` | quaternion of a rotation by x, then y, then z radians; always returns 1 | `EulerToQuat` |
| `0x801D426C` | `0x801D6B68` | `0x2C` | a block of the size, alignment and heap asked for, through the `alloc` callback of the memory functions | `_HSD_MemAlloc` |
| `0x801D4298` | `0x801D6B94` | `0x30` | bytes left in the heap, through the `get_remain` callback | `_HSD_MemGetRemain` |
| `0x801D4328` | `0x801D6C24` | `0x38` | a block aligned on 32 bytes, through the same `alloc` callback | `HSD_Alloc` |
| `0x801D45D8` | `0x801D6ED4` | `0x58` | random number from 0 included to 1 excluded, in steps of 1/65536 (the upper half of the seed) | `HSD_Randf` |

Byte matching with the original compiler (local check, every relocation compared by target and addend): all twenty-three give the original machine code in both versions, as 127 of the 135 functions of the batch do.

**`PSMTXConcat` does not keep the second half of three preserved registers** (`0x8016B8C0` in US, `0x8016E170` in PAL; read in both executables). It writes f14, f15 and f31 as pairs, but saves and restores them as single doubles (`stfd`, `lfd`): the first half comes back, the second one is lost. A caller that goes on with paired-single instructions in these registers after a call would see it. A tool that replays the effects of a recorded call has to give these halves back too: a replay limited to the volatile registers showed a false difference on `HSD_MtxSRTQuat` in both versions.

## Appendix N. sysdolphin (HSD) and game functions checked by the decompilation oracle on 2026-12-29

245 functions of 53 units (batches 8 to 11 of the decompilation), written from the disassembly as source that the original compiler and the port's compiler both build, and checked by the same oracle in both versions. **Method:** as in appendix M, with two longer game sessions added to the five reference scenarios of the main executable (the birthday party, then the first exit from the house), and `load-game` for 16 other executables in which some callers are left recompiled so that the calls of their callees are compared: every basic block of each original reached, and enough distinct cases. Result: 0 differences in US and PAL. What each function does is written in its source file (`games/chibi-robo/decomp/src/`). Names are labels, not verified facts; the file names are those of the decompiled sources.

| US | PAL | size | source | code name |
|---|---|---|---|---|
| `0x8000A4B8` | `0x8000A4D8` | `0x68` | `game.cpp` | `c_game_get_mode8` |
| `0x8000A520` | `0x8000A540` | `0xC` | `game.cpp` | `get_motion_camera` |
| `0x8000A548` | `0x8000A568` | `0x8` | `game.cpp` | `c_game_get_camera` |
| `0x8000A558` | `0x8000A578` | `0x8` | `game.cpp` | `c_game_get_member14` |
| `0x8000CD9C` | `0x8000CDD8` | `0x4` | `game.cpp` | `x_obj_no_op46` |
| `0x8000DF78` | `0x8000DFB4` | `0x30` | `game.cpp` | `c_light_set_position` |
| `0x8000F92C` | `0x8000F988` | `0x10` | `game.cpp` | `c_camera_set_vec_a4` |
| `0x8000F93C` | `0x8000F998` | `0x84` | `game.cpp` | `c_vec_add` |
| `0x80011270` | `0x80011398` | `0x1FC` | `game.cpp` | `c_game_list_active_objects` |
| `0x80013784` | `0x80013960` | `0x24` | `game.cpp` | `c_camera_set_fov` |
| `0x80015110` | `0x80015360` | `0x10` | `game.cpp` | `c_camera_set_vec94` |
| `0x80015C54` | `0x80015F14` | `0x10` | `game.cpp` | `c_camera_action_area_get_global_distance` |
| `0x80015DD8` | `0x80016098` | `0x4` | `game.cpp` | `c_camera_action_anim_no_op1` |
| `0x80015DE4` | `0x800160A4` | `0x4` | `game.cpp` | `c_camera_action_anim_no_op6` |
| `0x80015E28` | `0x800160E8` | `0x10` | `game.cpp` | `c_camera_action_set_vec_a` |
| `0x80015E70` | `0x80016130` | `0x10` | `game.cpp` | `c_camera_action_set_vec_b` |
| `0x80015EB8` | `0x80016178` | `0x10` | `game.cpp` | `c_camera_action_set_vec_c` |
| `0x80015EC8` | `0x80016188` | `0x8` | `game.cpp` | `c_camera_action_set_float30` |
| `0x80015ED0` | `0x80016190` | `0x8` | `game.cpp` | `c_camera_action_set_float34` |
| `0x80015EE0` | `0x800161A0` | `0x8` | `game.cpp` | `c_camera_action_return_zero18` |
| `0x80015EE8` | `0x800161A8` | `0x8` | `game.cpp` | `c_camera_action_get_result` |
| `0x80015EF0` | `0x800161B0` | `0x8` | `game.cpp` | `c_camera_action_get_constant20` |
| `0x80015EF8` | `0x800161B8` | `0x8` | `game.cpp` | `c_camera_action_return_zero21` |
| `0x80016C4C` | `0x80016F0C` | `0x58` | `game.cpp` | `c_interpolation_ease_out_divide_update` |
| `0x80016E14` | `0x800170D4` | `0x8` | `game.cpp` | `c_interpolation_ease_out_divide_get_value` |
| `0x8001A3A8` | `0x8001A668` | `0x1C` | `game.cpp` | `ct_18_c_interpolation_none_fv` |
| `0x8001AC64` | `0x8001AF24` | `0x1C` | `game.cpp` | `ct_27_c_interpolation_ease_out_divide_fv` |
| `0x8001AC80` | `0x8001AF40` | `0x1C` | `game.cpp` | `ct_21_c_interpolation_ease_out_fv` |
| `0x8001AC9C` | `0x8001AF5C` | `0x1C` | `game.cpp` | `ct_20_c_interpolation_linear_fv` |
| `0x8001ACB8` | `0x8001AF78` | `0x1C` | `game.cpp` | `ct_23_c_interpolation_ease_in_out_fv` |
| `0x8001AE64` | `0x8001B124` | `0x10` | `game.cpp` | `ct_7_c_tex_obj_fv` |
| `0x8001AE74` | `0x8001B134` | `0x28` | `game.cpp` | `ct_7_c_sprite_fv` |
| `0x8001AFAC` | `0x8001B26C` | `0x100` | `game.cpp` | `ct_4_x_obj_fv` |
| `0x8001B150` | `0x8001B410` | `0x8C` | `game.cpp` | `ct_9_cx_obj_intp_fv` |
| `0x8001B1DC` | `0x8001B49C` | `0x110` | `game.cpp` | `ct_5_cx_obj_fv` |
| `0x8001B2EC` | `0x8001B5AC` | `0x40` | `game.cpp` | `ct_11_cobj_archive_fv` |
| `0x8001B32C` | `0x8001B5EC` | `0x10` | `game.cpp` | `ct_4_c_vec_fv` |
| `0x8001B33C` | `0x8001B5FC` | `0x20` | `game.cpp` | `ct_10_c_generator_fv` |
| `0x8001B538` | `0x8001B7F8` | `0x6C` | `game.cpp` | `ct_6_c_light_fv` |
| `0x8001D29C` | `0x8001D648` | `0x34` | `game.cpp` | `c_camera_set_scale` |
| `0x8001D3C4` | `0x8001D770` | `0x10` | `game.cpp` | `c_camera_set_vec_b4` |
| `0x8001D8A0` | `0x8001DC84` | `0x20` | `game.cpp` | `vi_draw_done_xfb` |
| `0x8001DF00` | `0x8001E330` | `0x10C` | `sound.cpp` | `sound_get_volume_at_distance` |
| `0x80021474` | `0x80021840` | `0x8C` | `cscrnwipe.cpp` | `c_scrn_roboeyes_update` |
| `0x80023B38` | `0x80023F8C` | `0x23C` | `cscrnwipe.cpp` | `c_scrn_color_update` |
| `0x8002442C` | `0x800248CC` | `0x74` | `cscrnwipe.cpp` | `c_vec_divide` |
| `0x800244A0` | `0x80024940` | `0x84` | `cscrnwipe.cpp` | `c_vec_subtract` |
| `0x800245F0` | `0x80024A90` | `0x10` | `cptcldust.cpp` | `c_ptcl_one_clear` |
| `0x8002571C` | `0x80025BBC` | `0x4` | `cxobj.cpp` | `x_obj_no_op35` |
| `0x80025A40` | `0x80025EE0` | `0x8` | `cxobj.cpp` | `x_obj_return_second_argument62` |
| `0x80025A98` | `0x80025F38` | `0x8` | `cxobj.cpp` | `x_obj_get_anm_queue_word` |
| `0x800492C0` | `0x8004AD74` | `0xA0` | `menu.cpp` | `as_7_c_tex_obj_frc7_c_tex_obj` |
| `0x800621E0` | `0x80063F64` | `0xD8` | `cmenu.cpp` | `x_obj_get_start_position` |
| `0x80063404` | `0x80065188` | `0x18` | `cmenu.cpp` | `ct_11_status_entry_fv` |
| `0x8006DBF0` | `0x8006FA3C` | `0x28` | `globals.cpp` | `globals_get_text` |
| `0x8006DCFC` | `0x8006FB48` | `0x48` | `globals.cpp` | `globals_get_section4_c_value` |
| `0x8006E66C` | `0x800704B8` | `0x68` | `globals.cpp` | `globals_block_f8_contains` |
| `0x8006E734` | `0x80070580` | `0x88` | `globals.cpp` | `globals_get_block_f4_entry` |
| `0x8006EAF0` | `0x8007093C` | `0x6C` | `globals.cpp` | `globals_get_section08_value` |
| `0x8006EBC8` | `0x80070A14` | `0x6C` | `globals.cpp` | `globals_get_section00_value` |
| `0x8006EDC8` | `0x80070C14` | `0x14` | `globals.cpp` | `globals_get_record_b` |
| `0x8006EDDC` | `0x80070C28` | `0x3C` | `globals.cpp` | `globals_get_info_of_record` |
| `0x8006F390` | `0x800711D8` | `0x1C` | `globals.cpp` | `globals_get_slot_short` |
| `0x8006F43C` | `0x80071284` | `0x54` | `globals.cpp` | `stage_get_entry180` |
| `0x8006F490` | `0x800712D8` | `0x10` | `globals.cpp` | `stage_get_file_data` |
| `0x8006F4A0` | `0x800712E8` | `0x18` | `globals.cpp` | `stage_get_coord_entry` |
| `0x8006F4B8` | `0x80071300` | `0x10` | `globals.cpp` | `stage_get_env_info` |
| `0x8007E978` | `0x8008088C` | `0x4` | `evt.cpp` | `evt_do_nothing` |
| `0x8008C1F4` | `0x8008E248` | `0x80` | `xobj.cpp` | `c_vec_multiply` |
| `0x8008DEC0` | `0x8008FF14` | `0x74` | `xobj.cpp` | `x_obj_disable_shapes` |
| `0x800901E8` | `0x8009223C` | `0x6C` | `xobj.cpp` | `c_vec_half_angle` |
| `0x80090C84` | `0x80092D30` | `0x250` | `xobj.cpp` | `x_obj_fade_colors` |
| `0x800928E8` | `0x80094994` | `0xDC` | `xobj.cpp` | `x_obj_reset` |
| `0x800A2C34` | `0x800A5064` | `0x14` | `xobjchr.cpp` | `chr_state_is_a` |
| `0x800A2C48` | `0x800A5078` | `0x28` | `xobjchr.cpp` | `ct_4_c_vec_frc3_vec` |
| `0x800A2C70` | `0x800A50A0` | `0x14` | `xobjchr.cpp` | `chr_state_is_b` |
| `0x800A2C84` | `0x800A50B4` | `0x14` | `xobjchr.cpp` | `chr_state_is_c` |
| `0x800A2C98` | `0x800A50C8` | `0x1C` | `xobjchr.cpp` | `as_4_c_vec_frc3_vec` |
| `0x800A2CB4` | `0x800A50E4` | `0x14` | `xobjchr.cpp` | `chr_state_is_d` |
| `0x800A2E2C` | `0x800A525C` | `0x28` | `xobjchr.cpp` | `ct_4_c_vec_frc4_c_vec` |
| `0x800A2E54` | `0x800A5284` | `0x34` | `xobjchr.cpp` | `x_obj_has_status_bit0` |
| `0x800A8454` | `0x800AA8F0` | `0x40` | `xobjchr.cpp` | `evt_command_is_sfx_playing` |
| `0x800B207C` | `0x800B45D8` | `0xC` | `xobjchr.cpp` | `c_status_clear` |
| `0x800B2088` | `0x800B45E4` | `0x18` | `xobjchr.cpp` | `vec_group_is_vec_b_rising` |
| `0x800B2128` | `0x800B4684` | `0xC` | `xobjchr.cpp` | `c_game_get_object_count` |
| `0x800B2134` | `0x800B4690` | `0x8` | `xobjchr.cpp` | `x_obj_get_selected_height` |
| `0x800B2504` | `0x800B4A60` | `0x14` | `xobjchr.cpp` | `c_game_get_group_object_count` |
| `0x800B253C` | `0x800B4A98` | `0xC` | `xobjchr.cpp` | `x_obj_chr_test_flags_a` |
| `0x800B2548` | `0x800B4AA4` | `0x1C` | `xobjchr.cpp` | `c_game_get_group_short` |
| `0x800B2580` | `0x800B4ADC` | `0x14` | `xobjchr.cpp` | `x_obj_get_touched_shape_height` |
| `0x800B2594` | `0x800B4AF0` | `0x8` | `xobjchr.cpp` | `x_obj_get_float6_f8` |
| `0x800B26B4` | `0x800B4C10` | `0x8` | `xobjchr.cpp` | `cx_obj_get_word38` |
| `0x800B26D0` | `0x800B4C2C` | `0x1C` | `xobjchr.cpp` | `c_game_get_group_object` |
| `0x800B27E0` | `0x800B4D3C` | `0xBC` | `xobjchr.cpp` | `shape_table_get_offset` |
| `0x800B289C` | `0x800B4DF8` | `0xBC` | `xobjchr.cpp` | `shape_table_get_size` |
| `0x800B2958` | `0x800B4EB4` | `0x1C` | `xobjchr.cpp` | `vec_group_copy_vec_a` |
| `0x800B2974` | `0x800B4ED0` | `0x10` | `xobjchr.cpp` | `vec_set` |
| `0x800B29B8` | `0x800B4F14` | `0x8` | `xobjchr.cpp` | `chr_state_always_a` |
| `0x800B29C0` | `0x800B4F1C` | `0x8` | `xobjchr.cpp` | `chr_state_always_b` |
| `0x800B29C8` | `0x800B4F24` | `0x2C` | `xobjchr.cpp` | `chr_state_is0_or6_or9` |
| `0x800B29F4` | `0x800B4F50` | `0x8` | `xobjchr.cpp` | `chr_state_always_c` |
| `0x800B29FC` | `0x800B4F58` | `0x8` | `xobjchr.cpp` | `chr_state_always_d` |
| `0x800B2A4C` | `0x800B4FA8` | `0x24` | `xobjchr.cpp` | `chr_state_is0_or4` |
| `0x800B2A70` | `0x800B4FCC` | `0x10` | `xobjchr.cpp` | `chr_state_is0` |
| `0x800B2A80` | `0x800B4FDC` | `0x8` | `xobjchr.cpp` | `chr_state_always_e` |
| `0x800B2A88` | `0x800B4FE4` | `0x34` | `xobjchr.cpp` | `vec_normalize` |
| `0x800B2D2C` | `0x800B5288` | `0x14` | `xobjchr.cpp` | `chr_state_is_e` |
| `0x800B2D40` | `0x800B529C` | `0x14` | `xobjchr.cpp` | `chr_state_is_f` |
| `0x800B2E80` | `0x800B53DC` | `0x24` | `xobjchr.cpp` | `chr_state_is0_or10_b` |
| `0x800B2EA4` | `0x800B5400` | `0xC` | `xobjchr.cpp` | `c_game_get_word8580` |
| `0x800B2EB0` | `0x800B540C` | `0x8` | `xobjchr.cpp` | `x_obj_chr_get_word_d3_c` |
| `0x800B2EB8` | `0x800B5414` | `0x18` | `xobjchr.cpp` | `c_game_get_entry_d0` |
| `0x800B2ED0` | `0x800B542C` | `0x8` | `xobjchr.cpp` | `vec_group_set_vec_by` |
| `0x800B2F38` | `0x800B5494` | `0x14` | `xobjchr.cpp` | `chr_state_is_g` |
| `0x800B2F74` | `0x800B54D0` | `0x18` | `xobjchr.cpp` | `c_game_is_blocked` |
| `0x800B2F8C` | `0x800B54E8` | `0x14` | `xobjchr.cpp` | `chr_state_is_h` |
| `0x800B2FA0` | `0x800B54FC` | `0x20` | `xobjchr.cpp` | `vec_distance` |
| `0x800B2FC0` | `0x800B551C` | `0x4` | `xobjchr.cpp` | `chr_state_no_op` |
| `0x800B2FC4` | `0x800B5520` | `0x14` | `xobjchr.cpp` | `c_game_test_flags` |
| `0x800B2FD8` | `0x800B5534` | `0xC` | `xobjchr.cpp` | `vec_group_set_y_and_vec_ay` |
| `0x800B2FEC` | `0x800B5548` | `0x1C` | `xobjchr.cpp` | `vec_group_set_with_vec_a` |
| `0x800B3008` | `0x800B5564` | `0x8` | `xobjchr.cpp` | `vec_set_z` |
| `0x800B3010` | `0x800B556C` | `0x8` | `xobjchr.cpp` | `vec_set_x` |
| `0x800B3088` | `0x800B55E4` | `0x8` | `xobjchr.cpp` | `vec_group_set_vec_bz` |
| `0x800B3090` | `0x800B55EC` | `0x8` | `xobjchr.cpp` | `vec_group_set_vec_bx` |
| `0x800B30A0` | `0x800B55FC` | `0x20` | `xobjchr.cpp` | `vec_length` |
| `0x800B30C0` | `0x800B561C` | `0x8` | `xobjchr.cpp` | `vec_group_get_vec_a` |
| `0x800B30C8` | `0x800B5624` | `0x8` | `xobjchr.cpp` | `vec_group_set_vec_az` |
| `0x800B30D0` | `0x800B562C` | `0x8` | `xobjchr.cpp` | `vec_group_set_vec_ax` |
| `0x800B30D8` | `0x800B5634` | `0x24` | `xobjchr.cpp` | `cosf` |
| `0x800B3104` | `0x800B5660` | `0x24` | `xobjchr.cpp` | `sinf` |
| `0x800B3130` | `0x800B568C` | `0x14` | `xobjchr.cpp` | `chr_state_is_i` |
| `0x800B3144` | `0x800B56A0` | `0x8` | `xobjchr.cpp` | `x_obj_get_vec_a` |
| `0x800B314C` | `0x800B56A8` | `0x8` | `xobjchr.cpp` | `cx_obj_get_group1` |
| `0x800B3154` | `0x800B56B0` | `0x14` | `xobjchr.cpp` | `c_game_get_object` |
| `0x800B317C` | `0x800B56D8` | `0x14` | `xobjchr.cpp` | `chr_state_is_j` |
| `0x800B3190` | `0x800B56EC` | `0x1C` | `xobjchr.cpp` | `ct_4_c_vec_ffff` |
| `0x800B31AC` | `0x800B5708` | `0xC` | `xobjchr.cpp` | `x_obj_chr_test_flags_b` |
| `0x800BD320` | `0x800BF8D0` | `0x4` | `xobjchrmove.cpp` | `chr_action_no_op` |
| `0x800CBDB4` | `0x800CE414` | `0x18` | `xobjchrmove.cpp` | `chr_action_stop` |
| `0x800D9068` | `0x800DB738` | `0x34` | `xobjwireeff.cpp` | `wire_get_point` |
| `0x800DB7D8` | `0x800DDEA8` | `0x38` | `xobjeffect.cpp` | `wire_set_end` |
| `0x800DB810` | `0x800DDEE0` | `0x26C` | `xobjeffect.cpp` | `wire_place_in_circle` |
| `0x800DBC80` | `0x800DE350` | `0x18` | `xobjeffect.cpp` | `ct_9_wire_point_fv` |
| `0x800DFB24` | `0x800E21F4` | `0x44` | `xobjitem.cpp` | `x_obj_dust_get_flag_number` |
| `0x800E20F8` | `0x800E47C8` | `0x44` | `xobjitem.cpp` | `x_obj_coin_get_flag_number` |
| `0x800E21FC` | `0x800E48CC` | `0x44` | `xobjitem.cpp` | `x_obj_item_get_flag_number` |
| `0x800E2300` | `0x800E49D0` | `0x9C` | `xobjitem.cpp` | `x_obj_flags_clear_shared_flags` |
| `0x800E6410` | `0x800E8A54` | `0x98` | `xobjleticker.cpp` | `x_obj_leticker_reset` |
| `0x8010024C` | `0x80102AB4` | `0x18` | `xobjspidersmall.cpp` | `ct_7_c_status_fv` |
| `0x801076A8` | `0x80109ECC` | `0x8` | `xobjactor.cpp` | `x_obj_actor_get_angle_limit` |
| `0x80108014` | `0x8010A838` | `0x1DC` | `xobjactor.cpp` | `x_obj_actor_reset_state` |
| `0x801081F0` | `0x8010AA14` | `0x200` | `xobjactor.cpp` | `x_obj_actor_reset` |
| `0x80121AB4` | `0x801242C0` | `0x54` | `xobjactortoy.cpp` | `ct_5_c_jobj_fv` |
| `0x801232A8` | `0x80125AB4` | `0x4` | `xobjactorjenny.cpp` | `x_obj_actor_jenny_state_no_op` |
| `0x80126848` | `0x80129054` | `0x4` | `xobjactormama.cpp` | `x_obj_actor_mama_state_no_op` |
| `0x80129ED8` | `0x8012C6E4` | `0x4` | `xobjactorpapa.cpp` | `x_obj_actor_papa_state_no_op` |
| `0x8012D86C` | `0x80130078` | `0x4` | `xobjactortao.cpp` | `x_obj_actor_tao_state_no_op` |
| `0x80133BD0` | `0x801363DC` | `0x3C` | `xobjs.cpp` | `ct_8_x_obj_free_fv` |
| `0x80133C44` | `0x80136450` | `0x44` | `xobjs.cpp` | `ct_8_x_obj_h_box_fv` |
| `0x80133CF0` | `0x801364FC` | `0x48` | `xobjs.cpp` | `ct_8_x_obj_dust_fv` |
| `0x80133D38` | `0x80136544` | `0x44` | `xobjs.cpp` | `ct_9_x_obj_flags_fv` |
| `0x80133E10` | `0x8013661C` | `0x74` | `xobjs.cpp` | `ct_15_x_obj_spider_small_fv` |
| `0x80133EBC` | `0x801366C8` | `0x84` | `xobjs.cpp` | `ct_10_x_obj_spider_fv` |
| `0x80134000` | `0x8013680C` | `0x14` | `xobjs.cpp` | `ct_8_c_vec_pair_fv` |
| `0x801340A4` | `0x801368B0` | `0x5C` | `xobjs.cpp` | `ct_9_x_obj_actor_fv` |
| `0x80134280` | `0x80136A8C` | `0x80` | `xobjs.cpp` | `ct_12_x_obj_actor_toy_fv` |
| `0x80134338` | `0x80136B44` | `0x48` | `xobjs.cpp` | `ct_12_x_obj_leticker_fv` |
| `0x801343B8` | `0x80136BC4` | `0x48` | `xobjs.cpp` | `ct_8_x_obj_item_fv` |
| `0x80134438` | `0x80136C44` | `0x48` | `xobjs.cpp` | `ct_8_x_obj_coin_fv` |
| `0x8013462C` | `0x80136E38` | `0x30` | `xobjs.cpp` | `ct_10_c_ptcl_dust3_fv` |
| `0x80134BF4` | `0x80137400` | `0x2C` | `xobjs.cpp` | `ct_29_c_interpolation_ease_in_out_holder_fv` |
| `0x80134CC8` | `0x801374D4` | `0x30` | `xobjs.cpp` | `ct_10_c_ptcl_dust2_fv` |
| `0x80134D74` | `0x80137580` | `0x18` | `xobjs.cpp` | `ct_7_c_trigon_fv` |
| `0x80135278` | `0x80137A84` | `0x8` | `cinterpolation.cpp` | `c_interpolation_ease_in_out_get_value` |
| `0x80135280` | `0x80137A8C` | `0x94` | `cinterpolation.cpp` | `c_interpolation_ease_in_out_update` |
| `0x80135D10` | `0x8013851C` | `0x18` | `caminfo.cpp` | `ct_8_cam_point_fv` |
| `0x80138284` | `0x8013A9C8` | `0x10` | `caminfo.cpp` | `ct_8_cam_group_fv` |
| `0x80140FAC` | `0x8014381C` | `0x40` | `ccameraactionmap2.cpp` | `c_camera_action_map_set_vec48` |
| `0x80140FEC` | `0x8014385C` | `0x40` | `ccameraactionmap2.cpp` | `c_camera_action_map_set_vec_d8` |
| `0x8018E824` | `0x8019108C` | `0x80` | `cutil.cpp` | `triangle_get_edge_perpendicular` |
| `0x8018EA50` | `0x801912B8` | `0x21C` | `cutil.cpp` | `quad_contains_xz` |
| `0x8018EC6C` | `0x801914D4` | `0x1C0` | `cutil.cpp` | `triangle_contains_xz` |
| `0x8018EE60` | `0x801916C8` | `0x68` | `cutil.cpp` | `triangle_get_normal` |
| `0x80190178` | `0x801929E0` | `0x24` | `cutil.cpp` | `quaternion_copy` |
| `0x801908F8` | `0x80193160` | `0x1B8` | `cutil.cpp` | `jobj_find_jobj_anim` |
| `0x80192328` | `0x80194B90` | `0x10` | `ccamera.cpp` | `c_camera_set_vec_c4` |
| `0x80192598` | `0x80194E00` | `0x38` | `ccamera.cpp` | `c_camera_update_distance` |
| `0x80192A8C` | `0x801952F4` | `0x44` | `ccamera.cpp` | `c_camera_set_scissor_from_mode` |
| `0x80192AD0` | `0x80195338` | `0x14C` | `ccamera.cpp` | `c_camera_set_viewport_from_mode` |
| `0x801941E0` | `0x80196A48` | `0x24` | `clight.cpp` | `c_shadow_add_rect` |
| `0x801964E0` | `0x80198D48` | `0x38` | `cdraw.cpp` | `ct_13_sprite_and_tile_fv` |
| `0x8019AE94` | `0x8019D704` | `0x3C` | `cgxstate.cpp` | `cgx_channels_apply` |
| `0x8019AED0` | `0x8019D740` | `0xD0` | `cgxstate.cpp` | `cgx_tev_apply` |
| `0x8019B278` | `0x8019DAE8` | `0xD4` | `cgxstate.cpp` | `cgx_pixel_apply` |
| `0x8019B34C` | `0x8019DBBC` | `0x14` | `cgxstate.cpp` | `cgx_pixel_set_line_width` |
| `0x8019B360` | `0x8019DBD0` | `0x10` | `cgxstate.cpp` | `cgx_pixel_set_cull_mode` |
| `0x8019B464` | `0x8019DCD4` | `0xA0` | `cgxstate.cpp` | `cgx_pixel_set_z_mode` |
| `0x8019B504` | `0x8019DD74` | `0x68` | `cgxstate.cpp` | `cgx_pixel_set_alpha_compare` |
| `0x8019B56C` | `0x8019DDDC` | `0x64` | `cgxstate.cpp` | `cgx_pixel_set_blend_mode` |
| `0x8019B648` | `0x8019DEB8` | `0x78` | `cgxstate.cpp` | `cgx_pixel_set_color_update` |
| `0x8019B8F0` | `0x8019E168` | `0x54` | `cgxstate.cpp` | `primitive_transform_draw_cylinder` |
| `0x8019E3C8` | `0x801A0C40` | `0x28` | `cprimitive.cpp` | `ct_4_c_pad_f_uc` |
| `0x8019E3F0` | `0x801A0C68` | `0x20` | `cprimitive.cpp` | `pad_renew_callback` |
| `0x8019E5DC` | `0x801A0E54` | `0x288` | `cpad.cpp` | `c_pad_one_update` |
| `0x8019FC50` | `0x801A24C8` | `0x50` | `cfile.cpp` | `cfile_convert_path_to_entrynum` |
| `0x801A16B0` | `0x801A3F28` | `0x4C` | `cobj.cpp` | `cx_obj_intp_add_joint_value` |
| `0x801A4308` | `0x801A6B80` | `0x10` | `cobj.cpp` | `count_one` |
| `0x801A45F8` | `0x801A6E70` | `0x8C` | `cobj.cpp` | `triangle_ref_get_vertices` |
| `0x801C0D58` | `0x801C3654` | `0x64` | `cobj.cpp` | `hsd_cobj_get_inv_viewing_mtx_ptr_direct` |
| `0x801A6098` | `0x801A8910` | `0x2C` | `cmodelutil.cpp` | `sorted_record_compare_key` |
| `0x801A99F8` | `0x801AC2F4` | `0x3C` | `cmemcard.cpp` | `c_mem_card_probe_once` |
| `0x801A9F7C` | `0x801AC878` | `0x60` | `state.c` | `hsd_state_invalidate` |
| `0x801A9FDC` | `0x801AC8D8` | `0x58` | `state.c` | `hsd_state_invalidate_render_mode` |
| `0x801AA034` | `0x801AC930` | `0x20` | `state.c` | `hsd_state_invalidate_vtx_attr` |
| `0x801AA054` | `0x801AC950` | `0x1C` | `state.c` | `hsd_state_invalidate_primitive` |
| `0x801AA070` | `0x801AC96C` | `0x48` | `state.c` | `hsd_state_set_alpha_update` |
| `0x801AA100` | `0x801AC9FC` | `0x64` | `state.c` | `hsd_state_set_point_size` |
| `0x801AA164` | `0x801ACA60` | `0x90` | `state.c` | `hsd_state_set_z_mode` |
| `0x801AA1F4` | `0x801ACAF0` | `0x3C` | `state.c` | `hsd_state_set_cull_mode` |
| `0x801AA230` | `0x801ACB2C` | `0x64` | `state.c` | `hsd_state_set_line_width` |
| `0x801AA294` | `0x801ACB90` | `0x10` | `state.c` | `hsd_set_material_shininess` |
| `0x801AA2A4` | `0x801ACBA0` | `0x74` | `state.c` | `hsd_set_material_color` |
| `0x801B95AC` | `0x801BBEA8` | `0x18` | `mobj.c` | `hsd_mobj_get_default_class` |
| `0x801BE990` | `0x801C128C` | `0xC` | `lobj.c` | `hsd_lobj_get_color` |
| `0x801C1F4C` | `0x801C4848` | `0xA4` | `fobj.c` | `hsd_fobj_req_anim_all` |
| `0x801C43E4` | `0x801C6CE0` | `0x7C` | `jobj.c` | `hsd_jobj_remove_anim_by_flags` |
| `0x801C4460` | `0x801C6D5C` | `0x2A4` | `jobj.c` | `hsd_jobj_remove_anim_all_by_flags` |
| `0x801C4704` | `0x801C7000` | `0x24` | `jobj.c` | `hsd_jobj_remove_anim_all` |
| `0x801C4728` | `0x801C7024` | `0x88` | `jobj.c` | `hsd_jobj_req_anim_by_flags` |
| `0x801C47B0` | `0x801C70AC` | `0x2C8` | `jobj.c` | `hsd_jobj_req_anim_all_by_flags` |
| `0x801C4A9C` | `0x801C7398` | `0x74` | `jobj.c` | `hsd_jobj_req_anim` |
| `0x801CA498` | `0x801CCD94` | `0x16C` | `displayfunc.c` | `zlist_sort` |
| `0x801CA604` | `0x801CCF00` | `0x50` | `displayfunc.c` | `hsd_zlist_sort` |
| `0x801CA71C` | `0x801CD018` | `0xA0` | `displayfunc.c` | `hsd_zlist_clear` |
| `0x801CD4DC` | `0x801CFDD8` | `0x1A0` | `controller.c` | `hsd_pad_renew_game_status` |
| `0x801D2DD4` | `0x801D56D0` | `0xAC` | `id.c` | `hsd_id_remove_by_id_from_table` |
| `0x801D3148` | `0x801D5A44` | `0x68` | `wobj.c` | `wobj_load` |
| `0x801D4630` | `0x801D6F2C` | `0x3C` | `random.c` | `hsd_randi` |
| `0x801DE660` | `0x801E0F5C` | `0x38` | `particle.c` | `ps_read_unaligned_float` |
| `0x801E4E00` | `0x801E76FC` | `0x130` | `psdisptev.c` | `ps_setup_tev_common` |
| `0x801E56F8` | `0x801E7FF4` | `0x98` | `psappsrt.c` | `ps_add_generator_app_srt_begin` |
| `0x801EA2E8` | `0x801ECCDC` | `0x20` | `axdriver.c` | `hsd_audio_p_stream_is_started` |
| `0x801EA308` | `0x801ECCFC` | `0x90` | `axdriver.c` | `hsd_audio_p_stream_set_loop_range_all` |
| `0x801EF2F0` | `0x801F1CE4` | `0x5C` | `synth.c` | `hsd_synth_sfx_update_volume` |

Byte matching with the original compiler (local check, every relocation compared by target and addend): 235 of the 245 give the original machine code in both versions.

## Appendix O. Game functions checked by the decompilation oracle on 2027-01-01

45 functions of 24 units (44 from batches 12 and 13 of the decompilation, and `c_vec_scale` from an earlier one), written from the disassembly as source that the original compiler and the port's compiler both build, and checked by the same oracle in both versions. **Method:** as in appendix N, with `load-game` for 14 other executables in which some callers are left recompiled so that the calls of their callees are compared. Names are ours.

| US | PAL | size | source | code name |
|---|---|---|---|---|
| `0x8000F8F4` | `0x8000F950` | `0x38` | `game.cpp` | `c_camera_set_vec_a4_from` |
| `0x8000F9C0` | `0x8000FA1C` | `0x80` | `game.cpp` | `c_vec_scale` |
| `0x800150D8` | `0x80015328` | `0x38` | `game.cpp` | `c_camera_set_vec94_from` |
| `0x80015DF0` | `0x800160B0` | `0x38` | `game.cpp` | `c_camera_action_set_vec_a_from` |
| `0x80015E38` | `0x800160F8` | `0x38` | `game.cpp` | `c_camera_action_set_vec_b_from` |
| `0x80015E80` | `0x80016140` | `0x38` | `game.cpp` | `c_camera_action_set_vec_c_from` |
| `0x8001633C` | `0x800165FC` | `0xE0` | `game.cpp` | `c_vector_ease_in_out_interpolation_update_steps` |
| `0x800164D0` | `0x80016790` | `0xBC` | `game.cpp` | `c_vector_ease_in_out_interpolation_get_value` |
| `0x80016BC8` | `0x80016E88` | `0x84` | `game.cpp` | `c_interpolation_ease_out_divide_update_steps` |
| `0x8001D9A8` | `0x8001DDD8` | `0x8` | `ccameraactionmap.cpp` | `c_camera_action_map_get_word44` |
| `0x80023438` | `0x80023804` | `0x2B4` | `cscrnwipe.cpp` | `c_scrn_wipe_start` |
| `0x8002390C` | `0x80023D60` | `0x22C` | `cscrnwipe.cpp` | `c_scrn_color_draw` |
| `0x80024FAC` | `0x8002544C` | `0x84` | `cptcldust.cpp` | `particle_set_init` |
| `0x8003D7A0` | `0x8003F1A0` | `0x24` | `menu.cpp` | `menu_get_text` |
| `0x80068C24` | `0x8006AA40` | `0x68` | `menucursor.cpp` | `hud_state_get_icon_position` |
| `0x8007BCC0` | `0x8007DBD4` | `0x74` | `evt.cpp` | `evt_command_call_entry` |
| `0x8007BD34` | `0x8007DC48` | `0x58` | `evt.cpp` | `evt_command_call_place` |
| `0x8007F040` | `0x80080F54` | `0x154` | `evt.cpp` | `evt_reset` |
| `0x80087A1C` | `0x80089978` | `0x24` | `msg2.cpp` | `save_manager_probe_card` |
| `0x80088848` | `0x8008A7E4` | `0x58` | `msg2.cpp` | `save_manager_poll_thread` |
| `0x8009D600` | `0x8009F9BC` | `0x178` | `xobjchr.cpp` | `spin_effect_update` |
| `0x800BB728` | `0x800BDCBC` | `0x54` | `xobjchr.cpp` | `x_obj_attachment_hide` |
| `0x800BBD7C` | `0x800BE32C` | `0x30` | `xobjchr.cpp` | `x_action_set_robot` |
| `0x800D7CC8` | `0x800DA398` | `0x34` | `xobjattachment.cpp` | `x_obj_attachment_reset_state` |
| `0x800E10D8` | `0x800E37A8` | `0x60` | `xobjitem.cpp` | `x_obj_h_box_reset` |
| `0x800E1138` | `0x800E3808` | `0x30` | `xobjitem.cpp` | `x_obj_h_box_reset_state` |
| `0x800FFB00` | `0x80102368` | `0x2E0` | `xobjspidersmall.cpp` | `x_obj_spider_small_reset_fields` |
| `0x800FFDE0` | `0x80102648` | `0xDC` | `xobjspidersmall.cpp` | `x_obj_spider_small_reset_state` |
| `0x8010AD00` | `0x8010D4F0` | `0x20` | `xobjactor3.cpp` | `x_obj_actor3_reset_state` |
| `0x8010AD20` | `0x8010D510` | `0x34` | `xobjactor3.cpp` | `x_obj_actor3_reset` |
| `0x80122D38` | `0x80125544` | `0x60` | `xobjactortoy.cpp` | `x_obj_actor_toy_reset_state` |
| `0x80135314` | `0x80137B20` | `0x84` | `cinterpolation.cpp` | `c_interpolation_ease_in_out_update_times` |
| `0x8014384C` | `0x8014615C` | `0xD4` | `ccameraactionevt.cpp` | `c_camera_action_evt_start` |
| `0x80149674` | `0x8014BF24` | `0x2C` | `cmotioncontrolcamera.cpp` | `c_motion_control_camera_is_action` |
| `0x80149754` | `0x8014C004` | `0x38` | `cmotioncontrolcamera.cpp` | `c_motion_control_camera_call_action_slot6` |
| `0x801922F0` | `0x80194B58` | `0x38` | `ccamera.cpp` | `c_camera_set_vec_c4_from` |
| `0x8019BA88` | `0x8019E300` | `0x7C` | `cgxstate.cpp` | `c_sprite_draw_texture` |
| `0x8019BB04` | `0x8019E37C` | `0x15C` | `csprite.cpp` | `c_sprite_init` |
| `0x8019E188` | `0x801A0A00` | `0x120` | `ccircle.cpp` | `primitive_transform_init` |
| `0x8019E410` | `0x801A0C88` | `0x80` | `cprimitive.cpp` | `pad_set_update` |
| `0x801A12C4` | `0x801A3B3C` | `0x64` | `cobj.cpp` | `cx_obj_intp_update_scale` |
| `0x801A1328` | `0x801A3BA0` | `0x64` | `cobj.cpp` | `cx_obj_intp_update_translate` |
| `0x801A138C` | `0x801A3C04` | `0x64` | `cobj.cpp` | `cx_obj_intp_update_rotation` |
| `0x801A30F4` | `0x801A596C` | `0xE4` | `cobj.cpp` | `cx_obj_intp_reset` |
| `0x801A7C40` | `0x801AA4B8` | `0x21C` | `screentex.cpp` | `screen_noise_update` |

Byte matching with the original compiler (local check, every relocation compared by target and addend): 43 of the 45 give the original machine code in both versions.
