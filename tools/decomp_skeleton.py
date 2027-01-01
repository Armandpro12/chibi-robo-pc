#!/usr/bin/env python3
"""Skeleton of a decompilation unit (stage 2): everything a batch writes by hand before the first function body, set
up by a script from the game's tables (generic; parameters in games/<game>/: matching.toml, game.toml, the version
maps, the transposition report, the globals table, the functions table).

Usage:
  py -3 tools/decomp_skeleton.py <game> --unit NAME [--text START END] [--out DIR | --in-place]
                                 [--flags GROUP]... [--compiler GC/x] [--like UNIT] [--no-drafts]
                                 [--coddog DIR] [--with-cbr DIR] [--check] [--config COPY --table COPY]
  py -3 tools/decomp_skeleton.py <game> --unit NAME --derive [--config COPY] [--out DIR]
  py -3 tools/decomp_skeleton.py --self-test

NAME: the original unit's path as dtk names it (e.g. src/engine/list.c). Its code bounds, in the reference
version (game.toml [decomp] reference): --text (hexadecimal, [START, END)), else the dtk splits.txt of the game
([symbols] dtk_dir). A unit found in neither is refused (exit 2): bounds are never guessed. An entry of the unit
already in matching.toml is NEVER read to build the skeleton (only by --check, to compare): the nearest unit, whose
prelude and flags are taken, is another one (--like the unit itself is refused).

What it writes (default: build/skeleton/<stem>/, ignored by Git; --out DIR: a folder inside this checkout,
relative to its root, else refused (exit 2); --in-place: into this checkout, refusing any file,
matching.toml entry or functions table row (same name, or same address of a version) that already exists; never a
commit; --config/--table: copies of matching.toml and of the functions table to read, and append to with --in-place,
instead of the game's):
  tree/<decomp dir>/src/<NAME>     the source: the prelude of the nearest unit of matching.toml (its preprocessor
                                   lines only: same zone, same compiler pragmas), the unit's header, the list of the
                                   functions it calls and of the data it reads (both versions), one stub per function
                                   (a body that compiles under both compilers) and its draft under `#if 0`
  tree/.../<stem>_exports.cpp      clang companion: the globals table rows the original code reaches (gc::global,
                                   gc::guest_function), the unit included in a namespace, one GC_DECOMP_EXPORT a row.
                                   Namespace and export names that are C or C++ keywords get a prefix (the nearest
                                   unit's namespace prefix, e.g. <prefix>_class)
  tree/.../<stem>.h                the unit's header of this checkout when it has one (copied, so that the original
                                   compiler finds it next to the source), else a minimal one
  functions-rows.tsv               rows of the functions table: proposed name, module, addresses of every version, size,
                                   status `disabled`, pal_oracle `-`
  matching-unit.toml               the [[unit]] entry: zone flags and compiler of the nearest unit, text and functions of
                                   every version; externals and sections left TODO (SKELETON_TODO comments),
                                   with [hypothesis] candidates in those comments (never values): per data
                                   section, the lowest address the original code references there; per
                                   referenced address with no name in the version maps, an external to name or
                                   the unit's own data. --derive derives them
  matching.toml, functions.tsv     copies of the game's tables with the generated entry and rows in place of the
                                   unit's (for the checks below; never copied back)
  drafts/<function>.<angle>.<ID>.c every draft, per version
  report.txt                       bounds, functions, references, drafts, parity of the versions, TODO list

Drafts, in this order (licence rule of the project): `sister` (the body of a function coddog finds >= 98.5 % alike and
that matching.tsv records `matched` in that version, from this repository's sources), then `m2c` (the reference object
split out of the user's DOL by dtk, disassembled by dtk, decompiled by external/m2c). A draft is a starting point to
rewrite, marked as such; m2c output is never to be committed as is. Markers (SKELETON_MARKERS below): each stub
carries SKELETON_STUB, each draft (sister, m2c, cbr) SKELETON_DRAFT, an m2c draft "m2c draft" too, every TODO the
skeleton writes (source, header, companion, matching.toml entry, --derive's entry) SKELETON_TODO in place of TODO;
tools/decomp_checks.py (check `skeleton`) refuses a tracked file of the decompiled sources that still holds one.
`cbr` (--with-cbr DIR: a body from that folder's src/<NAME>) is off by default and is never read otherwise.

--check (build mode): compiles the source with the original compiler in every version (tools/mwcc_match.py diff, the
copies of the tables), the companion with clang-cl /Zs, reads the copy of the functions table with
tools/decomp_progress.py, and compares the skeleton with the unit's files and rows of this checkout when it has them.

--derive (once every body is written): the unit's entry of matching.toml (or of the --config copy, e.g. the one a
skeleton wrote into its output folder) is derived again by tools/mwcc_match.py's generate_unit, in this process: text,
functions, externals and sections from the compiled object paired with the original's, in every version. Written to
<out>/<stem>/derived-unit.toml (default build/skeleton/<stem>/), compared with the entry, never written into a table.
Refused (exit 2, nothing written) while the source holds a SKELETON_STUB: a stub compiles to a lone blr that no
original takes, so its function, its references and its data would be left out with no TODO. Refused too (exit 2, no
entry written) when a function fits several originals (ambiguous placement), and on a tool error of mwcc_match.py (the
compiler failed, an object with no .text section, dtk split failed). Exit 0: derived with no TODO; 1: derived
with TODOs left (names, section_ends, ...). Not with --in-place nor --check.

--check decides "compiled" from the output of mwcc_match.py diff (its table of functions present, no "failed on"),
never from its exit code alone (1 means both "a function differs" and "the compiler failed").

Generic: every parameter comes from games/<game>/. What is fixed is the GameCube decompilation frame every tool of
tools/ shares: module "dol" of the functions table (as tools/decomp_functions.py), gc::global / gc::guest_function /
GC_DECOMP_EXPORT of runtime/core/decomp (as tools/decomp_companion.py), external/m2c and external/coddog.

Exit code: 0 done (and every check passed), 1 a check failed, 2 usage error or unknown unit."""
from __future__ import annotations

import argparse
import contextlib
import io
import re
import subprocess
import sys
import tomllib
from itertools import zip_longest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import decomp_common as dc  # noqa: E402
import decomp_functions as df  # noqa: E402
import decomp_globals as dg  # noqa: E402
import mwcc_match as mm  # noqa: E402
import toolchain as tc  # noqa: E402

THRESHOLD = "0.985"  # coddog sister threshold (the one tests/outils/classer_nonmatching.py uses)
RESERVED = {"assert", "panic", "main", "new", "delete", "init"}  # too generic for an export name alone
# Keywords and alternative tokens of C++20 ([lex.key], [lex.digraph]) and of C (C11 6.4.1, C23 additions): never an
# identifier the skeleton writes (namespace, export name).
KEYWORDS = frozenset("""
alignas alignof and and_eq asm auto bitand bitor bool break case catch char char8_t char16_t char32_t class compl
concept const consteval constexpr constinit const_cast continue co_await co_return co_yield decltype default delete do
double dynamic_cast else enum explicit export extern false float for friend goto if inline int long mutable namespace
new noexcept not not_eq nullptr operator or or_eq private protected public register reinterpret_cast requires return
short signed sizeof static static_assert static_cast struct switch template this thread_local throw true try typedef
typeid typename union unsigned using virtual void volatile wchar_t while xor xor_eq restrict typeof typeof_unqual
_Alignas _Alignof _Atomic _BitInt _Bool _Complex _Decimal32 _Decimal64 _Decimal128 _Generic _Imaginary _Noreturn
_Static_assert _Thread_local""".split())
# Markers of what the skeleton writes and a commit may not keep (tools/decomp_checks.py, check `skeleton`, refuses a
# tracked file of the decompiled sources or the game's matching.toml holding one): the stub of each function, every
# draft under #if 0 whatever its source (a sister body is not reviewed for the unit either), an m2c draft's own marker
# on top, each [hypothesis] candidate of the matching.toml entry's TODO comments (an address nobody checked), and
# TODO_MARKER, which every TODO the skeleton writes carries in place of a plain TODO (source, header, companion, the
# matching.toml entry, the entry --derive writes): a human's own `TODO` stays allowed.
STUB_MARKER = "SKELETON_STUB"
DRAFT_MARKER = "SKELETON_DRAFT"
M2C_MARKER = "m2c draft"
CANDIDATE_MARKER = "[hypothesis] candidate"
TODO_MARKER = "SKELETON_TODO"
SKELETON_MARKERS = (STUB_MARKER, DRAFT_MARKER, M2C_MARKER, CANDIDATE_MARKER, TODO_MARKER)
CORE_PRELUDE = re.compile(r'^\s*#\s*(if|ifdef|ifndef|else|elif|endif|pragma|include\s+"decomp/)')


