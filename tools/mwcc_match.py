#!/usr/bin/env python3
"""Byte-matching check of decompiled units with the original compiler (local only; generic, parameters in
games/<game>/matching.toml).

Subcommands:
  split    <game> --version ID   split the reference objects of every unit out of the user's DOL with dtk
                                 (output: <out>/<ID>/split/, ignored by Git). REL units (`module` key, see the REL
                                 section of the code): a second dtk run on the DOL plus their modules
                                 (<out>/<ID>/split-rel/<module>/obj/), then every relocation of each reference object
                                 is checked against the REL file's relocation table (exit 2 if one disagrees)
  compile  <game> --version ID [--unit NAME] [--compiler GC/x] [--extra-flag F]...
                                 compile the unit source with CodeWarrior (output: <out>/<ID>/obj/)
  diff     <game> --version ID [--unit NAME] [--source FILE] [--show FUNCTION] [--record]
                                 compare function by function; a % per function. A relocated field is masked, but
                                 the relocation itself must match: same type, same target address + addend (S + A,
                                 what the linker writes; a target that cannot be resolved is a difference).
                                 The unit's own initialized data (jump tables, strings, vtables, type descriptors,
                                 exception tables) are compared with the DOL: at their place (section start from
                                 `sections` + their offset), else found by content in the original's section, when
                                 the original compiler laid them out in another order ("moved": the content and the
                                 references to it match, the layout differs; counted apart). A unit whose section also holds
                                 its externs (game tables) gives `section_ends`: the search then runs up to there. A relocation to one of
                                 them resolves to where the DOL has it. Functions our object defines that are not
                                 the unit's (weak inline functions such as destructors, kept from another unit in the
                                 original) are not compared; their exception table entries are left out; a reference
                                 to one resolves through `externals`.
                                 REL unit: addresses are module locations (printed m<id>:s<section>+<offset>), a call
                                 into the DOL resolves through the REL's relocation table (module 0 + addend), never
                                 through the raw bl (which points to _unresolved); an own data object of a REL unit
                                 matches when each relocation (S + A) equals the REL table's entry at the same place
                                 (R_PPC_ADDR32 only, else exit 2) and its other bytes equal the file's; a relocated word
                                 (0 in the file) is never compared as bytes. Data are never recorded in matching.tsv.
                                 --source compiles another copy of the unit's source (counter-tests);
                                 --config (split, compile, diff) reads another copy of matching.toml;
                                 --table (diff, tests only) reads and writes another copy of decomp/matching.tsv.
                                 --check-recorded compares the rows of matching.tsv with this measure instead (exit 1
                                 and a STALE line per row recorded otherwise).
                                 --record writes the result rows of this version into games/<game>/decomp/matching.tsv
                                 in place, each unit with its own flag groups (new functions at the end; a record whose
                                 measure did not change leaves the file byte for byte identical). The address column
                                 of a DOL row is its address (8 hex digits); that of a REL row is
                                 "<module>:<offset>" (8 hex digits, offset in the module's code section, the functions
                                 table's notation): a row is the function (symbol, module), so the _prolog of two
                                 modules are two rows, and a reader that parses the column as one number fails loudly.
  unit     <game> --unit NAME [--compare] [--source FILE --flags G --compiler C --include DIR]
                                 derive the unit's [[unit]] entry from the objects alone (lot mechanics, task 5):
                                 functions placed on the reference version's function list by their bodies
                                 (relocations masked; the anchors fix the order), the other versions through the
                                 transposition report, text = first function to the end of the last; dtk splits
                                 with these bounds, then externals (names of our object not in the version's map)
                                 and section starts from the relocations paired with the reference objects. A value
                                 that cannot be derived is a TODO, never a guess (exit 1). --compare checks, value by
                                 value, against the unit's entry (comments are not compared). Output: <out>/unit-*.toml
  probe-pragma <game> [--unit NAME] [--versions ID]
                                 task 4: functions matched with and without `#pragma use_lmw_stmw off` (two copies
                                 of the source, same file name, through diff --source), in every version
  globals-rows <game> --unit NAME [--compare-commit SHA] [--config TOML]
                                 task 7: candidate rows of the game's globals table for the globals the unit's
                                 functions reference (addresses in every version, size, section, kind, used_by from
                                 the original code's references); id, name, status and evidence are left TODO.
                                 Uses tools/decomp_globals.py read-only. --compare-commit: against the rows a merge
                                 commit added or changed. A REL unit: a global of its module is written
                                 <module>:<offset in its section> (candidate only: tools/decomp_globals.py does not
                                 read such rows yet), and a target the original's relocations or branches do not
                                 confirm is a TODO
  stripped <game> [--unit U] [--version ID] [--source FILE] [--config TOML]
                                 the reconstructed stripped functions (human decision of 2026-12-16: functions the
                                 original linker removed, whose strings stay in the unit's data, rebuilt for the
                                 original compiler only). For each unit with `stripped = ["Name", ...]`, in every
                                 version, a REFUSED line (exit 1) when: a name is not defined in a block only the
                                 original compiler sees (#ifdef __MWERKS__, #if GC_ORIGINAL_COMPILER...) right below
                                 a comment holding RECONSTRUCTED_STRIPPED, or such a comment is not right above the
                                 definition of a listed name; a name exists in the original (reference object,
                                 symbol map, unit functions, functions table); an own data object of the unit is not
                                 `matched` at its place (diff's data rows: moved, not found, not placed). diff never
                                 counts these functions (they are not the unit's). --source and --config: copies of
                                 the source and of matching.toml (tests). No unit with `stripped`: nothing compiled
  selftest                       checks the ELF reader and the comparison on built-in cases

The compiled objects, the split objects and the DOL never leave the output folder (all ignored by Git).
Exit code, every subcommand:
  0  measured, everything as expected (diff: every function and own data object matched; --check-recorded: every
     row as measured; stripped: no refusal; unit, globals-rows: no TODO, --compare identical)
  1  measured, something differs (diff: a function or an own data object; --check-recorded: a STALE row; stripped:
     a REFUSED line; unit, globals-rows: a TODO or a difference)
  2  nothing valid was measured: usage error, the compiler failed on the source ("error: <compiler> failed on <file>",
     its messages above), or a tool error (missing reference object, compiler, dtk, DOL, unit; dtk split failed;
     our compiled object with no .text section (diff, unit, globals-rows, stripped), or diff's reference object).
     Never read a 2 as a result. diff --record writes unit by unit: a unit whose compilation failed writes nothing
     (units measured before it in the same run are recorded).
"""
from __future__ import annotations

import argparse
import os
import re
import shlex
import struct
import subprocess
import sys
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# PowerPC ELF relocation types and the instruction bits each one fills in (masked before comparing).
R_PPC_ADDR32, R_PPC_ADDR16_LO, R_PPC_ADDR16_HI, R_PPC_ADDR16_HA = 1, 4, 5, 6
R_PPC_REL24, R_PPC_REL14, R_PPC_EMB_SDA21 = 10, 11, 109
HALF_RELOCS = {R_PPC_ADDR16_LO, R_PPC_ADDR16_HI, R_PPC_ADDR16_HA}


def reloc_mask(rtype: int) -> int:
    """Bits of the instruction word a relocation of this type writes (the word starts at the 4-aligned offset)."""
    if rtype in HALF_RELOCS:
        return 0x0000FFFF
    if rtype == R_PPC_REL24:
        return 0x03FFFFFC
    if rtype == R_PPC_REL14:
        return 0x0000FFFC
    if rtype == R_PPC_EMB_SDA21:
        return 0x001FFFFF  # base register (r0 -> r13 or r2) and 16-bit offset
    return 0xFFFFFFFF


