"""Mechanical parts of a unit's clang companion <unit>_exports.cpp (stage 2, decompilation): what a script can derive
from the unit's source, its headers, the globals table and matching.toml, so the agent writes only the judgment parts
(messages, guest frames, variadic calls, shortcuts, entry adapters).

Usage:
  py -3 tools/decomp_companion.py draft  --unit NAME [--game chibi-robo]
  py -3 tools/decomp_companion.py compare --unit NAME [--game chibi-robo] [--companion PATH]

NAME: a unit of games/<game>/matching.toml (its `name`, e.g. sysdolphin/baselib/dobj.c, or the file name dobj.c).

draft prints four blocks:
  1. static_assert of the guest layout: sizeof of every record of the unit's headers that the unit's source names, and
     offsetof of every field the source reaches (`->field`, `.field`) in every record of those headers that has it.
     The numbers come from clang itself (-fdump-record-layouts on a probe that includes the headers with the
     project's flags), never typed; a field name shared by several records gives one line per record.
  2. guest functions the unit calls (globals table rows of kind function or callback used by a function of the unit,
     or named "(<unit file>)"), as gc::guest_function lines;
  3. game data (kind data, vtable, text...) the same way, as gc::global lines, the size in a comment (the agent picks
     the type: a record of the unit, an array of bytes for a text);
  4. GC_DECOMP_EXPORT lines: the rows of the functions table whose address is one of the unit's functions (matching.toml),
     with flag_path_marked when the source function holds a path mark (GC_TAKEN, GC_FALLS_THROUGH, GC_PATH_*).
  Left to the agent, and listed under "judgment": records reached only through the companion, guest frames (locals
  whose address a guest function gets), variadic calls, argument adapters, shortcuts.
compare reads the existing companion and counts, for each block, what the draft reproduces (same atom, same value) and
what differs, without writing anything. Exit code 0 when every value both have agrees (a disagreement would be a
wrong number in one of them: 1).

Reads only tracked files and runs clang-cl once (one probe file, no link) in build/decomp-companion/<unit>/."""
from __future__ import annotations

import argparse
import re
import subprocess
import sys
import tomllib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import decomp_functions as df  # noqa: E402
import decomp_globals as dg  # noqa: E402
import toolchain as tc  # noqa: E402
from decomp_mutants import blank, functions_in, EXPORT, INCLUDE  # noqa: E402

PATH_MARK = re.compile(r"\bGC_(?:TAKEN|FALLS_THROUGH|PATH_\w+)\s*\(")
MEMBER = re.compile(r"(?:->|\.)\s*([A-Za-z_]\w*)")
SIZEOF = re.compile(r"sizeof\(\s*(\w+)\s*\)\s*==\s*(0[xX][0-9A-Fa-f]+|\d+)")
OFFSETOF = re.compile(r"offsetof\(\s*(\w+)\s*,\s*([\w.]+)\s*\)\s*==\s*(0[xX][0-9A-Fa-f]+|\d+)")
GLOBAL_ID = re.compile(r"global_id::(\w+)")
FUNCTION_KINDS = {"function", "callback"}
PROBE_NS = "probe_unit"


def load_unit(game_cfg: dict, name: str) -> dict:
    mt = tomllib.loads((game_cfg["_dir"] / "matching.toml").read_text(encoding="utf-8"))
    units = [u for u in mt.get("unit", []) if u["name"] == name or Path(u["name"]).name == name]
    if len(units) != 1:
        raise SystemExit(f"--unit {name}: {len(units)} units of matching.toml match (expected one)")
    return dict(units[0], _versions=list(mt.get("versions", {})))


def unit_rows(game_cfg: dict, unit: dict) -> list[tuple[str, str]]:
    """[(table name, source name)] of the functions table rows whose address in the first version of matching.toml is
    one of the unit's functions, in the unit's order."""
    v = unit["_versions"][0]
    by_addr = {f.addresses.get(v): f.name for f in df.read_table(game_cfg)}
    return [(by_addr[pair[0]], src) for src, pair in unit.get("functions", {}).items() if pair[0] in by_addr]