# --- pure helpers (self-tested) -------------------------------------------------------------------------------------

def snake(symbol: str) -> str:
    """Export name proposed for a symbol: words split at a lower-to-upper change, lower case (LIB_DObjSetCurrent ->
    lib_dobj_set_current)."""
    if re.fullmatch(r"(fn|lbl)_[0-9A-Fa-f]{8}", symbol):
        return symbol  # an automatic name stays visible as such (decomp_progress counts it)
    s = re.sub(r"(?<=[a-z0-9])(?=[A-Z])", "_", symbol.strip("_"))
    return re.sub(r"_+", "_", s).lower()


def prelude_lines(source: str, own_header: str) -> list[str]:
    """Preprocessor lines of a unit's prelude (before its first declaration), comments and its own header left out."""
    out, in_comment = [], False
    for line in source.splitlines():
        stripped = line.strip()
        if in_comment:
            in_comment = "*/" not in stripped
            continue
        if stripped.startswith("/*"):
            in_comment = "*/" not in stripped
            continue
        if not stripped or stripped.startswith("//"):
            continue
        if not stripped.startswith("#"):
            break
        if re.match(rf'#\s*include\s+"{re.escape(own_header)}"', stripped):
            continue
        if CORE_PRELUDE.match(stripped):
            out.append(stripped)
        if stripped.startswith('#include "decomp/'):
            break  # the core include closes the shared prelude; what follows is the unit's own
    return out


def remove_unit_block(text: str, name: str) -> str:
    """matching.toml text without the [[unit]] block of `name` (from its [[unit]] line to the next one)."""
    parts = re.split(r"(?m)^(?=\[\[unit\]\])", text)
    keep = [p for p in parts if not re.match(rf'\[\[unit\]\]\s*\nname\s*=\s*"{re.escape(name)}"', p)]
    return "".join(keep)


def function_definition(text: str, name: str) -> str | None:
    """Text of the top-level definition of `name` in a C source (its signature line to its closing brace)."""
    m = re.search(rf"(?m)^[A-Za-z_][^;{{}}\n]*?\b{re.escape(name)}\s*\([^;{{}}]*\)\s*\{{", text)
    if not m:
        return None
    depth, i = 0, m.end() - 1
    while i < len(text):
        depth += {"{": 1, "}": -1}.get(text[i], 0)
        if depth == 0:
            return text[m.start():i + 1]
        i += 1
    return None


def companion_namespace(ids: list[str], stem: str, near_prefix: str | None) -> str:
    """Namespace of the clang companion: <common prefix of the export names>_<stem>, else the stem; a C/C++ keyword
    (a unit named class.c) gets the nearest unit's namespace prefix, else "unit"."""
    first = {i.split("_")[0] for i in ids}
    ns = f"{first.pop()}_{stem}" if len(first) == 1 and not ids[0].startswith(stem) else stem
    return f"{near_prefix or 'unit'}_{ns}" if ns in KEYWORDS else ns


def mwcc_compiled(output: str, vid: str) -> bool:
    """Did tools/mwcc_match.py diff compile the unit? Its table summary is there and the compiler did not fail. The
    output decides, not the exit code (2 for a compiler or tool failure since fix-mwcc-exit-code, 1 before it)."""
    return "failed on " not in output and re.search(rf"(?m)^{re.escape(vid)}: \d+/\d+ functions matched", output) is not None


def table_conflicts(rows: list[str], table_text: str, naddr: int) -> list[str]:
    """Rows of `rows` (functions table lines) whose name, or address in one version column, is already in the table."""
    names, addrs = set(), set()
    for ln in table_text.splitlines():
        p = ln.split("\t")
        if ln.startswith("#") or len(p) < 2 + naddr:
            continue
        names.add(p[0])
        addrs |= {(p[1], i, a.upper()) for i, a in enumerate(p[2:2 + naddr]) if a != "-"}
    out = []
    for ln in rows:
        p = ln.split("\t")
        hit = [f"name {p[0]}"] if p[0] in names else []
        hit += [f"address {a}" for i, a in enumerate(p[2:2 + naddr]) if (p[1], i, a.upper()) in addrs]
        if hit:
            out.append(f"{p[0]}: " + ", ".join(hit))
    return out


def sizes_text(game: "Game", f: dict) -> str:
    """Size of a function for a report: one number, or one per version when they differ."""
    if len(set(f["size"].values())) == 1:
        return f"0x{f['size'][game.ref]:X}"
    return ", ".join(f"{v} 0x{s:X}" for v, s in f["size"].items())


def strip_addresses(text: str) -> str:
    """Draft text with every 8-digit hexadecimal address masked (parity of two versions' drafts)."""
    return re.sub(r"[ \t]+", " ", re.sub(r"(?i)(0x)?[0-9a-f]{8}", "<addr>", text))


def candidates(refs: dict[str, list[dict]], vids: list[str], names: dict[str, dict[int, str]]) -> tuple[dict, list]:
    """[hypothesis] values for the entry's sections and externals, from the original code's references alone (no body
    needed). Sections: {section: [lowest address the code references there, per version]} (data sections only; right
    when the unit's own data comes first in the section). Externals: [(section, [address per version], function)], one
    per referenced address with no name in the version map: either an external, whose name is the source's, or the
    unit's own data. Versions are paired by position when their lists have the same shape, else listed apart."""
    secs: dict[str, list] = {}
    for col, v in enumerate(vids):
        for r in refs[v]:
            s = r.get("section")
            if r["kind"] == "data" and s and s != ".text":
                row = secs.setdefault(s, [None] * len(vids))
                row[col] = r["address"] if row[col] is None else min(row[col], r["address"])
    unnamed = {v: [r for r in refs[v] if r["address"] not in names[v] and (r["kind"] == "call" or r.get("section"))]
               for v in vids}
    where = lambda r: ".text" if r["kind"] == "call" else r["section"]  # noqa: E731
    shapes = {tuple(where(r) for r in rs) for rs in unnamed.values()}
    ext = []
    if len(shapes) == 1:
        for col_refs in zip(*(unnamed[v] for v in vids)):
            ext.append((where(col_refs[0]), [r["address"] for r in col_refs], col_refs[0]["function"]))
    else:
        for col, v in enumerate(vids):
            for r in unnamed[v]:
                ext.append((where(r), [r["address"] if i == col else None for i in range(len(vids))], r["function"]))
    return dict(sorted(secs.items())), ext


def hexrow(row: list) -> str:
    return "[" + ", ".join("-" if a is None else f"0x{a:08X}" for a in row) + "]"


CANDIDATE = re.compile(r"(?m)^# " + TODO_MARKER + r" (?:sections\.(?P<sec>\S+)|externals): " + re.escape(CANDIDATE_MARKER)
                       + r" \[(?P<row>[^\]]*)\]")


def parse_candidates(entry_text: str) -> tuple[dict, list]:
    """The candidates of a skeleton's [[unit]] entry, read back from its TODO comments: ({section: row}, [row])."""
    secs, ext = {}, []
    for m in CANDIDATE.finditer(entry_text):
        row = [None if x.strip() == "-" else int(x, 16) for x in m.group("row").split(",")]
        if m.group("sec"):
            secs[m.group("sec")] = row
        else:
            ext.append(row)
    return secs, ext


