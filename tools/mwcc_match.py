#!/usr/bin/env python3
"""Byte-matching check of decompiled units with the original compiler (local only; generic, parameters in
games/<game>/matching.toml).

Subcommands:
  split    <game> --version ID   split the reference objects of every unit out of the user's DOL with dtk
                                 (output: <out>/<ID>/split/, ignored by Git)
  compile  <game> --version ID [--unit NAME] [--compiler GC/x] [--extra-flag F]...
                                 compile the unit source with CodeWarrior (output: <out>/<ID>/obj/)
  diff     <game> --version ID [--unit NAME] [--source FILE] [--show FUNCTION] [--record]
                                 compare function by function; a % per function. A relocated field is masked, but
                                 the relocation itself must match: same type, same target resolved to its address
                                 in the version, same addend (a target that cannot be resolved is a difference).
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
                                 --source compiles another copy of the unit's source (counter-tests).
                                 --record writes the result rows of this version into games/<game>/decomp/matching.tsv
  selftest                       checks the ELF reader and the comparison on built-in cases

The compiled objects, the split objects and the DOL never leave the output folder (all ignored by Git).
Exit code: 0 ok (diff: every function at 100 %), 1 a function differs, 2 usage or tool error.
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
                                             type=info & 0xF, shndx=shndx))

    def _str(self, base: int, off: int) -> str:
        end = self.data.index(b"\0", base + off)
        return self.data[base + off:end].decode("latin-1")

    def section_index(self, name: str) -> int:
        for i, s in enumerate(self.sections):
            if s["name"] == name:
                return i
        raise KeyError(name)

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
    """Same type, same resolved target, same addend; an unresolved target on either side never matches."""
    return ra[0] == rb[0] and ra[1] is not None and rb[1] is not None and ra[1] == rb[1] and ra[2] == rb[2]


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

def load(game: str) -> dict:
    path = ROOT / "games" / game / "matching.toml"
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


# --- split ---------------------------------------------------------------------------------------------------------

def cmd_split(cfg: dict, args) -> int:
    vid = args.version
    ver = version(cfg, vid)
    out = out_dir(cfg, vid)
    conf = out / "config"
    conf.mkdir(parents=True, exist_ok=True)
    by_addr = {}
    for u in cfg["unit"]:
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
    for u in cfg["unit"]:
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
    for u in cfg["unit"]:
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
    col = list(cfg["versions"]).index(vid)
    ver = version(cfg, vid)
    names = read_map(ROOT / ver["map"]) if ver.get("map") else {}
    funcs = {n: a[col] for n, a in unit["functions"].items()}
    externals = {n: a[col] for n, a in unit.get("externals", {}).items()}
    places = {n: a[col] for n, a in unit.get("sections", {}).items()}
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


def own_data_bytes(ours: Elf, idx: int, sym: dict, resolve) -> bytes | None:
    """An own data object's bytes with its relocations applied (absolute 32-bit only); None if one is not resolved."""
    v, n = sym["value"], sym["size"]
    want = bytearray(ours.section_bytes(idx)[v:v + n])
    for off, (t, target, add) in ours.relocs(idx).items():
        if v <= off < v + n:
            a = resolve(target)
            if t != R_PPC_ADDR32 or a is None:
                return None
            struct.pack_into(">I", want, off - v, (a + add) & 0xFFFFFFFF)
    return bytes(want)


def place_own_data(cfg: dict, unit: dict, vid: str, ours: Elf, dol: bytes) -> tuple[dict, dict]:
    """Where the DOL has each own data object of our object: ({(section, offset): address}, {(section, offset): (name,
    address or None, size, status)}). An object is at its place (section start + offset) or, when the original laid the
    section out in another order, found by content in that section (4-aligned, not over an object already placed;
    the largest first, so that a short one such as an empty string does not take another's place); its relocations
    must resolve first (to functions, externals or objects already placed), so the search runs until nothing more is
    placed."""
    col = list(cfg["versions"]).index(vid)
    places = {n: a[col] for n, a in unit.get("sections", {}).items()}
    ends = {n: a[col] for n, a in unit.get("section_ends", {}).items()}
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
                want = own_data_bytes(ours, idx, sym, resolve)
                if want is None:
                    continue
                base, n = places[ours.sections[idx]["name"]], sym["size"]
                taken = used.setdefault(idx, [])
                free = lambda a: all(a + n <= u0 or u1 <= a for u0, u1 in taken)  # noqa: E731
                at = base + sym["value"]
                if dol_bytes(dol, at, n) == want and free(at):
                    hits = [at]
                else:
                    window = ours.sections[idx]["size"] + 0x40
                    # The unit's own end of the section, when externs of the unit (game tables) lie between its objects.
                    end = ends.get(ours.sections[idx]["name"])
                    if end is not None:
                        window = max(window, end - base)
                    hits = [a for a in range(base, base + window - n + 1, 4) if free(a) and dol_bytes(dol, a, n) == want]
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
            got = own_data_bytes(ours, idx, sym, resolve)
            status[key] = (sym["name"], at, sym["size"],
                           "relocation unresolved" if got is None else "not found in the original's section")
    return placed, status


