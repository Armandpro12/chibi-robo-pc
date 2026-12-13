#!/usr/bin/env python3
"""Byte-matching check of decompiled units with the original compiler (local only; generic, parameters in
games/<game>/matching.toml).

Subcommands:
  split    <game> --version ID   split the reference objects of every unit out of the user's DOL with dtk
                                 (output: <out>/<ID>/split/, ignored by Git)
  compile  <game> --version ID [--unit NAME] [--compiler GC/x] [--extra-flag F]...
                                 compile the unit source with CodeWarrior (output: <out>/<ID>/obj/)
  diff     <game> --version ID [--unit NAME] [--show FUNCTION] [--record]
                                 compare function by function, relocated fields masked; a % per function.
                                 --record writes the result rows of this version into games/<game>/decomp/matching.tsv
  selftest                       checks the ELF reader and the masked comparison on built-in cases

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

    def relocs(self, index: int) -> dict[int, tuple[int, str]]:
        """offset in section -> (type, target symbol name) for the RELA section that applies to `index`."""
        out = {}
        for s in self.sections:
            if s["type"] == 4 and s["info"] == index:  # SHT_RELA
                for j in range(s["size"] // 12):
                    off, info, _addend = struct.unpack_from(">IIi", self.data, s["off"] + j * 12)
                    out[off] = (info & 0xFF, self.symbols[info >> 8]["name"])
        return out

    def functions(self) -> dict[str, tuple[int, int]]:
        """name -> (offset, size) of every function symbol of .text."""
        text = self.section_index(".text")
        return {s["name"]: (s["value"], s["size"]) for s in self.symbols
                if s["type"] == 2 and s["shndx"] == text and s["size"]}


def word_relocs(relocs: dict[int, tuple[int, str]], start: int, size: int) -> dict[int, tuple[int, str]]:
    """Relocations inside [start, start+size), keyed by the offset of their instruction word from `start`."""
    return {(off - start) & ~3: r for off, r in relocs.items() if start <= off < start + size}


def compare(ref: bytes, ref_rel: dict, ours: bytes, our_rel: dict, same_target) -> tuple[int, int, list[int]]:
    """Masked comparison of two function bodies. Returns (equal words, words, offsets that differ).
    A word matches when both sides have the same relocation type (or none) and the same bits outside the relocated
    field; when `same_target(a, b)` says False for the two targets, the word differs."""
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
        if (ra is None) != (rb is None) or (ra and ra[0] != rb[0]) or (ra and not same_target(ra[1], rb[1])):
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

def compile_unit(cfg: dict, unit: dict, vid: str, compiler: str | None, extra: list[str]) -> Path:
    ver = version(cfg, vid)
    comp = tool_path(cfg, "compilers", "GC_MWCC_COMPILERS") / (compiler or unit["compiler"]) / "mwcceppc.exe"
    if not comp.is_file():
        raise SystemExit(f"error: compiler not found: {comp}")
    flags = []
    for group in unit["flags"]:
        for f in cfg["flags"][group]:
            flags += shlex.split(f)
    src = ROOT / unit["source"]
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
        obj = compile_unit(cfg, u, args.version, args.compiler, args.extra_flag or [])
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


def cmd_diff(cfg: dict, args) -> int:
    vid = args.version
    col = list(cfg["versions"]).index(vid)
    rows, worst = [], 0
    report = []
    for u in units(cfg, args.unit):
        ref_path = out_dir(cfg, vid) / "split" / "obj" / obj_name(u)
        if not ref_path.is_file():
            raise SystemExit(f"error: no reference object {ref_path} (run split)")
        ours_path = compile_unit(cfg, u, vid, args.compiler, args.extra_flag or [])
        ref, ours = Elf(ref_path.read_bytes()), Elf(ours_path.read_bytes())
        rt, ot = ref.section_index(".text"), ours.section_index(".text")
        rcode, ocode = ref.section_bytes(rt), ours.section_bytes(ot)
        rrel, orel = ref.relocs(rt), ours.relocs(ot)
        rf, of = ref.functions(), ours.functions()
        unit_names = set(u["functions"])
        same = lambda a, b: a == b or a not in unit_names or b not in unit_names  # noqa: E731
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
            eq, n, bad = compare(rb, word_relocs(rrel, r0, rn), ob, word_relocs(orel, o0, on), same)
            pct = 100.0 * eq / n if n else 0.0
            status = "matched" if not bad and rn == on else f"{pct:.1f}%"
            if status != "matched":
                worst = 1
            rows.append((fname, addr, rn, on, status))
            if args.show in (fname, "all") and (bad or args.show == fname):
                ra, oa = disasm(rb, addr), disasm(ob, addr)
                report.append(f"--- {fname} (ref 0x{rn:X}, ours 0x{on:X})")
                rr, orr = word_relocs(rrel, r0, rn), word_relocs(orel, o0, on)
                for i in range(max(len(ra), len(oa))):
                    off = i * 4
                    mark = "*" if off in bad else " "
                    a = ra[i] if i < len(ra) else ""
                    b = oa[i] if i < len(oa) else ""
                    ann = f"  [{rr[off][1]}]" if off in rr else ""
                    report.append(f"{mark} {off:04X}  {a:<34}{ann:<26} | {b}")
        if args.record:
            record(cfg, vid, compiler, flags, rows)
    width = max(len(r[0]) for r in rows)
    lines = [f"{'function':<{width}}  address   ref   ours  result"]
    lines += [f"{n:<{width}}  {a:08X}  {rs:>4X}  {os_:>4X}  {s}" for n, a, rs, os_, s in rows]
    matched = sum(1 for r in rows if r[4] == "matched")
    lines.append(f"{vid}: {matched}/{len(rows)} functions matched")
    text = "\n".join(lines + report) + "\n"
    rep = out_dir(cfg, vid) / "diff.txt"
    rep.write_text(text, encoding="utf-8")
    print(text if args.show else "\n".join(lines))
    return worst


def record(cfg: dict, vid: str, compiler: str, flags: str, rows: list) -> None:
    """Rewrites this version's rows of decomp/matching.tsv (other versions' rows kept)."""
    path = ROOT / "games" / cfg["_game"] / "decomp" / "matching.tsv"
    header = ["# Byte-matching status of decompiled functions with the original compiler (tools/mwcc_match.py diff",
              "# --record), local check only: never a merge condition (the oracle is). Read by tools/decomp_progress.py.",
              "# Columns: symbol, version, address, status (matched or the % of equal words), compiler, flag groups.",
              "symbol\tversion\taddress\tstatus\tcompiler\tflags"]
    kept = []
    if path.is_file():
        for line in path.read_text(encoding="utf-8").splitlines():
            if line and not line.startswith("#") and not line.startswith("symbol\t"):
                if line.split("\t")[1] != vid:
                    kept.append(line)
    new = [f"{n}\t{vid}\t{a:08X}\t{s}\t{compiler}\t{flags}" for n, a, _, _, s in rows]
    body = sorted(kept + new, key=lambda l: (l.split("\t")[2], l.split("\t")[1]))
    path.write_text("\n".join(header + body) + "\n", encoding="utf-8")
    print(f"recorded {len(new)} rows of {vid} in {path.relative_to(ROOT)}")


# --- self-test ---------------------------------------------------------------------------------------------------

def cmd_selftest(_cfg, _args) -> int:
    same = lambda a, b: a == b  # noqa: E731
    bl_a, bl_b = struct.pack(">I", 0x48000001), struct.pack(">I", 0x4BFFFF01)  # bl, different displacements
    li = struct.pack(">I", 0x38000000)
    cases = [
        ("relocated call field masked", bl_a + li, {0: (R_PPC_REL24, "f")}, bl_b + li, {0: (R_PPC_REL24, "f")},
         (2, [])),
        ("other target in the unit", bl_a, {0: (R_PPC_REL24, "f")}, bl_b, {0: (R_PPC_REL24, "g")}, (0, [0])),
        ("reloc on one side only", bl_a, {0: (R_PPC_REL24, "f")}, bl_a, {}, (0, [0])),
        ("opcode differs", li, {}, struct.pack(">I", 0x38000001), {}, (0, [0])),
        ("sda21 base register masked", struct.pack(">I", 0x80600000), {0: (R_PPC_EMB_SDA21, "x")},
         struct.pack(">I", 0x806D1234), {0: (R_PPC_EMB_SDA21, "x")}, (1, [])),
        ("length differs", li + li, {}, li, {}, (1, [4])),
    ]
    ok = True
    for name, a, ra, b, rb, want in cases:
        eq, _, bad = compare(a, ra, b, rb, same)
        good = (eq, bad) == want
        ok &= good
        print(f"{'ok ' if good else 'BAD'} {name}: equal {eq}, differ {bad}")
    print("selftest:", "passed" if ok else "FAILED")
    return 0 if ok else 1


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