# --- tables ---------------------------------------------------------------------------------------------------------

class Game:
    def __init__(self, game: str, config: str | None = None, table: str | None = None):
        self.name = game
        self.config = Path(config).resolve() if config else ROOT / "games" / game / "matching.toml"
        self.cfg = mm.load(game, str(self.config))
        self.gcfg, self.ref, self.trans = mm.game_tables(game)
        self.vids = list(self.cfg["versions"])
        self.maps = {v: mm.read_map(ROOT / self.cfg["versions"][v]["map"]) for v in self.vids}
        self.names = {v: {a: n for n, a in m.items()} for v, m in self.maps.items()}
        self.globals = dg.read_table(self.gcfg)
        dec = self.gcfg.get("decomp", {})
        self.decomp_dir = self.gcfg["_dir"] / dec.get("dir", "decomp")
        self.table = Path(table).resolve() if table else self.gcfg["_dir"] / dec["functions"]

    def bounds(self, unit: str, text: list[str] | None) -> tuple[int, int] | None:
        if text:
            return int(text[0], 16), int(text[1], 16)
        d = self.gcfg.get("symbols", {}).get("dtk_dir")
        splits = ROOT / d / "splits.txt" if d else None
        if splits and splits.is_file():
            cur = None
            for line in splits.read_text(encoding="utf-8").splitlines():
                if line and not line[0].isspace():
                    cur = line.rstrip(":")
                elif cur == unit and (m := re.match(r"\s*\.text\s+start:0x([0-9A-Fa-f]+)\s+end:0x([0-9A-Fa-f]+)", line)):
                    return int(m.group(1), 16), int(m.group(2), 16)
        return None

    def functions(self, start: int, end: int, todos: list[str]) -> list[dict]:
        """The reference version's functions in [start, end), with their address in every version."""
        other = next(iter(self.trans.values()), {})
        known = {v: df.known_entries(self.gcfg, v) for v in self.trans}
        out = []
        for a in sorted(x for x in other if start <= x < end):
            t = other[a]
            f = dict(name=self.names[self.ref].get(a, f"fn_{a:08X}"), size=dict.fromkeys(self.vids, t.ref_size), addr={self.ref: a})
            for v in self.trans:
                target, how = dc.paired_address(a, known[v].trans, known[v].gaps_by_ref)
                gap = known[v].gaps_by_ref.get(a) if how.startswith("gap-") else None
                sizes = {gap.size} if gap else {s for s in known[v].sizes.get(("dol", target), {}).values() if s}
                f["addr"][v] = target
                if target is None or len(sizes) != 1 or None in sizes or 0 in sizes:
                    todos.append(f"{f['name']}: no established {v} address and size ({how})")
                    f["addr"][v] = None
                    continue
                f["size"][v] = sizes.pop()
                if self.names[v].get(target, f["name"]) != f["name"]:
                    todos.append(f"{f['name']}: {v} map names {target:08X} {self.names[v][target]}")
                if f["size"][v] != t.ref_size:
                    todos.append(f"{f['name']}: 0x{f['size'][v]:X} bytes in {v}, 0x{t.ref_size:X} in {self.ref}: write "
                                 "the difference with a version condition")
            if f["name"].startswith("fn_"):
                todos.append(f"{f['name']}: automatic name (no name in the {self.ref} map): name it")
            out.append(f)
        if out and out[-1]["addr"][self.ref] + out[-1]["size"][self.ref] != end:
            todos.append(f"text end {end:08X} is not the end of the last function "
                         f"({out[-1]['addr'][self.ref] + out[-1]['size'][self.ref]:08X})")
        return out

    def nearest_unit(self, unit: str, start: int, like: str | None) -> dict | None:
        """Unit of matching.toml whose prelude and flags the skeleton takes: --like, else the closest one by code
        address in the reference version. Never `unit` itself (its entry is never read to build its skeleton)."""
        units = [u for u in self.cfg.get("unit", []) if u["name"] != unit]
        if like:
            return next((u for u in units if u["name"] == like), None)
        cand = [u for u in units if self.ref in u.get("text", {})]
        return min(cand, key=lambda u: min(abs(u["text"][self.ref][0] - start), abs(u["text"][self.ref][1] - start)),
                   default=None)

    def global_at(self, vid: str, address: int):
        return next((r for r in self.globals if r.addresses.get(vid) == address), None)


def references(game: Game, funcs: list[dict], todos: list[str]) -> dict[str, list[dict]]:
    """Per version: the calls out of the unit and the data the original code of its functions reads or takes."""
    out = {}
    for v in game.vids:
        lay = dg.layout(game.gcfg, dg._disc_root(game.gcfg, v) / game.gcfg["code"]["dol"])
        starts = {f["addr"][v] for f in funcs if f["addr"].get(v)}
        refs = []
        for f in funcs:
            a = f["addr"].get(v)
            if a is None:
                continue
            for r in dg.branch_references(lay, a, f["size"][v]):
                if r.address in starts or a <= r.address < a + f["size"][v]:
                    continue
                name = game.names[v].get(r.address, f"fn_{r.address:08X}")
                if not mm.RUNTIME_HELPER.match(name):
                    refs.append(dict(kind="call", name=name, address=r.address, function=f["name"]))
            for r in dg.references(lay, a, f["size"][v]):
                row = game.global_at(v, r.address)
                name = row.name if row else game.names[v].get(r.address, f"{lay.section_of(r.address)}:{r.address:08X}")
                refs.append(dict(kind="data", name=name, address=r.address, function=f["name"], row=row,
                                 section=lay.section_of(r.address), how=r.text))
        seen, uniq = set(), []
        for r in refs:
            if (r["kind"], r["address"]) not in seen:
                seen.add((r["kind"], r["address"]))
                uniq.append(r)
        out[v] = uniq
    shapes = {v: [(r["kind"], strip_addresses(r["name"]) if r.get("row") or r["kind"] == "call" else r["section"])
                  for r in rs]
              for v, rs in out.items()}
    if len({tuple(s) for s in shapes.values()}) > 1:
        todos.append("references differ between the versions: " + "; ".join(f"{v} {len(s)}" for v, s in shapes.items()))
    return out


# --- drafts ---------------------------------------------------------------------------------------------------------

def matched_rows(game: Game) -> dict[tuple[str, int], str]:
    path = game.decomp_dir / "matching.tsv"
    out = {}
    if path.is_file():
        for line in path.read_text(encoding="utf-8").splitlines():
            p = line.split("\t")
            if len(p) >= 4 and not line.startswith("#") and p[3] == "matched" and re.fullmatch(r"[0-9A-Fa-f]{8}", p[2]):
                out[(p[1], int(p[2], 16))] = p[0]
    return out


def sister_draft(game: Game, cdir: Path, vid: str, addr: int, matched: dict) -> tuple[str, str] | None:
    """(draft, note) from the best matched coddog sister of the function at `addr`, or None."""
    vdir, exe = cdir / vid, ROOT / "external/coddog/bin/coddog.exe"
    if not (vdir / "map.txt").is_file() or not exe.is_file():
        return None
    by_addr, by_name = {}, {}
    for line in (vdir / "map.txt").read_text().splitlines():
        a, _, n = line.split()[:3]
        by_addr[int(a, 16)], by_name[n] = n, int(a, 16)
    if addr not in by_addr:
        return None
    res = subprocess.run([str(exe), "match", by_addr[addr], "-t", THRESHOLD], cwd=vdir, capture_output=True, text=True)
    for line in res.stdout.splitlines():
        m = re.match(r"\s*([\d.]+)% - (\S+)", re.sub(r"\x1b\[[0-9;]*m", "", line))
        if not m or (vid, by_name.get(m.group(2), -1)) not in matched:
            continue
        sym = matched[(vid, by_name[m.group(2)])]
        unit = next((u for u in game.cfg["unit"] if sym in u["functions"]), None)
        if unit is None:
            continue
        body = function_definition((ROOT / unit["source"]).read_text(encoding="utf-8"), sym)
        if body:
            return body, f"sister {sym} ({unit['name']}, coddog {m.group(1)} %, matched {vid})"
    return None