class Elf:
    """Minimal big-endian ELF32 relocatable object reader: sections, symbols, RELA relocations."""

    def __init__(self, data: bytes):
        if data[:4] != b"\x7fELF" or data[4] != 1 or data[5] != 2:
            raise ValueError("not a big-endian ELF32 object")
        shoff, = struct.unpack_from(">I", data, 0x20)
        shentsize, shnum, shstrndx = struct.unpack_from(">HHH", data, 0x2E)
        self.data = data
        self.sections = []
        for i in range(shnum):
            name, typ, flags, addr, off, size, link, info, align, entsize = struct.unpack_from(
                ">10I", data, shoff + i * shentsize)
            self.sections.append(dict(name=name, type=typ, off=off, size=size, link=link, info=info,
                                      entsize=entsize))
        names = self.sections[shstrndx]
        for s in self.sections:
            s["name"] = self._str(names["off"], s["name"])
        self.symbols = []
        for s in self.sections:
            if s["type"] == 2:  # SHT_SYMTAB
                strtab = self.sections[s["link"]]["off"]
                for j in range(s["size"] // 16):
                    nm, value, size, info, other, shndx = struct.unpack_from(">IIIBBH", data, s["off"] + j * 16)
                    self.symbols.append(dict(name=self._str(strtab, nm), value=value, size=size,
                                             type=info & 0xF, shndx=shndx, bind=info >> 4))

    def _str(self, base: int, off: int) -> str:
        end = self.data.index(b"\0", base + off)
        return self.data[base + off:end].decode("latin-1")

    def section_index(self, name: str) -> int:
        for i, s in enumerate(self.sections):
            if s["name"] == name:
                return i
        raise KeyError(name)

    def has_section(self, name: str) -> bool:
        return any(s["name"] == name for s in self.sections)

    def section_bytes(self, index: int) -> bytes:
        s = self.sections[index]
        return self.data[s["off"]:s["off"] + s["size"]]

    def relocs(self, index: int) -> dict[int, tuple[int, dict, int]]:
        """offset in section -> (type, target symbol, addend) for the RELA section that applies to `index`."""
        out = {}
        for s in self.sections:
            if s["type"] == 4 and s["info"] == index:  # SHT_RELA
                for j in range(s["size"] // 12):
                    off, info, addend = struct.unpack_from(">IIi", self.data, s["off"] + j * 12)
                    out[off] = (info & 0xFF, self.symbols[info >> 8], addend)
        return out

    def functions(self) -> dict[str, tuple[int, int]]:
        """name -> (offset, size) of every function symbol of .text."""
        text = self.section_index(".text")
        return {s["name"]: (s["value"], s["size"]) for s in self.symbols
                if s["type"] == 2 and s["shndx"] == text and s["size"]}


def word_relocs(relocs: dict, start: int, size: int, resolve) -> dict[int, tuple[int, int | None, int, str]]:
    """Relocations inside [start, start+size), keyed by the offset of their instruction word from `start`, as
    (type, target address in the version or None when it cannot be resolved, addend, target name)."""
    return {(off - start) & ~3: (t, resolve(sym), add, sym["name"] or "<section>")
            for off, (t, sym, add) in relocs.items() if start <= off < start + size}


def same_reloc(ra, rb) -> bool:
    """Same type and same resolved target + addend (S + A); an unresolved target on either side never matches.
    The linker writes every PowerPC relocation from S + A (minus the place P, the same offset on both sides, for the
    relative ones), so two relocations with the same sum give the same linked bytes even when the symbol and the
    addend differ: dtk names a label in the middle of an object (lbl_X + 0) where the source says object + 4.
    For R_PPC_EMB_SDA21 the base register also depends on the symbol's small data section; S + A is the accessed
    address, inside that section on both sides, so the section is the same."""
    return ra[0] == rb[0] and ra[1] is not None and rb[1] is not None and ra[1] + ra[2] == rb[1] + rb[2]


def compare(ref: bytes, ref_rel: dict, ours: bytes, our_rel: dict) -> tuple[int, int, list[int]]:
    """Comparison of two function bodies. Returns (equal words, words, offsets that differ).
    A word matches when both sides have no relocation, or relocations that `same_reloc` accepts, and the same bits
    outside the relocated field."""
    n = max(len(ref), len(ours)) // 4
    equal, bad = 0, []
    for i in range(n):
        off = i * 4
        if off + 4 > len(ref) or off + 4 > len(ours):
            bad.append(off)
            continue
        a, = struct.unpack_from(">I", ref, off)
        b, = struct.unpack_from(">I", ours, off)
        ra, rb = ref_rel.get(off), our_rel.get(off)
        if (ra is None) != (rb is None) or (ra and not same_reloc(ra, rb)):
            bad.append(off)
            continue
        mask = ~reloc_mask(ra[0]) & 0xFFFFFFFF if ra else 0xFFFFFFFF
        if a & mask == b & mask:
            equal += 1
        else:
            bad.append(off)
    return equal, n, bad


# --- configuration -----------------------------------------------------------------------------------------------

def load(game: str, path: str | None = None) -> dict:
    path = Path(path).resolve() if path else ROOT / "games" / game / "matching.toml"
    if not path.is_file():
        raise SystemExit(f"error: {path} not found")
    cfg = tomllib.loads(path.read_text(encoding="utf-8"))
    cfg["_game"] = game
    return cfg


def tool_path(cfg: dict, key: str, env: str) -> Path:
    p = Path(os.environ.get(env) or ROOT / cfg["toolchain"][key])
    if not p.exists():
        raise SystemExit(f"error: {key} not found: {p} (set {env}); the pilot downloads nothing: blocker")
    return p


def out_dir(cfg: dict, vid: str) -> Path:
    return ROOT / cfg["toolchain"]["out"] / vid


def units(cfg: dict, name: str | None) -> list[dict]:
    us = [u for u in cfg["unit"] if name in (None, u["name"])]
    if not us:
        raise SystemExit(f"error: no unit {name!r}")
    return us


def version(cfg: dict, vid: str) -> dict:
    if vid not in cfg["versions"]:
        raise SystemExit(f"error: version {vid} not in matching.toml")
    return cfg["versions"][vid]


def obj_name(unit: dict) -> str:
    return re.sub(r"\.(c|cpp)$", "", unit["name"]) + ".o"


# --- REL modules ---------------------------------------------------------------------------------------------------
# A unit with `module = "<name>"` is code of the REL module <name>.rel of the version's `rel_dir`. Its values in
# matching.toml are offsets in the module's sections, as the functions table counts a REL row: `text` and `functions`
# in its code section, `sections` and `section_ends` in the named section; an `externals` value is a DOL address
# (integer) or a place in the module ("<section>:0x<offset>", dtk's notation). The tool turns them into module
# locations (Rel.addr): a number above every DOL address, so that a place in the module and one in the DOL never
# compare equal. The reference objects come from a dtk split of the DOL plus the modules (split-rel/<module>/obj/),
# and every relocation of a reference object is checked against the REL file's own relocation table (check_rel).

REL_SPACE = 1 << 32  # module locations: module id << 32 | section index << 24 | offset; DOL addresses stay below
R_DOLPHIN_NOP, R_DOLPHIN_SECTION, R_DOLPHIN_END = 201, 202, 203


def is_rel(unit: dict) -> bool:
    return bool(unit.get("module"))


def dol_units(cfg: dict) -> list[dict]:
    return [u for u in cfg["unit"] if not is_rel(u)]


def refuse_rel(unit: dict, what: str) -> None:
    if is_rel(unit):
        raise SystemExit(f"error: {unit['name']} is a REL unit (module {unit['module']}): {what} handles DOL units only")


class Rel:
    """A REL module of a version: its sections (named in the order dtk names them: the sections that have a size, by
    index) and its relocation table {(section, offset): (type, module, target section, addend)}.
    A relocation to module 0 targets the DOL address `addend` (the raw bytes of a call into the DOL point to
    `_unresolved` until the module is linked: issue #81); one to the module itself, its section + addend."""

    def __init__(self, path: Path, names: list[str]):
        data = path.read_bytes()
        self.path, self.data = path, data
        self.id, _, _, nsec, secoff = struct.unpack_from(">5I", data, 0)
        imp_off, imp_size = struct.unpack_from(">II", data, 0x28)
        bss_size = struct.unpack_from(">I", data, 0x20)[0]
        self.sections = [struct.unpack_from(">II", data, secoff + i * 8) for i in range(nsec)]  # (offset | exec, size)
        # The bss is the section with a size and no offset in the file, as our OSLink places it
        # (runtime/core/hle/oslink.c); the header's bssSection byte (tools/gcinfo.py) is 0 in the files.
        bss = [i for i, (o, n) in enumerate(self.sections) if n and not o & ~1]
        if len(bss) > 1:
            raise SystemExit(f"error: {path.name}: sections {bss} have a size and no offset, a REL has one bss at most")
        if (self.sections[bss[0]][1] if bss else 0) != bss_size:
            raise SystemExit(f"error: {path.name}: bss section {bss} of size "
                             f"0x{self.sections[bss[0]][1] if bss else 0:X}, the header's bssSize is 0x{bss_size:X}")
        present = [i for i, (o, n) in enumerate(self.sections) if n]
        if len(names) != len(present):
            raise SystemExit(f"error: {path.name}: dtk names {len(names)} sections, the REL has {len(present)}")
        for name, i in zip(names, present):
            kind = "bss" if i in bss else "code" if self.sections[i][0] & 1 else "data"
            if kind != {".text": "code", ".bss": "bss"}.get(name, "data"):
                raise SystemExit(f"error: {path.name}: dtk names section {i} {name}, the REL's section {i} is {kind}")
        self.index = dict(zip(names, present))
        self.name = {i: n for n, i in self.index.items()}
        code = [i for i, (o, n) in enumerate(self.sections) if o & 1 and n]
        self.text = code[0]
        self.relocs = {}
        for j in range(imp_size // 8):
            module, pos = struct.unpack_from(">II", data, imp_off + j * 8)
            sec, off = None, 0
            while True:
                delta, typ, s, add = struct.unpack_from(">HBBI", data, pos)
                pos += 8
                if typ == R_DOLPHIN_END:
                    break
                if typ == R_DOLPHIN_SECTION:
                    sec, off = s, 0
                    continue
                off += delta
                if typ != R_DOLPHIN_NOP:
                    self.relocs[(sec, off)] = (typ, module, s, add)

    def addr(self, section: int, offset: int) -> int:
        return self.id * REL_SPACE + (section << 24) + offset

    def section(self, name: str) -> int:
        if name not in self.index:
            raise SystemExit(f"error: {self.path.name} has no section {name} (sections: {', '.join(self.index)})")
        return self.index[name]

    def place(self, value) -> int:
        """An `externals` value: a DOL address, or "<section>:0x<offset>" in the module."""
        if isinstance(value, int):
            return value
        m = re.fullmatch(r"(\S+):0x([0-9A-Fa-f]+)", value)
        if not m:
            raise SystemExit(f"error: {value!r}: a REL place is written <section>:0x<offset>")
        return self.addr(self.section(m.group(1)), int(m.group(2), 16))

    def target(self, entry: tuple) -> int | None:
        """S + A of a relocation table entry; None for another module (never equal to anything)."""
        typ, module, sec, add = entry
        if module == 0:
            return add
        return self.addr(sec, add) if module == self.id else None

    def check_data_relocs(self, section: int) -> None:
        """The relocation table's entries in a data section, before own data are compared with them: each one must be
        R_PPC_ADDR32 (the only type a data word gets) to the DOL or to a section of this module that has a size, else
        the comparison is not defined: refused (exit 2), never counted as equal."""
        for (sec, off), (typ, module, s, add) in sorted(self.relocs.items()):
            if sec != section:
                continue
            where = f"{self.path.name}: {self.name.get(sec, sec)}+{off:X}"
            if typ != R_PPC_ADDR32:
                raise SystemExit(f"error: {where}: relocation type {typ} in a data section, only {R_PPC_ADDR32} "
                                 f"(R_PPC_ADDR32) is compared")
            if module == self.id and (s >= len(self.sections) or not self.sections[s][1]):
                raise SystemExit(f"error: {where}: relocation to section {s}, which the module does not have")

    def data_at(self, addr: int, raw: bytes, relocs: dict) -> bool:
        """Whether an own data object (raw bytes, relocations {offset: (target, addend)} as own_data_parts gives them)
        is at the module location `addr`: the table's entries over the object at the same offsets as its relocations,
        each with S + A equal to the entry's target, and the bytes outside the relocated words equal. A relocated word
        is 0 in the file (its value is in the table): never compared with ours. A relocation of ours whose word runs
        past the object's end is not a case the comparison defines: refused (exit 2), never counted as equal."""
        for k in relocs:
            if k + 4 > len(raw):
                raise SystemExit(f"error: own data object of 0x{len(raw):X} bytes has a relocation at +0x{k:X} whose "
                                 f"4-byte word runs past its end: not compared")
        got = self.bytes(addr, len(raw))
        if got is None:
            return False
        sec, off = (addr % REL_SPACE) >> 24, addr & 0xFFFFFF
        table = {o - off: e for (s, o), e in self.relocs.items() if s == sec and off - 4 < o < off + len(raw)}
        if table.keys() != relocs.keys():  # also an entry over the object's first bytes (negative key)
            return False
        if any(self.target(e) is None or self.target(e) != relocs[k][0] + relocs[k][1] for k, e in table.items()):
            return False
        return all(got[i] == raw[i] for i in range(len(raw)) if not any(k <= i < k + 4 for k in table))

    def bytes(self, addr: int, size: int) -> bytes | None:
        """Bytes at a module location, None outside the module's sections with content (bss, the DOL)."""
        if addr // REL_SPACE != self.id:
            return None
        sec, off = (addr % REL_SPACE) >> 24, addr & 0xFFFFFF
        if sec >= len(self.sections):
            return None
        o, n = self.sections[sec]
        o &= ~1
        if not o or off + size > n:
            return None
        return self.data[o + off:o + off + size]


def show_addr(addr: int | None) -> str:
    """An address as the reports print it: 8 hex digits in the DOL, m<id>:<section>+<offset> in a module."""
    if addr is None:
        return "?"
    if addr < REL_SPACE:
        return f"{addr:08X}"
    return f"m{addr // REL_SPACE}:s{(addr % REL_SPACE) >> 24}+{addr & 0xFFFFFF:X}"


def rel_paths(cfg: dict, vid: str, module: str) -> tuple[Path, Path]:
    """(the REL file of a module, the folder of dtk's configuration of it, written by split)."""
    ver = version(cfg, vid)
    if not ver.get("rel_dir"):
        raise SystemExit(f"error: matching.toml gives no rel_dir for {vid}")
    return ROOT / ver["rel_dir"] / f"{module}.rel", out_dir(cfg, vid) / "config-rel" / module


_RELS: dict = {}


def rel_module(cfg: dict, vid: str, module: str) -> Rel:
    """The REL module, its sections named as the split's dtk configuration names them (run split first)."""
    path, conf = rel_paths(cfg, vid, module)
    key = (path, conf)
    if key not in _RELS:
        splits = conf / "splits.txt"
        if not path.is_file():
            raise SystemExit(f"error: REL not found: {path} (extract the user's disc first)")
        if not splits.is_file():
            raise SystemExit(f"error: no dtk configuration of {module} for {vid}: {splits} (run split)")
        names, inside = [], False
        for line in splits.read_text(encoding="utf-8").splitlines():
            if line.strip() == "Sections:":
                inside = True
            elif inside and line.startswith("\t"):
                names.append(line.split()[0])
            elif inside:
                break
        _RELS[key] = Rel(path, names)
    return _RELS[key]


def locations(cfg: dict, unit: dict, vid: str) -> dict:
    """The unit's values for the version, as addresses: functions, externals, sections, section_ends. A DOL
    unit: as matching.toml gives them; a REL unit: module locations (see the REL section above)."""
    col = list(cfg["versions"]).index(vid)
    if is_rel(unit):
        rel = rel_module(cfg, vid, unit["module"])
        code = lambda v: rel.addr(rel.text, v)  # noqa: E731
        sec = lambda n, v: rel.addr(rel.section(n), v)  # noqa: E731
        ext = rel.place
    else:
        code, sec, ext = (lambda v: v), (lambda n, v: v), (lambda v: v)
    return dict(functions={n: code(a[col]) for n, a in unit["functions"].items()},
                externals={n: ext(a[col]) for n, a in unit.get("externals", {}).items()},
                sections={n: sec(n, a[col]) for n, a in unit.get("sections", {}).items()},
                section_ends={n: sec(n, a[col]) for n, a in unit.get("section_ends", {}).items()})


def reference_path(cfg: dict, unit: dict, vid: str) -> Path:
    if is_rel(unit):
        return out_dir(cfg, vid) / "split-rel" / unit["module"] / "obj" / obj_name(unit)
    return out_dir(cfg, vid) / "split" / "obj" / obj_name(unit)


def check_rel(rel: Rel, ref: Elf, resolve, start: int, end: int) -> tuple[int, list[str]]:
    """Every relocation of the reference object's .text against the REL file: an entry of the REL's relocation table
    at the same place with the same type and S + A, or, for a branch inside the module's code (the linker resolves
    those, the table has no entry), the branch's target in the REL's own bytes. Every entry of the table between
    `start` and `end` (offsets in the code section) must be in the reference object. Returns (relocations checked,
    problems): a problem means dtk's names or the section names disagree with the file (a tool error)."""
    t = ref.section_index(".text")
    problems, seen, n = [], set(), 0
    code_off = rel.sections[rel.text][0] & ~1
    for off, (typ, sym, add) in sorted(ref.relocs(t).items()):
        n += 1
        got = resolve(sym)
        got = None if got is None else got + add
        key = (rel.text, start + off)
        entry = rel.relocs.get(key)
        seen.add(key)
        if entry is not None:
            want = rel.target(entry)
            if entry[0] != typ or want is None or got != want:
                problems.append(f"+{start + off:X}: reference {typ} {sym['name']}+{add:X} = {show_addr(got)}, REL "
                                f"{entry[0]} module {entry[1]} = {show_addr(want)}")
            continue
        if typ in (R_PPC_REL24, R_PPC_REL14):
            word, = struct.unpack_from(">I", rel.data, code_off + start + off)
            disp = word & (0x03FFFFFC if typ == R_PPC_REL24 else 0xFFFC)
            bits = 26 if typ == R_PPC_REL24 else 16
            if disp >> (bits - 1):
                disp -= 1 << bits
            want = rel.addr(rel.text, start + off + disp)
            if got != want:
                problems.append(f"+{start + off:X}: reference branch to {sym['name']} = {show_addr(got)}, REL bytes "
                                f"{show_addr(want)}")
            continue
        problems.append(f"+{start + off:X}: reference relocation {typ} to {sym['name']}, none in the REL")
    for (sec, off), entry in sorted(rel.relocs.items()):
        if sec == rel.text and start <= off < end and (sec, off) not in seen:
            problems.append(f"+{off:X}: REL relocation {entry[0]} module {entry[1]} missing from the reference object")
    return n, problems


# --- split ---------------------------------------------------------------------------------------------------------

def split_dol(cfg: dict, vid: str, dus: list[dict]) -> int:
    """dtk split of the DOL with the DOL units' bounds (output: <out>/<ID>/split/)."""
    ver = version(cfg, vid)
    out = out_dir(cfg, vid)
    conf = out / "config"
    conf.mkdir(parents=True, exist_ok=True)
    by_addr = {}
    for u in dus:
        col = list(cfg["versions"]).index(vid)
        for fname, addrs in u["functions"].items():
            by_addr[addrs[col]] = fname
    # Symbols: the version's dtk symbols (if any) with the unit functions renamed, else only the unit functions.
    lines, seen = [], set()
    if ver.get("symbols"):
        for line in (ROOT / ver["symbols"]).read_text(encoding="utf-8").splitlines():
            m = re.match(r"(\S+) = \.text:0x([0-9A-Fa-f]{8});(.*)", line)
            if m and int(m.group(2), 16) in by_addr:
                a = int(m.group(2), 16)
                line = f"{by_addr[a]} = .text:0x{a:08X};{m.group(3)}"
                seen.add(a)
            lines.append(line)
    for u in dus:
        col = list(cfg["versions"]).index(vid)
        starts = sorted(a[col] for a in u["functions"].values()) + [u["text"][vid][1]]
        for a, nxt in zip(starts, starts[1:]):
            if a not in seen:
                lines.append(f"{by_addr[a]} = .text:0x{a:08X}; // type:function size:0x{nxt - a:X} scope:global")
    (conf / "symbols.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    splits = ["Sections:"] + [f"\t{s}" for s in (
        ".init       type:code", "extab       type:rodata", "extabindex  type:rodata", ".text       type:code",
        ".ctors      type:rodata", ".dtors      type:rodata", ".rodata     type:rodata", ".data       type:data",
        ".bss        type:bss", ".sdata      type:data", ".sbss       type:bss", ".sdata2     type:rodata",
        ".sbss2      type:bss")] + [""]
    for u in dus:
        s, e = u["text"][vid]
        splits += [f"{u['name']}:", f"\t.text       start:0x{s:08X} end:0x{e:08X}", ""]
    (conf / "splits.txt").write_text("\n".join(splits), encoding="utf-8")
    dol = ROOT / ver["dol"]
    if not dol.is_file():
        raise SystemExit(f"error: DOL not found: {dol} (extract the user's disc first)")
    (conf / "config.yml").write_text(
        f"name: {vid}\nobject: {dol.as_posix()}\nsymbols: {(conf / 'symbols.txt').as_posix()}\n"
        f"splits: {(conf / 'splits.txt').as_posix()}\nmw_comment_version: 8\nwrite_asm: false\n", encoding="utf-8")
    dtk = tool_path(cfg, "dtk", "GC_DTK")
    log = out / "split.log"
    with open(log, "w", encoding="utf-8") as f:
        r = subprocess.run([str(dtk), "--no-color", "dol", "split", str(conf / "config.yml"), str(out / "split")],
                           stdout=f, stderr=subprocess.STDOUT)
    print(f"dtk split {vid}: exit {r.returncode}, log {log}")
    return 0 if r.returncode == 0 else 2


def split_rel(cfg: dict, vid: str, rus: list[dict]) -> int:
    """dtk split of the DOL plus the REL modules of the REL units (output: <out>/<ID>/split-rel/<module>/obj/), in a
    run of its own (config-rel/), so that the DOL units' split never changes. The DOL gets the version's dtk symbols
    as they are (names of the modules' calls into it) and no unit; a module gets only its units' functions, at their
    offsets in its code section, and dtk names its sections and its other symbols itself. Then each REL unit's
    reference object is checked against its REL file (check_rel)."""
    ver = version(cfg, vid)
    col = list(cfg["versions"]).index(vid)
    out = out_dir(cfg, vid)
    conf = out / "config-rel"
    conf.mkdir(parents=True, exist_ok=True)
    dol = ROOT / ver["dol"]
    if not dol.is_file():
        raise SystemExit(f"error: DOL not found: {dol} (extract the user's disc first)")
    dol_syms = (ROOT / ver["symbols"]).read_text(encoding="utf-8") if ver.get("symbols") else ""
    (conf / "symbols.txt").write_text(dol_syms, encoding="utf-8")
    (conf / "splits.txt").write_text("Sections:\n" + "".join(f"\t{s}\n" for s in (
        ".init       type:code", "extab       type:rodata", "extabindex  type:rodata", ".text       type:code",
        ".ctors      type:rodata", ".dtors      type:rodata", ".rodata     type:rodata", ".data       type:data",
        ".bss        type:bss", ".sdata      type:data", ".sbss       type:bss", ".sdata2     type:rodata",
        ".sbss2      type:bss")), encoding="utf-8")
    yml = [f"name: {vid}", f"object: {dol.as_posix()}", f"symbols: {(conf / 'symbols.txt').as_posix()}",
           f"splits: {(conf / 'splits.txt').as_posix()}", "mw_comment_version: 8", "write_asm: false", "modules:"]
    modules = sorted({u["module"] for u in rus})
    for m in modules:
        rel_path, mconf = rel_paths(cfg, vid, m)
        if not rel_path.is_file():
            raise SystemExit(f"error: REL not found: {rel_path} (extract the user's disc first)")
        mconf.mkdir(parents=True, exist_ok=True)
        lines, splits = [], []
        for u in (u for u in rus if u["module"] == m):
            starts = sorted((a[col], n) for n, a in u["functions"].items())
            ends = [a for a, _ in starts[1:]] + [u["text"][vid][1]]
            lines += [f"{n} = .text:0x{a:08X}; // type:function size:0x{e - a:X} scope:global"
                      for (a, n), e in zip(starts, ends)]
            s, e = u["text"][vid]
            splits += [f"{u['name']}:", f"\t.text       start:0x{s:08X} end:0x{e:08X}", ""]
        (mconf / "symbols.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
        (mconf / "splits.txt").write_text("\n".join(splits), encoding="utf-8")
        yml += [f"- object: {rel_path.as_posix()}", f"  symbols: {(mconf / 'symbols.txt').as_posix()}",
                f"  splits: {(mconf / 'splits.txt').as_posix()}"]
    (conf / "config.yml").write_text("\n".join(yml) + "\n", encoding="utf-8")
    dtk = tool_path(cfg, "dtk", "GC_DTK")
    log = out / "split-rel.log"
    with open(log, "w", encoding="utf-8") as f:
        r = subprocess.run([str(dtk), "--no-color", "dol", "split", str(conf / "config.yml"), str(out / "split-rel")],
                           stdout=f, stderr=subprocess.STDOUT)
    print(f"dtk split {vid} (modules {', '.join(modules)}): exit {r.returncode}, log {log}")
    if r.returncode != 0:
        return 2
    _RELS.clear()  # the section names come from the configuration dtk just rewrote
    bad = 0
    for u in rus:
        rel, ref = rel_module(cfg, vid, u["module"]), Elf(reference_path(cfg, u, vid).read_bytes())
        s, e = u["text"][vid]
        n, problems = check_rel(rel, ref, ref_resolver(cfg, vid, u, ref), s, e)
        for p in problems:
            print(f"  {u['name']}: {p}")
        print(f"{u['name']}: {n} relocations of the reference object checked against {rel.path.name}, "
              f"{len(problems)} disagree")
        bad += len(problems)
    return 2 if bad else 0


def cmd_split(cfg: dict, args) -> int:
    vid = args.version
    dus, rus = dol_units(cfg), [u for u in cfg["unit"] if is_rel(u)]
    worst = 0
    if dus or not rus:
        worst = split_dol(cfg, vid, dus)
    if rus:
        worst = max(worst, split_rel(cfg, vid, rus))
    return worst


# --- compile -------------------------------------------------------------------------------------------------------

def compile_unit(cfg: dict, unit: dict, vid: str, compiler: str | None, extra: list[str],
                 source: str | None = None) -> Path:
    ver = version(cfg, vid)
    comp = tool_path(cfg, "compilers", "GC_MWCC_COMPILERS") / (compiler or unit["compiler"]) / "mwcceppc.exe"
    if not comp.is_file():
        raise SystemExit(f"error: compiler not found: {comp}")
    flags = []
    for group in unit["flags"]:
        for f in cfg["flags"][group]:
            flags += shlex.split(f)
    src = ROOT / unit["source"]
    if source:  # another copy of the source (counter-tests): the unit's own folder stays on the include path
        flags += ["-i", str(src.parent)]
        src = Path(source).resolve()
    flags += ["-i", str(src.parent)]
    for inc in unit.get("includes", []):
        flags += ["-i", str(ROOT / inc)]
    flags += [f"-DVERSION={ver['version_number']}"] + extra
    obj = out_dir(cfg, vid) / "obj" / obj_name(unit)
    obj.parent.mkdir(parents=True, exist_ok=True)
    # Run from the source folder with its bare name: __FILE__ is then the unit's file name, as in the original.
    r = subprocess.run([str(comp), *flags, "-c", src.name, "-o", str(obj)], capture_output=True, text=True,
                       cwd=src.parent)
    if r.returncode != 0:
        sys.stderr.write(r.stdout + r.stderr)
        raise SystemExit(f"error: {comp.parent.name} failed on {src.name}")
    return obj


def compiled_object(cfg: dict, unit: dict, vid: str, compiler: str | None = None, extra: list[str] | None = None,
                    source: str | None = None) -> Elf:
    """Our unit compiled and read. An object with no .text section (a source with no function) has no code to compare,
    place or read: a tool error (exit 2), never a KeyError further on (issues #82 for diff, #83 for unit, --derive of
    tools/decomp_skeleton.py, globals-rows and stripped)."""
    path = compile_unit(cfg, unit, vid, compiler, extra or [], source)
    obj = Elf(path.read_bytes())
    if not obj.has_section(".text"):
        raise SystemExit(f"error: {Path(source or unit['source']).name} compiled to an object with no .text section "
                         f"({path}): no function to compare or place")
    return obj


def cmd_compile(cfg: dict, args) -> int:
    for u in units(cfg, args.unit):
        obj = compile_unit(cfg, u, args.version, args.compiler, args.extra_flag or [], args.source)
        print(f"{u['name']}: {obj}")
    return 0


# --- diff ----------------------------------------------------------------------------------------------------------

def disasm(code: bytes, base: int) -> list[str]:
    try:
        import capstone
    except ImportError:
        return [f"{struct.unpack_from('>I', code, i)[0]:08X}" for i in range(0, len(code) - 3, 4)]
    md = capstone.Cs(capstone.CS_ARCH_PPC, capstone.CS_MODE_32 | capstone.CS_MODE_BIG_ENDIAN)
    out = []
    for i in range(0, len(code) - 3, 4):
        ins = list(md.disasm(code[i:i + 4], base + i))
        out.append(f"{ins[0].mnemonic} {ins[0].op_str}" if ins else f".long 0x{code[i:i + 4].hex()}")
    return out


def read_dtk_symbols(path: Path) -> dict[str, int]:
    """name -> address from a dtk symbols.txt (`name = .section:0xADDRESS; ...`)."""
    out = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        m = re.match(r"(\S+) = [^:\s]+:0x([0-9A-Fa-f]{8});", line)
        if m:
            out[m.group(1)] = int(m.group(2), 16)
    return out


def read_dtk_sizes(path: Path) -> dict[int, int]:
    """address -> size of the objects and functions of a dtk symbols.txt (`... // type:object size:0x48`)."""
    out = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        m = re.match(r"\S+ = [^:\s]+:0x([0-9A-Fa-f]{8});.*\bsize:0x([0-9A-Fa-f]+)", line)
        if m:
            out[int(m.group(1), 16)] = int(m.group(2), 16)
    return out


def read_map(path: Path) -> dict[str, int]:
    """name -> address from a symbol map (`ADDRESS SIZE NAME`, hexadecimal); a name given two addresses is dropped
    (unresolvable, so a difference, never a guess)."""
    out, twice = {}, set()
    for line in path.read_text(encoding="utf-8").splitlines():
        parts = line.split()
        if len(parts) >= 3 and not line.startswith("#"):
            a = int(parts[0], 16)
            if out.get(parts[2], a) != a:
                twice.add(parts[2])
            out[parts[2]] = a
    return {n: a for n, a in out.items() if n not in twice}


def dol_bytes(dol: bytes, addr: int, size: int) -> bytes | None:
    """Bytes at `addr` in a DOL (7 text and 11 data sections), None outside its sections."""
    offs = struct.unpack_from(">18I", dol, 0)
    addrs = struct.unpack_from(">18I", dol, 0x48)
    sizes = struct.unpack_from(">18I", dol, 0x90)
    for o, a, n in zip(offs, addrs, sizes):
        if n and a <= addr and addr + size <= a + n:
            return dol[o + addr - a:o + addr - a + size]
    return None


def our_resolver(cfg: dict, unit: dict, vid: str, ours: Elf, placed: dict | None = None):
    """Address in the version of a symbol of our object: a unit function (matching.toml), an external of the unit
    (its `externals` table), a name of the version's symbol map; a symbol defined in our object: inside a unit
    function, a function that is not the unit's (weak, kept from another unit in the original) by its `externals`
    entry, an own data object where `placed` found it in the DOL (place_own_data: None if it was not found), a
    section symbol at the place the unit's `sections` table gives. Anything else: None."""
    ver = version(cfg, vid)
    names = read_map(ROOT / ver["map"]) if ver.get("map") else {}
    loc = locations(cfg, unit, vid)
    funcs, externals, places = loc["functions"], loc["externals"], loc["sections"]
    text = ours.section_index(".text")
    spans = [(o0, on, funcs[n]) for n, (o0, on) in ours.functions().items() if n in funcs]

    def resolve(sym: dict) -> int | None:
        if sym["shndx"] == 0:
            n = sym["name"]
            return funcs.get(n, externals.get(n, names.get(n)))
        if sym["shndx"] == text:
            if sym["name"] not in funcs and sym["name"] in externals:
                return externals[sym["name"]]
            return next((a + sym["value"] - o0 for o0, on, a in spans if o0 <= sym["value"] < o0 + on), None)
        if placed is not None and (sym["shndx"], sym["value"]) in placed and sym["type"] == 1:
            return placed[(sym["shndx"], sym["value"])]
        if sym["shndx"] < len(ours.sections) and ours.sections[sym["shndx"]]["name"] in places:
            if placed is not None and sym["type"] == 1 and sym["size"] and ours.sections[sym["shndx"]]["type"] == 1:
                return None  # an own initialized data object that place_own_data did not find in the DOL
            return places[ours.sections[sym["shndx"]]["name"]] + sym["value"]
        return None
    return resolve


def extra_function_data(ours: Elf, unit: dict) -> set[tuple[int, int]]:
    """Exception table entries (extabindex, and the extab entries they point to) of the functions our object defines
    that are not the unit's (weak inline functions kept from another unit in the original): left out of the data."""
    funcs = set(unit["functions"])
    out = set()
    try:
        idx = ours.section_index("extabindex")
    except KeyError:
        return out
    rel = ours.relocs(idx)
    for sym in ours.symbols:
        if sym["shndx"] != idx or sym["type"] != 1 or not sym["size"]:
            continue
        target = rel.get(sym["value"])
        if target and target[1]["shndx"] == ours.section_index(".text") and target[1]["name"] not in funcs:
            out.add((idx, sym["value"]))
            entry = rel.get(sym["value"] + 8)
            if entry:
                out.add((entry[1]["shndx"], entry[1]["value"] + entry[2]))
    return out


def own_data_parts(ours: Elf, idx: int, sym: dict, resolve) -> tuple[bytes, dict] | None:
    """An own data object's raw bytes and relocations {offset in the object: (target address, addend)} (absolute
    32-bit only); None if one is not resolved or of another type. An object that runs past its section, or a relocation
    whose 4-byte word runs past the object's end, is not a case the comparison defines (slicing would silently drop the
    missing bytes, issue #84): refused (exit 2), never counted as equal."""
    v, n = sym["value"], sym["size"]
    where = f"own data object {sym['name']} (0x{n:X} bytes at {ours.sections[idx]['name']}+0x{v:X})"
    if v + n > ours.sections[idx]["size"]:
        raise SystemExit(f"error: {where} runs past its section of 0x{ours.sections[idx]['size']:X} bytes: not compared")
    relocs = {}
    for off, (t, target, add) in ours.relocs(idx).items():
        if v <= off < v + n:
            if off + 4 > v + n:
                raise SystemExit(f"error: {where} has a relocation at +0x{off - v:X} whose 4-byte word runs past its "
                                 f"end: not compared")
            a = resolve(target)
            if t != R_PPC_ADDR32 or a is None:
                return None
            relocs[off - v] = (a, add)
    return ours.section_bytes(idx)[v:v + n], relocs


def own_data_bytes(ours: Elf, idx: int, sym: dict, resolve) -> bytes | None:
    """An own data object's bytes with its relocations applied, as the DOL holds them; None if one is not resolved
    or targets a REL module (a REL unit's data are compared by Rel.data_at)."""
    parts = own_data_parts(ours, idx, sym, resolve)
    if parts is None or any(a >= REL_SPACE for a, _ in parts[1].values()):
        return None
    want = bytearray(parts[0])
    for off, (a, add) in parts[1].items():
        struct.pack_into(">I", want, off, (a + add) & 0xFFFFFFFF)
    return bytes(want)


def place_own_data(cfg: dict, unit: dict, vid: str, ours: Elf, dol: bytes) -> tuple[dict, dict]:
    """Where the DOL has each own data object of our object: ({(section, offset): address}, {(section, offset): (name,
    address or None, size, status)}). An object is at its place (section start + offset) or, when the original laid the
    section out in another order, found by content in that section (4-aligned, not over an object already placed;
    the largest first, so that a short one such as an empty string does not take another's place); its relocations
    must resolve first (to functions, externals or objects already placed), so the search runs until nothing more is
    placed."""
    loc = locations(cfg, unit, vid)
    places, ends = loc["sections"], loc["section_ends"]
    if is_rel(unit):  # `dol` is not read: the unit's data are in its module, their relocations in its table
        rel = rel_module(cfg, vid, unit["module"])
        for name in places:
            if rel.section(name) != rel.text:
                rel.check_data_relocs(rel.section(name))
        wanted, fits = own_data_parts, lambda a, n, want: rel.data_at(a, *want)  # noqa: E731
    else:
        wanted, fits = own_data_bytes, lambda a, n, want: dol_bytes(dol, a, n) == want  # noqa: E731
    skip = extra_function_data(ours, unit)
    objects = []
    for idx, sec in enumerate(ours.sections):
        if sec["type"] != 1 or sec["name"] not in places:
            continue
        for sym in ours.symbols:
            if sym["shndx"] == idx and sym["type"] == 1 and sym["size"] and (idx, sym["value"]) not in skip:
                objects.append((idx, sym))
    objects.sort(key=lambda o: -o[1]["size"])
    def run(placed: dict, used: dict, status: dict) -> list:
        """Places what can be placed without a choice; returns the objects found at several free places."""
        progress, ambiguous = True, []
        while progress:
            progress, ambiguous = False, []
            resolve = our_resolver(cfg, unit, vid, ours, placed)
            for idx, sym in objects:
                key = (idx, sym["value"])
                if key in placed:
                    continue
                want = wanted(ours, idx, sym, resolve)
                if want is None:
                    continue
                base, n = places[ours.sections[idx]["name"]], sym["size"]
                taken = used.setdefault(idx, [])
                free = lambda a: all(a + n <= u0 or u1 <= a for u0, u1 in taken)  # noqa: E731
                at = base + sym["value"]
                if fits(at, n, want) and free(at):
                    hits = [at]
                else:
                    window = ours.sections[idx]["size"] + 0x40
                    # The unit's own end of the section, when externs of the unit (game tables) lie between its objects.
                    end = ends.get(ours.sections[idx]["name"])
                    if end is not None:
                        window = max(window, end - base)
                    hits = [a for a in range(base, base + window - n + 1, 4) if free(a) and fits(a, n, want)]
                if len(hits) > 1:
                    ambiguous.append((key, hits))
                if len(hits) != 1:
                    continue
                where = hits[0]
                how = "matched" if where == at else f"moved: original +{where - base:X}, ours +{sym['value']:X}"
                placed[key] = where
                taken.append((where, where + n))
                status[key] = (sym["name"], where, n, how)
                progress = True
        return ambiguous

    def choose(placed: dict, used: dict, status: dict) -> None:
        """Objects of the same content (two equal base lists): each place is tried and the one after which the most
        objects are placed is kept (a type descriptor that points to the wrong list is then not found)."""
        ambiguous = run(placed, used, status)
        while ambiguous:
            (key, hits), best = ambiguous[0], None
            idx, n = key[0], next(sym["size"] for i, sym in objects if (i, sym["value"]) == key)
            base = places[ours.sections[idx]["name"]]
            for where in hits:
                trial = (dict(placed), {k: list(v) for k, v in used.items()}, dict(status))
                trial[0][key] = where
                trial[1].setdefault(idx, []).append((where, where + n))
                name = next(sym["name"] for i, sym in objects if (i, sym["value"]) == key)
                trial[2][key] = (name, where, n, "matched" if where == base + key[1] else
                                 f"moved: original +{where - base:X}, ours +{key[1]:X}")
                choose(*trial)
                if best is None or len(trial[0]) > len(best[0]):
                    best = trial
            placed.clear(), placed.update(best[0])
            used.clear(), used.update(best[1])
            status.clear(), status.update(best[2])
            ambiguous = [a for a in run(placed, used, status) if a[0] not in placed]

    placed, used, status = {}, {}, {}
    choose(placed, used, status)
    resolve = our_resolver(cfg, unit, vid, ours, placed)
    for idx, sym in objects:
        key = (idx, sym["value"])
        if key not in status:
            at = places[ours.sections[idx]["name"]] + sym["value"]
            got = wanted(ours, idx, sym, resolve)
            status[key] = (sym["name"], at, sym["size"],
                           "relocation unresolved" if got is None else "not found in the original's section")
    return placed, status


def ref_resolver(cfg: dict, vid: str, unit: dict, ref: Elf):
    """Address of a symbol of the reference object: in its .text (the unit's start), else dtk's symbols of the
    version (the copy dtk rewrote during split)."""
    if is_rel(unit):
        return rel_ref_resolver(cfg, vid, unit, ref)
    names = read_dtk_symbols(out_dir(cfg, vid) / "config" / "symbols.txt")
    text, start = ref.section_index(".text"), unit["text"][vid][0]

    def resolve(sym: dict) -> int | None:
        if sym["shndx"] == text:
            return start + sym["value"]
        return names.get(sym["name"]) if sym["shndx"] == 0 else None
    return resolve


def rel_ref_resolver(cfg: dict, vid: str, unit: dict, ref: Elf):
    """ref_resolver of a REL unit: in its .text, the unit's start in the module's code section; an undefined name,
    the module's symbols of dtk's split (section + offset), else the DOL's symbols of that split (an address)."""
    rel = rel_module(cfg, vid, unit["module"])
    conf = rel_paths(cfg, vid, unit["module"])[1]
    local = {}
    for line in (conf / "symbols.txt").read_text(encoding="utf-8").splitlines():
        m = re.match(r"(\S+) = ([^:\s]+):0x([0-9A-Fa-f]{8});", line)
        if m:
            local[m.group(1)] = rel.addr(rel.section(m.group(2)), int(m.group(3), 16))
    names = read_dtk_symbols(conf.parent / "symbols.txt")
    text, start = ref.section_index(".text"), rel.addr(rel.text, unit["text"][vid][0])

    def resolve(sym: dict) -> int | None:
        if sym["shndx"] == text:
            return start + sym["value"]
        return local.get(sym["name"], names.get(sym["name"])) if sym["shndx"] == 0 else None
    return resolve


def check_data(cfg: dict, unit: dict, vid: str, ours: Elf, status: dict) -> list[tuple]:
    """The unit's own initialized data objects (switch jump tables, strings, vtables, type descriptors, exception
    tables) against the DOL (place_own_data); a section the unit does not place is a difference."""
    places = {n for n in unit.get("sections", {})}
    rows = []
    for idx, sec in enumerate(ours.sections):
        if sec["type"] == 1 and sec["name"] not in (".text", ".comment") and sec["size"] and sec["name"] not in places:
            rows.append((f"{sec['name']} (whole section)", 0, sec["size"], "not placed"))
    rows += [status[k] for k in sorted(status)]
    return rows


def cmd_diff(cfg: dict, args) -> int:
    vid = args.version
    col = list(cfg["versions"]).index(vid)
    rows, worst = [], 0
    report, data_rows = [], []
    nrel = unresolved = ndata = 0
    measured = []  # (symbol, version, address, status, compiler, flags) of each unit, as matching.tsv records them
    if getattr(args, "table", None):
        cfg["_table"] = Path(args.table).resolve()
    for u in units(cfg, args.unit):
        first = len(rows)
        ref_path = reference_path(cfg, u, vid)
        if not ref_path.is_file():
            raise SystemExit(f"error: no reference object {ref_path} (run split)")
        ours = compiled_object(cfg, u, vid, args.compiler, args.extra_flag, args.source)
        ref = Elf(ref_path.read_bytes())
        if not ref.has_section(".text"):
            raise SystemExit(f"error: the reference object {ref_path} has no .text section (run split again)")
        if is_rel(u):  # the reference object must agree with the REL file before anything is compared with it
            n, problems = check_rel(rel_module(cfg, vid, u["module"]), ref, ref_resolver(cfg, vid, u, ref),
                                    *u["text"][vid])
            if problems:
                raise SystemExit(f"error: {ref_path} disagrees with the REL file on {len(problems)} of {n} "
                                 f"relocations (split again): " + "; ".join(problems[:3]))
        rt, ot = ref.section_index(".text"), ours.section_index(".text")
        rcode, ocode = ref.section_bytes(rt), ours.section_bytes(ot)
        rrel, orel = ref.relocs(rt), ours.relocs(ot)
        rf, of = ref.functions(), ours.functions()
        placed, data_status = place_own_data(cfg, u, vid, ours, (ROOT / version(cfg, vid)["dol"]).read_bytes())
        rres, ores = ref_resolver(cfg, vid, u, ref), our_resolver(cfg, u, vid, ours, placed)
        if is_rel(u):  # relocations of the data objects found in the module, each equal to its table entry
            ndata += sum(1 for i, v in placed for off in ours.relocs(i) if v <= off < v + data_status[(i, v)][2])
        compiler = args.compiler or u["compiler"]
        flags = "+".join(u["flags"]) + "".join(f" {x}" for x in (args.extra_flag or []))
        for fname in sorted(u["functions"], key=lambda n: u["functions"][n][col]):
            addr = u["functions"][fname][col]
            if fname not in rf:
                raise SystemExit(f"error: {fname} not in the reference object {ref_path}")
            r0, rn = rf[fname]
            rb = rcode[r0:r0 + rn]
            if fname not in of:
                rows.append((fname, addr, rn, 0, "missing"))
                worst = 1
                continue
            o0, on = of[fname]
            ob = ocode[o0:o0 + on]
            rr, orr = word_relocs(rrel, r0, rn, rres), word_relocs(orel, o0, on, ores)
            eq, n, bad = compare(rb, rr, ob, orr)
            nrel += len(rr) + len(orr)
            unresolved += sum(1 for r in (*rr.values(), *orr.values()) if r[1] is None)
            pct = 100.0 * eq / n if n else 0.0
            status = "matched" if not bad and rn == on else f"{pct:.1f}%"
            if status != "matched":
                worst = 1
            rows.append((fname, addr, rn, on, status))
            if args.show in (fname, "all") and (bad or args.show == fname):
                ra, oa = disasm(rb, addr), disasm(ob, addr)
                report.append(f"--- {fname} (ref 0x{rn:X}, ours 0x{on:X})")
                note = lambda r: (f"  [{r[3]}+0x{r[2]:X}={show_addr(r[1])}]"  # noqa: E731
                                  if r else "")
                for i in range(max(len(ra), len(oa))):
                    off = i * 4
                    mark = "*" if off in bad else " "
                    a = ra[i] if i < len(ra) else ""
                    b = oa[i] if i < len(oa) else ""
                    report.append(f"{mark} {off:04X}  {a:<32}{note(rr.get(off)):<36} | {b:<32}{note(orr.get(off))}")
        data_rows += check_data(cfg, u, vid, ours, data_status)
        measured += [(n, vid, tsv_address(a, u.get("module")), st, compiler, flags) for n, a, _, _, st in rows[first:]]
        if args.record:
            record(cfg, vid, compiler, flags, rows[first:], u.get("module"))
    width = max(len(r[0]) for r in rows)
    lines = [f"{'function':<{width}}  address   ref   ours  result"]
    lines += [f"{n:<{width}}  {a:08X}  {rs:>4X}  {os_:>4X}  {s}" for n, a, rs, os_, s in rows]
    matched = sum(1 for r in rows if r[4] == "matched")
    lines.append(f"{vid}: {matched}/{len(rows)} functions matched; {nrel} relocations compared by target "
                 f"address and addend (both objects), {unresolved} unresolved")
    lines += [f"data {n:<{width - 5}}  {show_addr(a)}  {sz:>4X}        {s}" for n, a, sz, s in data_rows]
    dmatched = sum(1 for r in data_rows if r[3] == "matched")
    dmoved = sum(1 for r in data_rows if r[3].startswith("moved"))
    lines.append(f"{vid}: {dmatched}/{len(data_rows)} own data objects matched at their place, {dmoved} matched by "
                 f"content at another place (layout differs)")
    if any(is_rel(u) for u in units(cfg, args.unit)):
        lines.append(f"{vid}: {ndata} relocations of own data compared with the REL's relocation table")
    if dmatched != len(data_rows):
        worst = 1
    text = "\n".join(lines + report) + "\n"
    rep = out_dir(cfg, vid) / "diff.txt"
    rep.write_text(text, encoding="utf-8")
    print(text if args.show else "\n".join(lines))
    if getattr(args, "check_recorded", False):
        return check_recorded(cfg, vid, measured, whole=not args.unit)
    return worst


def table_path(cfg: dict) -> Path:
    """decomp/matching.tsv of the game, or the copy given by diff --table (tests)."""
    return cfg.get("_table") or ROOT / "games" / cfg["_game"] / "decomp" / "matching.tsv"


def tsv_address(addr: int, module: str | None) -> str:
    """The address column of a matching.tsv row: a DOL address, or "<module>:<offset>" for a REL unit's function."""
    return f"{module}:{addr:08X}" if module else f"{addr:08X}"


def row_key(symbol: str, address: str) -> tuple[str, str]:
    """A row is the function (symbol, module): "" for the DOL, the module of a "<module>:<offset>" address."""
    return symbol, address.split(":", 1)[0] if ":" in address else ""


def check_recorded(cfg: dict, vid: str, measured: list, whole: bool) -> int:
    """Compares the rows of decomp/matching.tsv of this version with a new measure (address, status, compiler, flag
    groups): 0 when every measured function is recorded as measured, 1 otherwise (a STALE line each). With every unit
    measured (whole), a recorded row of this version that no unit has any more is stale too. Rows are keyed by
    (symbol, module) (row_key), so the same name in the DOL and in modules gives distinct rows."""
    path = table_path(cfg)
    recorded = {}
    if path.is_file():
        for line in path.read_text(encoding="utf-8").splitlines():
            if line and not line.startswith("#") and not line.startswith("symbol\t"):
                cols = line.split("\t")
                if len(cols) >= 6 and cols[1] == vid:
                    recorded[row_key(cols[0], cols[2])] = tuple(cols[:6])
    stale = []
    keys = set()
    for row in measured:
        key = row_key(row[0], row[2])
        keys.add(key)
        got = recorded.get(key)
        if got != row:
            stale.append(f"STALE {vid} {row[0]}: recorded {' '.join(got[2:]) if got else '(no row)'}"
                         f" -> measured {' '.join(row[2:])}")
    if whole:
        stale += [f"STALE {vid} {k[0]}: recorded {' '.join(r[2:])} -> no unit has this function"
                  for k, r in sorted(recorded.items()) if k not in keys]
    for line in stale:
        print(line)
    print(f"{vid}: matching.tsv {len(measured) - sum(1 for l in stale if 'no unit has' not in l)}/{len(measured)} "
          f"rows as measured" + (f", {len(stale)} stale" if stale else ""))
    return 1 if stale else 0


def record(cfg: dict, vid: str, compiler: str, flags: str, rows: list, module: str | None = None) -> None:
    """Writes this version's rows of one unit's functions (`rows`, measured with this unit's compiler and flag groups;
    `module`: the REL module of the unit, None for the DOL) into decomp/matching.tsv, in place: a recorded row (same
    version, same row_key) is rewritten where it stands, a function with no row yet is added at the end, every other
    line (header, other versions, other units, other modules) is kept byte for byte. A record whose measure did not
    change leaves the file identical. LF line ends."""
    path = table_path(cfg)
    header = ["# Byte-matching status of decompiled functions with the original compiler (tools/mwcc_match.py diff",
              "# --record), local check only: never a merge condition (the oracle is). Read by tools/decomp_progress.py.",
              "# Columns: symbol, version, address, status (matched or the % of equal words), compiler, flag groups.",
              "symbol\tversion\taddress\tstatus\tcompiler\tflags"]
    new = {}
    for n, a, _, _, s in rows:
        addr = tsv_address(a, module)
        new[row_key(n, addr)] = f"{n}\t{vid}\t{addr}\t{s}\t{compiler}\t{flags}"
    lines = path.read_text(encoding="utf-8").splitlines() if path.is_file() else list(header)
    done = set()
    for i, line in enumerate(lines):
        if line and not line.startswith("#") and not line.startswith("symbol\t"):
            cols = line.split("\t")
            key = row_key(cols[0], cols[2]) if len(cols) > 2 else None
            if len(cols) > 2 and cols[1] == vid and key in new and key not in done:
                lines[i] = new[key]
                done.add(key)
    lines += [line for key, line in new.items() if key not in done]
    path.write_bytes(("\n".join(lines) + "\n").encode("utf-8"))
    shown = path.relative_to(ROOT) if path.is_relative_to(ROOT) else path
    print(f"recorded {len(new)} rows of {vid} in {shown} ({len(new) - len(done)} new)")


# --- reconstructed stripped functions -------------------------------------------------------------------------------
# Human decision of 2026-12-16: a function the original linker removed, whose strings are still in the unit's data,
# may be rebuilt for the original compiler only, its body limited to what its strings impose, so that the unit's data
# are laid out as the original's. Two marks check each other: a comment holding STRIPPED_KEYWORD right above the
# definition, inside a block only the original compiler sees, and the unit's `stripped = ["Name", ...]` list.

STRIPPED_KEYWORD = "RECONSTRUCTED_STRIPPED"
# Macros whose value depends on the compiler: name -> ((defined, true) under the original compiler, same under clang).
# GC_ORIGINAL_COMPILER is the two-mode prelude's switch (runtime/core/decomp/gcsrc.h: 1 under __MWERKS__, else 0).
COMPILER_MACROS = {"__MWERKS__": ((True, True), (False, False)), "__clang__": ((False, False), (True, True)),
                   "GC_ORIGINAL_COMPILER": ((True, True), (True, False))}


def pp_value(cond: str, which: int) -> bool | None:
    """Truth of a preprocessor condition under one compiler (0 the original, 1 clang), three-valued: defined(X),
    defined X, X, integers, !, &&, || and parentheses over the macros of COMPILER_MACROS. Any other macro is unknown
    (None), and so is a comparison (VERSION == 0); a condition with any other operator is unknown as a whole."""
    toks = re.findall(r"&&|\|\||[=!<>]=|[A-Za-z_]\w*|\d+|\S", cond.split("//")[0].split("/*")[0])
    pos = 0

    def take() -> str:
        nonlocal pos
        if pos >= len(toks):
            raise ValueError(cond)
        pos += 1
        return toks[pos - 1]

    def atom() -> bool | None:
        v = operand()
        if pos < len(toks) and toks[pos] in ("==", "!=", "<=", ">=", "<", ">"):
            take()
            operand()
            return None  # a comparison of values: unknown
        return v

    def operand() -> bool | None:
        t = take()
        if t == "!":
            v = atom()
            return None if v is None else not v
        if t == "(":
            v = disj()
            if take() != ")":
                raise ValueError(cond)
            return v
        if t == "defined":
            paren = pos < len(toks) and toks[pos] == "("
            if paren:
                take()
            name = take()
            if paren and take() != ")":
                raise ValueError(cond)
            return COMPILER_MACROS[name][which][0] if name in COMPILER_MACROS else None
        if t.isdigit():
            return int(t) != 0
        if re.fullmatch(r"[A-Za-z_]\w*", t):
            return COMPILER_MACROS[t][which][1] if t in COMPILER_MACROS else None
        raise ValueError(cond)

    def both(op: str, sub) -> bool | None:
        v = sub()
        while pos < len(toks) and toks[pos] == op:
            take()
            w = sub()
            if op == "&&":
                v = False if v is False or w is False else (True if v and w else None)
            else:
                v = True if v is True or w is True else (False if v is False and w is False else None)
        return v

    def conj() -> bool | None:
        return both("&&", atom)

    def disj() -> bool | None:
        return both("||", conj)

    try:
        v = disj()
        return v if pos == len(toks) else None
    except ValueError:
        return None


def pp_guard(stack: list[dict]) -> str:
    """Who compiles a line under this #if stack: "original" (the original compiler only), "clang" (clang may),
    "dead" (neither). A branch is off for a compiler when its condition is false there, or an earlier branch of its
    chain is true there."""
    off = [any(f["own"][c] is False or any(e[c] is True for e in f["earlier"]) for f in stack) for c in (0, 1)]
    return "dead" if off[0] and off[1] else ("original" if off[1] else "clang")


def stripped_scan(text: str) -> tuple[list[dict], list[dict]]:
    """File-level function definitions and keyword comments of a C/C++ source, with an #if/#ifdef/#ifndef/#elif/
    #else/#endif stack: ([{name, line, guard, marker}], [{line, error}]). A keyword comment belongs to the next
    file-level declaration; it must be a function definition (otherwise, or inside a body, it is an orphan). Comments,
    strings and character literals are skipped; extern "C" and namespace blocks are transparent."""
    defs, orphans, stack = [], [], []
    i, n, line, depth = 0, len(text), 1, 0
    transparent: list[int] = []  # depths of the extern "C" / namespace blocks
    stmt, stmt_line, pending, line_start = [], 0, None, True

    def keyword(at: int) -> None:
        nonlocal pending
        if depth > len(transparent):
            orphans.append({"line": at, "error": "inside a function body"})
            return
        if pending:
            orphans.append({"line": pending["line"], "error": "followed by another keyword comment, not a definition"})
        pending = {"line": at, "guard": pp_guard(stack)}

    while i < n:
        c = text[i]
        if c == "\n":
            line, line_start, i = line + 1, True, i + 1
            continue
        if line_start and c == "#":
            j = i
            while True:  # the directive, with its backslash continuations
                k = text.find("\n", j)
                k = n if k < 0 else k
                if text[j:k].rstrip().endswith("\\"):
                    j = k + 1
                    continue
                break
            opened = text.rfind("/*", i, k)
            if opened >= 0 and text.find("*/", opened, k) < 0:  # a comment that goes on after the directive's line
                k = text.find("*/", opened)
                k = n if k < 0 else k + 2
            directive = text[i + 1:k].replace("\\\n", " ").strip()
            m = re.match(r"(\w+)\s*(.*)", directive, re.S)
            word, rest = (m.group(1), m.group(2).strip()) if m else ("", "")
            values = lambda cond: tuple(pp_value(cond, w) for w in (0, 1))  # noqa: E731
            if word in ("if", "ifdef", "ifndef"):
                cond = rest if word == "if" else (f"defined({rest.split()[0]})" if rest else "")
                stack.append({"own": values(cond if word != "ifndef" else f"!{cond}"), "earlier": []})
            elif word in ("elif", "else") and stack:
                stack[-1]["earlier"].append(stack[-1]["own"])
                stack[-1]["own"] = values(rest) if word == "elif" else (True, True)
            elif word == "endif" and stack:
                stack.pop()
            line += text.count("\n", i, k)
            i = k
            continue
        if not c.isspace():
            line_start = False
        if text.startswith("/*", i):
            k = text.find("*/", i + 2)
            k = n if k < 0 else k + 2
            if STRIPPED_KEYWORD in text[i:k]:
                keyword(line)
            line += text.count("\n", i, k)
            i = k
            continue
        if text.startswith("//", i):
            k = text.find("\n", i)
            k = n if k < 0 else k
            if STRIPPED_KEYWORD in text[i:k]:
                keyword(line)
            i = k
            continue
        if c in "\"'":
            k = i + 1
            while k < n and text[k] != c and text[k] != "\n":
                k += 2 if text[k] == "\\" else 1
            i = k + 1
            if depth == len(transparent):
                stmt.append(" ")
            continue
        file_level = depth == len(transparent)
        if c == "{":
            if file_level:
                s = "".join(stmt).strip()
                name = None
                if s.endswith(")") and "=" not in s:
                    level, k = 0, len(s) - 1
                    while k >= 0:  # the parameter list: the parenthesis that closes at the end
                        level += {")": 1, "(": -1}.get(s[k], 0)
                        if level == 0:
                            break
                        k -= 1
                    m = re.search(r"([A-Za-z_~][\w:~]*)\s*$", s[:max(k, 0)])
                    name = m.group(1) if m and k > 0 else None
                if re.match(r'(extern\s*"C(\+\+)?"|namespace\b)', s):
                    transparent.append(depth + 1)
                elif name:
                    defs.append({"name": name, "line": stmt_line, "guard": pp_guard(stack), "marker": pending})
                    pending = None
                elif pending:
                    orphans.append({"line": pending["line"], "error": "not followed by a function definition"})
                    pending = None
                stmt = []
            depth += 1
        elif c == "}":
            if transparent and transparent[-1] == depth:
                transparent.pop()
            depth = max(depth - 1, 0)
            stmt = []
        elif file_level:
            if c == ";":
                if pending and "".join(stmt).strip():
                    orphans.append({"line": pending["line"], "error": "not followed by a function definition"})
                    pending = None
                stmt = []
            else:
                if not stmt and not c.isspace():
                    stmt_line = line
                if stmt or not c.isspace():
                    stmt.append(c)
        i += 1
    if pending:
        orphans.append({"line": pending["line"], "error": "not followed by a function definition"})
    return defs, orphans


def stripped_source_problems(text: str, names: list[str]) -> list[str]:
    """Check 1: every name of `stripped` is defined in a block only the original compiler sees, right below a keyword
    comment; every keyword comment of the source is right above the definition of a name of `stripped`."""
    defs, orphans = stripped_scan(text)
    out = [f"line {o['line']}: {STRIPPED_KEYWORD} comment {o['error']}" for o in orphans]
    for d in defs:
        m = d["marker"]
        if m and d["name"] not in names:
            out.append(f"line {m['line']}: {STRIPPED_KEYWORD} comment above {d['name']}, which is not in the unit's "
                       f"stripped list")
        if m and m["guard"] != "original":
            out.append(f"line {m['line']}: {STRIPPED_KEYWORD} comment outside a block only the original compiler "
                       f"sees (#ifdef __MWERKS__ or #if GC_ORIGINAL_COMPILER)")
    for name in names:
        found = [d for d in defs if d["name"] == name]
        if not found:
            out.append(f"{name}: not defined in the source")
        for d in found:
            if d["guard"] != "original":
                out.append(f"{name} (line {d['line']}): defined outside a block only the original compiler sees ("
                           + ("no compiler sees it)" if d["guard"] == "dead" else "clang would compile it)"))
            if d["marker"] is None:
                out.append(f"{name} (line {d['line']}): not preceded by a {STRIPPED_KEYWORD} comment")
    return out


def table_function_names(game: str) -> set[str]:
    """Names of the game's decompiled functions table (games/<game>/game.toml, [decomp] functions)."""
    gpath = ROOT / "games" / game / "game.toml"
    rel = tomllib.loads(gpath.read_text(encoding="utf-8")).get("decomp", {}).get("functions") if gpath.is_file() else None
    path = ROOT / "games" / game / (rel or "decomp/functions.tsv")
    if not path.is_file():
        return set()
    return {l.split("\t")[0] for l in path.read_text(encoding="utf-8").splitlines() if l and not l.startswith("#")}


def stripped_absence_problems(cfg: dict, unit: dict, vid: str, names: list[str], ref: Elf, table: set[str]) -> list[str]:
    """Check 2: a removed function exists nowhere in the original: not a function of the reference object, not a
    name of the version's symbol map (every line, even a name given two addresses), not a function of the unit, not a
    row of the functions table.
    shortcut: names are compared as written in the source; a C++ unit's original names are mangled
    (Name__5ClassFv), so a C++ reconstruction needs its mangled name in `stripped`, or this check extended, first."""
    ver = version(cfg, vid)
    mp = set()
    if ver.get("map"):
        mp = {p[2] for p in (l.split() for l in (ROOT / ver["map"]).read_text(encoding="utf-8").splitlines()
                             if not l.startswith("#")) if len(p) >= 3}
    ref_funcs = set(ref.functions())
    out = []
    for name in names:
        where = [w for w, there in (("a function of the reference object", name in ref_funcs),
                                    (f"in the symbol map {ver.get('map')}", name in mp),
                                    ("a function of the unit (matching.toml)", name in unit["functions"]),
                                    ("a row of the functions table", name in table)) if there]
        if where:
            out.append(f"{name}: exists in the original ({'; '.join(where)}), so it was not removed by the linker")
    return out


def cmd_stripped(cfg: dict, args) -> int:
    """The reconstructed stripped functions of every unit that declares them, in every version (or --version):
    check 1 (source marks, stripped_source_problems), check 2 (absent from the original, stripped_absence_problems)
    and check 3 (decision point 4: the unit's own data all at their place, check_data rows all `matched`, which proves
    the rebuilt strings are the original's, where the original has them). One REFUSED line per failure, exit 1."""
    if args.source and not args.unit:
        raise SystemExit("error: --source needs --unit")
    vids = [args.version] if args.version else list(cfg["versions"])
    for v in vids:
        version(cfg, v)
    todo = [u for u in units(cfg, args.unit) if "stripped" in u]
    if not todo:
        print("stripped: no unit declares stripped functions (nothing to check)")
        return 0
    table = table_function_names(cfg["_game"])
    refused = total = 0
    for u in todo:
        refuse_rel(u, "stripped")
        names = u["stripped"]
        if not isinstance(names, list) or not all(isinstance(x, str) and x for x in names) or not names:
            print(f"REFUSED {u['name']}: stripped must be a non-empty list of function names")
            refused += 1
            continue
        total += len(names)
        src = Path(args.source).resolve() if args.source else ROOT / u["source"]
        source_problems = stripped_source_problems(src.read_text(encoding="utf-8", errors="replace"), names)
        for p in source_problems:
            print(f"REFUSED {u['name']}: {p}")
        refused += len(source_problems)
        for vid in vids:
            ref_path = out_dir(cfg, vid) / "split" / "obj" / obj_name(u)
            if not ref_path.is_file():
                raise SystemExit(f"error: no reference object {ref_path} (run split)")
            probs = stripped_absence_problems(cfg, u, vid, names, Elf(ref_path.read_bytes()), table)
            ours = compiled_object(cfg, u, vid, source=args.source)
            _, status = place_own_data(cfg, u, vid, ours, (ROOT / version(cfg, vid)["dol"]).read_bytes())
            rows = check_data(cfg, u, vid, ours, status)
            if not rows:
                probs.append("no own data object: nothing ties the reconstruction to the original's strings")
            probs += [f"data {n} at {a:08X} ({sz:X} bytes): {s}" for n, a, sz, s in rows if s != "matched"]
            for p in probs:
                print(f"REFUSED {u['name']} {vid}: {p}")
            refused += len(probs)
            if not probs and not source_problems:
                print(f"PASS {u['name']} {vid}: {len(names)} reconstructed stripped ({', '.join(names)}); "
                      f"{len(rows)}/{len(rows)} own data objects matched at their place")
    print(f"stripped: {len(todo)} unit(s), {total} reconstructed stripped function(s), versions {', '.join(vids)}: "
          + (f"{refused} refusal(s)" if refused else "passed"))
    return 1 if refused else 0


# --- lot mechanics: unit entry, pragma probes, paired relocations ---------------------------------------------------
# Deterministic answers to the mechanical parts of a decompilation batch, written from the compiled object, the
# reference objects dtk splits out of the user's DOL, the reference version's function list and the transposition
# report (games/<game>/symbols/<ref>-to-<ID>.tsv). A value that cannot be derived is reported as TODO, never guessed.

GEN_OUT = "build/matching-gen"  # output folder of the generator (ignored by Git), apart from the diff's own folder


def game_tables(game: str):
    """(game.toml, reference version, {version: transposition rows}) through the repository's generic readers."""
    sys.path.insert(0, str(ROOT / "tools"))
    import decomp_common as dc  # noqa: E402
    import toolchain as tc  # noqa: E402
    gcfg = tc.load_game(game)
    ref = gcfg.get("decomp", {}).get("reference") or gcfg.get("symbols", {}).get("reference")
    trans = {v["game_id"]: dc.read_transposition(dc.transposition_path(gcfg, ROOT, v["game_id"]))
             for v in gcfg.get("versions", []) if v["game_id"] != ref}
    return gcfg, ref, trans


def ordered_functions(elf: Elf) -> list[tuple[str, int, int]]:
    """(name, offset, size) of the object's .text functions in address order."""
    return sorted(((n, o, s) for n, (o, s) in elf.functions().items()), key=lambda f: f[1])


def masked_equal(code: bytes, relocs: dict, start: int, size: int, ref: bytes | None) -> bool:
    """Our function body equals `ref` outside the fields our relocations fill in."""
    if ref is None or len(ref) != size:
        return False
    fields = {(off - start) & ~3: t for off, (t, _, _) in relocs.items() if start <= off < start + size}
    for off in range(0, size - size % 4, 4):
        a, = struct.unpack_from(">I", code, start + off)
        b, = struct.unpack_from(">I", ref, off)
        mask = ~reloc_mask(fields[off]) & 0xFFFFFFFF if off in fields else 0xFFFFFFFF
        if (a ^ b) & mask:
            return False
    return True


SIMILAR = 0.6        # least shape similarity of a non-matching function to its original [hypothesis: lots 5 and 6]
SIZE_SPAN = (0.75, 1.34)  # a candidate original is at most a third longer or a quarter shorter


def shape(code: bytes) -> list[int]:
    """Instruction shapes of a body (primary opcode, and the extended opcode where there is one): registers,
    displacements and relocated fields left out, so that two compilations of the same function compare."""
    out = []
    for i in range(0, len(code) - 3, 4):
        w = int.from_bytes(code[i:i + 4], "big")
        op = w >> 26
        out.append((op << 11) | ((w >> 1) & 0x3FF) if op in (4, 19, 31, 59, 63) else op << 11)
    return out


def locate_unit(ours: Elf, ref_funcs: list[tuple[int, int]], dol: bytes) -> tuple[dict, list[str], list[str]]:
    """Places our object's functions on the reference version's function list (address, size). A function whose body
    is found once, relocations masked, is an anchor; the anchors give the unit's window. Every other function takes
    the original of the window most similar in shape (difflib ratio >= SIMILAR, sizes within SIZE_SPAN), one original
    per function; a tie is settled by the order of the placed neighbours, else it is a TODO. A function with no such
    original is left out (inlined or stripped in the original: the diff ignores it). An original inside the unit's
    bounds that no function took is a TODO (a human choice: one of ours is shaped otherwise). Returns
    ({name: index in ref_funcs}, notes, todos)."""
    import difflib
    text = ours.section_index(".text")
    code, rel = ours.section_bytes(text), ours.relocs(text)
    funcs = ordered_functions(ours)
    n = len(funcs)
    by_size: dict[int, list[int]] = {}
    for j, (a, s) in enumerate(ref_funcs):
        by_size.setdefault(s, []).append(j)
    exact = {k: [j for j in by_size.get(s, []) if masked_equal(code, rel, o, s, dol_bytes(dol, ref_funcs[j][0], s))]
             for k, (_, o, s) in enumerate(funcs)}
    anchors = sorted(js[0] for js in exact.values() if len(js) == 1)
    if anchors:  # the largest run of anchors no further apart than the unit's own function count
        runs, cur = [], [anchors[0]]
        for j in anchors[1:]:
            if j - cur[-1] <= n + 2:
                cur.append(j)
            else:
                runs.append(cur)
                cur = [j]
        runs.append(cur)
        run = max(runs, key=len)
        window = range(max(0, run[0] - n - 2), min(len(ref_funcs), run[-1] + n + 3))
    else:
        window = range(len(ref_funcs))
    scores: dict[int, list[tuple[float, int]]] = {}
    for k, (_, o, s) in enumerate(funcs):
        mine = shape(code[o:o + s])
        cands = []
        for j in window:
            rs = ref_funcs[j][1]
            if j in exact[k]:
                cands.append((1.0, j))
            elif SIZE_SPAN[0] * s <= rs <= SIZE_SPAN[1] * s:
                ratio = difflib.SequenceMatcher(None, mine, shape(dol_bytes(dol, ref_funcs[j][0], rs) or b""),
                                                autojunk=False).ratio()
                if ratio >= SIMILAR:
                    cands.append((ratio, j))
        scores[k] = sorted(cands, reverse=True)
    placed: dict[int, int] = {}
    taken: set[int] = set()
    pending = set(range(n))
    for k, js in exact.items():  # a body found once, relocations masked, is decisive
        inside = [j for j in js if j in window]
        if len(inside) == 1 and inside[0] not in taken:
            placed[k] = inside[0]
            taken.add(inside[0])
            pending.discard(k)
    progress = True
    while progress:
        progress = False
        for k in sorted(pending, key=lambda k: -(scores[k][0][0] if scores[k] else 0)):
            free = [(sc, j) for sc, j in scores[k] if j not in taken]
            if not free:
                continue
            # Order of the placed neighbours, when known, bounds the candidates.
            lo = max((placed[i] for i in placed if i < k), default=-1)
            hi = min((placed[i] for i in placed if i > k), default=len(ref_funcs))
            if len(free) > 1 and free[1][0] > free[0][0] - 0.02:
                free = [c for c in free if lo < c[1] < hi]
                if len(free) > 1 and free[1][0] > free[0][0] - 0.02:
                    continue
            if free:
                placed[k] = free[0][1]
                taken.add(free[0][1])
                pending.discard(k)
                progress = True
                break
    # Ties left: in a gap between placed neighbours with as many free originals as pending functions, by order.
    for k in sorted(pending):
        if k not in pending:
            continue
        lo_k = max((i for i in placed if i < k), default=None)
        hi_k = min((i for i in placed if i > k), default=None)
        if lo_k is None or hi_k is None:
            continue
        mine = [i for i in range(lo_k + 1, hi_k) if i in pending]
        free = [j for j in range(placed[lo_k] + 1, placed[hi_k]) if j not in taken]
        if len(mine) == len(free) and all(any(jj == j for _, jj in scores[i]) for i, j in zip(mine, free)):
            for i, j in zip(mine, free):
                placed[i] = j
                taken.add(j)
                pending.discard(i)
    notes = [f"anchors (same body, relocations masked, found once): {len(anchors)} of {n}"]
    todos = []
    for k in sorted(pending):
        name = funcs[k][0]
        if any(j not in taken for _, j in scores[k]):
            todos.append(f"functions.{name}: several originals of the same shape: " + ", ".join(
                f"0x{ref_funcs[j][0]:08X} ({sc:.2f})" for sc, j in scores[k] if j not in taken))
        else:
            notes.append(f"{name}: no original of its shape in the window: left out (inlined or stripped there)")
    if not placed:
        return {}, notes, todos + ["functions and text: no function of the object was found in the original"]
    lo, hi = min(placed.values()), max(placed.values())
    holes = [j for j in range(lo, hi + 1) if j not in taken]
    for j in holes:
        todos.append(f"functions: the original at 0x{ref_funcs[j][0]:08X} (0x{ref_funcs[j][1]:X} bytes), inside the "
                     f"unit's bounds, matches none of our functions")
    for k, j in sorted(placed.items()):
        name, _, s = funcs[k]
        if j not in exact[k]:
            sc = next(sc for sc, jj in scores[k] if jj == j)
            notes.append(f"{name}: placed by shape ({sc:.2f}), size 0x{s:X} here, 0x{ref_funcs[j][1]:X} in the original")
    return {funcs[k][0]: j for k, j in placed.items()}, notes, todos


def pair_relocations(cfg: dict, unit: dict, vid: str, ours: Elf, ref: Elf) -> list[dict]:
    """Relocations of our unit functions paired with the reference object's, function by function. Trust 1: the
    function's body equals the original's (relocations masked, same relocation offsets and types): pairs by offset.
    Trust 2: otherwise, relocations of the same type at instructions that difflib aligns in the two bodies (shapes,
    `shape`). Each pair: function, offset, type, our symbol, our addend, trust, and `target` = the address the
    reference resolves to (None if it does not)."""
    import difflib
    rres = ref_resolver(cfg, vid, unit, ref)
    rt, ot = ref.section_index(".text"), ours.section_index(".text")
    rcode, ocode = ref.section_bytes(rt), ours.section_bytes(ot)
    rrel, orel = ref.relocs(rt), ours.relocs(ot)
    rf, of = ref.functions(), ours.functions()
    out = []
    for fname in unit["functions"]:
        if fname not in rf or fname not in of:
            continue
        (r0, rn), (o0, on) = rf[fname], of[fname]
        rr = {off - r0: v for off, v in rrel.items() if r0 <= off < r0 + rn}
        oo = {off - o0: v for off, v in orel.items() if o0 <= off < o0 + on}
        same = rn == on and {k: v[0] for k, v in rr.items()} == {k: v[0] for k, v in oo.items()} and \
            masked_equal(ocode, orel, o0, on, rcode[r0:r0 + rn])
        if same:
            pairs = [(off, rr[off], oo[off], 1) for off in sorted(oo)]
        else:
            sm = difflib.SequenceMatcher(None, shape(ocode[o0:o0 + on]), shape(rcode[r0:r0 + rn]), autojunk=False)
            word = {}
            for i, j, size in sm.get_matching_blocks():
                for d in range(size):
                    word[4 * (i + d)] = 4 * (j + d)
            pairs = []
            for off in sorted(oo):
                roff = word.get(off & ~3)
                r = rr.get(roff + (off & 3)) if roff is not None else None
                if r is not None and r[0] == oo[off][0] and not named_apart(r[1]["name"], oo[off][1]["name"]):
                    pairs.append((off, r, oo[off], 2))
        for off, (t, rsym, radd), (_, osym, oadd), trust in pairs:
            a = rres(rsym)
            out.append(dict(function=fname, offset=off, type=t, symbol=osym, addend=oadd, trust=trust,
                            target=None if a is None else (a + radd) & 0xFFFFFFFF))
    return out


AUTO_NAME = re.compile(r"^(fn|lbl|jumptable|gap|switch|func|data|bss|sdata|sbss|unplaced)_[0-9A-Fa-f_]+$|^@|^\\.|^$")


def named_apart(ref_name: str, our_name: str) -> bool:
    """Two real names (not dtk's or the compiler's automatic ones) that differ: a pair of trust 2 between them is
    refused (e.g. _restgpr_22 in the original against our _restgpr_23)."""
    return not AUTO_NAME.match(ref_name) and not AUTO_NAME.match(our_name) and ref_name != our_name


def implied(pairs: list[dict], key) -> dict:
    """{key(symbol): set of addresses the pairs imply for the symbol itself (target minus our addend)}, from the
    pairs of trust 1 when there are any for that key, else from those of trust 2."""
    out: dict = {}
    for p in pairs:
        k = key(p["symbol"])
        if k is not None and p["target"] is not None:
            out.setdefault(k, {}).setdefault(p["trust"], set()).add((p["target"] - p["addend"]) & 0xFFFFFFFF)
    return {k: v for k, v in out.items()}


def best_trust(by_trust: dict) -> set:
    """The addresses of the most trusted level (1 before 2)."""
    return by_trust[min(by_trust)]


def generate_unit(cfg: dict, base: dict, out: str, split: bool = True) -> tuple[dict, list[str], list[str]]:
    """The [[unit]] entry of `base` (name, source, includes, compiler, flags) with text, functions, externals and
    sections derived from the objects alone (the entry's own values are never read). Returns (entry, notes, todos)."""
    vids = list(cfg["versions"])
    gcfg, ref_vid, trans = game_tables(cfg["_game"])
    if ref_vid not in vids:
        raise SystemExit(f"error: reference version {ref_vid} not in matching.toml")
    other = next(iter(trans.values()), {})
    ref_funcs = sorted((t.ref, t.ref_size) for t in other.values())
    if not ref_funcs:
        raise SystemExit("error: no transposition report: the reference function list is unknown")
    gen_cfg = dict(cfg, toolchain=dict(cfg["toolchain"], out=out))
    unit = {k: base[k] for k in ("name", "source", "includes", "compiler", "flags") if k in base}
    unit.update(functions={}, text={})
    notes, todos = [], []
    dols = {v: (ROOT / version(cfg, v)["dol"]).read_bytes() for v in vids}
    ours_ref = compiled_object(gen_cfg, unit, ref_vid)
    placed, n, t = locate_unit(ours_ref, ref_funcs, dols[ref_vid])
    notes += n
    todos += t
    if not placed:
        return unit, notes, todos
    first, last = min(placed.values()), max(placed.values())
    end_ref = ref_funcs[last][0] + ref_funcs[last][1]
    for name, j in sorted(placed.items(), key=lambda x: x[1]):
        a = ref_funcs[j][0]
        row = []
        for v in vids:
            if v == ref_vid:
                row.append(a)
                continue
            tr = trans[v].get(a)
            if tr is None or not tr.target:
                todos.append(f"functions.{name}: no {v} address in the transposition report")
                row = None
                break
            row.append(tr.target)
        if row:
            unit["functions"][name] = row
    for v in vids:
        start = ref_funcs[first][0]
        if v != ref_vid:
            ts, te = trans[v].get(start), trans[v].get(end_ref)
            if not (ts and ts.target and te and te.target):
                todos.append(f"text.{v}: the unit's bounds have no {v} counterpart in the transposition report")
                continue
            unit["text"][v] = [ts.target, te.target]
        else:
            unit["text"][v] = [start, end_ref]
    if any(not ln.startswith("functions: the original at") for ln in todos) or len(unit["text"]) != len(vids):
        todos.append("externals and sections: not derived (the functions or the bounds are incomplete)")
        return unit, notes, todos
    # An original inside the bounds that none of ours took (a TODO above) is still split as its own function, so
    # that its neighbours keep their bounds; it is never written into the entry.
    split_unit = dict(unit, functions=dict(unit["functions"]))
    for j in range(first, last + 1):
        if j not in placed.values():
            a = ref_funcs[j][0]
            row = [a if v == ref_vid else (trans[v].get(a).target if trans[v].get(a) else 0) for v in vids]
            if not all(row):
                todos.append("externals and sections: not derived (an original inside the bounds has no counterpart)")
                return unit, notes, todos
            split_unit["functions"][f"unplaced_{a:08X}"] = row
    # Externals and sections, from the relocations paired with the reference objects of each version.
    def derive(unit: dict, split_unit: dict) -> tuple[dict, dict, dict]:
        """Splits with `split_unit`'s bounds and pairs the relocations of each version: (externals found,
        section starts found, our objects), by version column."""
        names = {}
        found_ext: dict[str, list] = {}
        found_sec: dict[str, list] = {}
        objs = {}
        for col, v in enumerate(vids):
            if split and cmd_split(dict(gen_cfg, unit=[split_unit]), argparse.Namespace(version=v)) != 0:
                raise SystemExit(f"error: dtk split failed for {v}")
            ours = compiled_object(gen_cfg, unit, v)
            ref = Elf((out_dir(gen_cfg, v) / "split" / "obj" / obj_name(unit)).read_bytes())
            objs[v] = ours
            names[v] = read_map(ROOT / version(cfg, v)["map"]) if version(cfg, v).get("map") else {}
            pairs = pair_relocations(gen_cfg, unit, v, ours, ref)
            text = ours.section_index(".text")
            unit_funcs = set(unit["functions"])

            def ext_key(sym, text=text, unit_funcs=unit_funcs, v=v):
                if sym["shndx"] == 0 and sym["name"] and sym["name"] not in unit_funcs and sym["name"] not in names[v]:
                    return sym["name"]
                if sym["shndx"] == text and sym["type"] == 2 and sym["name"] not in unit_funcs:
                    return sym["name"]  # a function our object defines that is not the unit's (weak, from another unit)
                return None

            def sec_key(sym, ours=ours):
                if 0 < sym["shndx"] < len(ours.sections):
                    sec = ours.sections[sym["shndx"]]
                    if sec["type"] == 1 and sec["name"] not in (".text", ".comment"):
                        return sec["name"], sym["value"]
                return None
            for name, by_trust in implied(pairs, ext_key).items():
                found_ext.setdefault(name, [None] * len(vids))[col] = best_trust(by_trust)
            # Names our unit functions reference that no pair reached: reported, never left out silently.
            for off, (_, sym, _) in ours.relocs(text).items():
                name = ext_key(sym)
                if name is not None and any(o <= off < o + s for f, (o, s) in ours.functions().items() if f in unit_funcs):
                    found_ext.setdefault(name, [None] * len(vids))
            # A section's start: where the original has the first of our objects that a pair reaches (the lowest offset
            # in our section), minus that offset; the original may order the rest otherwise (the diff then finds them
            # by content).
            first: dict[str, tuple[int, set]] = {}
            for (sname, value), by_trust in implied(pairs, sec_key).items():
                if sname not in first or value < first[sname][0]:
                    first[sname] = (value, {(a - value) & 0xFFFFFFFF for a in best_trust(by_trust)})
            for sname, (_, starts) in first.items():
                found_sec.setdefault(sname, [None] * len(vids))[col] = starts
        return found_ext, found_sec, objs

    found_ext, found_sec, objs = derive(unit, split_unit)
    # An original inside the bounds that one of our left-out functions is called at, in every version, is that
    # function (the call pairs with the original's): it joins the unit, and the pairing runs again.
    moved = False
    for name, cols in list(found_ext.items()):
        if name in ours_ref.functions() and all(c is not None and len(c) == 1 for c in cols):
            row = [next(iter(c)) for c in cols]
            hole = next((k for k, r in split_unit["functions"].items() if k.startswith("unplaced_") and r == row), None)
            if hole:
                del split_unit["functions"][hole]
                unit["functions"][name] = split_unit["functions"][name] = row
                todos[:] = [t_ for t_ in todos if f"0x{row[0]:08X}" not in t_]
                notes.append(f"{name}: placed at 0x{row[0]:08X}, the original its callers call (no shape match)")
                moved = True
    if moved:
        found_ext, found_sec, objs = derive(unit, split_unit)
    # A function of ours left out (no original: inlined or stripped there) is no external, unless it is weak (an
    # inline function the original kept from another unit, e.g. a destructor).
    weak = {s["name"] for s in ours_ref.symbols if s["type"] == 2 and s.get("bind") == 2}
    for name in [n for n in found_ext if n in ours_ref.functions() and n not in unit["functions"] and n not in weak]:
        del found_ext[name]
    externals = {}
    for name, cols in sorted(found_ext.items()):
        if all(c is not None and len(c) == 1 for c in cols):
            row = [next(iter(c)) for c in cols]
            ref_a = row[vids.index(ref_vid)]
            clash = [v for i, v in enumerate(vids) if v != ref_vid and trans[v].get(ref_a)
                     and trans[v][ref_a].target and trans[v][ref_a].target != row[i]]
            if clash:
                todos.append(f"externals.{name}: " + ", ".join(f"{v} 0x{a:08X}" for v, a in zip(vids, row)) +
                             f" disagree with the transposition report ({', '.join(clash)})")
                continue
            externals[name] = row
        else:
            todos.append(f"externals.{name}: " + ", ".join(
                f"{v} " + ("not paired" if c is None else "/".join(f"0x{a:08X}" for a in sorted(c)))
                for v, c in zip(vids, cols)))
    unit["externals"] = externals
    # Data sections: one start per version; several candidates (the original laid the section out in another
    # order) are tried with place_own_data, the one that finds every object, most of them at their place, wins.
    sections = {}
    for sname, cols in sorted(found_sec.items()):
        if all(c is not None and len(c) == 1 for c in cols):
            sections[sname] = [next(iter(c)) for c in cols]
        else:
            todos.append(f"sections.{sname}: " + ", ".join(
                f"{v} " + ("not paired" if c is None else "/".join(f"0x{a:08X}" for a in sorted(c)))
                for v, c in zip(vids, cols)))
    for col, v in enumerate(vids):
        trial = dict(unit, externals=externals, sections=sections)
        st = place_own_data(cfg, trial, v, objs[v], dols[v])[1]
        lost: dict[str, int] = {}
        for k, x in st.items():
            if not (x[3] == "matched" or x[3].startswith("moved")):
                sname = objs[v].sections[k[0]]["name"]
                lost[sname] = lost.get(sname, 0) + 1
        for sname, count in sorted(lost.items()):
            todos.append(f"section_ends.{sname}: {v}: {count} own object(s) not found from the start (a section_ends "
                         f"value, a split of the range, or nothing: a human choice)")
    sections = {s: r for s, r in sections.items() if None not in r}
    unit["sections"] = sections
    # Sections our object has data in but no code reference reaches: not placed, a TODO.
    for v in vids[:1]:
        for sec in objs[v].sections:
            if sec["type"] == 1 and sec["size"] and sec["name"] not in (".text", ".comment") \
                    and sec["name"] not in sections and not any(t.startswith(f"sections.{sec['name']}:") for t in todos):
                todos.append(f"sections.{sec['name']}: no code reference reaches it; its start is not derived")
    return unit, notes, todos


def toml_unit(unit: dict, vids: list[str], todos: list[str], todo: str = "TODO") -> str:
    """The entry in matching.toml's style (inline tables, hexadecimal addresses), TODO lines as comments, each opened
    by `todo` (tools/decomp_skeleton.py passes its SKELETON_TODO marker, which the skeleton check refuses)."""
    def table(d: dict) -> str:
        key = lambda k: k if re.fullmatch(r"[A-Za-z0-9_\-]+", k) else f'"{k}"'  # noqa: E731
        return "{ " + ", ".join(f"{key(k)} = [" + ", ".join(f"0x{a:08X}" for a in v) + "]" for k, v in d.items()) + " }"
    lines = ["[[unit]]", f'name = "{unit["name"]}"', f'source = "{unit["source"]}"',
             "includes = [" + ", ".join(f'"{i}"' for i in unit.get("includes", [])) + "]",
             f'compiler = "{unit["compiler"]}"', "flags = [" + ", ".join(f'"{f}"' for f in unit["flags"]) + "]"]
    lines += [f"# {todo} {t}" for t in todos]
    for field in ("text", "functions", "externals", "sections"):
        if unit.get(field):
            lines.append(f"{field} = {table(unit[field])}")
    return "\n".join(lines) + "\n"


def compare_unit(gen: dict, have: dict, vids: list[str], todos: list[str] = ()) -> tuple[list[str], dict]:
    """Field by field, value by value, per version: generated against the entry in matching.toml (comments are not
    compared). Returns (lines, {field: {version: [identical, total]}})."""
    lines, counts = [], {}
    for field in ("text", "functions", "externals", "sections", "section_ends"):
        g, h = gen.get(field, {}), have.get(field, {})
        if field == "text":
            g = {"bounds": [tuple(g[v]) if v in g else None for v in vids]}
            h = {"bounds": [tuple(h[v]) if v in h else None for v in vids]}
        col = lambda d, k, i: d[k][i] if k in d and d[k] is not None else None  # noqa: E731
        c = counts.setdefault(field, {v: [0, 0] for v in vids})
        for k in sorted(set(g) | set(h)):
            for i, v in enumerate(vids):
                a, b = col(g, k, i), col(h, k, i)
                if b is not None:
                    c[v][1] += 1
                if a is not None and a == b:
                    c[v][0] += 1
                    continue
                fmt = lambda x: "-" if x is None else (f"0x{x:08X}" if isinstance(x, int) else  # noqa: E731
                                                     "[" + ", ".join(f"0x{y:08X}" for y in x) + "]")
                todo = any(t_.startswith((f"{field}.{k}:", f"{field}:", f"{field} and")) for t_ in todos) or \
                    (field == "section_ends" and any(t_.startswith(f"section_ends.{k}:") for t_ in todos))
                what = ("missing (TODO)" if todo else "missing (not referenced by the unit's functions in our object)") if a is None else \
                    ("extra" if b is None else "differs")
                lines.append(f"{field}.{k} {v}: {what}: generated {fmt(a)}, matching.toml {fmt(b)}")
    return lines, counts


def cmd_unit(cfg: dict, args) -> int:
    known = [u for u in cfg["unit"] if u["name"] == args.unit]
    if known:
        refuse_rel(known[0], "unit")
        base = dict(known[0])
    elif args.source:
        base = dict(name=args.unit, source=args.source, includes=args.include or [], compiler=args.compiler or "GC/1.3.2",
                    flags=args.flags or ["base"])
    else:
        raise SystemExit(f"error: no unit {args.unit!r} in matching.toml: give --source (and --flags, --compiler)")
    vids = list(cfg["versions"])
    gen, notes, todos = generate_unit(cfg, base, args.out)
    text = toml_unit(gen, vids, todos)
    rep = ROOT / args.out / f"unit-{Path(obj_name(base)).stem}.toml"
    rep.parent.mkdir(parents=True, exist_ok=True)
    rep.write_text(text, encoding="utf-8")
    print(text if not args.compare else "", end="")
    for n_ in notes:
        print(f"note: {n_}")
    if args.compare:
        for t_ in todos:
            print(f"TODO {t_}")
    print(f"{len(todos)} TODO; entry written to {rep.relative_to(ROOT)}")
    if not args.compare:
        return 1 if todos else 0
    if not known:
        raise SystemExit("error: --compare needs the unit in matching.toml")
    lines, counts = compare_unit(gen, known[0], vids, todos)
    for ln in lines:
        print(ln)
    for field, c in counts.items():
        print(f"{field}: " + ", ".join(f"{v} {s}/{t}" for v, (s, t) in c.items()))
    same = all(s == t for c in counts.values() for s, t in c.values()) and not lines
    print("identical" if same else "DIFFERENT")
    return 0 if same else 1


PRAGMA_LINE = re.compile(r"^\s*#\s*pragma\s+use_lmw_stmw\b.*$", re.MULTILINE)


def pragma_variants(source: str) -> dict[str, str]:
    """The source with `#pragma use_lmw_stmw off` (added at the top under __MWERKS__ when absent) and without any
    use_lmw_stmw pragma (the flag set's own -use_lmw_stmw then applies)."""
    without = PRAGMA_LINE.sub("", source)
    if re.search(r"^\s*#\s*pragma\s+use_lmw_stmw\s+off\b", source, re.MULTILINE) and \
            not re.search(r"^\s*#\s*pragma\s+use_lmw_stmw\s+on\b", source, re.MULTILINE):
        with_ = source
    else:
        with_ = "#ifdef __MWERKS__\n#pragma use_lmw_stmw off\n#endif\n" + without
    return {"with": with_, "without": without}


def cmd_probe_pragma(cfg: dict, args) -> int:
    """Task 4: matched functions of the unit with and without `#pragma use_lmw_stmw off`, in every version, through
    `diff --source` on two copies of the source (same file name, so __FILE__ strings are unchanged)."""
    rows = []
    for u in units(cfg, args.unit):
        src = ROOT / u["source"]
        variants = pragma_variants(src.read_text(encoding="utf-8"))
        got = {}
        for label, body in variants.items():
            copy = ROOT / args.out / "probe" / label / src.name
            copy.parent.mkdir(parents=True, exist_ok=True)
            copy.write_text(body, encoding="utf-8")
            for v in args.versions or list(cfg["versions"]):
                r = subprocess.run([sys.executable, str(Path(__file__).resolve()), "diff", cfg["_game"], "--version", v,
                                    "--unit", u["name"], "--source", str(copy)], capture_output=True, text=True)
                m = re.search(rf"{v}: (\d+)/(\d+) functions matched", r.stdout)
                if not m:
                    sys.stderr.write(r.stdout + r.stderr)
                    raise SystemExit(f"error: diff of {u['name']} ({label}, {v}) gave no result")
                pcts = [100.0 if s == "matched" else float(s[:-1]) for s in
                        re.findall(r"^\S+\s+[0-9A-F]{8}\s+[0-9A-F]+\s+[0-9A-F]+\s+(matched|[\d.]+%)$", r.stdout, re.M)]
                got[(label, v)] = (int(m.group(1)), int(m.group(2)), sum(pcts) / len(pcts) if pcts else 0.0)
        vs = args.versions or list(cfg["versions"])
        # Matched functions first; on a tie, the mean % of equal words (a step towards matching counts too).
        w = [got[("with", v)][0::2] for v in vs]
        wo = [got[("without", v)][0::2] for v in vs]
        if all(a > b for a, b in zip(w, wo)):
            advice = "keep `#pragma use_lmw_stmw off`"
        elif all(a < b for a, b in zip(w, wo)):
            advice = "drop the pragma"
        elif all(a == b for a, b in zip(w, wo)):
            advice = "no effect (project rule decides)"
        else:
            advice = "versions disagree: human choice"
        has = bool(re.search(r"^\s*#\s*pragma\s+use_lmw_stmw\s+off\b", src.read_text(encoding="utf-8"), re.MULTILINE))
        rows.append((u["name"], ", ".join(f"{v} with {got[('with', v)][0]}/{got[('with', v)][1]} "
                                          f"(mean {got[('with', v)][2]:.1f} %) without {got[('without', v)][0]}/"
                                          f"{got[('without', v)][1]} (mean {got[('without', v)][2]:.1f} %)" for v in vs),
                     advice, "pragma off in source" if has else "no pragma in source"))
    for name, nums, advice, has in rows:
        print(f"{name}: {nums}; {advice}; {has}")
    return 0


def globals_tools():
    """tools/decomp_globals.py, imported read-only (its DOL layout, code scanner and functions table): it is a root of
    the oracle's source fingerprint, so this tool extends it from outside instead of editing it."""
    sys.path.insert(0, str(ROOT / "tools"))
    import decomp_globals as dg  # noqa: E402
    return dg


# ---------------------------------------------------------------------------------------------------------------
# globals-rows (lot mechanics, task 7)
# ---------------------------------------------------------------------------------------------------------------

# Metrowerks register save and restore helpers: called by the code the compiler writes, never named by decompiled
# code, so they need no row.
RUNTIME_HELPER = re.compile(r"^_(save|rest)[gf]pr_\d+$")
# The class of a relocation site of our code, for the original's site that confirms it (refused_sites).
SITE_CLASS = {R_PPC_ADDR16_LO: "access", R_PPC_EMB_SDA21: "access", R_PPC_REL24: "call", R_PPC_ADDR16_HA: "high",
              R_PPC_ADDR16_HI: "high"}
MECHANICAL = ("us_addr", "pal_addr", "size", "section", "kind", "used_by")  # judgment: id, name, status, evidence


def unit_rows(game_cfg: dict, cfg: dict, unit_name: str, todos: list[str]) -> list[dict]:
    """Candidate rows for the globals the unit's functions reference: every relocation target of our compiled unit
    (tools/mwcc_match.py: the unit's matching.toml entry, externals and own data placed in the DOL) other than the
    unit's own functions, with its address in every version, size, section, kind and the unit functions whose
    ORIGINAL code references it (the scanner of rule 4). Names, status and evidence are a human's: left as TODO.
    A target is only given when the original confirms its address in every version (issue #85: an address read from
    the symbol map or `externals` can be wrong): at the site of each relocation of our code or own data to it, the
    original has the same instruction or word with the same S + A (unconfirmed_sites; one site is enough in a function
    whose body is the original's), or it is an own data object whose bytes prove its place (unique_in_original);
    otherwise a TODO, never a row: a right target used only where our code is compiled otherwise is left to a human.
    A REL unit: rel_unit_rows."""
    dg = globals_tools()
    unit = next((u for u in cfg["unit"] if u["name"] == unit_name), None)
    if unit is None:
        raise SystemExit(f"globals-rows: no unit {unit_name!r} in matching.toml (write its entry first: mwcc_match.py unit)")
    if is_rel(unit):
        return rel_unit_rows(game_cfg, cfg, unit, todos)
    vids = list(cfg["versions"])
    columns = dg.version_columns(game_cfg)
    fns = dg.Functions(game_cfg)
    ref = fns.ref
    by_addr = {f.addresses.get(ref): f.name for f in fns.table.values() if f.module == "dol"}
    gen_cfg = dict(cfg, toolchain=dict(cfg["toolchain"], out=GEN_OUT))
    lays = {v: dg.layout(game_cfg, dg._disc_root(game_cfg, v) / game_cfg["code"]["dol"]) for v in vids}
    targets: dict[tuple, dict] = {}
    funcs: dict[str, dict] = {}  # version -> our unit function -> (offset, size)
    bodies: dict[str, dict] = {}  # version -> our unit function -> its code
    same: dict[str, set] = {}  # version -> our unit functions whose body is the original's, relocations masked
    data_sites: dict[str, dict] = {}  # version -> key -> [(S + A, the original's word there holds it, where)]
    for v in vids:
        import contextlib
        import io
        with contextlib.redirect_stdout(io.StringIO()):
            if cmd_split(dict(gen_cfg, unit=[unit]), argparse.Namespace(version=v)) != 0:
                raise SystemExit(f"globals-rows: dtk split failed for {v}")
        ours = compiled_object(gen_cfg, unit, v)
        dol = (ROOT / version(cfg, v)["dol"]).read_bytes()
        placed, _ = place_own_data(cfg, unit, v, ours, dol)
        resolve = our_resolver(cfg, unit, v, ours, placed)
        text = ours.section_index(".text")
        funcs[v] = {n: (o, s) for n, (o, s) in ours.functions().items() if n in unit["functions"]}
        objects = [s for s in ours.symbols if s["type"] == 1 and s["size"] and 0 < s["shndx"] < len(ours.sections)]
        sizes = read_dtk_sizes(out_dir(gen_cfg, v) / "config" / "symbols.txt")
        data_sites[v] = {}
        bodies[v] = {n: ours.section_bytes(text)[o:o + s_] for n, (o, s_) in funcs[v].items()}
        same[v] = {n for n, (o, s_) in funcs[v].items()
                   if masked_equal(ours.section_bytes(text), ours.relocs(text), o, s_,
                                   dol_bytes(dol, unit["functions"][n][vids.index(v)], s_))}

        def target(sym: dict, add: int):
            """(key, object or symbol, address, S + A) of a relocation's target; key None for a section offset that no
            own object holds. A section symbol + addend: the own object that holds that offset; an own object's own
            symbol gives the same key (#87: one object reached both ways is one row)."""
            if sym in objects:
                addr = resolve(sym)
                return ("own", sym["name"], sym["shndx"], sym["value"]), sym, addr, None if addr is None else addr + add
            if sym["shndx"] not in (0, text) and (sym["type"] == 3 or not sym["size"]):
                obj = next((o for o in objects if o["shndx"] == sym["shndx"] and o["value"] <= sym["value"] + add
                            < o["value"] + o["size"]), None)
                if obj is None:
                    return None, None, None, None
                addr = resolve(obj)
                return (("own", obj["name"], obj["shndx"], obj["value"]), obj, addr,
                        None if addr is None else addr + sym["value"] + add - obj["value"])
            addr = resolve(sym)
            return ("sym", sym["name"]), sym, addr, None if addr is None else addr + add
        for idx, sec in enumerate(ours.sections):
            if idx == text or sec["type"] != 1:
                continue
            for off, (t, sym, add) in ours.relocs(idx).items():
                obj = next((o for o in objects if o["shndx"] == idx and o["value"] <= off < o["value"] + o["size"]),
                           None)
                if t != R_PPC_ADDR32 or obj is None or (idx, obj["value"]) not in placed:
                    continue
                key, _, _, sa = target(sym, add)
                if key is None:
                    continue
                # A data site: the original's word at the same offset of the same object must be our S + A.
                word = dol_bytes(dol, placed[(idx, obj["value"])] + off - obj["value"], 4)
                data_sites[v].setdefault(key, []).append(
                    (sa, sa is not None and word is not None and struct.unpack(">I", word)[0] == sa,
                     f"{obj['name']}+0x{off - obj['value']:X}"))
        for off, (t, sym, add) in sorted(ours.relocs(text).items()):
            fname = next((n for n, (o, s) in funcs[v].items() if o <= off < o + s), None)
            if fname is None:
                continue
            k = (off & ~3) - funcs[v][fname][0]  # the instruction's offset in its function
            if RUNTIME_HELPER.match(sym["name"]) or \
                    (sym["shndx"] == text and sym["name"] in unit["functions"] and t == R_PPC_REL24):
                continue  # a call inside the unit, or a register save/restore helper the compiler calls itself
            key, obj, addr, sa = target(sym, add)
            if key is None:
                continue
            if key[0] == "own":
                size = obj["size"]
            else:
                size = 4 if t == R_PPC_REL24 else (sym["size"] if sym["shndx"] not in (0, text) else None)
            by_bytes = (key[0] == "own" or sym["type"] == 1) and (obj["shndx"], obj["value"]) in placed and \
                unique_in_original(dol, placed[(obj["shndx"], obj["value"])],
                                   own_data_bytes(ours, obj["shndx"], obj, resolve))
            row = targets.setdefault(key, dict(name=key[1], addr={}, size=size, branch=False, sizes={}, by_bytes={},
                                               sites={}, own=key[0] == "own" or sym["shndx"] not in (0, text)))
            row["addr"].setdefault(v, set()).add(addr)
            row["sites"].setdefault(v, []).append((fname, k, t, sa))
            row["by_bytes"][v] = by_bytes
            row["branch"] |= t == R_PPC_REL24
            if size is None and addr is not None and addr in sizes:
                row["sizes"][v] = sizes[addr]
    rows = []
    unit_ranges = [(n, a[vids.index(ref)]) for n, a in unit["functions"].items()]
    fn_addr = dict(unit_ranges)
    refused = {v: refused_sites(dg, fns, by_addr, lays[v], v, fn_addr,
                                {a[vids.index(v)] for a in unit["functions"].values()}, bodies[v],
                                [site for r in targets.values() for site in r["sites"].get(v, [])]) for v in vids}
    for key, r in targets.items():
        addrs = {}
        for v in vids:
            got = r["addr"].get(v, set())
            if len(got) != 1 or None in got:
                todos.append(f"{r['name']}: {v} address " + ("not resolved" if not got or None in got else
                                                              "ambiguous " + "/".join(f"{a:08X}" for a in got)))
                break
            addrs[v] = next(iter(got))
        else:
            sec = {v: lays[v].section_of(addrs[v]) for v in vids}
            if len(set(sec.values())) != 1 or None in sec.values():
                todos.append(f"{r['name']}: sections differ or outside the DOL ({sec})")
                continue
            section = sec[ref]
            code = section in (".text", ".init")
            # Size: 4 for code (a row of kind function or callback); our own object's size; for another unit's
            # object, the extent of the original's loads and stores into it when every reference is one (an address
            # only taken shows no size: TODO, with dtk's label size as a hint).
            size = 4 if code else (r["size"] if r["own"] else None)
            if size is None:
                span = r["sizes"].get(ref) or 4
                hits = [h for f_, a_ in unit_ranges
                        for h in dg.references(lays[ref], *fn_range(fns, by_addr, a_, ref)) if addrs[ref] <= h.address < addrs[ref] + span]
                if hits and all(h.width for h in hits):
                    size = max(h.address + h.width for h in hits) - addrs[ref]
                else:
                    todos.append(f"{r['name']}: size not shown by the code (address taken; dtk label size "
                                 f"{'0x%X' % r['sizes'][ref] if ref in r['sizes'] else 'none'})")
                    continue
            kind = ("function" if r["branch"] else "callback") if code else \
                ("const" if section in (".sdata2", ".rodata") else "data")
            used = []
            for fname, faddr in sorted(unit_ranges, key=lambda x: x[1]):
                rng = fns.range(by_addr.get(faddr, f"{faddr:08X}"), ref)
                if isinstance(rng, str):
                    todos.append(f"{r['name']}: used_by: {rng}")
                    continue
                hits = dg.branch_references(lays[ref], *rng) if kind == "function" else dg.references(lays[ref], *rng)
                if any(addrs[ref] <= h.address < addrs[ref] + size for h in hits):
                    used.append(by_addr.get(faddr, f"{faddr:08X}"))
            missing = {v: [] if r["by_bytes"].get(v) else
                       unconfirmed_sites(r["sites"].get(v, []), data_sites[v].get(key, []), refused[v],
                                         same[v]) for v in vids}
            if any(missing.values()):
                todos.append(f"{r['name']}: not referenced by the original ("
                             + ", ".join(f"{v} {addrs[v]:08X}+0x{size:X}" for v in vids if missing[v])
                             + ": the original does not show the same instruction and target at "
                             + "; ".join(f"{v} " + ", ".join(missing[v]) for v in vids if missing[v]) + ")")
                continue
            rows.append(dict(name=r["name"], us_addr=f"{addrs[vids[0]]:08X}", pal_addr=f"{addrs[vids[1]]:08X}"
                             if len(vids) > 1 else "-", size=f"{size:X}", section=section, kind=kind,
                             used_by=",".join(used) or "-", addresses=addrs))
    # Two rows at one address with different names or sizes: one of them at least is wrong (a shifted target the
    # sites did not catch); both are left to a human.
    clash = {id(r) for v in vids for r in rows
             if len({(o["name"], o["size"]) for o in rows if o["addresses"][v] == r["addresses"][v]}) > 1}
    for r in rows:
        if id(r) in clash:
            todos.append(f"{r['name']}: another row has its address ("
                         + ", ".join(f"{v} {r['addresses'][v]:08X}" for v in vids) + ")")
    rows = [r for r in rows if id(r) not in clash]
    return sorted(rows, key=lambda x: (x["section"], x["us_addr"]))


# A REL unit's globals. The table's address of a module's global is written "<module>:<offset>" (8 hex digits, offset
# in the section the row's `section` names: the convention of a REL row of matching.tsv), never a guest address: the
# module is placed by OSLink at load time (in the mixed executable, at its fixed address of tools/build.py
# rel_layout, runtime/core/hle/oslink.c). tools/decomp_globals.py does not read such rows yet (its int(address, 16)
# refuses them): this output is a candidate only, never written into the table.

REL_STAND_IN = 0x81800000  # the end of the console's 24 MiB: above every DOL address, and a REL24 still reaches the DOL


def read_rel_dtk_sizes(path: Path) -> dict[tuple[str, int], int]:
    """(section name, offset) -> size of the objects and functions of a module's dtk symbols.txt."""
    out = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        m = re.match(r"\S+ = ([^:\s]+):0x([0-9A-Fa-f]+);.*\bsize:0x([0-9A-Fa-f]+)", line)
        if m:
            out[(m.group(1), int(m.group(2), 16))] = int(m.group(3), 16)
    return out


def rel_scan_layout(dg, rel: Rel, dol_lay, ranges: list[tuple[int, int]]):
    """(layout, section starts): the DOL's layout plus the module's sections laid out one after the other from
    REL_STAND_IN, with the module's relocations to itself and to the DOL applied as OSLink applies them (a REL file
    holds zeroes, or a branch to _unresolved, where a relocation writes), so that the DOL code scanner
    (decomp_globals.references, branch_references) reads the module's code as it reads the DOL's. An entry inside
    the unit's code `ranges` (module locations) that is not applied (another type, another module, a branch out of
    reach) is refused (exit 2): the scan would read a zero there, never a reference."""
    starts, cursor = {}, REL_STAND_IN
    for i, (o, n) in enumerate(rel.sections):
        if n:
            starts[i], cursor = cursor, (cursor + n + 0xFF) & ~0xFF
    blobs = {i: bytearray(rel.data[o & ~1:(o & ~1) + n]) for i, (o, n) in enumerate(rel.sections) if n and o & ~1}
    for (sec, off), entry in sorted(rel.relocs.items()):
        typ, module, s, add = entry
        target = rel.target(entry)
        value = None if target is None else target if target < REL_SPACE else starts.get(s, 0) + add
        where = starts.get(sec, 0) + off
        inside = any(a <= rel.addr(sec, off) < b for a, b in ranges)
        if typ == R_PPC_REL24 and value is not None and not -(1 << 25) <= value - where < 1 << 25:
            value = None
        if value is None or sec not in blobs or typ not in (R_PPC_ADDR32, R_PPC_REL24, *HALF_RELOCS):
            if inside:
                raise SystemExit(f"error: {rel.path.name}: {rel.name.get(sec, sec)}+{off:X}: relocation type {typ} to "
                                 f"module {module} in the unit's code is not applied by globals-rows: not scanned")
            continue
        blob = blobs[sec]
        if typ == R_PPC_ADDR32:
            struct.pack_into(">I", blob, off, value)
        elif typ == R_PPC_REL24:
            w = struct.unpack_from(">I", blob, off)[0]
            struct.pack_into(">I", blob, off, (w & 0xFC000003) | ((value - where) & 0x03FFFFFC))
        else:
            half = {R_PPC_ADDR16_LO: value, R_PPC_ADDR16_HI: value >> 16,
                    R_PPC_ADDR16_HA: (value + 0x8000) >> 16}[typ] & 0xFFFF
            struct.pack_into(">H", blob, off, half)
    sections = dict(dol_lay.sections)
    for i, start in starts.items():
        sections[f"{rel.path.stem}:{rel.name[i]}"] = (start, start + rel.sections[i][1],
                                                      bytes(blobs[i]) if i in blobs else None)
    text = list(dol_lay.text) + [(starts[i], bytes(blobs[i])) for i, (o, n) in enumerate(rel.sections)
                                 if o & 1 and n and i in blobs]
    return dg.Layout(sections, dol_lay.r13, dol_lay.r2, text), starts


def rel_unit_rows(game_cfg: dict, cfg: dict, unit: dict, todos: list[str]) -> list[dict]:
    """unit_rows of a REL unit. A target is a DOL address (the row of a DOL global that module code uses) or a place in
    the module (address "<module>:<offset>", `section` the module's section). Size, kind and used_by as for the DOL,
    from the original code scanned in rel_scan_layout. In addition, a target is only given when every relocation of
    our code to it is confirmed by the original: its S + A is the target of an entry of the REL's relocation table in
    the unit's functions, or, for a branch, a branch target of their original code (a call inside the module has no
    entry); otherwise, or when no function of the unit references it, a TODO, never a row."""
    dg = globals_tools()
    vids, module = list(cfg["versions"]), unit["module"]
    fns = dg.Functions(game_cfg)
    ref = fns.ref
    names = {f.addresses.get(ref): f.name for f in fns.table.values() if f.module == module}
    gen_cfg = dict(cfg, toolchain=dict(cfg["toolchain"], out=GEN_OUT))
    seen: dict[str, dict] = {}
    targets: dict[tuple, dict] = {}
    for v in vids:
        import contextlib
        import io
        with contextlib.redirect_stdout(io.StringIO()):
            if cmd_split(dict(gen_cfg, unit=[unit]), argparse.Namespace(version=v)) != 0:
                raise SystemExit(f"globals-rows: dtk split failed for {v}")
        ours = compiled_object(gen_cfg, unit, v)
        placed, _ = place_own_data(gen_cfg, unit, v, ours, b"")
        resolve = our_resolver(gen_cfg, unit, v, ours, placed)
        rel = rel_module(gen_cfg, v, module)
        rsizes = read_rel_dtk_sizes(rel_paths(gen_cfg, v, module)[1] / "symbols.txt")
        dsizes = read_dtk_sizes(out_dir(gen_cfg, v) / "config" / "symbols.txt")
        ranges = {}
        for name, loc in locations(gen_cfg, unit, v)["functions"].items():
            size = rsizes.get((".text", loc & 0xFFFFFF))
            if not size:
                raise SystemExit(f"globals-rows: {v}: no size for {name} (.text+0x{loc & 0xFFFFFF:X}) in dtk's "
                                 f"symbols of {module}")
            ranges[name] = (loc, loc + size)
        dol_lay = dg.layout(game_cfg, dg._disc_root(game_cfg, v) / game_cfg["code"]["dol"])
        lay, starts = rel_scan_layout(dg, rel, dol_lay, list(ranges.values()))
        scan = lambda a, st=starts: a if a < REL_SPACE else st[(a % REL_SPACE) >> 24] + (a & 0xFFFFFF)  # noqa: E731
        orig = {n: (dg.references(lay, scan(a), b - a), dg.branch_references(lay, scan(a), b - a))
                for n, (a, b) in ranges.items()}
        table_sa = {rel.target(e) for (s, o), e in rel.relocs.items()
                    if any(a <= rel.addr(s, o) < b for a, b in ranges.values())}
        inside = [(scan(a), scan(a) + b - a) for a, b in ranges.values()]
        branches = {r.address for _, br in orig.values() for r in br  # those our code skips below confirm nothing
                    if not any(a <= r.address < b for a, b in inside) and not register_helper(dg, lay, r.address)}
        seen[v] = dict(rel=rel, lay=lay, scan=scan, orig=orig, rsizes=rsizes, dsizes=dsizes, ranges=ranges)
        text = ours.section_index(".text")
        spans = [(o, o + s) for n, (o, s) in ours.functions().items() if n in unit["functions"]]
        objects = [s for s in ours.symbols if s["type"] == 1 and s["size"] and 0 < s["shndx"] < len(ours.sections)]
        for off, (t, sym, add) in sorted(ours.relocs(text).items()):
            if not any(a <= off < b for a, b in spans) or RUNTIME_HELPER.match(sym["name"]) or \
                    (sym["shndx"] == text and sym["name"] in unit["functions"] and t == R_PPC_REL24):
                continue  # a call inside the unit, or a register save/restore helper the compiler calls itself
            if sym["shndx"] not in (0, text) and (sym["type"] == 3 or not sym["size"]):
                obj = next((o for o in objects if o["shndx"] == sym["shndx"] and o["value"] <= sym["value"] + add
                            < o["value"] + o["size"]), None)
                if obj is None:
                    continue
                key, size, addr = ("own", obj["name"], obj["shndx"], obj["value"]), obj["size"], resolve(obj)
                sa = None if addr is None else addr + sym["value"] + add - obj["value"]
            else:
                key, addr = ("sym", sym["name"]), resolve(sym)
                size = 4 if t == R_PPC_REL24 else (sym["size"] if sym["shndx"] not in (0, text) else None)
                sa = None if addr is None else addr + add
            row = targets.setdefault(key, dict(name=key[1], addr={}, size=size, branch=False, unconfirmed=[],
                                               own=key[0] == "own" or sym["shndx"] not in (0, text)))
            row["addr"].setdefault(v, set()).add(addr)
            row["branch"] |= t == R_PPC_REL24
            if sa is None:
                continue  # unresolved: the address check below gives the TODO
            ok = scan(sa) in branches if t == R_PPC_REL24 else t in (R_PPC_ADDR32, *HALF_RELOCS) and sa in table_sa
            if not ok:
                row["unconfirmed"].append(f"{v} {'call' if t == R_PPC_REL24 else 'type %d' % t} to {show_addr(sa)}")
    rows = []
    for key, r in targets.items():
        addrs = {}
        for v in vids:
            got = r["addr"].get(v, set())
            if len(got) != 1 or None in got:
                todos.append(f"{r['name']}: {v} address " + ("not resolved" if not got or None in got else
                                                              "ambiguous " + "/".join(show_addr(a) for a in got)))
                break
            addrs[v] = next(iter(got))
        else:
            if r["unconfirmed"]:
                todos.append(f"{r['name']}: no reference of the original code of the unit's functions to it "
                             f"({', '.join(r['unconfirmed'])}): target or offset not confirmed")
                continue
            in_rel = {a >= REL_SPACE for a in addrs.values()}
            sec = {v: (seen[v]["rel"].name.get((a % REL_SPACE) >> 24) if a >= REL_SPACE
                       else seen[v]["lay"].section_of(a)) for v, a in addrs.items()}
            if len(in_rel) != 1 or len(set(sec.values())) != 1 or None in sec.values():
                todos.append(f"{r['name']}: sections differ or outside the DOL and the module ({sec})")
                continue
            section, rel_row, s = sec[ref], in_rel.pop(), seen[ref]
            code = section == ".text" if rel_row else section in (".text", ".init")
            at = s["scan"](addrs[ref])
            size = 4 if code else (r["size"] if r["own"] else None)
            if size is None:
                hint = s["rsizes"].get((section, addrs[ref] & 0xFFFFFF)) if rel_row else s["dsizes"].get(addrs[ref])
                hits = [h for refs, _ in s["orig"].values() for h in refs if at <= h.address < at + (hint or 4)]
                if hits and all(h.width for h in hits):
                    size = max(h.address + h.width for h in hits) - at
                else:
                    todos.append(f"{r['name']}: size not shown by the code (address taken; dtk label size "
                                 f"{'0x%X' % hint if hint else 'none'})")
                    continue
            kind = ("function" if r["branch"] else "callback") if code else \
                ("const" if section in (".sdata2", ".rodata") else "data")
            used = [names.get(a & 0xFFFFFF, f"{module}:{a & 0xFFFFFF:08X}")
                    for n, (a, _) in sorted(s["ranges"].items(), key=lambda x: x[1])
                    if any(at <= h.address < at + size for h in s["orig"][n][1 if kind == "function" else 0])]
            if not used:
                todos.append(f"{r['name']}: no function of the unit references it in the original code")
                continue
            show = lambda a: f"{module}:{a & 0xFFFFFF:08X}" if rel_row else f"{a:08X}"  # noqa: E731
            rows.append(dict(name=r["name"], us_addr=show(addrs[vids[0]]), pal_addr=show(addrs[vids[1]])
                             if len(vids) > 1 else "-", size=f"{size:X}", section=section, kind=kind,
                             used_by=",".join(used), addresses=addrs))
    return sorted(rows, key=lambda x: (x["section"], x["us_addr"]))


def unique_in_original(dol: bytes, addr: int, want: bytes | None) -> bool:
    """Whether an own data object's bytes `want` prove its place `addr` in the DOL (unit_rows, #85): they are there,
    are at least 8 bytes long and not all zero, and occur nowhere else in the DOL section that holds them, at any byte
    offset. A short or zero object, a duplicate or a decoy proves no place (place_own_data takes its place when the
    bytes fit there, and the first of equal places: right for diff, not a proof of the address)."""
    if want is None or len(want) < 8 or not any(want) or dol_bytes(dol, addr, len(want)) != want:
        return False
    offs, addrs, sizes = (struct.unpack_from(">18I", dol, h) for h in (0, 0x48, 0x90))
    o, a, n = next((o, a, n) for o, a, n in zip(offs, addrs, sizes) if n and a <= addr < a + n)
    data = dol[o:o + n]
    first = data.find(want)
    return first == addr - a and data.find(want, first + 1) == -1


def relocated_access(dg, lay, start: int, ref) -> bool:
    """Whether a reference of decomp_globals.references is an access the linker relocated (an r13/r2 access, or a
    D-form whose immediate is the low half of the target on a lis base), not one through a base register an update
    form moved (lwzu then lwz 4(r): a field of the object reached, not its relocated address).
    shortcut: an updated base that is 64 KiB aligned passes as relocated; rare, upgrade if a witness shows one."""
    if ref.how != "abs":
        return True
    word = dg._words(lay.text, start + ref.offset, 4)[0]
    return (ref.address - dg._sext16(word & 0xFFFF)) & 0xFFFF == 0


def register_helper(dg, lay, addr: int) -> bool:
    """Whether the original's code at `addr` is a register save/restore helper (RUNTIME_HELPER), read from its
    instructions, so in any version and with no name: stw, lwz, stfd or lfd of rN at its place below r11, the same for
    each register up to r31, then blr."""
    first = (dg._words(lay.text, addr, 4) or [0])[0]
    op, n = first >> 26, first >> 21 & 31
    step = {36: 4, 32: 4, 54: 8, 50: 8}.get(op)
    if step is None or n < 14:
        return False
    want = [op << 26 | r << 21 | 11 << 16 | -step * (32 - r) & 0xFFFF for r in range(n, 32)] + [0x4E800020]
    return dg._words(lay.text, addr, 4 * len(want)) == want


def site_shape(code: bytes) -> list[int]:
    """`shape`, plus the immediate of cmpwi and cmplwi (never relocated): two loops of one shape differ by their
    bounds."""
    return [s | int.from_bytes(code[4 * i + 2:4 * i + 4], "big") << 17 if s >> 11 in (10, 11) else s
            for i, s in enumerate(shape(code))]


def refused_sites(dg, fns, by_addr: dict, lay, version: str, fn_addr: dict, own: set, bodies: dict,
                  sites: list) -> set:
    """(function, offset) of the sites of our code's relocations (`sites`: function f, instruction offset k, type,
    S + A, every target of the unit) that the original of a DOL unit does not confirm in `version` (unit_rows, #85).
    A site is confirmed when the instruction difflib aligns with k in the original's f (site_shape) is ours, registers
    included and relocated field left out, and reaches our S + A by a relocated access (relocated_access of
    decomp_globals.references) or a call out of f. Any other place leaves several targets possible (two accesses
    swapped by scheduling, a neighbour a few bytes away): refused. The original's calls to a function of the unit
    (addresses `own`) or to a register_helper confirm nothing: `sites` leaves ours out, and a function compiled
    otherwise can call another helper than the original. A high half (@ha) is confirmed by a confirmed low half of f to
    the same S + A; another relocation type is refused."""
    import difflib
    originals, held = {}, set()
    for fname in {s[0] for s in sites}:
        rng = fns.range(by_addr.get(fn_addr[fname], f"{fn_addr[fname]:08X}"), version)
        words = None if isinstance(rng, str) else dg._words(lay.text, *rng)
        if words is None:
            continue
        start, size = rng
        sm = difflib.SequenceMatcher(None, site_shape(bodies[fname]),
                                     site_shape(struct.pack(f">{len(words)}I", *words)), autojunk=False)
        at = {4 * (i + d): 4 * (j + d) for i, j, n in sm.get_matching_blocks() for d in range(n)}
        reach = {("access", h.offset): h.address for h in dg.references(lay, start, size)
                 if relocated_access(dg, lay, start, h)}
        reach |= {("call", h.offset): h.address for h in dg.branch_references(lay, start, size)
                  if not start <= h.address < start + size and h.address not in own
                  and not register_helper(dg, lay, h.address)}
        originals[fname] = at, words, reach
    for fname, k, t, sa in sites:
        at, words, reach = originals.get(fname, ({}, [], {}))
        cls, there = SITE_CLASS.get(t), at.get(k)
        if cls in ("access", "call") and sa is not None and reach.get((cls, there)) == sa and \
                not (int.from_bytes(bodies[fname][k:k + 4], "big") ^ words[there // 4]) & ~reloc_mask(t):
            held.add((fname, k, cls, sa))
    low = {(f, sa) for f, _, cls, sa in held if cls == "access"}
    return {(f, k) for f, k, t, sa in sites
            if (f, k, SITE_CLASS.get(t), sa) not in held and not (SITE_CLASS.get(t) == "high" and (f, sa) in low)}


def unconfirmed_sites(sites: list, data_sites: list, refused: set, same: set) -> list[str]:
    """The sites of one target the original does not confirm (unit_rows, #85): its code sites in `refused`
    (refused_sites), unless a word of our own data to the same target holds the same S + A, or a site in a function of
    `same` (body equal to the original's, relocations masked) is confirmed, which proves the target's address; and
    every word of our own data to it (data_sites) that does not hold our S + A at the same offset of the same object in
    the original."""
    words = {sa for sa, ok, _ in data_sites if ok}
    out = [f"{where} word {'?' if sa is None else f'{sa:08X}'}" for sa, ok, where in data_sites if not ok]
    if any(fname in same and (fname, k) not in refused for fname, k, _, _ in sites):
        return out
    out += [f"{fname}+0x{k:X} {'?' if sa is None else f'{sa:08X}'}" for fname, k, _, sa in sites
            if (fname, k) in refused and (sa is None or sa not in words)]
    return out


def fn_range(fns, by_addr: dict, addr: int, version: str) -> tuple[int, int]:
    rng = fns.range(by_addr.get(addr, f"{addr:08X}"), version)
    if isinstance(rng, str):
        raise SystemExit(f"globals-rows: {rng}")
    return rng


def table_rows(text: str) -> dict[str, dict]:
    """Rows of a globals table text by us_addr+id (column names of its header)."""
    header, out = None, {}
    for raw in text.splitlines():
        if not raw.strip() or raw.startswith("#"):
            continue
        cells = raw.split("\t")
        if header is None:
            header = cells
            continue
        r = dict(zip(header, cells))
        out[r["id"] + "@" + r["us_addr"]] = r
    return out


def compare_commit(rows: list[dict], commit: str, unit_functions: set[str], table: Path) -> list[str]:
    """The generated rows against the rows a merge commit added or changed in the table (its first parent before),
    those whose used_by gained a function of the unit: mechanical fields value by value; used_by compared on the
    unit's functions only (a set)."""
    import subprocess
    path = table.resolve().relative_to(ROOT).as_posix()
    show = lambda rev: subprocess.run(["git", "show", f"{rev}:{path}"], capture_output=True, text=True,  # noqa: E731
                                      cwd=ROOT, check=True).stdout
    before, after = table_rows(show(f"{commit}^1")), table_rows(show(commit))
    gen = {r["us_addr"]: r for r in rows}
    out, counts = [], {f: [0, 0] for f in MECHANICAL}
    seen = set()
    for key, r in after.items():
        old = before.get(key)
        if old is not None and old == r:
            continue
        mine = {u for u in r["used_by"].split(",") if u in unit_functions}
        gained = mine - ({u for u in old["used_by"].split(",")} if old else set())
        if not gained and not (old is None and r["us_addr"] in gen):
            continue
        g = gen.get(r["us_addr"])
        seen.add(r["us_addr"])
        if g is None:
            out.append(f"not generated: {r['id']} {r['us_addr']} ({'new' if old is None else 'changed'} row)")
            for f in MECHANICAL:
                counts[f][1] += 1
            continue
        for f in MECHANICAL:
            counts[f][1] += 1
            if f == "used_by":
                a = {u for u in g["used_by"].split(",") if u != "-"}
                b = mine if old is None else gained | (mine & a)
                same = (a == mine) if old is None else gained <= a
            else:
                same = g[f].upper().lstrip("0") == r[f].upper().lstrip("0")
            if same:
                counts[f][0] += 1
            else:
                out.append(f"{r['id']} {r['us_addr']}: {f}: generated {g[f]}, table {r[f]}")
    extra = [g for a, g in gen.items() if a not in seen and not any(x["us_addr"] == a for x in after.values())]
    for g in extra:
        out.append(f"extra (generated, no row in the table): {g['name']} {g['us_addr']} {g['kind']} {g['used_by']}")
    out.append(f"extra rows: {len(extra)}")
    out.append("identical: " + ", ".join(f"{f} {s}/{t}" for f, (s, t) in counts.items()))
    return out


def cmd_globals_rows(cfg: dict, args) -> int:
    """Task 7: candidate rows of the globals table for one unit (judgment columns left TODO); --compare-commit
    compares them with the rows a merge commit added or changed."""
    dg = globals_tools()
    import toolchain as tc  # noqa: E402
    game_cfg = tc.load_game(args.game)
    todos: list[str] = []
    rows = unit_rows(game_cfg, cfg, args.unit, todos)
    cols = ["id", "name", *dg.version_columns(game_cfg).values(), "size", "section", "kind", "used_by", "status",
            "evidence"]
    print("\t".join(cols))
    for r in rows:
        print("\t".join(["TODO", f"TODO ({r['name']})", r["us_addr"], r["pal_addr"], r["size"], r["section"],
                         r["kind"], r["used_by"], "TODO", "TODO"]))
    for t_ in todos:
        print(f"# TODO {t_}")
    if args.compare_commit:
        fns = dg.Functions(game_cfg)
        unit = next(u for u in cfg["unit"] if u["name"] == args.unit)
        ref_col = list(cfg["versions"]).index(fns.ref)
        names = {f.name for f in fns.table.values()
                 if f.addresses.get(fns.ref) in {a[ref_col] for a in unit["functions"].values()}}
        for line in compare_commit(rows, args.compare_commit, names, dg.table_path(game_cfg)):
            print(f"# {line}")
    return 1 if todos else 0


# --- self-test ---------------------------------------------------------------------------------------------------

def cmd_selftest(_cfg, _args) -> int:
    bl_a, bl_b = struct.pack(">I", 0x48000001), struct.pack(">I", 0x4BFFFF01)  # bl, different displacements
    li = struct.pack(">I", 0x38000000)
    lwz_a, lwz_b = struct.pack(">I", 0x80600000), struct.pack(">I", 0x806D1234)  # lwz r3, sda21 field
    call = lambda addr, add=0, name="f": {0: (R_PPC_REL24, addr, add, name)}  # noqa: E731
    cases = [
        ("relocated call field masked", bl_a + li, call(0x80001000), bl_b + li, call(0x80001000), (2, [])),
        ("other target in the unit", bl_a, call(0x80001000), bl_b, call(0x80001100, name="g"), (0, [0])),
        ("other external target", bl_a, call(0x8018A3B0, name="GXSetTevColorIn"), bl_b,
         call(0x8018A3F4, name="GXSetTevAlphaIn"), (0, [0])),
        ("same target, other addend", bl_a, call(0x80259350, 0x10, "lbl_80259350"), bl_b,
         call(0x80259350, 0x14, "prev_ch"), (0, [0])),
        ("unresolved target on our side", bl_a, call(0x80001000), bl_b, call(None), (0, [0])),
        ("unresolved on both sides, same name", bl_a, call(None), bl_b, call(None), (0, [0])),
        ("same address under two names", bl_a, call(0x80259350, 4, "lbl_80259350"), bl_b,
         call(0x80259350, 4, "prev_ch"), (1, [])),
        ("same S + A, other symbol and addend", lwz_a, {0: (R_PPC_EMB_SDA21, 0x8065B06C, 0, "lbl_8065B06C")},
         lwz_b, {0: (R_PPC_EMB_SDA21, 0x8065B068, 4, "zero_input")}, (1, [])),
        ("other S + A, same symbol", lwz_a, {0: (R_PPC_EMB_SDA21, 0x8065B068, 0, "zero_input")},
         lwz_b, {0: (R_PPC_EMB_SDA21, 0x8065B068, 4, "zero_input")}, (0, [0])),
        ("same S + A, other type", lwz_a, {0: (R_PPC_EMB_SDA21, 0x8065B06C, 0, "lbl_8065B06C")},
         lwz_b, {0: (R_PPC_ADDR16_LO, 0x8065B068, 4, "zero_input")}, (0, [0])),
        ("other relocation type", bl_a, call(0x80001000), bl_a, {0: (R_PPC_REL14, 0x80001000, 0, "f")}, (0, [0])),
        ("reloc on one side only", bl_a, call(0x80001000), bl_a, {}, (0, [0])),
        ("opcode differs", li, {}, struct.pack(">I", 0x38000001), {}, (0, [0])),
        ("sda21 base register masked", lwz_a, {0: (R_PPC_EMB_SDA21, 0x8065B990, 0, "x")},
         lwz_b, {0: (R_PPC_EMB_SDA21, 0x8065B990, 0, "current_tev")}, (1, [])),
        ("sda21 neighbouring global", lwz_a, {0: (R_PPC_EMB_SDA21, 0x8065B990, 0, "x")},
         lwz_b, {0: (R_PPC_EMB_SDA21, 0x8065B988, 0, "y")}, (0, [0])),
        ("length differs", li + li, {}, li, {}, (1, [4])),
    ]
    ok = True
    for name, a, ra, b, rb, want in cases:
        eq, _, bad = compare(a, ra, b, rb)
        good = (eq, bad) == want
        ok &= good
        print(f"{'ok ' if good else 'BAD'} {name}: equal {eq}, differ {bad}")
    # A DOL with one data section at 0x80001000 holding 4 bytes; reads outside it give None.
    dol = bytearray(0x100 + 4)
    struct.pack_into(">I", dol, 7 * 4, 0x100)
    struct.pack_into(">I", dol, 0x48 + 7 * 4, 0x80001000)
    struct.pack_into(">I", dol, 0x90 + 7 * 4, 4)
    dol[0x100:0x104] = b"tev\0"
    good = dol_bytes(bytes(dol), 0x80001001, 2) == b"ev" and dol_bytes(bytes(dol), 0x80001002, 4) is None
    ok &= good
    print(f"{'ok ' if good else 'BAD'} DOL read inside and across a section end")
    ok &= selftest_own_data()
    ok &= selftest_sites()
    print("selftest:", "passed" if ok else "FAILED")
    return 0 if ok else 1


def make_elf(sections: list, symbols: list, relas: dict) -> bytes:
    """A minimal big-endian ELF32 relocatable object for the self-test: sections [(name, type, bytes)] after the null
    one (index 1 on), symbols [(name, value, size, type, section index)], relas {section index: [(offset, symbol
    index, type, addend)]} (symbol indexes count the null symbol as 0)."""
    secs = [("", 0, b"")] + list(sections)
    strtab = b"\0" + b"".join(n.encode() + b"\0" for n, *_ in symbols)
    symtab, pos = bytes(16), 1
    for n, value, size, typ, shndx in symbols:
        symtab += struct.pack(">IIIBBH", pos, value, size, typ, 0, shndx)
        pos += len(n) + 1
    sym_index = len(secs)
    secs += [(".symtab", 2, symtab), (".strtab", 3, strtab)]
    rela_secs = [(f".rela{secs[i][0]}", 4, b"".join(struct.pack(">IIi", o, (si << 8) | t, a) for o, si, t, a in rs), i)
                 for i, rs in relas.items()]
    secs += [(n, t, d) for n, t, d, _ in rela_secs]
    secs.append((".shstrtab", 3, b""))
    names = b"\0" + b"".join(n.encode() + b"\0" for n, *_ in secs[1:])
    secs[-1] = (".shstrtab", 3, names)
    body, offs = bytearray(0x34), []
    for _, _, d in secs:
        offs.append(len(body))
        body += d
    shoff = len(body)
    name_pos = {}
    q = 1
    for n, *_ in secs[1:]:
        name_pos[n] = q
        q += len(n) + 1
    infos = {sym_index + 2 + k: target for k, (_, _, _, target) in enumerate(rela_secs)}
    for i, (n, t, d) in enumerate(secs):
        link = sym_index + 1 if t == 2 else sym_index if t == 4 else 0
        body += struct.pack(">10I", name_pos.get(n, 0) if i else 0, t, 0, 0, offs[i], len(d), link,
                            infos.get(i, 0), 4, 16 if t == 2 else 12 if t == 4 else 0)
    body[0:4] = b"\x7fELF"
    body[4], body[5] = 1, 2
    struct.pack_into(">I", body, 0x20, shoff)
    struct.pack_into(">HHH", body, 0x2E, 40, len(secs), len(secs) - 1)
    return bytes(body)


def selftest_sites() -> bool:
    """refused_sites (#85) on synthetic code: r13 = 0x80010000, X = r13 - 0x100 and its neighbour N = X + 4.
    f: lwz X(r13); lwz N(r13); blr. g: lwz N(r13); blr. h: lis r3, 0x8002; lwzu r4, 0x100(r3) (X2, relocated);
    lwz r5, 4(r3) (X2 + 4 through the updated base, not relocated); lis r6, 0x8002; lwz r7, 0x104(r6) (relocated).
    e: lwz X(r13); blr. s: a call to `far`, to e, and to one entry of each register save/restore block. p: two loops of
    one shape, i < 4 calling `far` and i < 7 calling `far2`; our body of p has other code around them, so that shapes
    alone align our second loop with the original's first. q: lwz r4, N(r13); lwz r3, X(r13); blr, which our body of q
    has in the other order (scheduling)."""
    dg = globals_tools()
    x, n, x2 = 0x8000FF00, 0x8000FF04, 0x80020100
    f = [0x806DFF00, 0x808DFF04, 0x4E800020]
    g = [0x80ADFF04, 0x4E800020]
    h = [0x3C608002, 0x84830100, 0x80A30004, 0x3CC08002, 0x80E60104, 0x4E800020]
    code = {"f": (0x80000000, f), "g": (0x80000100, g), "h": (0x80000200, h), "e": (0x80000300, [0x806DFF00, 0x4E800020]),
            "q": (0x80000380, [0x808DFF04, 0x806DFF00, 0x4E800020])}
    far, far2 = 0x80000900, 0x80000A00
    helpers = {}  # name -> (address of its r30 entry, the whole block r14..r31, blr)
    for i, (name, op, step) in enumerate((("_savegpr", 36, 4), ("_restgpr", 32, 4), ("_savefpr", 54, 8),
                                          ("_restfpr", 50, 8))):
        helpers[name] = (0x80000500 + 0x80 * i + 4 * 16,
                         [op << 26 | r << 21 | 11 << 16 | -step * (32 - r) & 0xFFFF for r in range(14, 32)]
                         + [0x4E800020])

    def calls(start, targets):
        return [0x48000001 | (t - start - 4 * i) & 0x03FFFFFC for i, t in enumerate(targets)]

    def loop(bound):  # its call is word 8
        return [0x80050000, 0x38C60004, 0x90070000, 0x80080004, 0x88090000, 0x90070008, 0x38E70004, 0x98090001,
                0x48000001, 0x3BDE0001, 0x2C1E0000 | bound, 0x4180FFD4]
    s_calls = [far, code["e"][0], *(a for a, _ in helpers.values())]
    code["s"] = (0x80000400, calls(0x80000400, s_calls) + [0x4E800020])
    p = [0x38600000, 0x38800000, *loop(4), 0x80A50000, *loop(7), 0x4E800020]
    p_calls = (4 * (2 + 8), 4 * (15 + 8))
    for off, t in zip(p_calls, (far, far2)):
        p[off // 4] |= (t - 0x80000800 - off) & 0x03FFFFFC
    code["p"] = (0x80000800, p)
    lay = dg.Layout({}, 0x80010000, None, [(a, struct.pack(f">{len(w)}I", *w)) for a, w in [
        *code.values(), *((a - 4 * 16, w) for a, w in helpers.values())]])

    class Fns:
        @staticmethod
        def range(name, _version):
            return code[name][0], 4 * len(code[name][1])
    bodies = {k: struct.pack(f">{len(w)}I", *w) for k, (_, w) in code.items()}
    ours_p = [0x3C600000, *loop(4), 0x38600000, 0x38800000, *loop(7), 0x4E800020]
    o1, o2 = 4 * (1 + 8), 4 * (15 + 8)  # our two calls
    bodies["p"] = struct.pack(f">{len(ours_p)}I", *ours_p)
    bodies["q"] = bodies["f"]
    by_addr = {a: k for k, (a, _) in code.items()}
    fn_addr = {k: a for k, (a, _) in code.items()}
    sda, lo, ha, call = R_PPC_EMB_SDA21, R_PPC_ADDR16_LO, R_PPC_ADDR16_HA, R_PPC_REL24

    def refused(sites):
        return sorted(refused_sites(dg, Fns, by_addr, lay, "T", fn_addr, {code["e"][0]}, bodies, sites))
    ok = True

    def check(name, got, want):
        nonlocal ok
        ok &= got == want
        print(f"{'ok ' if got == want else 'BAD'} sites: {name}: {got}")
    check("each access at its site", refused([("f", 0, sda, x), ("f", 4, sda, n), ("g", 0, sda, n)]), [])
    check("two externals exchanged", refused([("f", 0, sda, n), ("f", 4, sda, x)]), [("f", 0), ("f", 4)])
    check("every external shifted by 4", refused([("f", 0, sda, n), ("f", 4, sda, n + 4)]), [("f", 0), ("f", 4)])
    check("two accesses swapped by scheduling, right targets: left to a human",
          refused([("q", 0, sda, x), ("q", 4, sda, n)]), [("q", 0), ("q", 4)])
    check("two accesses swapped by scheduling, targets exchanged",
          refused([("q", 0, sda, n), ("q", 4, sda, x)]), [("q", 0), ("q", 4)])
    x_sites, left = [("f", 0, sda, x), ("q", 0, sda, x)], {("q", 0)}
    check("a confirmed site proves the target only in a function whose body is the original's",
          [unconfirmed_sites(x_sites, [], left, same) for same in ({"f"}, set())], [[], [f"q+0x0 {x:08X}"]])
    check("X shifted onto its neighbour accessed in the same function",
          refused([("f", 0, sda, n), ("f", 4, sda, n), ("g", 0, sda, n)]), [("f", 0)])
    check("X shifted onto its neighbour accessed in another function only",
          refused([("e", 0, sda, n), ("g", 0, sda, n)]), [("e", 0)])
    check("X2 shifted onto X2 + 4, accessed twice in h, once relocated",
          refused([("h", 0, ha, x2 + 4), ("h", 4, lo, x2 + 4), ("h", 0xC, ha, x2 + 4), ("h", 0x10, lo, x2 + 4)]),
          [("h", 4)])
    check("high halves follow their low halves", refused([("h", 0, ha, x2), ("h", 4, lo, x2), ("h", 0xC, ha, x2 + 4),
                                                         ("h", 0x10, lo, x2 + 4)]), [])
    check("another relocation type is refused", refused([("f", 0, R_PPC_ADDR32, x)]), [("f", 0)])
    check("a call at its site", refused([("s", 0, call, far)]), [])
    check("a call shifted onto a function of the unit", refused([("s", 0, call, code["e"][0])]), [("s", 0)])
    for name, (a, _) in helpers.items():
        check(f"a call shifted onto {name}_30, which the original calls", refused([("s", 0, call, a)]), [("s", 0)])
    check("register_helper: r14, r30 and r31 entries, not the blr nor a function",
          [[register_helper(dg, lay, a + d) for d in (-64, 0, 4, 8)] for a, _ in helpers.values()]
          + [register_helper(dg, lay, code["f"][0])], [[True, True, True, False]] * 4 + [False])
    check("two loops of one shape, each call at its site", refused([("p", o1, call, far), ("p", o2, call, far2)]), [])
    check("two loops of one shape, targets exchanged", refused([("p", o1, call, far2), ("p", o2, call, far)]),
          [("p", o1), ("p", o2)])
    return ok


def selftest_own_data() -> bool:
    """Own data placement (place_own_data) on a built object and DOL: weak function resolved by `externals`, objects
    the original laid out in another order, two objects of the same content, exception table entries of a weak
    function left out; each with a counter-test that must fail."""
    base_text, base_rodata, base_data, base_extab, base_extabindex = 0x80003000, 0x80001000, 0x80002000, 0x80004000, 0x80004100
    # Our object: .text = f (unit function) + w (weak destructor); .rodata = "AAA\0", "BB\0\0" (ours in that order);
    # .data = vtable {name A, w} then two equal lists L1, L2 and two descriptors {B, L1}, {B, L2};
    # extab = two entries; extabindex = {f, size, extab+0}, {w, size, extab+8}.
    text = bytes(8)
    rodata = b"AAA\0BB\0\0"
    data = bytes(8) + struct.pack(">II", 0x1234, 0) * 2 + bytes(16)
    extab = struct.pack(">II", 0x00080000, 0) + struct.pack(">II", 0x00180000, 0)
    extabindex = bytes(24)
    sections = [(".text", 1, text), (".rodata", 1, rodata), (".data", 1, data), ("extab", 1, extab),
                ("extabindex", 1, extabindex)]
    symbols = [("f", 0, 4, 2, 1), ("__dt__1W", 4, 4, 2, 1), ("@a", 0, 4, 1, 2), ("@b", 4, 4, 1, 2),
               ("__vt__1W", 0, 8, 1, 3), ("@l1", 8, 8, 1, 3), ("@l2", 16, 8, 1, 3), ("@r1", 24, 8, 1, 3),
               ("@r2", 32, 8, 1, 3), ("@e1", 0, 8, 1, 4), ("@e2", 8, 8, 1, 4), ("@i1", 0, 12, 1, 5),
               ("@i2", 12, 12, 1, 5)]
    relas = {3: [(0, 3, R_PPC_ADDR32, 0), (4, 2, R_PPC_ADDR32, 0), (24, 4, R_PPC_ADDR32, 0),
                 (28, 6, R_PPC_ADDR32, 0), (32, 4, R_PPC_ADDR32, 0), (36, 7, R_PPC_ADDR32, 0)],
             5: [(0, 1, R_PPC_ADDR32, 0), (8, 10, R_PPC_ADDR32, 0), (12, 2, R_PPC_ADDR32, 0),
                 (20, 11, R_PPC_ADDR32, 0)]}
    ours = Elf(make_elf(sections, symbols, relas))
    w_original = 0x80000100  # the destructor the original kept from another unit

    def dol_with(rod: bytes, dat: bytes, ext: bytes, idx: bytes) -> bytes:
        parts = [(base_rodata, rod), (base_data, dat), (base_extab, ext), (base_extabindex, idx)]
        head = bytearray(0x100)
        off = 0x100
        for k, (addr, blob) in enumerate(parts):
            struct.pack_into(">I", head, (7 + k) * 4, off)
            struct.pack_into(">I", head, 0x48 + (7 + k) * 4, addr)
            struct.pack_into(">I", head, 0x90 + (7 + k) * 4, len(blob))
            off += len(blob)
        return bytes(head) + b"".join(b for _, b in parts)

    # The original: "BB" first, then "AAA" (moved); lists in the same order; the descriptors swapped; its extabindex
    # has f's entry only (w's is in another unit).
    a, b = base_rodata + 4, base_rodata
    l1, l2 = base_data + 8, base_data + 16
    orig_data = (struct.pack(">II", a, w_original) + struct.pack(">II", 0x1234, 0) * 2 +
                 struct.pack(">IIII", b, l2, b, l1))
    orig_idx = struct.pack(">III", base_text, 0, base_extab) + bytes(12)
    good = dol_with(b"BB\0\0AAA\0", orig_data, extab[:8] + bytes(8), orig_idx)
    cfg = {"versions": {"T": {}}}
    unit = {"functions": {"f": [base_text]}, "externals": {"__dt__1W": [w_original]},
            "sections": {".rodata": [base_rodata], ".data": [base_data], "extab": [base_extab],
                         "extabindex": [base_extabindex]}}

    def statuses(u: dict, dol: bytes) -> dict:
        return {name: st for name, _, _, st in place_own_data(cfg, u, "T", ours, dol)[1].values()}

    ok = True

    def check(name: str, got, want) -> None:
        nonlocal ok
        good_ = got == want
        ok &= good_
        print(f"{'ok ' if good_ else 'BAD'} {name}: {got}")

    st = statuses(unit, good)
    check("weak destructor resolved by externals (vtable)", st["__vt__1W"], "matched")
    check("object laid out in another order", (st["@a"], st["@b"]), ("moved: original +4, ours +0", "moved: original +0, ours +4"))
    check("two equal lists, descriptors placed by what they point to", (st["@r1"][:5], st["@r2"][:5]), ("moved", "moved"))
    check("extab entries of a weak function left out", ("@i2" in st, "@e2" in st, st["@i1"], st["@e1"]),
          (False, False, "matched", "matched"))
    # Counter-tests: each must find a difference.
    no_ext = dict(unit, externals={})
    check("counter: weak destructor without externals", statuses(no_ext, good)["__vt__1W"], "relocation unresolved")
    check("counter: a string of the original changed", statuses(unit, dol_with(b"BB\0\0AAB\0", orig_data, extab[:8] + bytes(8), orig_idx))["@a"],
          "not found in the original's section")
    bad_desc = orig_data[:24] + struct.pack(">IIII", b, l2 + 4, b, l1)
    check("counter: a descriptor pointing elsewhere", statuses(unit, dol_with(b"BB\0\0AAA\0", bad_desc, extab[:8] + bytes(8), orig_idx))["@r2"],
          "not found in the original's section")
    check("counter: the unit function's extab entry changed",
          statuses(unit, dol_with(b"BB\0\0AAA\0", orig_data, struct.pack(">II", 0x00100000, 0) + bytes(8), orig_idx))["@e1"],
          "not found in the original's section")
    return ok


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    for name in ("split", "compile", "diff"):
        p = sub.add_parser(name)
        p.add_argument("game")
        p.add_argument("--version", required=True)
        if name != "split":
            p.add_argument("--unit")
            p.add_argument("--compiler", help="compiler version folder instead of the unit's (e.g. GC/1.2.5n)")
            p.add_argument("--extra-flag", action="append", help="extra compiler option (repeatable)")
            p.add_argument("--source", help="compile this copy of the unit's source instead (counter-tests)")
        if name == "diff":
            p.add_argument("--show", help="side-by-side disassembly of a function ('all': every differing one)")
            p.add_argument("--record", action="store_true", help="write the rows into decomp/matching.tsv")
            p.add_argument("--check-recorded", action="store_true",
                           help="exit 1 when decomp/matching.tsv differs from this measure (a STALE line each)")
            p.add_argument("--table", help="read and write this copy of decomp/matching.tsv instead (tests only)")
        p.add_argument("--config", help="read this copy of matching.toml instead of the game's (tests)")
    p = sub.add_parser("unit", help="derive a unit's [[unit]] entry (text, functions, externals, sections)")
    p.add_argument("game")
    p.add_argument("--unit", required=True, help="unit name (as in matching.toml, or a new one with --source)")
    p.add_argument("--source", help="new unit: its source, relative to the repository root")
    p.add_argument("--include", action="append", help="new unit: include folder (repeatable)")
    p.add_argument("--compiler", help="new unit: compiler version folder (default GC/1.3.2)")
    p.add_argument("--flags", action="append", help="new unit: flag group of [flags] (repeatable; default base)")
    p.add_argument("--compare", action="store_true", help="compare, value by value, with the unit's entry")
    p.add_argument("--out", default=GEN_OUT, help=f"output folder (default {GEN_OUT})")
    p = sub.add_parser("probe-pragma", help="matched functions with and without #pragma use_lmw_stmw off")
    p.add_argument("game")
    p.add_argument("--unit", help="one unit (default: every unit)")
    p.add_argument("--versions", action="append", help="version ID (repeatable; default: every version)")
    p.add_argument("--out", default=GEN_OUT, help=f"output folder of the source copies (default {GEN_OUT})")
    p = sub.add_parser("globals-rows", help="candidate rows of the globals table for a unit (task 7)")
    p.add_argument("game")
    p.add_argument("--unit", required=True, help="unit name of matching.toml")
    p.add_argument("--compare-commit", help="compare with the rows this merge commit added or changed")
    p.add_argument("--config", help="read this copy of matching.toml instead of the game's (tests)")
    p = sub.add_parser("stripped", help="check the reconstructed stripped functions (source marks, absence from the "
                                         "original, the unit's own data at their place)")
    p.add_argument("game")
    p.add_argument("--unit", help="one unit (default: every unit that declares stripped)")
    p.add_argument("--version", help="one version ID (default: every version)")
    p.add_argument("--source", help="check and compile this copy of the unit's source instead (tests; needs --unit)")
    p.add_argument("--config", help="read this copy of matching.toml instead of the game's (tests)")
    sub.add_parser("selftest")
    args = ap.parse_args()
    if args.cmd == "selftest":
        return cmd_selftest(None, args)
    try:
        cfg = load(args.game, getattr(args, "config", None))
        return {"split": cmd_split, "compile": cmd_compile, "diff": cmd_diff, "unit": cmd_unit,
                "probe-pragma": cmd_probe_pragma, "globals-rows": cmd_globals_rows,
                "stripped": cmd_stripped}[args.cmd](cfg, args)
    except SystemExit as e:
        if not isinstance(e.code, str):
            raise
        # A message (compiler failed, missing object...) would exit 1, the code of a measured difference: 2 instead.
        print(e.code, file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