RECORD = re.compile(r"\b(typedef\s+)?(?:struct|union|class)\s+(\w+)?\s*(?::[^{;()]*)?\{")


def records_in(code: str) -> list[tuple[int, int, list[str], bool]]:
    """[(start, end, names, top level)] of the record definitions of blanked `code`: its tag and its typedef name;
    `end` is past the ';' that closes the definition."""
    out = []
    for m in RECORD.finditer(code):
        depth, i = 0, m.end() - 1
        while i < len(code):
            depth += {"{": 1, "}": -1}.get(code[i], 0)
            if depth == 0:
                break
            i += 1
        tail = re.match(r"\s*(\w+)?\s*;", code[i + 1:])
        if not tail:
            continue
        names = [n for n in (m.group(2), tail.group(1) if m.group(1) else None) if n]
        top = code[:m.start()].count("{") == code[:m.start()].count("}")
        out.append((m.start(), i + 1 + tail.end(), names, top))
    return out


def local_headers(text: str, folder: Path, seen: list[Path]) -> list[Path]:
    """Headers `text` includes from `folder` (quoted, existing), and theirs, depth first, each once."""
    for name in INCLUDE.findall(text):
        h = (folder / name).resolve()
        if h.is_file() and h not in seen:
            seen.append(h)
            local_headers(h.read_text(encoding="utf-8"), h.parent, seen)
    return seen


def record_layouts(game_cfg: dict, headers: list[Path], source_records: str, work: Path) -> tuple[dict, list[str]]:
    """{record: {"size": n, "fields": {field: offset}}} of the records of `headers` and of `source_records` (record
    definitions copied from the unit's source), compiled in a namespace as the companions do, by clang
    -fdump-record-layouts on a probe that asks the size of each of them. Returns (layouts, problems)."""
    work.mkdir(parents=True, exist_ok=True)
    (work / "decomp_globals.h").write_text(dg.header_source(dg.read_table(game_cfg)), encoding="utf-8")
    declared = set()
    for code in [blank(h.read_text(encoding="utf-8")) for h in headers] + [blank(source_records)]:
        declared |= {n for _, _, names, _ in records_in(code) for n in names}
    lines = ['#include "decomp/gcsrc.h"', '#include "decomp_globals.h"', f"namespace {PROBE_NS} {{"]
    lines += [f'#include "{h.as_posix()}"' for h in headers] + [source_records]
    lines += [f"static_assert(sizeof({n}) > 0);" for n in sorted(declared)]
    lines += ["}", ""]
    probe = work / "probe.cpp"
    probe.write_text("\n".join(lines), encoding="utf-8")
    clang = tc.find_clang_cl()
    if not clang:
        raise SystemExit("clang-cl not found (tools/doctor.py)")
    r = subprocess.run([str(clang), "/nologo", "/Zs", "/std:c++20", f"/I{tc.ROOT / 'runtime' / 'core'}", f"/I{work}",
                        "-Xclang", "-fdump-record-layouts", str(probe)], capture_output=True, text=True,
                       env=tc.msvc_env())
    (work / "layouts.txt").write_text(r.stdout + r.stderr, encoding="utf-8")
    problems = [] if r.returncode == 0 else [f"clang-cl exit {r.returncode} on the probe (see {work / 'layouts.txt'})"]
    layouts: dict[str, dict] = {}
    current = None
    for line in r.stdout.splitlines():
        m = re.match(rf"^\s*0 \| (?:struct|class|union) {PROBE_NS}::(\w+)$", line)
        if m:
            current = layouts.setdefault(m.group(1), {"size": None, "fields": {}})
            continue
        if current is None:
            continue
        m = re.match(r"^\s*(\d+)(?::\d+-\d+)? \|   (?! )(.*\S) (\w+)$", line)
        if m:
            current["fields"].setdefault(m.group(3), int(m.group(1)))
            continue
        m = re.match(r"^\s*\| \[sizeof=(\d+),", line)
        if m:
            current["size"] = int(m.group(1))
            current = None
    return layouts, problems