def m2c_drafts(game: Game, unit: dict, funcs: list[dict], work: Path, header: Path | None, log: list[str]) -> dict:
    """{(function, version): draft}: dtk splits the reference object out of the version's DOL, disassembles it, and
    external/m2c decompiles each function (with the unit's header as context when it has one)."""
    m2c = ROOT / "external/m2c"
    py = m2c / ".venv/Scripts/python.exe"
    if not py.is_file():
        py = Path(sys.executable)
    out = {}
    gen = dict(game.cfg, unit=[unit], toolchain=dict(game.cfg["toolchain"], out=str((work / "matching").relative_to(ROOT))))
    dtk = mm.tool_path(game.cfg, "dtk", "GC_DTK")
    ctx = None
    if header is not None and (clang := tc.find_clang_cl()):
        pre = subprocess.run([str(clang), "/nologo", "/E", "/TC", "-D__MWERKS__", "-DM2C", f"/I{ROOT / 'runtime/core'}",
                              f"/I{header.parent}", str(header)], capture_output=True, text=True)
        if pre.returncode == 0:
            text = re.sub(r"__attribute__\s*\(\(.*?\)\)", "", pre.stdout)
            text = re.sub(r"(?m)^\s*#.*$", "", text)
            ctx = work / "m2c-context.h"
            ctx.write_text(text, encoding="utf-8")
    for v in game.vids:
        with contextlib.redirect_stdout(io.StringIO()):
            if mm.cmd_split(gen, argparse.Namespace(version=v)) != 0:
                log.append(f"m2c {v}: dtk split failed ({work / 'matching' / v / 'split.log'})")
                continue
        obj = work / "matching" / v / "split" / "obj" / mm.obj_name(unit)
        asm = work / "asm" / f"{Path(unit['name']).stem}-{v}.s"
        asm.parent.mkdir(parents=True, exist_ok=True)
        r = subprocess.run([str(dtk), "--no-color", "elf", "disasm", str(obj), str(asm)], capture_output=True, text=True)
        if r.returncode or not asm.is_file():
            log.append(f"m2c {v}: dtk elf disasm failed: {(r.stderr or r.stdout)[:300]}")
            continue
        # Names of the version's map for the addresses dtk left automatic (a version without dtk symbols).
        text = re.sub(r"\b(fn|lbl)_([0-9A-F]{8})\b", lambda m: game.names[v].get(int(m.group(2), 16), m.group(0)),
                      asm.read_text(encoding="utf-8"))
        for f in funcs:
            m = re.search(rf"(?ms)^\.fn {re.escape(f['name'])},.*?^\.endfn {re.escape(f['name'])}\s*$", text)
            if not m:
                log.append(f"m2c {v}: {f['name']} not in the disassembly")
                continue
            one = work / "asm" / f"{f['name']}-{v}.s"
            one.write_text(".section .text\n\n" + m.group(0) + "\n", encoding="utf-8")
            for use_ctx in ([ctx, None] if ctx else [None]):
                cmd = [str(py), str(m2c / "m2c.py"), "-t", "ppc-mwcc-c"] + (["--context", str(use_ctx)] if use_ctx else [])
                res = subprocess.run(cmd + [str(one)], capture_output=True, text=True)
                if res.returncode == 0 and res.stdout.strip():
                    out[(f["name"], v)] = res.stdout
                    break
            else:
                log.append(f"m2c {v}: {f['name']}: m2c failed: {res.stderr[:300]}")
    return out


def cbr_draft(cbr: Path, unit_name: str, name: str) -> str | None:
    """Opt-in only (--with-cbr): the definition of `name` in <cbr>/src/<unit>."""
    src = cbr / "src" / unit_name
    return function_definition(src.read_text(encoding="utf-8", errors="replace"), name) if src.is_file() else None


# --- generation -----------------------------------------------------------------------------------------------------