def ref_resolver(cfg: dict, vid: str, unit: dict, ref: Elf):
    """Address of a symbol of the reference object: in its .text (the unit's start), else dtk's symbols of the
    version (the copy dtk rewrote during split)."""
    names = read_dtk_symbols(out_dir(cfg, vid) / "config" / "symbols.txt")
    text, start = ref.section_index(".text"), unit["text"][vid][0]

    def resolve(sym: dict) -> int | None:
        if sym["shndx"] == text:
            return start + sym["value"]
        return names.get(sym["name"]) if sym["shndx"] == 0 else None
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
    nrel = unresolved = 0
    for u in units(cfg, args.unit):
        ref_path = out_dir(cfg, vid) / "split" / "obj" / obj_name(u)
        if not ref_path.is_file():
            raise SystemExit(f"error: no reference object {ref_path} (run split)")
        ours_path = compile_unit(cfg, u, vid, args.compiler, args.extra_flag or [], args.source)
        ref, ours = Elf(ref_path.read_bytes()), Elf(ours_path.read_bytes())
        rt, ot = ref.section_index(".text"), ours.section_index(".text")
        rcode, ocode = ref.section_bytes(rt), ours.section_bytes(ot)
        rrel, orel = ref.relocs(rt), ours.relocs(ot)
        rf, of = ref.functions(), ours.functions()
        placed, data_status = place_own_data(cfg, u, vid, ours, (ROOT / version(cfg, vid)["dol"]).read_bytes())
        rres, ores = ref_resolver(cfg, vid, u, ref), our_resolver(cfg, u, vid, ours, placed)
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
                note = lambda r: (f"  [{r[3]}+0x{r[2]:X}={'?' if r[1] is None else f'{r[1]:08X}'}]"  # noqa: E731
                                  if r else "")
                for i in range(max(len(ra), len(oa))):
                    off = i * 4
                    mark = "*" if off in bad else " "
                    a = ra[i] if i < len(ra) else ""
                    b = oa[i] if i < len(oa) else ""
                    report.append(f"{mark} {off:04X}  {a:<32}{note(rr.get(off)):<36} | {b:<32}{note(orr.get(off))}")
        data_rows += check_data(cfg, u, vid, ours, data_status)
        if args.record:
            record(cfg, vid, compiler, flags, rows)
    width = max(len(r[0]) for r in rows)
    lines = [f"{'function':<{width}}  address   ref   ours  result"]
    lines += [f"{n:<{width}}  {a:08X}  {rs:>4X}  {os_:>4X}  {s}" for n, a, rs, os_, s in rows]
    matched = sum(1 for r in rows if r[4] == "matched")
    lines.append(f"{vid}: {matched}/{len(rows)} functions matched; {nrel} relocations compared by target "
                 f"address and addend (both objects), {unresolved} unresolved")
    lines += [f"data {n:<{width - 5}}  {a:08X}  {sz:>4X}        {s}" for n, a, sz, s in data_rows]
    dmatched = sum(1 for r in data_rows if r[3] == "matched")
    dmoved = sum(1 for r in data_rows if r[3].startswith("moved"))
    lines.append(f"{vid}: {dmatched}/{len(data_rows)} own data objects matched at their place, {dmoved} matched by "
                 f"content at another place (layout differs)")
    if dmatched != len(data_rows):
        worst = 1
    text = "\n".join(lines + report) + "\n"
    rep = out_dir(cfg, vid) / "diff.txt"
    rep.write_text(text, encoding="utf-8")
    print(text if args.show else "\n".join(lines))
    return worst


def record(cfg: dict, vid: str, compiler: str, flags: str, rows: list) -> None:
    """Rewrites this version's rows of the compared functions in decomp/matching.tsv (the rows of other versions and
    of other units kept), with LF line ends."""
    path = ROOT / "games" / cfg["_game"] / "decomp" / "matching.tsv"
    header = ["# Byte-matching status of decompiled functions with the original compiler (tools/mwcc_match.py diff",
              "# --record), local check only: never a merge condition (the oracle is). Read by tools/decomp_progress.py.",
              "# Columns: symbol, version, address, status (matched or the % of equal words), compiler, flag groups.",
              "symbol\tversion\taddress\tstatus\tcompiler\tflags"]
    kept, names = [], {n for n, *_ in rows}
    if path.is_file():
        for line in path.read_text(encoding="utf-8").splitlines():
            if line and not line.startswith("#") and not line.startswith("symbol\t"):
                cols = line.split("\t")
                if cols[1] != vid or cols[0] not in names:
                    kept.append(line)
    new = [f"{n}\t{vid}\t{a:08X}\t{s}\t{compiler}\t{flags}" for n, a, _, _, s in rows]
    body = sorted(kept + new, key=lambda l: (l.split("\t")[2], l.split("\t")[1]))
    path.write_bytes(("\n".join(header + body) + "\n").encode("utf-8"))
    print(f"recorded {len(new)} rows of {vid} in {path.relative_to(ROOT)}")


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
    sub.add_parser("selftest")
    args = ap.parse_args()
    if args.cmd == "selftest":
        return cmd_selftest(None, args)
    cfg = load(args.game)
    return {"split": cmd_split, "compile": cmd_compile, "diff": cmd_diff}[args.cmd](cfg, args)


if __name__ == "__main__":
    sys.exit(main())