def draft(game_cfg: dict, unit: dict, work: Path) -> dict:
    source = tc.ROOT / unit["source"]
    text = source.read_text(encoding="utf-8")
    code = blank(text)
    headers = local_headers(text, source.parent, [])
    own = "\n".join(text[s:e] for s, e, _, top in records_in(code) if top)
    layouts, problems = record_layouts(game_cfg, headers, own, work)
    words = set(re.findall(r"\b\w+\b", code))
    members = set(MEMBER.findall(code))
    sizes = {r: l["size"] for r, l in layouts.items() if r in words and l["size"] is not None}
    offsets = {(r, f): o for r, l in layouts.items() for f, o in l["fields"].items() if f in members}
    rows = unit_rows(game_cfg, unit)
    names = {t for t, _ in rows}
    file = Path(unit["source"]).name
    bodies = {f.name: code[f.open:f.close] for f in functions_in(code)}
    called = set(re.findall(r"\b([A-Za-z_]\w*)\s*\(", code)) - set(bodies)
    table = dg.read_table(game_cfg)
    base = lambda g: g.name.split(" (")[0]  # noqa: E731
    unique = {b for b in (base(g) for g in table) if sum(base(h) == b for h in table) == 1}
    of_file = re.compile(rf"\({re.escape(file)}[,)]")
    # A row is the unit's when a function of the unit uses it (used_by), when its name says the unit's file, when it is
    # a function the source calls by name (not one it defines), or when its name is unique and the source names it.
    used = [g for g in table if set(g.used_by) & names or of_file.search(g.name)
            or (g.kind in FUNCTION_KINDS and g.name in called)
            or (g.kind not in FUNCTION_KINDS and base(g) in unique and base(g) in words)]
    calls = [g for g in used if g.kind in FUNCTION_KINDS]
    data = [g for g in used if g.kind not in FUNCTION_KINDS]
    exports = [(t, s, "flag_path_marked" if PATH_MARK.search(bodies.get(s, "")) else "flag_none") for t, s in rows]
    # Every version of game.toml must place each row (US/PAL parity): a row without an address cannot be bound.
    versions = [v["game_id"] for v in game_cfg.get("versions", [])]
    problems += [f"{g.id}: no address in {v}" for g in used for v in versions if g.addresses.get(v) is None]
    return {"sizes": sizes, "offsets": offsets, "calls": calls, "data": data, "exports": exports,
            "problems": problems + [f"{s}: not defined in {file}" for _, s, _ in exports if s not in bodies]}


def print_draft(d: dict, ns: str) -> None:
    print("// --- 1. guest layout (numbers from clang -fdump-record-layouts) ---")
    for r, n in sorted(d["sizes"].items()):
        print(f"static_assert(sizeof({r}) == 0x{n:X}, \"guest size of {r}\");")
    for (r, f), o in sorted(d["offsets"].items()):
        print(f"static_assert(offsetof({r}, {f}) == 0x{o:X}, \"guest offset of {r}::{f}\");")
    print("// --- 2. guest functions the unit calls (globals table) ---")
    for g in d["calls"]:
        print(f"constexpr gc::guest_function<global_id::{g.id}> {g.id}{{}};  // {g.name}")
    print("// --- 3. game data the unit uses (globals table; type chosen by the agent) ---")
    for g in d["data"]:
        print(f"// gc::global<TYPE, global_id::{g.id}>  {g.name}, {g.size:#x} bytes, {g.section}, {g.kind}")
    print("// --- 4. exports ---")
    for t, s, flag in d["exports"]:
        print(f"GC_DECOMP_EXPORT({t}, {ns}::{s}, gc::abi::{flag});")
    print("// judgment (agent): messages, records reached only by the companion, guest frames, variadic calls, "
          "argument adapters, shortcuts")