def build(args) -> int:
    game = Game(args.game, args.config, args.table)
    todos: list[str] = []
    bounds = game.bounds(args.unit, args.text)
    if bounds is None:
        print(f"error: unknown unit {args.unit!r}: not in the dtk splits; give its {game.ref} code bounds with --text "
              f"START END", file=sys.stderr)
        return 2
    if not re.search(r"\.(c|cpp)$", args.unit):
        print(f"error: {args.unit!r}: a unit name ends in .c or .cpp", file=sys.stderr)
        return 2
    start, end = bounds
    funcs = game.functions(start, end, todos)
    if not funcs:
        print(f"error: no function of the {game.ref} map in [{start:08X}, {end:08X})", file=sys.stderr)
        return 2
    if args.like == args.unit:
        print(f"error: --like {args.unit}: the unit's own entry is never read to build its skeleton", file=sys.stderr)
        return 2
    near = game.nearest_unit(args.unit, start, args.like)
    if near is None:
        print("error: no other unit in matching.toml to take the zone's prelude and flags from (give --like)",
              file=sys.stderr)
        return 2
    stem, folder = Path(args.unit).stem, Path(args.unit).parent
    rel_src = game.decomp_dir.relative_to(ROOT) / "src" / args.unit

    # Versions and their columns, export names, rows of the functions table.
    columns = dg.version_columns(game.gcfg)
    for f in funcs:
        base = snake(f["name"])
        f["id"] = base if base not in RESERVED and base not in KEYWORDS else f"{stem}_{base}"
    rows = []
    order = sorted(game.vids, key=lambda v: list(columns.values()).index(columns[v]) if v in columns else 0)
    for f in funcs:
        addrs = ["-" if f["addr"].get(v) is None else f"{f['addr'][v]:08X}" for v in order]
        own = [f"0x{f['size'][v]:X}" if f["size"][v] != f["size"][game.ref] else "-"
               for v in df.size_columns(game.gcfg)]
        rows.append("\t".join([f["id"], "dol", *addrs, f"0x{f['size'][game.ref]:X}", "disabled", "-",
                               *(own if any(c != "-" for c in own) else [])]))

    if args.in_place:
        work = ROOT / "build" / "skeleton" / stem
        tree = ROOT
        for p in (ROOT / rel_src, (ROOT / rel_src).with_name(stem + "_exports.cpp")):
            if p.exists():
                print(f"error: --in-place: {p.relative_to(ROOT)} exists (never overwritten)", file=sys.stderr)
                return 2
        if any(u["name"] == args.unit for u in game.cfg.get("unit", [])):
            print(f"error: --in-place: {args.unit} is already in matching.toml", file=sys.stderr)
            return 2
        clash = table_conflicts(rows, game.table.read_text(encoding="utf-8") if game.table.is_file() else "",
                                len(order))
        if clash:
            print(f"error: --in-place: already in {game.table.name} (never duplicated): " + "; ".join(clash),
                  file=sys.stderr)
            return 2
    else:
        work = (ROOT / args.out / stem).resolve() if args.out else ROOT / "build" / "skeleton" / stem
        tree = work / "tree"
    work.mkdir(parents=True, exist_ok=True)
    src_path = tree / rel_src
    src_path.parent.mkdir(parents=True, exist_ok=True)

    refs = references(game, funcs, todos)
    ref_refs = refs[game.ref]

    # Header: the unit's header of this checkout if any (copied next to the source, where the original compiler looks
    # for it), else a minimal one.
    header_rel = folder / f"{stem}.h"
    repo_header = ROOT / game.decomp_dir.relative_to(ROOT) / "src" / header_rel
    context_header = repo_header if repo_header.is_file() else None  # m2c context: a real header only
    hp = src_path.with_name(f"{stem}.h")
    if context_header is not None:
        if hp.resolve() != repo_header.resolve():
            hp.write_bytes(repo_header.read_bytes())
    else:
        guard = re.sub(r"[^A-Za-z0-9]", "_", str(header_rel)).upper()
        if not hp.exists():
            hp.write_text(f"/* Types of {args.unit} shared by {stem}{Path(args.unit).suffix} and its clang companion "
                          f"{stem}_exports.cpp\n * (skeleton of tools/decomp_skeleton.py: {TODO_MARKER} records still to write). */\n"
                          f"#ifndef {guard}\n#define {guard}\n\n#include \"decomp/gcsrc.h\"\n\n#endif\n",
                          encoding="utf-8")

    # Drafts: sister matched, then m2c (both versions); cbr only when asked.
    log: list[str] = []
    drafts: dict[str, tuple[str, str]] = {}
    per_version: dict[tuple[str, str], str] = {}
    if not args.no_drafts:
        matched = matched_rows(game)
        cdir = Path(args.coddog).resolve()  # relative to the current folder (a worktree has its own build/)
        if not (cdir / game.ref / "map.txt").is_file():
            log.append(f"sister: no coddog set-up in {cdir} (give --coddog): sister drafts skipped")
        m2c = m2c_drafts(game, dict(name=args.unit, source=str(rel_src), includes=near.get("includes", []),
                                    compiler=near["compiler"], flags=near["flags"],
                                    functions={f["name"]: [f["addr"].get(v) or 0 for v in game.vids] for f in funcs},
                                    text={v: [min(f["addr"][v] for f in funcs), max(f["addr"][v] + f["size"][v] for f in funcs)]
                                          for v in game.vids if all(f["addr"].get(v) for f in funcs)}),
                         funcs, work, context_header, log) \
            if all(all(f["addr"].get(v) for f in funcs) for v in game.vids) else {}
        (work / "drafts").mkdir(exist_ok=True)
        for f in funcs:
            for v in game.vids:
                got = None
                if f["addr"].get(v):
                    s = sister_draft(game, cdir, v, f["addr"][v], matched)
                    if s:
                        got = ("sister", s[1], s[0])
                    elif (f["name"], v) in m2c:
                        got = ("m2c", f"{M2C_MARKER}: rewrite, never commit as is", m2c[(f["name"], v)])
                    if args.with_cbr:  # opt-in only: always kept apart, chosen last
                        c = cbr_draft(Path(args.with_cbr), args.unit, f["name"])
                        if c:
                            (work / "drafts" / f"{f['name']}.cbr.{v}.c").write_text(c, encoding="utf-8")
                            if got is None:
                                got = ("cbr", f"cbr draft ({args.with_cbr}, check its licence and origin)", c)
                if got:
                    (work / "drafts" / f"{f['name']}.{got[0]}.{v}.c").write_text(got[2], encoding="utf-8")
                    per_version[(f["name"], v)] = got[0] + "\n" + got[2]
                    if v == game.ref:
                        drafts[f["name"]] = (got[1], got[2])
            if f["name"] not in drafts:
                todos.append(f"{f['name']}: no draft (no matched sister, no m2c output)")

    # Source.
    near_src = (ROOT / near["source"]).read_text(encoding="utf-8")
    prelude = prelude_lines(near_src, f"{Path(near['name']).stem}.h")
    calls = [r for r in ref_refs if r["kind"] == "call"]
    data = [r for r in ref_refs if r["kind"] == "data"]
    L = [f"/* {args.unit}: {TODO_MARKER} one paragraph on what the unit does.",
         " *",
         " * Skeleton written by tools/decomp_skeleton.py: prelude of " + near["name"] + " (nearest unit, same zone),",
         " * bounds and names from games/" + game.name + "/ (matching.toml entry, version maps). Every " + TODO_MARKER + ", stub and draft",
         " * below is to be replaced; drafts are starting points, never code to keep as is. */", ""]
    L += prelude + [f'#include "{stem}.h"', ""]
    L += ["#if GC_ORIGINAL_COMPILER",
          f"/* {TODO_MARKER} declarations, from the references of the original code (" + game.ref + "; the same in every version"
          " unless the report says otherwise):"]
    for r in calls:
        L.append(f" *   call {r['name']} ({r['address']:08X}) from {r['function']}")
    for r in data:
        rid = f", globals row {r['row'].id or r['row'].name}" if r.get("row") else ", no globals row"
        L.append(f" *   data {r['name']} ({r['section']} {r['address']:08X}{rid}) from {r['function']}")
    L += [" * Program data the unit owns (strings, tables) may be defined here under __MWERKS__ (project rule on",
          " * program data); the rest stays extern. */", "#endif", ""]
    for f in funcs:
        note, body = drafts.get(f["name"], ("", ""))
        where = ", ".join(f"{v} {f['addr'][v]:08X}" if f["addr"].get(v) else f"{v} -" for v in game.vids)
        L += [f"/* {STUB_MARKER} {TODO_MARKER} {f['name']} ({where}, {sizes_text(game, f)} bytes): stub, to rewrite from the draft "
              "below. */",
              f"void {f['name']}(void)", "{", "}", ""]
        if body:
            L += [f"#if 0 /* {DRAFT_MARKER} {note} */", body.rstrip(), "#endif", ""]
    src_path.write_text("\n".join(L), encoding="utf-8")

    # Companion.
    near_comp = (ROOT / near["source"]).with_name(Path(near["source"]).stem + "_exports.cpp")
    m = re.search(rf"(?m)^namespace (\w+?)_{re.escape(Path(near['name']).stem)}\s*\{{", near_comp.read_text(
        encoding="utf-8")) if near_comp.is_file() else None
    ns = companion_namespace([f["id"] for f in funcs], stem, m.group(1) if m else None)
    C = [f"// Clang companion of {Path(args.unit).name} (skeleton of tools/decomp_skeleton.py): binds the unit's data and",
         "// the functions it calls to guest memory and guest code, compiles the unit inside a namespace, then exports its",
         f"// functions to the gateway. {TODO_MARKER}: static_assert of the guest layout (tools/decomp_companion.py draft), types.",
         '#include "decomp/gcsrc.h"', '#include "decomp_globals.h"', "", f"namespace {ns} {{", "",
         f'#include "{stem}.h"', ""]
    for r in data:
        row = r.get("row")
        if row and row.id:
            C.append(f"constexpr gc::global<gc::array<BE(u8), 0x{row.size:X}>, global_id::{row.id}> {row.id}_global{{}};"
                     f"  // {TODO_MARKER} type ({row.name}, {row.section})")
        else:
            C.append(f"// {TODO_MARKER} {r['name']} ({r['section']} {r['address']:08X}): no globals row (mwcc_match.py globals-rows)")
    for r in calls:
        row = game.global_at(game.ref, r["address"])
        if row and row.id:
            C.append(f"constexpr gc::guest_function<global_id::{row.id}> {row.id}{{}};  // {r['name']}")
        else:
            C.append(f"// {TODO_MARKER} call {r['name']} ({r['address']:08X}): no globals row (mwcc_match.py globals-rows)")
    C += ["", f'#include "{Path(args.unit).name}"', "", f"}} // namespace {ns}", ""]
    C += [f"GC_DECOMP_EXPORT({f['id']}, {ns}::{f['name']}, gc::abi::flag_none);" for f in funcs]
    src_path.with_name(f"{stem}_exports.cpp").write_text("\n".join(C) + "\n", encoding="utf-8")

    # matching.toml entry, functions rows, table copies.
    entry = dict(name=args.unit, source=str(rel_src).replace("\\", "/"), includes=near.get("includes", []),
                 compiler=args.compiler or near["compiler"], flags=args.flags or near["flags"],
                 text={v: [funcs[0]["addr"][v], funcs[-1]["addr"][v] + funcs[-1]["size"][v]]
                       for v in game.vids if funcs[0]["addr"].get(v) and funcs[-1]["addr"].get(v)},
                 functions={f["name"]: [f["addr"].get(v) or 0 for v in game.vids] for f in funcs})
    # externals and sections stay TODO: only candidates, never values (their names are the source's; a section's
    # start is wrong when another unit's object comes first). --derive derives them once the bodies compile.
    cand_secs, cand_ext = candidates(refs, game.vids, game.names)
    unit_todos = [f"flags and compiler of the nearest unit {near['name']}: check the zone",
                  "externals: names of the source for what the unit uses and does not define "
                  "(decomp_skeleton.py --derive, once the bodies compile)",
                  "sections: where the original placed the unit's own data (decomp_skeleton.py --derive, once the "
                  "bodies compile)"]
    unit_todos += [f"sections.{s}: {CANDIDATE_MARKER} {hexrow(row)}, the lowest address the original code "
                   f"references in {s} (wrong when another unit's object comes first there)"
                   for s, row in cand_secs.items()]
    unit_todos += [f"externals: {CANDIDATE_MARKER} {hexrow(row)} ({s}, from {fn}): no name in the version maps; "
                   "an external to name from the source, or the unit's own data" for s, row, fn in cand_ext]
    unit_todos.append("section_ends, extab, extabindex, vtables: no candidate (never derived from the code's "
                      "references; mwcc_match.py diff shows what is left)")
    toml_text = mm.toml_unit(entry, game.vids, unit_todos, todo=TODO_MARKER)
    (work / "matching-unit.toml").write_text(toml_text, encoding="utf-8")
    (work / "functions-rows.tsv").write_text("\n".join(rows) + "\n", encoding="utf-8")
    if args.in_place:
        with open(game.config, "a", encoding="utf-8") as fh:
            fh.write("\n" + toml_text)
        with open(game.table, "a", encoding="utf-8") as fh:
            fh.write(f"# {args.unit} (skeleton of tools/decomp_skeleton.py): proposed names, disabled\n" + "\n".join(rows) + "\n")
    else:
        cfg_text = remove_unit_block(game.config.read_text(encoding="utf-8"), args.unit)
        out_rel = (work / "matching").relative_to(ROOT).as_posix()
        cfg_text = re.sub(r'(?m)^out\s*=\s*".*"$', f'out = "{out_rel}"', cfg_text, count=1)
        build_entry = mm.toml_unit(dict(entry, source=src_path.relative_to(ROOT).as_posix()), game.vids, unit_todos,
                                   todo=TODO_MARKER)
        (work / "matching.toml").write_text(cfg_text.rstrip() + "\n\n" + build_entry, encoding="utf-8")
        addrs = {f["addr"][game.ref] for f in funcs}
        kept = [ln for ln in game.table.read_text(encoding="utf-8").splitlines()
                if ln.startswith("#") or not ln.strip() or not re.fullmatch(r"[0-9A-Fa-f]{8}", ln.split("\t")[2])
                or int(ln.split("\t")[2], 16) not in addrs] \
            if game.table.is_file() else []
        (work / "functions.tsv").write_text("\n".join(kept + rows) + "\n", encoding="utf-8")
    (work / "decomp_globals.h").write_text(dg.header_source(game.globals), encoding="utf-8")

    # Parity of the versions: the same skeleton once the addresses are masked.
    parity = []
    for f in funcs:
        # m2c sorts its extern lines by name, so an address inside a name moves them: compare sorted lines.
        texts = {v: tuple(sorted(strip_addresses(per_version.get((f["name"], v), "")).splitlines())) for v in game.vids}
        parity.append(f"{f['name']}: drafts " + ("identical" if len(set(texts.values())) == 1 else "DIFFER") +
                      " in " + "/".join(game.vids) + " (addresses masked)")
    rshape = {v: [(r["kind"], strip_addresses(r["name"]) if r["kind"] == "call" or r.get("row") else r["section"])
                  for r in refs[v]]
              for v in game.vids}
    parity.append("references: " + ("identical" if len({tuple(s) for s in rshape.values()}) == 1 else "DIFFER") +
                  " in " + "/".join(game.vids) + f" ({len(ref_refs)} in {game.ref})")
    rep = [f"unit {args.unit}: {game.ref} [{start:08X}, {end:08X}), {len(funcs)} functions; nearest unit {near['name']}",
           f"source {src_path}", ""] + [f"  {f['id']}: {f['name']} " + " ".join(
               f"{v}={f['addr'][v]:08X}" if f["addr"].get(v) else f"{v}=-" for v in game.vids) + f" size {sizes_text(game, f)}"
               for f in funcs] + ["", "drafts:"] + [f"  {n}: {d[0]}" for n, d in drafts.items()] + \
        ["", "parity:"] + [f"  {p}" for p in parity] + ["", "log:"] + [f"  {x}" for x in log] + \
        ["", f"TODO ({len(todos) + len(unit_todos)}):"] + [f"  {t}" for t in todos + unit_todos]
    (work / "report.txt").write_text("\n".join(rep) + "\n", encoding="utf-8")
    print("\n".join(rep[:2] + rep[3:3 + len(funcs)]))
    print(f"drafts: {len(drafts)}/{len(funcs)}; parity: " + ("ok" if all("DIFFER" not in p for p in parity) else "DIFFERENT")
          + f"; {len(todos) + len(unit_todos)} TODO; report {work / 'report.txt'}")
    if args.check and not args.in_place:
        return check(game, args.unit, work, src_path)
    return 0


def check(game: Game, unit: str, work: Path, src: Path) -> int:
    """Compile with the original compiler in every version and with clang-cl, read the copy of the functions table,
    compare with the unit of this checkout. One line each."""
    ok = True
    for v in game.vids:
        r = subprocess.run([sys.executable, str(ROOT / "tools/mwcc_match.py"), "diff", game.name, "--version", v,
                            "--unit", unit, "--config", str(work / "matching.toml")], capture_output=True, text=True)
        (work / f"mwcc-{v}.txt").write_text(r.stdout + r.stderr, encoding="utf-8")
        compiled = mwcc_compiled(r.stdout + r.stderr, v)
        print(f"check mwcc {v}: exit {r.returncode} ({'compiled' if compiled else 'FAILED'}), "
              f"{work / f'mwcc-{v}.txt'}")
        ok &= compiled
    clang = tc.find_clang_cl()
    comp = src.with_name(src.stem + "_exports.cpp")
    r = subprocess.run([str(clang), "/nologo", "/Zs", "/std:c++20", "/EHsc", f"/I{ROOT / 'runtime/core'}", f"/I{src.parent}",
                        f"/I{ROOT / game.decomp_dir.relative_to(ROOT) / 'src' / Path(unit).parent}", f"/I{work}",
                        str(comp)], capture_output=True, text=True)
    (work / "clang.txt").write_text(r.stdout + r.stderr, encoding="utf-8")
    print(f"check clang-cl /Zs: exit {r.returncode}, {work / 'clang.txt'}")
    ok &= r.returncode == 0
    r = subprocess.run([sys.executable, str(ROOT / "tools/decomp_progress.py"), game.name, "--table",
                        str(work / "functions.tsv"), "--decomp-dir", str(work / "tree" / game.decomp_dir.relative_to(ROOT))],
                       capture_output=True, text=True)
    (work / "progress.txt").write_text(r.stdout + r.stderr, encoding="utf-8")
    print(f"check decomp_progress (table copy): exit {r.returncode}, {work / 'progress.txt'}")
    ok &= r.returncode == 0
    ok &= compare(game, unit, work, src)
    return 0 if ok else 1