def compare(d: dict, companion: Path, game_cfg: dict) -> int:
    text = companion.read_text(encoding="utf-8")
    code = re.sub(r"//[^\n]*", "", text)
    hand_sizes = {r: int(v, 0) for r, v in SIZEOF.findall(code)}
    hand_offsets = {(r, f): int(v, 0) for r, f, v in OFFSETOF.findall(code)}
    wrong = []
    def count(label, hand: dict, gen: dict) -> None:
        same = [k for k in hand if k in gen and gen[k] == hand[k]]
        wrong.extend(f"{label} {k}: hand {hand[k]:#x}, clang {gen[k]:#x}" for k in hand if k in gen and gen[k] != hand[k])
        missing = [k for k in hand if k not in gen]
        print(f"{label}: hand {len(hand)}, reproduced {len(same)}, missing {len(missing)}, generated in addition "
              f"{len([k for k in gen if k not in hand])}" + (f"; missing: {missing}" if missing else ""))
    count("sizeof", hand_sizes, d["sizes"])
    count("offsetof", hand_offsets, d["offsets"])
    kinds = {g.id: g.kind for g in dg.read_table(game_cfg)}
    hand_ids = set(GLOBAL_ID.findall(code))
    for label, gen in (("guest functions", {g.id for g in d["calls"]}), ("game data", {g.id for g in d["data"]})):
        want = {i for i in hand_ids if (kinds.get(i) in FUNCTION_KINDS) == (label == "guest functions")}
        print(f"{label}: hand {len(want)}, reproduced {len(want & gen)}, missing {sorted(want - gen)}, generated in "
              f"addition {sorted(gen - want)}")
    hand_exports = {m.group(1): m.group(2).split("::")[-1] for m in EXPORT.finditer(code)}
    hand_flags = {t: "flag_path_marked" if "flag_path_marked" in f else "flag_none"
                  for t, f in re.findall(r"GC_DECOMP_EXPORT\(\s*(\w+)\s*,[^,]+,([^)]*)\)", code)}
    gen = {t: (s, f) for t, s, f in d["exports"]}
    same_names = [t for t in hand_exports if t in gen and gen[t][0] == hand_exports[t]]
    same_flags = [t for t in hand_flags if t in gen and gen[t][1] == hand_flags[t]]
    print(f"exports: hand {len(hand_exports)}, reproduced {len(same_names)} (path-mark flag too: {len(same_flags)}), missing "
          f"{sorted(set(hand_exports) - set(gen))}, generated in addition {sorted(set(gen) - set(hand_exports))}, "
          f"other flag {sorted(t for t in hand_flags if t in gen and gen[t][1] != hand_flags[t])}")
    for w in wrong:
        print(f"WRONG {w}")
    for p in d["problems"]:
        print(f"PROBLEM {p}")
    return 1 if wrong or d["problems"] else 0


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("command", choices=["draft", "compare"])
    ap.add_argument("--unit", required=True)
    ap.add_argument("--game")
    ap.add_argument("--companion", help="compare: companion to read (default: <source>_exports.cpp beside the source)")
    ns = ap.parse_args()
    from decomp_oracle import game_name
    game_cfg = tc.load_game(game_name(ns.game))
    unit = load_unit(game_cfg, ns.unit)
    stem = Path(unit["source"]).stem
    d = draft(game_cfg, unit, tc.ROOT / "build" / "decomp-companion" / stem)
    if ns.command == "draft":
        print_draft(d, f"<namespace of {stem}>")
        for p in d["problems"]:
            print(f"PROBLEM {p}")
        return 1 if d["problems"] else 0
    companion = Path(ns.companion) if ns.companion else (tc.ROOT / unit["source"]).with_name(f"{stem}_exports.cpp")
    return compare(d, companion, game_cfg)


if __name__ == "__main__":
    sys.exit(main())