def compare(game: Game, unit: str, work: Path, src: Path) -> bool:
    """Skeleton against the unit of this checkout, when it has one: prelude, companion frame, table rows, entry."""
    have = next((u for u in game.cfg.get("unit", []) if u["name"] == unit), None)
    real = ROOT / game.decomp_dir.relative_to(ROOT) / "src" / unit
    if have is None or not real.is_file():
        print("compare: the unit is not in this checkout (nothing to compare)")
        return True
    lines = []
    stem = Path(unit).stem
    same = prelude_lines(real.read_text(encoding="utf-8"), f"{stem}.h") == \
        prelude_lines(src.read_text(encoding="utf-8"), f"{stem}.h")
    lines.append(f"prelude: {'identical' if same else 'DIFFERENT'}")
    gen = tomllib.loads((work / "matching-unit.toml").read_text(encoding="utf-8"))["unit"][0]
    for key in ("name", "includes", "compiler", "flags"):
        lines.append(f"matching.toml {key}: " + ("identical" if gen.get(key) == have.get(key) else
                                                 f"DIFFERENT (skeleton {gen.get(key)}, repo {have.get(key)})"))
    diff, _counts = mm.compare_unit(dict(gen, text={v: tuple(x) for v, x in gen["text"].items()}),
                                    dict(have, text={v: tuple(x) for v, x in have["text"].items()}), game.vids,
                                    ["externals:", "sections:"])
    lines += [f"matching.toml {d}" for d in diff] or ["matching.toml text/functions: identical"]
    # [hypothesis] candidates against the repository's values: a section is right when its candidate is the value; an
    # external's address may be among the candidates, its name never (a key left without a right value either way).
    cs, ce = parse_candidates((work / "matching-unit.toml").read_text(encoding="utf-8"))
    for i, v in enumerate(game.vids):
        sec_ok = [s for s, row in have.get("sections", {}).items() if cs.get(s) and cs[s][i] == row[i]]
        addrs = {row[i] for row in ce}
        ext_ok = [n for n, row in have.get("externals", {}).items() if row[i] in addrs]
        nsec, next_ = len(have.get("sections", {})), len(have.get("externals", {}))
        lines.append(f"candidates {v}: sections {len(sec_ok)}/{nsec} identical, externals addresses {len(ext_ok)}/{next_} "
                     f"among {len(addrs)} candidate(s), names 0/{next_}; keys without a right value: "
                     f"{nsec - len(sec_ok) + next_} [hypothesis values, never written as values]")
    real_rows = {}
    for ln in game.table.read_text(encoding="utf-8").splitlines():
        p = ln.split("\t")
        if not ln.startswith("#") and len(p) > 4:
            real_rows[p[2]] = p
    for ln in (work / "functions-rows.tsv").read_text(encoding="utf-8").splitlines():
        p = ln.split("\t")
        r = real_rows.get(p[2])
        if r is None:
            lines.append(f"functions.tsv {p[0]}: no row in the repository")
            continue
        cols = ["name", "module", "us_addr", "pal_addr", "size", "status", "pal_oracle", "pal_size"]
        d = [f"{c} {a!r}/{b!r}" for c, a, b in zip_longest(cols, p, r, fillvalue="-") if a != b]
        lines.append(f"functions.tsv {p[0]}: " + ("identical" if not d else "differs: " + ", ".join(d)))
    comp_real = real.with_name(stem + "_exports.cpp")
    if comp_real.is_file():
        rt, gt = comp_real.read_text(encoding="utf-8"), src.with_name(stem + "_exports.cpp").read_text(encoding="utf-8")
        rx = re.compile(r"GC_DECOMP_EXPORT\((\w+), (\w+)::(\w+)")
        lines.append("companion exports: " + ("identical names and namespace" if
                     [m.groups() for m in rx.finditer(rt)] == [m.groups() for m in rx.finditer(gt)] else
                     f"DIFFERENT (repo {[m.groups() for m in rx.finditer(rt)]}, skeleton {[m.groups() for m in rx.finditer(gt)]})"))
    else:
        lines.append("companion: the repository has none for this unit")
    (work / "compare.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(f"compare: {x}" for x in lines))
    return True  # differences are reported, never a failure: the repository's choices are a human's


def derive(args) -> int:
    """--derive: the unit's entry with externals and sections derived by tools/mwcc_match.py (generate_unit) from the
    compiled bodies, in this process. Refused (exit 2, nothing written) while a stub is left in the source: a stub
    compiles to a lone blr that no original takes, so a derivation would leave its function, references and data out
    with no TODO. Refused too when an object's function fits several originals (ambiguous placement)."""
    game = Game(args.game, args.config, args.table)
    have = next((u for u in game.cfg.get("unit", []) if u["name"] == args.unit), None)
    if have is None:
        print(f"error: --derive: {args.unit} is not in {game.config} (build the skeleton, then give its matching.toml "
              "copy with --config; an --in-place skeleton is in the game's)", file=sys.stderr)
        return 2
    src = ROOT / have["source"]
    if not src.is_file():
        print(f"error: --derive: source {src} not found", file=sys.stderr)
        return 2
    stubs = [f"{src.name}:{n}" for n, ln in enumerate(src.read_text(encoding="utf-8").splitlines(), 1)
             if STUB_MARKER in ln]
    if stubs:
        print(f"error: --derive: {len(stubs)} {STUB_MARKER} left ({', '.join(stubs[:5])}): write every body first; "
              "nothing derived, nothing written", file=sys.stderr)
        return 2
    stem = Path(args.unit).stem
    work = (ROOT / args.out / stem).resolve() if args.out else ROOT / "build" / "skeleton" / stem
    base = {k: have[k] for k in ("name", "source", "includes", "compiler", "flags") if k in have}
    try:
        with contextlib.redirect_stdout(io.StringIO()):  # dtk split's own lines
            gen, notes, todos = mm.generate_unit(game.cfg, base, (work / "derive").relative_to(ROOT).as_posix())
    except SystemExit as e:
        if not isinstance(e.code, str):
            raise
        # A tool error of mwcc_match.py (compiler failed, object with no .text: issue #83, dtk split failed...): exit 2
        # as its own command line does, never 1 (derived with TODOs).
        print(f"{e.code}\nerror: --derive: nothing derived, nothing written", file=sys.stderr)
        return 2
    ambiguous = [t for t in todos if "several originals of the same shape" in t]
    if ambiguous:
        print("error: --derive: ambiguous placement, no entry written:\n  " + "\n  ".join(ambiguous), file=sys.stderr)
        return 2
    out = work / "derived-unit.toml"
    work.mkdir(parents=True, exist_ok=True)
    out.write_text(mm.toml_unit(gen, game.vids, todos, todo=TODO_MARKER), encoding="utf-8")
    for n in notes:
        print(f"note: {n}")
    for t in todos:
        print(f"TODO {t}")
    lines, counts = mm.compare_unit(gen, have, game.vids, todos)
    for ln in lines:
        print(f"against {game.config.name}: {ln}")
    for field, c in counts.items():
        print(f"{field}: " + ", ".join(f"{v} {s}/{t}" for v, (s, t) in c.items()))
    print(f"{len(todos)} TODO; derived entry {out} (never written into {game.config.name}: paste it)")
    return 1 if todos else 0


def self_test() -> int:
    fails = 0

    def eq(what, got, want):
        nonlocal fails
        if got != want:
            fails += 1
            print(f"FAIL {what}: {got!r} != {want!r}")
    eq("snake 1", snake("LIB_DObjSetCurrent"), "lib_dobj_set_current")
    eq("snake 2", snake("LIB_HashSearch"), "lib_hash_search")
    eq("snake 3", snake("__assert"), "assert")
    eq("snake auto", snake("fn_801DD1B0"), "fn_801DD1B0")
    eq("snake 4", snake("LIB_LObjGetLightMaskDiffuse"), "lib_lobj_get_light_mask_diffuse")
    eq("namespace prefix", companion_namespace(["lib_hash_search"], "hash", "lib"), "lib_hash")
    eq("namespace stem", companion_namespace(["lib_a", "get_b", "fn_801D5F80"], "list", "lib"), "list")
    eq("namespace keyword", companion_namespace(["lib_a", "get_b"], "class", "lib"), "lib_class")
    eq("namespace keyword, no prefix", companion_namespace(["lib_a", "get_b"], "class", None), "unit_class")
    eq("namespace C keyword", companion_namespace(["x", "y_z"], "register", None), "unit_register")
    ok = "x  address   ref   ours  result\nGGTE01: 0/1 functions matched; 2 relocations\n"
    eq("mwcc compiled", mwcc_compiled(ok, "GGTE01"), True)
    eq("mwcc compiled, other version", mwcc_compiled(ok, "GGTP01"), False)
    eq("mwcc failed", mwcc_compiled("#   the file 'u.h' cannot be opened\nerror: 1.3.2 failed on u.c\n",
                                                 "GGTE01"), False)
    eq("mwcc tool error", mwcc_compiled("error: no reference object x.o (run split)\n", "GGTE01"), False)
    table = "# c\nlib_a\tdol\t80001000\t80002000\t0x10\tdisabled\t-\n"
    eq("table free", table_conflicts(["lib_b\tdol\t80003000\t80004000\t0x8\tdisabled\t-"], table, 2), [])
    eq("table name", table_conflicts(["lib_a\tdol\t80003000\t-\t0x8\tdisabled\t-"], table, 2), ["lib_a: name lib_a"])
    eq("table address", table_conflicts(["lib_c\tdol\t-\t80002000\t0x8\tdisabled\t-"], table, 2),
       ["lib_c: address 80002000"])
    eq("table other module", table_conflicts(["lib_c\tstage01\t80001000\t-\t0x8\tdisabled\t-"], table, 2), [])
    src = ('/* c */\n#ifdef __MWERKS__\n/* x\n * y */\n#pragma use_lmw_stmw off\n#endif\n#include "decomp/gcsrc.h"\n'
           '#include "u.h"\nint x;\n')
    eq("prelude", prelude_lines(src, "u.h"), ["#ifdef __MWERKS__", "#pragma use_lmw_stmw off", "#endif",
                                               '#include "decomp/gcsrc.h"'])
    toml = '[toolchain]\nout = "o"\n\n[[unit]]\nname = "a.c"\nx = 1\n# c\n[[unit]]\nname = "b.c"\ny = 2\n'
    eq("remove block", remove_unit_block(toml, "a.c"), '[toolchain]\nout = "o"\n\n[[unit]]\nname = "b.c"\ny = 2\n')
    c = "static int g;\nvoid F(int a)\n{\n    if (a) { g = 1; }\n}\nvoid G(void) {}\n"
    eq("definition", function_definition(c, "F"), "void F(int a)\n{\n    if (a) { g = 1; }\n}")
    eq("definition absent", function_definition(c, "H"), None)
    eq("mask", strip_addresses("lbl_801D64E0  0x8025AC90"), "lbl_<addr> <addr>")
    g = Game.__new__(Game)  # tables only, no game read
    g.ref, g.cfg = "V", {"unit": [{"name": "a.c", "text": {"V": [0x100, 0x200]}},
                                  {"name": "b.c", "text": {"V": [0x300, 0x400]}}]}
    eq("nearest never the unit itself", g.nearest_unit("a.c", 0x100, None)["name"], "b.c")
    eq("nearest of a new unit", g.nearest_unit("c.c", 0x110, None)["name"], "a.c")
    eq("--like the unit itself", g.nearest_unit("a.c", 0x100, "a.c"), None)
    refs = {"A": [dict(kind="data", section=".data", address=0x120, function="f"),
                  dict(kind="data", section=".data", address=0x100, function="g"),
                  dict(kind="data", section=".bss", address=0x300, function="f"),
                  dict(kind="data", section=".text", address=0x500, function="f"),
                  dict(kind="data", section=None, address=0xFFFF, function="f"),
                  dict(kind="call", address=0x600, function="g")],
            "B": [dict(kind="data", section=".data", address=0x220, function="f"),
                  dict(kind="data", section=".data", address=0x200, function="g"),
                  dict(kind="data", section=".bss", address=0x400, function="f"),
                  dict(kind="data", section=".text", address=0x510, function="f"),
                  dict(kind="data", section=None, address=0xFFFF, function="f"),
                  dict(kind="call", address=0x700, function="g")]}
    names = {"A": {0x120: "named", 0x500: "fn", 0x600: "callee"}, "B": {0x220: "named", 0x510: "fn"}}
    cs, ce = candidates(refs, ["A", "B"], names)
    eq("candidate sections: lowest per section, data sections only", cs,
       {".bss": [0x300, 0x400], ".data": [0x100, 0x200]})
    eq("candidate externals: unnamed only, apart when the shapes differ", ce,
       [(".data", [0x100, None], "g"), (".bss", [0x300, None], "f"), (".data", [None, 0x200], "g"),
        (".bss", [None, 0x400], "f"), (".text", [None, 0x700], "g")])
    names["A"].pop(0x600)
    eq("candidate externals: paired when the shapes agree", candidates(refs, ["A", "B"], names)[1],
       [(".data", [0x100, 0x200], "g"), (".bss", [0x300, 0x400], "f"), (".text", [0x600, 0x700], "g")])
    text = mm.toml_unit(dict(name="u.c", source="s", compiler="c", flags=["f"]), ["A", "B"],
                        [f"sections.{s}: {CANDIDATE_MARKER} {hexrow(r)}, x" for s, r in cs.items()]
                        + [f"externals: {CANDIDATE_MARKER} {hexrow(r)} (s, from f): y" for _, r, _ in ce],
                        todo=TODO_MARKER)
    eq("candidates read back", parse_candidates(text), (cs, [r for _, r, _ in ce]))
    eq("every TODO line carries the marker", all(ln.startswith(f"# {TODO_MARKER} ") for ln in text.splitlines()
                                                 if "TODO" in ln), True)
    eq("a plain TODO is not read as a candidate", parse_candidates(text.replace(TODO_MARKER, "TODO")), ({}, []))
    eq("candidates are comments only", "sections" in tomllib.loads(text)["unit"][0] or
       "externals" in tomllib.loads(text)["unit"][0], False)
    print("self-test: " + ("PASS" if not fails else f"FAIL ({fails})"))
    return 1 if fails else 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("game", nargs="?")
    ap.add_argument("--unit")
    ap.add_argument("--text", nargs=2, metavar=("START", "END"), help="reference version's code bounds (hex)")
    ap.add_argument("--out", help="output folder inside this checkout, relative to its root "
                                    "(default build/skeleton/<stem>/)")
    ap.add_argument("--in-place", action="store_true", help="write into this checkout (refuses existing files/entries)")
    ap.add_argument("--flags", action="append", help="flag group instead of the nearest unit's (repeatable)")
    ap.add_argument("--compiler", help="compiler instead of the nearest unit's")
    ap.add_argument("--like", help="take the prelude, flags and compiler of this unit instead of the nearest one")
    ap.add_argument("--no-drafts", action="store_true", help="stubs only")
    ap.add_argument("--coddog", default="build/outils-accel/coddog",
                    help="coddog set-up folder holding <ID>/map.txt, relative to the current folder")
    ap.add_argument("--with-cbr", metavar="DIR", help="opt-in: also take a draft from DIR/src/<unit> (off by default)")
    ap.add_argument("--check", action="store_true", help="build mode: compile both ways, read the table copy, compare")
    ap.add_argument("--config", help="copy of the game's matching.toml to read (and append to with --in-place)")
    ap.add_argument("--table", help="copy of the game's functions table to read (and append to with --in-place)")
    ap.add_argument("--derive", action="store_true",
                    help="once every body is written: derive externals and sections (tools/mwcc_match.py) into "
                         "<out>/<stem>/derived-unit.toml; refused while a stub is left")
    ap.add_argument("--self-test", action="store_true")
    args = ap.parse_args()
    if args.self_test:
        return self_test()
    if not args.game or not args.unit:
        ap.error("give <game> and --unit")
    if args.in_place and args.out:
        ap.error("--in-place and --out exclude each other")
    if args.derive and (args.in_place or args.check):
        ap.error("--derive never writes into the checkout's tables and has no --check: give --config (and --out)")
    # The copies of matching.toml it writes record the output and the source relative to the checkout (mwcc_match.py
    # joins them to its root): refused before anything is written, never a traceback halfway.
    if args.out and not (ROOT / args.out).resolve().is_relative_to(ROOT):
        ap.error(f"--out {args.out}: outside this checkout ({ROOT}); give a folder inside it, e.g. under build/")
    return derive(args) if args.derive else build(args)


if __name__ == "__main__":
    sys.exit(main())
