"""Table of the decompiled functions of a game (generic; parameters in games/<game>/game.toml, [decomp]).

The table (`[decomp] functions`, a TSV file in games/<game>/) lists, for every decompiled function, the identifier of
its export record (GC_DECOMP_EXPORT in the decompiled code), its module, its address in each version (one column per
version, named in `[decomp.columns]`), its size and its status. Only names, addresses and sizes: no game data. A
function whose size is not the same in every version gives the other version's size in that version's own column
(`[decomp.size_columns]`, the last cells of the line, left out by the rows of one size).

This tool:
  * reads and checks the table (columns, one line per name, statuses). Statuses are read as tools/decomp_progress.py
    reads them (tools/decomp_common.py: whole word, case-insensitive, surrounding "[]"/backquotes ignored; lists in
    [decomp] done_statuses, replaced_statuses, listed_statuses). A done or replaced status (verified, unverified)
    enables the function; a listed one (disabled) does not; any other status refuses the table;
  * resolves the addresses of one version after two checks, both required for every enabled function:
    1. activation lock (`check_sources`): the address is ESTABLISHED in that version's symbol sources, all of them
       files in Git next to the symbol maps ([symbols] map_dir), so that a build needs neither the dtk symbols nor
       generated/ symbol files. Reference version: the reference columns of the transposition reports
       (<ref>-to-<ID>.tsv of tools/symbols.py transpose, [decomp] transposition: every reference function with its
       size), <ID>.map, <ID>-rel.tsv. Other versions: the target column of the transposition report, <ID>.map,
       <ID>-rel.tsv and <ID>-gaps.tsv.
       (a) an address that <ID>-gaps.tsv gives at the level position or sized is refused unless the row's oracle
           column for that version ([decomp.oracle_columns]) is "yes" (the oracle has passed on that version); a
           level other than strong, graph, position or sized is refused;
       (b) the row's size for that version must equal the size of the function there (gap target size first,
           otherwise the sizes the other sources give, which must agree; a transposition size only for an identical
           match): an unknown or different size is refused, and so is a range holding another known function start of that
           version strictly inside it;
       (c) an address found in none of the sources is refused;
       (d) pairing: in a version other than the reference, the address must be the one that version's
           transposition report or <ID>-gaps.tsv gives to the row's REFERENCE address (tools/decomp_common.py
           paired_address), so that both columns name the same function; for a REL row, both <ID>-rel.tsv files
           must give that function the same non-automatic name at the two offsets;
    2. code check: in that version's DOL or REL the address is the start of a function of the expected size (the
       instruction before it ends a function or is padding, the last one is blr/b/bctr).
    A function enabled for the build must have an address in EVERY version (parity);
  * follows the jump tables of the code (jump_analysis, comment "Jump tables"): the block hooks and the graph of paths
    see their cases, and a table-shaped bctr that is not proven refuses the function;
  * writes the registration table of the version (C++ file for runtime/core/decomp/gc_abi.h, build folder only).
tools/build.py calls it for the HLE hooks (DolRecomp --hle-hooks) and the registration table.

Usage: py -3 tools/decomp_functions.py <game> check [--version ID ...]     (default: every version of game.toml)
       py -3 tools/decomp_functions.py <game> list --version ID          (resolved addresses of one version)
Options of check:
  --parity      first compares the masked code of every row between the versions, all of them whatever --version says,
                disabled rows included: same, differs, unknown (tools/decomp_proof.py). Warnings, refuses nothing. It
                runs before the address checks, so that a refusal does not hide it
  --strict      with --parity: exit code 1 on an enabled row that differs with no stated reason and no version condition
                in its source unit, or that could not be compared. A disc not extracted is reported, not refused
  --table PATH  reads this table of functions instead of the configured one
"""

from __future__ import annotations

import argparse
import re
import sys
from collections.abc import Callable
from dataclasses import dataclass, field
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import decomp_common as dc  # noqa: E402
import toolchain as tc  # noqa: E402

# Status kinds (tools/decomp_common.py, lists in [decomp] of game.toml): done (`verified` = replaces its recompiled
# version and passed the oracle) and replaced (`unverified` = replaces it, not yet checked by the oracle) are built;
# listed (`disabled`) is not (no hook, no registration).
ENABLED_KINDS = ("done", "replaced")
IDENT = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")
ABSENT = ("", "-")

BLR, BCTR, RFI = 0x4E800020, 0x4E800420, 0x4C000064


@dataclass
class Function:
    name: str
    module: str  # "dol", or the REL file name without extension
    addresses: dict[str, int | None]  # version ID -> address (DOL) or offset in the REL code section; None = absent
    size: int
    status: str  # normalized (tools/decomp_common.py)
    line: int
    oracle: dict[str, bool] = field(default_factory=dict)  # version -> oracle column "yes" ([decomp.oracle_columns])
    kind: str = "listed"  # done, replaced or listed
    sizes: dict[str, int] = field(default_factory=dict)  # version -> size, only where it differs from `size`

    @property
    def enabled(self) -> bool:
        return self.kind in ENABLED_KINDS

    def size_in(self, version: str) -> int:
        """Size of the original in `version` (`size` is the reference version's)."""
        return self.sizes.get(version, self.size)

    def hash_line(self, versions: list[str]) -> str:
        """Name, module, addresses and sizes, for the fingerprints of the oracle. A row of one size gives the line it
        gave before the size columns existed."""
        return "\t".join([self.name, self.module, *(f"{self.addresses.get(v) or 0:08X}" for v in versions),
                          f"{self.size:X}", *(f"{v}={s:X}" for v, s in sorted(self.sizes.items()))])


def config(game_cfg: dict) -> tuple[Path, dict[str, str]]:
    """(table path, {version ID: column name}) from [decomp] of game.toml."""
    d = game_cfg.get("decomp", {})
    if "functions" not in d or "columns" not in d:
        raise SystemExit("game.toml: [decomp] functions and [decomp.columns] are required for decompiled functions")
    columns = dict(d["columns"])
    versions = {v["game_id"] for v in game_cfg.get("versions", [])}
    if set(columns) != versions:
        raise SystemExit(f"game.toml [decomp.columns]: one column per version expected ({sorted(versions)}), "
                         f"got {sorted(columns)}")
    return game_cfg["_dir"] / d["functions"], columns


def size_columns(game_cfg: dict) -> dict[str, str]:
    """{version ID: column name} of [decomp.size_columns]: the versions, other than the reference, that may have a size
    of their own."""
    d = game_cfg.get("decomp", {})
    columns = dict(d.get("size_columns", {}))
    allowed = set(d.get("columns", {})) - {d.get("reference")}
    if not set(columns) <= allowed:
        raise SystemExit(f"game.toml [decomp.size_columns]: versions other than the reference expected "
                         f"({sorted(allowed)}), got {sorted(columns)}")
    return columns


def guest_cost_path(game_cfg: dict) -> Path | None:
    """Guest cost table of [decomp] guest_cost (relative to games/<game>/), None if the key is missing."""
    rel = game_cfg.get("decomp", {}).get("guest_cost")
    return game_cfg["_dir"] / rel if rel else None


GUEST_COST_FRACTION = 256  # registration::guest_cost_256ths: the gateway charges 1/256 cycle units (gc_abi.h)
GUEST_COST_CELL = re.compile(r"^(\d+)(?:\.(\d{1,4}))?$")


def guest_cost_256ths(cell: str) -> int:
    """1/256-cycle units of a cell of the guest cost table: a whole number of cycles (a constant cost) or a mean with at
    most 4 decimals ("6.6049"), rounded half up to the nearest 1/256 cycle (exact arithmetic, no float). The gateway
    carries the remainder from call to call, so N calls charge N x the mean to within 1/512 cycle per call."""
    m = GUEST_COST_CELL.match(cell)
    if not m:
        raise ValueError(f"{cell!r}: number of cycles expected (digits, at most 4 decimals)")
    decimals = m.group(2) or ""
    scale = 10 ** len(decimals)
    value = int(m.group(1)) * scale + (int(decimals) if decimals else 0)  # cycles x scale
    return (2 * value * GUEST_COST_FRACTION + scale) // (2 * scale)


def format_guest_cost(cycles: int, calls: int) -> str:
    """Cell of the guest cost table for a mean of `cycles` / `calls`: the whole number when it is exact, otherwise the
    mean rounded half up to 4 decimals (guest_cost_256ths reads it back)."""
    if calls <= 0:
        raise ValueError("no call")
    if cycles % calls == 0:
        return str(cycles // calls)
    q = (2 * cycles * 10000 + calls) // (2 * calls)  # mean x 10^4, rounded half up
    return f"{q // 10000}.{q % 10000:04d}"


def read_guest_costs(game_cfg: dict) -> dict[str, dict[str, int]]:
    """{function name: {version ID: guest cost per call, in 1/256 cycle}} of the guest cost table (tools/decomp_oracle.py
    cost writes it): what the gateway charges to the cycle clock for each call of the decompiled function, the mean
    exclusive cost of its recompiled original measured by the oracle. Missing table, row or cell ("-"): no cost for
    that function and version (tools/build.py refuses a production build that enables it)."""
    path = guest_cost_path(game_cfg)
    if not path or not path.exists():
        return {}
    out: dict[str, dict[str, int]] = {}
    header: list[str] | None = None
    for n, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        cells = line.split("\t")
        if header is None:
            header = cells
            if header[0] != "name":
                raise SystemExit(f"{path}:{n}: header 'name<TAB><version>...' expected")
            continue
        if len(cells) != len(header):
            raise SystemExit(f"{path}:{n}: {len(header)} columns expected")
        row: dict[str, int] = {}
        for version, cell in zip(header[1:], cells[1:]):
            if cell not in ("", "-"):
                try:
                    row[version] = guest_cost_256ths(cell)
                except ValueError as e:
                    raise SystemExit(f"{path}:{n}: {e}")
        if cells[0] in out:
            raise SystemExit(f"{path}:{n}: {cells[0]} listed twice")
        out[cells[0]] = row
    return out


def read_table(game_cfg: dict) -> list[Function]:
    path, columns = config(game_cfg)
    if not path.exists():
        return []
    sets = dc.status_sets(game_cfg.get("decomp", {}))
    oracle_cols = dc.oracle_columns(game_cfg.get("decomp", {}))
    size_cols = size_columns(game_cfg)
    optional = 0  # size columns at the end of the header: a row may stop before them
    header = None
    out: list[Function] = []
    seen: dict[str, int] = {}
    errors: list[str] = []
    # Oracle builds only (tools/build.py --decomp-enable): disabled rows built as if they were unverified.
    forced = set(game_cfg.get("_decomp_enable", ()))
    for n, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not raw.strip() or raw.startswith("#"):
            continue
        cells = raw.split("\t")
        if header is None:
            header = cells
            need = ["name", "module", *columns.values(), "size", "status"]
            missing = [c for c in need if c not in header]
            if missing:
                raise SystemExit(f"{path}:{n}: missing columns {missing} (header: {header})")
            while optional < len(header) and header[-1 - optional] in size_cols.values():
                optional += 1
            continue
        if not len(header) - optional <= len(cells) <= len(header):
            errors.append(f"{path}:{n}: {len(cells)} cells, {len(header)} columns")
            continue
        row = dict(zip(header, cells))
        name, status = row["name"], dc.normalize_status(row["status"])
        kind = dc.status_kind(status, sets)
        if kind == "listed" and name in forced:
            kind = "replaced"  # tools/build.py --decomp-enable (oracle builds only)
        if not IDENT.match(name):
            errors.append(f"{path}:{n}: name {name!r} is not a C identifier")
        if name in seen:
            errors.append(f"{path}:{n}: {name} already listed line {seen[name]}")
        seen[name] = n
        if kind is None:
            errors.append(f"{path}:{n}: status {row['status']!r} is not a recognized status (expected one of "
                          f"{', '.join(dc.all_statuses(sets))}: [decomp] done_statuses, replaced_statuses, "
                          f"listed_statuses; compared whole, case-insensitive)")
            kind = "listed"
        oracle: dict[str, bool] = {}
        for version, column in oracle_cols.items():
            try:
                oracle[version] = dc.parse_oracle(row.get(column, ""))
            except ValueError:
                errors.append(f"{path}:{n}: {column} {row[column]!r} must be yes, no or - (yes = the oracle has "
                              f"passed on {version})")
                oracle[version] = False
        addresses: dict[str, int | None] = {}
        for version, column in columns.items():
            value = row[column].strip()
            try:
                addresses[version] = None if value in ABSENT else int(value, 16)
            except ValueError:
                errors.append(f"{path}:{n}: {column} {value!r} is not a hexadecimal address")
                addresses[version] = None
        try:
            size = int(row["size"], 0)
        except ValueError:
            errors.append(f"{path}:{n}: size {row['size']!r}")
            size = 0
        if size <= 0 or size % 4:
            errors.append(f"{path}:{n}: size {row['size']!r} must be a positive multiple of 4")
        sizes: dict[str, int] = {}
        for version, column in size_cols.items():
            value = row.get(column, "").strip()
            if value in ABSENT:
                continue
            try:
                own = int(value, 0)
            except ValueError:
                own = 0
            if own <= 0 or own % 4 or own == size:
                errors.append(f"{path}:{n}: {column} {value!r} must be a positive multiple of 4 other than the size "
                              f"column (one size in every version: leave the cell out)")
                continue
            sizes[version] = own
        if kind in ENABLED_KINDS:
            absent = [v for v, a in addresses.items() if a is None]
            if absent:
                errors.append(f"{path}:{n}: {name} is {status} but has no address for {', '.join(absent)}: a "
                              f"function without an address in every version cannot be enabled (status disabled)")
        out.append(Function(name, row["module"].strip(), addresses, size, status, n, oracle, kind, sizes))
    unknown = sorted(forced - set(seen))
    if unknown:
        errors.append(f"--decomp-enable: {', '.join(unknown)} not in {path.name}")
    if errors:
        raise SystemExit("Table of decompiled functions refused:\n  " + "\n  ".join(errors))
    return out


def _word(blob: bytes, offset: int) -> int:
    return int.from_bytes(blob[offset:offset + 4], "big")


def _ends_function(word: int) -> bool:
    """blr, bctr, rfi, or an unconditional relative branch without link (tail call)."""
    return word in (BLR, BCTR, RFI) or ((word >> 26) == 18 and (word & 3) == 0)


def check_code(ranges: list[tuple[int, bytes]], address: int, size: int) -> str | None:
    """Reason why [address, address + size) is not a whole function of `ranges` (code sections), None if it is."""
    for base, blob in ranges:
        if base <= address < base + len(blob):
            off = address - base
            if off % 4:
                return "address not aligned on 4"
            if off + size > len(blob):
                return f"size 0x{size:X} goes past the end of its code section"
            if off and not (_ends_function(_word(blob, off - 4)) or _word(blob, off - 4) == 0):
                return (f"the instruction before it ({_word(blob, off - 4):08X}) does not end a function: not a "
                        f"function start")
            last = _word(blob, off + size - 4)
            if not _ends_function(last):
                return f"its last instruction ({last:08X}) is not blr/bctr/b: size 0x{size:X} is not the function's"
            return None
    return "address outside the code sections"


@dataclass
class Known:
    """Function starts of one version from its symbol sources."""
    sizes: dict[tuple[str, int], dict[str, int | None]]  # (module, address or REL offset) -> {source: size or None}
    gaps: dict[int, dc.Gap]  # DOL address in the version -> row of <ID>-gaps.tsv (non-reference versions)
    sources: list[str]
    ref: str = ""
    trans: dict[int, dc.Transposed] = field(default_factory=dict)  # reference address -> report row (other versions)
    gaps_by_ref: dict[int, dc.Gap] = field(default_factory=dict)  # reference address -> gap row (other versions)
    trans_name: str = ""
    rel_names: dict[str, dict[tuple[str, int], str]] = field(default_factory=dict)  # version -> (module, off) -> name


def _rel_names(path: Path) -> dict[tuple[str, int], str]:
    """<ID>-rel.tsv: (module, offset) -> name."""
    out: dict[tuple[str, int], str] = {}
    if path.exists():
        for line in path.read_text(encoding="utf-8").splitlines():
            p = line.split("\t")
            if line.startswith("#") or len(p) < 6:
                continue
            try:
                out[(p[1], int(p[3], 16))] = p[5].strip()
            except ValueError:
                pass
    return out


def _map_entries(path: Path) -> dict[tuple[str, int], int]:
    """<ID>.map ("ADDRESS SIZE NAME") and <ID>-rel.tsv ("module_id module section offset size name"), hexadecimal:
    (module, address or offset) -> size (0 = unknown)."""
    out: dict[tuple[str, int], int] = {}
    if not path.exists():
        return out
    rel = path.suffix == ".tsv"
    for line in path.read_text(encoding="utf-8").splitlines():
        if line.startswith("#") or not line.strip():
            continue
        p = line.split("\t") if rel else line.split()
        try:
            if rel and len(p) >= 6:
                out[(p[1], int(p[3], 16))] = int(p[4], 16)
            elif not rel and len(p) == 3:
                out[("dol", int(p[0], 16))] = int(p[1], 16)
        except ValueError:
            pass
    return out


def known_entries(game_cfg: dict, version: str) -> Known:
    """Every known function start of `version`, with the size each source gives there (None = unknown)."""
    import symbols as sy  # noqa: E402  (generic tool of the repository)
    sym = game_cfg.get("symbols", {})
    d = game_cfg.get("decomp", {})
    slug = game_cfg["_dir"].name
    ref = d.get("reference") or sym.get("reference")
    map_dir = game_cfg["_dir"] / sym.get("map_dir", "symbols")
    sizes: dict[tuple[str, int], dict[str, int | None]] = {}
    used: list[str] = []

    def add(key: tuple[str, int], source: str, size: int | None) -> None:
        sizes.setdefault(key, {})[source] = size

    others = [v["game_id"] for v in game_cfg.get("versions", []) if v["game_id"] != ref]

    def report(vid: str) -> tuple[Path, dict[int, dc.Transposed]]:
        path = dc.transposition_path(game_cfg, tc.ROOT, vid)
        shown = path.relative_to(tc.ROOT).as_posix() if path.is_relative_to(tc.ROOT) else str(path)
        if not path.exists():
            raise SystemExit(f"Decompiled functions refused for {version}: transposition report {shown} missing (a "
                             f"file in Git, next to the symbol maps: restore it with `git checkout -- {shown}`, or "
                             f"write it again with `py -3 tools/symbols.py {slug} transpose --to {vid}`, which needs "
                             f"the dtk symbols and the Ghidra analysis of {vid}); the {version} addresses cannot be "
                             f"established without it")
        return path, dc.read_transposition(path)

    trans: dict[int, dc.Transposed] = {}
    trans_name = ""
    if version == ref and others:
        # Every reference function with its size: the reference columns of the transposition reports (written from
        # the dtk symbols by tools/symbols.py transpose); two reports that disagree refuse the size (rule (b)).
        for vid in others:
            path, rows = report(vid)
            for t in rows.values():
                add(("dol", t.ref), path.name, t.ref_size)
            used.append(path.name)
    elif version == ref:
        dtk = tc.ROOT / sym["dtk_dir"] / "symbols.txt" if sym.get("dtk_dir") else None
        if dtk is None or not dtk.exists():
            raise SystemExit(f"Decompiled functions refused for {version}: dtk symbols of the reference version "
                             f"missing ({dtk or '[symbols] dtk_dir'}): its addresses cannot be established")
        for s in sy.functions(sy.read_dtk(dtk)):
            add(("dol", s.addr), "dtk", s.size)
        used.append("dtk symbols")
    else:
        path, trans = report(version)
        trans_name = path.name
        for t in trans.values():
            if t.target:  # size of the reference: the version's size only for an identical match
                add(("dol", t.target), path.name, t.ref_size if t.identical else None)
        used.append(path.name)
    for key, size in _map_entries(map_dir / f"{version}.map").items():
        add(key, f"{version}.map", size or None)
    for key, size in _map_entries(map_dir / f"{version}-rel.tsv").items():
        add(key, f"{version}-rel.tsv", size or None)
    used += [f"{version}.map", f"{version}-rel.tsv"]
    gaps: dict[int, dc.Gap] = {}
    gaps_by_ref: dict[int, dc.Gap] = {}
    gpath = dc.gaps_path(game_cfg, version)
    for g in dc.read_gaps(gpath):
        if g.target:
            gaps[g.target] = g
            gaps_by_ref[g.ref] = g
            add(("dol", g.target), gpath.name, g.size or None)
    if gpath.exists():
        used.append(gpath.name)
    rel_names = {v: _rel_names(map_dir / f"{v}-rel.tsv") for v in {ref, version}}
    return Known(sizes, gaps, used, ref, trans, gaps_by_ref, trans_name, rel_names)


def check_sources(game_cfg: dict, version: str, f: Function, addr: int, known: Known) -> str | None:
    """Activation lock: reason why `addr` (DOL address or REL offset) of `f` is not established in `version`'s symbol
    sources with the row's size, None if it is (rules (a), (b), (c) of the header)."""
    gname = dc.gaps_path(game_cfg, version).name
    gap = known.gaps.get(addr) if f.module == "dol" else None
    size: int | None
    if gap is not None:
        if gap.level in dc.ORACLE_LEVELS:
            # An oracle build (tools/build.py --oracle) may enable it: that executable only compares the function
            # with its original and keeps the original's results; the mark is set by tools/decomp_oracle.py --promote.
            if not f.oracle.get(version) and not game_cfg.get("_oracle_build"):
                col = dc.oracle_columns(game_cfg.get("decomp", {})).get(version)
                return (f"{version} address placed by {gname} at level {gap.level}: enabled only once the oracle has "
                        f"passed on {version} (column {col} = yes)" if col else
                        f"{version} address placed by {gname} at level {gap.level}: enabled only once the oracle has "
                        f"passed on {version} ([decomp.oracle_columns] has no column for {version})")
        elif gap.level not in dc.ESTABLISHED_LEVELS:
            return f"{version} address placed by {gname} at level {gap.level}: not established"
        size = gap.size or None
        if size is None:
            return f"no {version} size in {gname}"
    else:
        found = known.sizes.get((f.module, addr))
        if found is None:
            return (f"not a known function start of {version} (sources: {', '.join(known.sources)}): establish it "
                    f"through tools/symbols.py first")
        given = {s for s in found.values() if s is not None}
        if not given:
            return f"size not established in {version} (known there with an unknown size: {', '.join(found)})"
        if len(given) > 1:
            return (f"the {version} sources disagree on its size ("
                    f"{', '.join(f'{k} 0x{v:X}' for k, v in found.items() if v is not None)})")
        size = given.pop()
    listed = f.size_in(version)
    inside = sorted(a for (m, a) in known.sizes if m == f.module and addr < a < addr + listed)
    if inside:
        return (f"range 0x{addr:X}+0x{listed:X} holds another known {version} function start "
                f"({', '.join(f'{a:X}' for a in inside[:4])})")
    if listed != size:
        column = size_columns(game_cfg).get(version)
        return (f"size 0x{listed:X} differs from the {version} size 0x{size:X}"
                + (f" (a size of its own goes in the column {column})" if column else ""))
    return check_pairing(game_cfg, version, f, addr, known)


def check_pairing(game_cfg: dict, version: str, f: Function, addr: int, known: Known) -> str | None:
    """Rule (d): reason why `addr` is not, in `version`, the same function as the row's reference address."""
    ref = known.ref
    if version == ref:
        return None
    us = f.addresses.get(ref)
    if us is None:
        return f"no {ref} address: the {version} address cannot be paired with a {ref} function"
    if f.module != "dol":
        import symbols as sy  # noqa: E402  (automatic names, as tools/symbols.py writes them)
        a = known.rel_names.get(ref, {}).get((f.module, us))
        b = known.rel_names.get(version, {}).get((f.module, addr))
        if not a or not b or a != b or sy.AUTO_RE.match(a):
            return (f"{version} offset {addr:X} of {f.module} not paired with {ref} offset {us:X}: {ref}-rel.tsv and "
                    f"{version}-rel.tsv must give both the same non-automatic name (found {a or 'none'} and "
                    f"{b or 'none'}; the build does not run the REL matcher)")
        return None
    want, how = dc.paired_address(us, known.trans, known.gaps_by_ref)
    source = dc.gaps_path(game_cfg, version).name if how.startswith("gap-") else known.trans_name
    if want is None:
        gname = dc.gaps_path(game_cfg, version).name
        return (f"{ref} {us:08X} has no {version} address in {known.trans_name} nor in {gname} ({how}): the two "
                f"columns cannot be shown to name the same function")
    if want != addr:
        return (f"not the same function as {ref} {us:08X}: {source} gives that function the {version} address "
                f"{want:08X} ({how}), not {addr:08X}")
    return None


def _locate(f: Function, addr: int, dol, rels: dict) -> tuple[list[tuple[int, bytes]], int] | str:
    """(code ranges of the function's module, guest address of `f`), or the reason it cannot be located."""
    if f.module == "dol":
        return dol.ranges, addr
    if f.module in rels:
        code = [(a, blob) for (_, a, _, ex, blob) in rels[f.module]["sections"] if ex]
        if not code:
            return f"{f.name}: module {f.module} has no code section"
        return code, code[0][0] + addr  # offset in the first code section, as in the dtk symbols
    return f"{f.name}: unknown module {f.module!r} (dol, or one of {', '.join(sorted(rels))})"


def code_blocks(ranges: list[tuple[int, bytes]], address: int, size: int,
                tables: dict[int, JumpTable] | None = None,
                no_return: set[int] | None = None) -> tuple[list[int], list[int]]:
    """Basic blocks of the function [address, address + size) of `ranges`, from its own code: (start addresses of
    the blocks reachable from the entry, start addresses of the blocks no path from the entry reaches). A block
    starts at the entry, at every branch target inside the function and after every branch. Edges: a conditional
    branch goes to its target and to the next instruction; `b` (without link) to its target; blr, bctr, rfi and the
    always-taken forms of bclr/bcctr end the path, except the bctr of a table of `tables` (jump_analysis), which goes to
    every entry of its table; a call (link bit) goes on to the next instruction, except an always-taken call to a
    function of `no_return` (no_return_addresses: the oracle ends a case there, convention A4, so the block after it
    runs only if it has another predecessor; same edge as tools/decomp_graph.py control_flow); a branch out of the
    function ends the path. BO & 0x14 == 0x14 is "branch always" (PowerPC UISA, bc: neither CTR nor condition
    tested)."""
    tables = tables or {}
    no_return = no_return or set()
    blob = base = None
    for b, data in ranges:
        if b <= address < b + len(data):
            base, blob = b, data
            break
    if blob is None:
        return [address], []
    n = size // 4
    words = [_word(blob, address - base + 4 * i) for i in range(n)]
    leaders = {0}
    succ: list[list[int]] = []
    for i, w in enumerate(words):
        op, lk = w >> 26, w & 1
        nxt = [i + 1] if i + 1 < n else []
        if op in (16, 18):
            if op == 18:
                off = w & 0x03FFFFFC
                off -= 0x04000000 if off & 0x02000000 else 0
            else:
                off = w & 0xFFFC
                off -= 0x10000 if off & 0x8000 else 0
            t = off if (w & 2) else address + 4 * i + off
            target = (t - address) // 4 if address <= t < address + size and (t - address) % 4 == 0 else None
            always = op == 18 or ((w >> 21) & 0x14) == 0x14
            edges = [target] if target is not None else []
            if lk:
                # A call comes back to the next instruction, unless it is a call that does not return.
                edges = [] if (always and _branch_target(w, address + 4 * i) in no_return) else nxt
            elif not always:
                edges = edges + nxt
            succ.append(edges)
            if target is not None:
                leaders.add(target)
            if i + 1 < n:
                leaders.add(i + 1)
        elif op == 19 and ((w >> 1) & 0x3FF) in (16, 50, 528):  # bclr, rfi, bcctr
            always = ((w >> 1) & 0x3FF) == 50 or ((w >> 21) & 0x14) == 0x14
            table = tables.get(address + 4 * i) if ((w >> 1) & 0x3FF) == 528 else None
            cases = sorted({(t - address) // 4 for t in table.entries}) if table else []
            succ.append(cases if table else nxt if (lk or not always) else [])
            leaders.update(cases)
            if i + 1 < n:
                leaders.add(i + 1)
        else:
            succ.append(nxt)
    seen = {0}
    todo = [0]
    while todo:
        for j in succ[todo.pop()]:
            if j not in seen:
                seen.add(j)
                todo.append(j)
    reachable = sorted(address + 4 * i for i in leaders if i in seen)
    dead = sorted(address + 4 * i for i in leaders if i not in seen)
    return reachable, dead


# Jump tables. A dense `switch` compiles to a compare of the index, a conditional branch taken when it is out of range,
# then a word loaded from a table in the data sections and a bctr to it:
#     cmplwi r3, 8; bgt default; lis r4, table@ha; slwi r0, r3, 2; addi r3, r4, table@l; lwzx r0, r3, r0; mtctr r0; bctr
# jump_analysis follows such a bctr only on a proof made on this code, in the manner of the AArch64 proof of REA
# (MIT, its docs/native-investigation.md; REA proves nothing for PowerPC, and tools/ghidra/scripts/ExportJumpTables.java
# is our own cross-check of this proof):
#   * bound: the comparison is an unsigned compare with an immediate, of the very value that indexes the table (a
#     register evaluation from the start of the block, through copies, and with the scaling by 4 seen), and the branch
#     out of range tests that compare (cmplwi + bgt: immediate + 1 entries; cmplwi + bge: immediate entries);
#   * no other way in: no branch of the function, direct or through a table, lands after the compare;
#   * table: its address is a constant of the code, and exactly that many words are read from the image;
#   * targets: every entry is an instruction of the function other than its entry (a jump to the entry would be a
#     recursive tail call; the oracle's run-time check tells a case from a tail call by the same rule); two tables of
#     a function do not overlap.
# Any failure is a refusal with its reason (`refused`): the table is then not followed, and no case is ever guessed
# (an index out of range is the bound branch, kept apart as `default`). A bctr whose CTR plainly comes from something
# else than an indexed load has no table shape: an indirect tail call, listed in `plain`, ending the path as before.
@dataclass(frozen=True)
class JumpTable:
    site: int                  # the bctr
    base: int                  # address of the table
    entries: tuple[int, ...]   # target of each index, as many as the bound proves
    compare: int               # the compare of the index
    bound_branch: int          # the branch taken when the index is out of range
    default: int | None        # its target, None when it leaves the function
    index_register: int        # register compared


@dataclass
class JumpAnalysis:
    tables: dict[int, JumpTable] = field(default_factory=dict)  # bctr -> proven table
    refused: dict[int, str] = field(default_factory=dict)       # bctr -> why its table is not proven
    plain: list[int] = field(default_factory=list)              # bctr without table shape


class FunctionWords(list):
    """Instruction words of an original (resolve `words`) with what jump_analysis found in them: tools/decomp_path_cost.py
    reads `jump_tables` {bctr: targets by index} and `jump_refusals` {bctr: reason}."""

    def __init__(self, words: list[int], analysis: JumpAnalysis | None = None):
        super().__init__(words)
        self.jump_tables = {s: t.entries for s, t in analysis.tables.items()} if analysis else {}
        self.jump_refusals = dict(analysis.refused) if analysis else {}


SPR_CTR = 9
# Primary opcodes whose register result is in the rD field, in the rA field, and the update forms that also write rA.
_WRITES_RD = frozenset({7, 8, 12, 13, 14, 15, 32, 34, 40, 42})
_WRITES_RA = frozenset({20, 21, 23, 24, 25, 26, 27, 28, 29})
_UPDATE_RD_RA = frozenset({33, 35, 41, 43})
_UPDATE_RA = frozenset({37, 39, 45, 49, 51, 53, 55, 57, 61})
_NO_GPR = frozenset({4, 10, 11, 36, 38, 44, 47, 48, 50, 52, 54, 56, 59, 60, 63})
# Opcode 31: extended opcodes with the result in rA; without register result (compares, cache, indexed stores, FP
# indexed loads, mtspr, mtcrf); XO-form and other results in rD (9-bit field: bit 21 is OE in the XO forms).
_X31_RA = frozenset({24, 26, 28, 60, 124, 284, 316, 412, 444, 476, 536, 792, 824, 922, 954})
_X31_NONE = frozenset({0, 32, 86, 144, 151, 215, 407, 467, 535, 599, 663, 727})
_X31_RD = frozenset({8, 10, 11, 19, 23, 40, 75, 87, 104, 136, 138, 200, 202, 232, 234, 235, 266, 279, 339, 343, 459, 491})
_CR_LOGICAL = frozenset({0, 33, 129, 193, 225, 257, 289, 417, 449})


def _gpr_written(word: int) -> tuple[int, ...] | None:
    """General registers `word` writes (PowerPC UISA instruction forms), None for a form not modelled here (no proof
    goes through one). Branches are not asked here."""
    op, rd, ra, xo = word >> 26, (word >> 21) & 31, (word >> 16) & 31, (word >> 1) & 0x3FF
    if op in _WRITES_RD:
        return (rd,)
    if op in _WRITES_RA:
        return (ra,)
    if op in _UPDATE_RD_RA:
        return (rd, ra)
    if op in _UPDATE_RA:
        return (ra,)
    if op in _NO_GPR:
        return ()
    if op == 46:  # lmw
        return tuple(range(rd, 32))
    if op == 19 and xo in _CR_LOGICAL:
        return ()
    if op == 31:
        if xo in _X31_RA:
            return (ra,)
        if xo in _X31_NONE:
            return ()
        if (xo & 0x1FF) in _X31_RD:
            return (rd,)
    return None


def _writes_cr(word: int) -> bool:
    """True if `word` may change a CR field: compares, the record forms, CR logical instructions, mcrf, mcrfs (63/64),
    mcrxr (31/512), mtcrf, stwcx. (31/150, whatever its Rc bit). Checked against the instruction list of Dolphin's
    PPCTables.cpp (tests/decomp/test_jump_tables.py)."""
    op, xo = word >> 26, (word >> 1) & 0x3FF
    if op in (10, 11, 13, 28, 29) or (op == 19 and xo in _CR_LOGICAL):
        return True
    if op in (20, 21, 23, 59, 63, 4):
        return bool(word & 1) or (op == 63 and xo in (0, 32, 64)) or (op == 4 and xo in (0, 32, 64, 96))
    return op == 31 and (bool(word & 1) or xo in (0, 32, 144, 150, 512))


def _is_branch(word: int) -> bool:
    op, xo = word >> 26, (word >> 1) & 0x3FF
    return op in (16, 17, 18) or (op == 19 and xo in (16, 50, 528))


def _is_mtctr(word: int) -> bool:
    return word >> 26 == 31 and (word >> 1) & 0x3FF == 467 and (((word >> 16) & 31) | (((word >> 11) & 31) << 5)) == SPR_CTR


def _direct_targets(words: list[int], address: int) -> set[int]:
    """Targets of the direct branches without link of `words` (function at `address`)."""
    return {_branch_target(w, address + 4 * i) for i, w in enumerate(words) if w >> 26 in (16, 18) and not w & 1}


def _table_of_index(memory, start: int, compare: int, site: int, index: int) -> int | str:
    """Address of the table the bctr at `site` reads, from a register evaluation of the instructions [start, site), or
    the reason there is none: `index` is the register compared at `compare`. Values: ("const", value), ("index",),
    ("scaled",) for the index times 4, ("entry", table address) for the word of the table; anything else is unknown
    (absent). The only branch in the range is the bound branch, not taken here."""
    regs: dict[int, tuple] = {}
    ctr = None

    def kind(r: int) -> str:
        return regs[r][0] if r in regs else ""

    for at in range(start, site, 4):
        w = memory.word(at)
        op, rs, ra, rb, xo = w >> 26, (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31, (w >> 1) & 0x3FF
        if at == compare:
            regs[index] = ("index",)
            continue
        if _is_branch(w):
            continue
        if _is_mtctr(w):
            ctr = regs.get(rs)
            continue
        written = _gpr_written(w)
        if written is None:
            return f"instruction {w:08X} at {at:08X} is not modelled"
        imm = w & 0xFFFF
        simm = imm - 0x10000 if imm & 0x8000 else imm
        value = None
        if op == 15 and (ra == 0 or kind(ra) == "const"):  # lis, addis
            value = ("const", ((regs[ra][1] if ra else 0) + (imm << 16)) & 0xFFFFFFFF)
        elif op == 14 and (ra == 0 or kind(ra) == "const"):  # li, addi
            value = ("const", ((regs[ra][1] if ra else 0) + simm) & 0xFFFFFFFF)
        elif op == 24 and kind(rs) == "const":  # ori
            value = ("const", regs[rs][1] | imm)
        elif op == 31 and xo == 444 and rs == rb:  # mr
            value = regs.get(rs)
        elif op == 21 and kind(rs) == "index" and (rb, (w >> 6) & 31, (w >> 1) & 31) == (2, 0, 29):  # slwi 2
            value = ("scaled",)
        elif op == 31 and xo == 23 and ra and {kind(ra), kind(rb)} == {"const", "scaled"}:  # lwzx
            value = ("entry", regs[ra][1] if kind(ra) == "const" else regs[rb][1])
        for r in written:
            regs.pop(r, None)
        if value is not None:
            regs[written[0]] = value
    if ctr is None or ctr[0] != "entry":
        return "the bctr does not jump to the word read at the compared index, scaled by 4, from a constant address"
    return ctr[1]


def _ctr_source(memory, address: int, site: int) -> str:
    """How CTR reaches the bctr at `site`: "table" (the last mtctr of its block takes a word from an indexed load),
    "plain" (it takes something else), or the reason it cannot be told."""
    at = site - 4
    while at >= address and not _is_mtctr(memory.word(at)):
        if _is_branch(memory.word(at)):
            return f"no mtctr in the block of the bctr at {site:08X}"
        at -= 4
    if at < address:
        return f"no mtctr before the bctr at {site:08X}"
    source = (memory.word(at) >> 21) & 31
    at -= 4
    while at >= address:
        x = memory.word(at)
        if _is_branch(x):
            break
        written = _gpr_written(x)
        if written is None:
            return f"instruction {x:08X} at {at:08X} is not modelled"
        if source in written:
            return "table" if x >> 26 == 31 and (x >> 1) & 0x3FF == 23 else "plain"
        at -= 4
    return f"r{source} of the mtctr before the bctr at {site:08X} comes from another block"


def _prove_table(memory, address: int, size: int, site: int, targets: set[int]) -> JumpTable | str:
    """The table of the bctr at `site` of the function [address, address + size), or the reason it is not proven."""
    # The bound branch: the nearest branch before the bctr, a conditional one.
    bound = site - 4
    while bound >= address and not _is_branch(memory.word(bound)):
        bound -= 4
    if bound < address:
        return "no bound check before the table"
    b = memory.word(bound)
    bo, bi = (b >> 21) & 31, (b >> 16) & 31
    if b >> 26 != 16 or b & 1 or (bo & 0x14) == 0x14:
        return f"the branch before the table, at {bound:08X}, is not a conditional bound check"
    compare = bound - 4
    while compare >= address and not _writes_cr(memory.word(compare)):
        if _is_branch(memory.word(compare)):
            return f"no compare in the block of the bound branch at {bound:08X}"
        compare -= 4
    if compare < address:
        return f"no compare before the bound branch at {bound:08X}"
    c = memory.word(compare)
    if c >> 26 != 10 or (c >> 21) & 3 or (c >> 23) & 7 != bi >> 2:
        return (f"the bound branch at {bound:08X} does not test an unsigned compare of a register with an immediate "
                f"({c:08X} at {compare:08X})")
    index, limit = (c >> 16) & 31, c & 0xFFFF
    if bo == 12 and bi & 3 == 1:  # branch if greater: in range up to `limit` included
        count = limit + 1
    elif bo == 4 and bi & 3 == 0:  # branch if not less: in range below `limit`
        count = limit
    else:
        return f"the bound branch at {bound:08X} (BO {bo}, BI {bi}) does not leave on an index out of range"
    if count == 0:
        return f"the bound at {compare:08X} leaves no entry"
    inside = sorted(t for t in targets if compare < t <= site)
    if inside:
        return f"a branch lands at {inside[0]:08X}, after the compare at {compare:08X}: the bound may not hold there"
    start = compare
    while start > address and start not in targets and not _is_branch(memory.word(start - 4)):
        start -= 4
    base = _table_of_index(memory, start, compare, site, index)
    if isinstance(base, str):
        return base
    entries = []
    for i in range(count):
        t = memory.word((base + 4 * i) & 0xFFFFFFFF)
        if t is None:
            return f"entry {i} of {count} of the table at {base:08X} is outside the image"
        if t % 4 or not address <= t < address + size:
            return f"entry {i} of {count} of the table at {base:08X} ({t:08X}) is not an instruction of the function"
        if t == address:
            return f"entry {i} of {count} of the table at {base:08X} jumps to the function's entry"
        entries.append(t)
    target = _branch_target(b, bound)
    return JumpTable(site, base, tuple(entries), compare, bound,
                     target if address <= target < address + size else None, index)


def jump_analysis(memory, address: int, size: int) -> JumpAnalysis:
    """Every bcctr without link of the function [address, address + size) of `memory` (word(address) -> word or None;
    code and data, relocated for a REL: dol_memory, rel_memory): its table if proven, or why not, or `plain`. See
    "Jump tables" above."""
    out = JumpAnalysis()
    words = [memory.word(address + 4 * i) for i in range(size // 4)]
    if None in words:
        raise ValueError(f"{address:08X}+0x{size:X} is outside the image")
    targets = _direct_targets(words, address)
    for i, w in enumerate(words):
        if w >> 26 != 19 or (w >> 1) & 0x3FF != 528 or w & 1:
            continue
        site = address + 4 * i
        source = _ctr_source(memory, address, site)
        if (w >> 21) & 0x14 != 0x14:
            out.refused[site] = "conditional bcctr"
        elif source == "plain":
            out.plain.append(site)
        elif source != "table":
            out.refused[site] = source
        else:
            found = _prove_table(memory, address, size, site, targets)
            if isinstance(found, str):
                out.refused[site] = found
            else:
                out.tables[site] = found
    # A table entry is a way in too: none may land after the compare of a table.
    for site, table in list(out.tables.items()):
        inside = sorted({t for other in out.tables.values() for t in other.entries if table.compare < t <= site})
        if inside:
            del out.tables[site]
            out.refused[site] = (f"a table entry lands at {inside[0]:08X}, after the compare at {table.compare:08X}: the "
                                 f"bound may not hold there")
    spans = sorted(out.tables.values(), key=lambda t: t.base)
    for a, b in zip(spans, spans[1:]):
        if a.base + 4 * len(a.entries) > b.base:
            for t in (a, b):
                out.tables.pop(t.site, None)
                out.refused[t.site] = f"the tables at {a.base:08X} and {b.base:08X} overlap"
    return out


def has_indirect_jump(ranges: list[tuple[int, bytes]], address: int, size: int) -> bool:
    """True if the function holds a bcctr without link (only then is the data of its module read)."""
    base, blob = _code_of(ranges, address)
    if blob is None:
        return False
    return any(w >> 26 == 19 and (w >> 1) & 0x3FF == 528 and not w & 1
               for w in (_word(blob, address - base + 4 * i) for i in range(size // 4)))


def dol_memory(path: Path):
    """Code and data sections of a DOL by address (tools/symbols.py Image)."""
    import gcinfo  # noqa: E402  (generic tool of the repository)
    import symbols as sy  # noqa: E402
    data = path.read_bytes()
    return sy.Image([(s["addr"], data[s["offset"]:s["offset"] + s["size"]])
                     for s in gcinfo.describe_dol(data)["segments"] if s["size"]])


# REL relocation entries (Dolphin OS module format; type names in tools/gcinfo.py): an offset from the previous entry, a
# type, a section, an addend. Those that give the code the address of a table and the table its targets: 1 R_PPC_ADDR32,
# 4 R_PPC_ADDR16_LO, 5 R_PPC_ADDR16_HI, 6 R_PPC_ADDR16_HA; those that give a branch its target: 10 R_PPC_REL24,
# 11 R_PPC_REL14 (displacement from the site, patch formulas as in tools/gcimage.py _patch); 201 R_DOLPHIN_NOP,
# 202 R_DOLPHIN_SECTION (start of a section), 203 R_DOLPHIN_END.
def rel_memory(path: Path, module: dict):
    """Sections of the REL file `path` at the addresses of `module` (tools/build.py rel_layout), with the relocations
    against itself and against the DOL applied, as OSLink does at load time. In the file, a data word or half a
    relocation fills holds zero, and a relocated branch aims at the module's `_unresolved` (issue #81: every REL24
    against the DOL of the game, US and PAL). Relocations against another module are not applied, except that a
    branch to it gets a displacement of 0: _local_scan reads that as a call whose target is unknown, never as a call
    to `_unresolved`."""
    import struct
    import symbols as sy  # noqa: E402
    data = path.read_bytes()

    def be32(offset: int) -> int:
        return int.from_bytes(data[offset:offset + 4], "big")

    # BSS sections are listed with their address and no bytes: a relocation may point at them.
    addresses = {i: addr for i, addr, *_ in module["sections"]}
    sections = {i: bytearray(blob) for i, _, _, _, blob in module["sections"]}
    for k in range(be32(0x2C) // 8):
        wanted, offset = be32(be32(0x28) + 8 * k), be32(be32(0x28) + 8 * k + 4)
        foreign = wanted not in (0, module["id"])
        where = None
        here = 0
        while offset + 8 <= len(data):
            step, kind, section, addend = struct.unpack_from(">HBBI", data, offset)
            offset += 8
            here += step
            if kind == 203:
                break
            if kind == 202:
                where, here = section, 0
            elif kind in (1, 4, 5, 6, 10, 11) and where in sections and not (foreign and kind < 10):
                site = addresses[where] + here
                value = site if foreign else (addresses.get(section, 0) + addend if wanted else addend) & 0xFFFFFFFF
                if kind in (10, 11):
                    mask = 0x03FFFFFC if kind == 10 else 0xFFFC
                    word = int.from_bytes(sections[where][here:here + 4], "big")
                    word = (word & ~mask & 0xFFFFFFFF) | ((value - site) & mask)
                    sections[where][here:here + 4] = word.to_bytes(4, "big")
                elif kind == 1:
                    sections[where][here:here + 4] = value.to_bytes(4, "big")
                else:
                    half = {4: value, 5: value >> 16, 6: (value + 0x8000) >> 16}[kind] & 0xFFFF
                    sections[where][here:here + 2] = half.to_bytes(2, "big")
    return sy.Image([(addresses[i], bytes(blob)) for i, blob in sections.items() if blob])


def module_memory(game_cfg: dict, disc_root: Path, module: str, rels: dict[str, dict]):
    """Code and data of a module of the table ("dol" or a REL name, `rels` by name as in resolve), for jump_analysis."""
    if module == "dol":
        return dol_memory(disc_root / game_cfg["code"]["dol"])
    code = game_cfg.get("code", {})
    rel_dir = disc_root / code["rel_dir"] if code.get("rel_dir") else None
    found = sorted(rel_dir.rglob(f"{module}.rel")) if rel_dir and rel_dir.exists() else []
    if not found or module not in rels:
        raise SystemExit(f"module {module}: no REL file under {rel_dir}")
    return rel_memory(found[0], rels[module])


def any_function_words(game_cfg: dict, disc_root: Path, module: str, offset: int, size: int,
                       layout: list[dict]) -> tuple[int, FunctionWords]:
    """(guest address, words with their jump tables) of a function that need not be in the table, for a diagnostic:
    `offset` is its address, or its offset in the code of a REL `module`."""
    rels = {m["name"]: m for m in layout}
    memory = module_memory(game_cfg, disc_root, module, rels)
    guest = offset
    if module != "dol":
        guest += next(a for (_, a, _, executable, _) in rels[module]["sections"] if executable)
    words = [memory.word(guest + 4 * i) for i in range(size // 4)]
    if None in words:
        raise SystemExit(f"{guest:08X}+0x{size:X} is outside {module}")
    return guest, FunctionWords(words, jump_analysis(memory, guest, size))


def _branch_target(word: int, at: int) -> int:
    """Target of the relative or absolute branch `word` (b/bl or bc/bcl) found at `at`."""
    if word >> 26 == 18:
        off = word & 0x03FFFFFC
        off -= 0x04000000 if off & 0x02000000 else 0
    else:
        off = word & 0xFFFC
        off -= 0x10000 if off & 0x8000 else 0
    return (off & 0xFFFFFFFF) if (word & 2) else (at + off) & 0xFFFFFFFF


def _code_of(ranges: list[tuple[int, bytes]], address: int) -> tuple[int, bytes] | tuple[None, None]:
    for b, data in ranges:
        if b <= address < b + len(data):
            return b, data
    return None, None


def call_sites(ranges: list[tuple[int, bytes]], address: int, size: int) -> list[int]:
    """Addresses of the instructions of [address, address + size) that leave the function for another one: calls
    (bl, bcl, bclrl, bcctrl) and tail branches out of the function (b, and bc without link, whose target is outside
    it; bcctr). The oracle build compiles a hook at each one (runtime/core/decomp/gc_oracle.cpp: the call is recorded,
    its callee run once, and replayed to the decompiled version). blr and bclr (returns) are not calls. The bctr of a
    jump table stays listed: its hook reads CTR at run time (gc_oracle_branch.h decode_branch), so a target inside the
    function runs as compiled, and a target out of it would be seen as the tail call it is."""
    base, blob = _code_of(ranges, address)
    if blob is None:
        return []
    out = []
    for i in range(size // 4):
        at = address + 4 * i
        w = _word(blob, at - base)
        op, lk, xo = w >> 26, w & 1, (w >> 1) & 0x3FF
        if op in (16, 18):
            t = _branch_target(w, at)
            if lk or not (address <= t < address + size):
                out.append(at)
        elif op == 19 and ((xo == 16 and lk) or xo == 528):
            out.append(at)
    return out


def assertion_blocks(ranges: list[tuple[int, bytes]], address: int, size: int, no_return: set[int],
                     tables: dict[int, JumpTable] | None = None) -> list[int]:
    """Reachable basic blocks (starts from code_blocks) that only lead to a function that never returns (`no_return`:
    guest addresses in this version, [decomp] no_return of game.toml): a block whose last instruction is an
    unconditional call (bl) to one of them, or whose successors all are such blocks (fixed point). The oracle report
    lists them apart (tools/decomp_oracle.py): no scenario reaches them without stopping the game, so synthetic cases,
    whose calls the oracle simulates, cover them."""
    tables = tables or {}
    reach, _ = code_blocks(ranges, address, size, tables, no_return)
    base, blob = _code_of(ranges, address)
    if blob is None or not no_return:
        return []
    starts = sorted(reach)
    end = address + size
    leaders = set(starts)
    # A block runs up to the next leader of the whole function (reachable or not).
    every, dead = code_blocks(ranges, address, size, tables)
    bounds = sorted(set(every) | set(dead))
    end_of = {s: next((b for b in bounds if b > s), end) for s in starts}

    def block_of(at: int) -> int | None:
        best = None
        for s in starts:
            if s <= at:
                best = s
        return best

    succ: dict[int, list[int]] = {}
    panic: set[int] = set()
    for s in starts:
        last = end_of[s] - 4
        w = _word(blob, last - base)
        op, lk, xo = w >> 26, w & 1, (w >> 1) & 0x3FF
        nxt = [end_of[s]] if end_of[s] < end and end_of[s] in leaders else []
        if op in (16, 18):
            t = _branch_target(w, last)
            inside = address <= t < end
            always = op == 18 or ((w >> 21) & 0x14) == 0x14
            if lk:
                if t in no_return and always:
                    panic.add(s)
                    succ[s] = []
                else:
                    succ[s] = nxt
            else:
                succ[s] = ([t] if inside else []) + ([] if always else nxt)
        elif op == 19 and xo in (16, 50, 528):
            always = xo == 50 or ((w >> 21) & 0x14) == 0x14
            table = tables.get(last) if xo == 528 else None
            succ[s] = sorted(set(table.entries)) if table else nxt if (lk or not always) else []
        else:
            succ[s] = nxt
    found = set(panic)
    changed = True
    while changed:
        changed = False
        for s in starts:
            if s in found or not succ[s]:
                continue
            if all(block_of(t) in found for t in succ[s]):
                found.add(s)
                changed = True
    return sorted(found)


def after_no_return_blocks(ranges: list[tuple[int, bytes]], address: int, size: int, no_return: set[int],
                           tables: dict[int, JumpTable] | None = None) -> list[int]:
    """Blocks that code_blocks calls unreachable only because of `no_return`: reached from the entry when every call
    returns, not when a call to a function of `no_return` ends the path (the fall-through after such a call, and what
    only it leads to). A block that has another predecessor (a branch, a table entry) stays reachable, so required."""
    plain, _ = code_blocks(ranges, address, size, tables)
    reach, _ = code_blocks(ranges, address, size, tables, no_return)
    return sorted(set(plain) - set(reach))


def no_return_addresses(game_cfg: dict, version: str) -> set[int]:
    """[decomp.no_return] of game.toml, {name: {version: "address"}}: the guest addresses, in `version`, of the
    functions that never return (a failed assertion, a panic)."""
    out = set()
    for per_version in (game_cfg.get("decomp", {}).get("no_return") or {}).values():
        a = per_version.get(version) if isinstance(per_version, dict) else None
        if a:
            out.add(int(str(a), 16))
    return out


# Floating-point instructions as DolRecomp guards them (src/frontend/decoder.h ppc_op_uses_fpu: every opcode from
# PPC_OP_STFIWX to PPC_OP_PS_SEL; src/backend/emitter.c emits `if (!ppc_fp_available_inline(ctx, cia)) return;` before
# each one, the "FPU unavailable" exception when MSR[FP] = 0). Primary opcodes: 48-55 lfs, lfsu, lfd, lfdu, stfs,
# stfsu, stfd, stfdu; 56, 57 psq_l, psq_lu; 60, 61 psq_st, psq_stu; 59 single-precision arithmetic; 63 double-precision
# arithmetic, compares and the FPSCR instructions; 4 paired singles and psq_lx/stx/lux/stux, except extended opcode
# 1014 (dcbz_l); 31 with the extended opcodes of lfsx, lfsux, lfdx, lfdux, stfsx, stfsux, stfdx, stfdux and stfiwx.
# This is a superset: an encoding of these opcodes that DolRecomp's decoder rejects (PPC_OP_UNKNOWN, not guarded) is
# counted too, which only makes the gateway decline more often (tests/decomp: checked against the guards of the whole
# generated code of both versions).
FPU_PRIMARY = frozenset({48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 59, 60, 61, 63})
FPU_X31 = frozenset({535, 567, 599, 631, 663, 695, 727, 759, 983})


def is_fpu_instruction(word: int) -> bool:
    """True if `word` is a floating-point instruction (one that raises "FPU unavailable" when MSR[FP] = 0)."""
    op, xo = word >> 26, (word >> 1) & 0x3FF
    if op in FPU_PRIMARY:
        return True
    if op == 4:
        return xo != 1014
    return op == 31 and xo in FPU_X31


def fpu_instructions(ranges: list[tuple[int, bytes]], address: int, size: int) -> list[int]:
    """Addresses of the floating-point instructions (is_fpu_instruction) of [address, address + size) of `ranges`."""
    for base, blob in ranges:
        if base <= address < base + len(blob):
            return [address + 4 * i for i in range(size // 4)
                    if is_fpu_instruction(_word(blob, address - base + 4 * i))]
    return []


def _paired_stack_access(word: int, r0: int | None) -> tuple[bool, int, int] | None:
    """(is a store, register, slot) of a paired access (psq_st, psq_stx, psq_l, psq_lx and update forms) of f14..f31 on
    the stack (based on r1), None for any other instruction. `r0`: its value if known (a large frame: li r0, d; psq_stx
    fN, r1, r0). ValueError for an access whose slot or format cannot be read (half pair, quantized, r0 unknown)."""
    op, reg, ra, rb = word >> 26, (word >> 21) & 31, (word >> 16) & 31, (word >> 11) & 31
    indexed = op == 4 and (word >> 1) & 0x3F in (6, 7, 38, 39)
    if reg < 14 or not (op in (56, 57, 60, 61) or indexed) or not (ra == 1 or (indexed and rb == 1)):
        return None
    name = f"paired access of f{reg} on the stack ({word:08X})"
    if indexed:
        store, update, fmt = bool(word & 2), (word >> 1) & 0x3F >= 38, (word >> 7) & 15
        if ra != 1 or rb != 0 or r0 is None:
            raise ValueError(f"{name}: its slot is not known")
        slot = r0
    else:
        store, update, fmt = op >= 60, op in (57, 61), (word >> 12) & 15
        slot = (word & 0xFFF) - ((word & 0x800) << 1)
    if update or fmt:
        raise ValueError(f"{name}: update form, half pair or quantized")
    return store, reg, slot


def paired_saves(words: list[int]) -> int:
    """Bit n set for each fN (14..31) that the original (its instruction `words`) saves as a pair on its stack and gives
    back: psq_st then psq_l (or psq_stx, psq_lx) of the same slot (registration::paired_fprs, gc_abi.h). ValueError when
    it holds a paired access of f14..f31 on the stack that is not such a save: the build then stops, since a register
    left out would be lost without a word (tools/build.py)."""
    stores: set[tuple[int, int]] = set()
    loads: set[tuple[int, int]] = set()
    r0: int | None = None
    for word in words:
        access = _paired_stack_access(word, r0)
        if access:
            (stores if access[0] else loads).add(access[1:])
        if word >> 16 == 0x3800:  # li r0, d
            r0 = (word & 0xFFFF) - ((word & 0x8000) << 1)
        elif access is None and not is_fpu_instruction(word):
            r0 = None  # any other instruction may write r0
    if stores != loads or len({reg for reg, _ in stores}) != len(stores):
        raise ValueError(f"paired stores (register, slot) {sorted(stores)} and loads {sorted(loads)} on the stack do "
                         f"not match")
    return sum(1 << reg for reg, _ in stores)


def paired_saves_of(words: dict[int, list[int]], names: dict[int, str]) -> dict[int, int]:
    """paired_saves() of each function {guest address: instruction words}; SystemExit naming those it cannot read."""
    out, errors = {}, []
    for address, code in words.items():
        try:
            out[address] = paired_saves(code)
        except ValueError as e:
            errors.append(f"{names.get(address, '?')} ({address:08X}): {e}")
    if errors:
        raise SystemExit("Registers saved as pairs not understood (tools/decomp_functions.py paired_saves):\n  " +
                         "\n  ".join(errors))
    return out


# Files outside the decompiled sources that decide what an oracle run measures, relative to the repository root
# (folders: every file below them): the basic-block analysis and the table checks (this file, decomp_common.py, the
# globals table checks and generation decomp_globals.py, the
# code reader symbols.py), the generation of the block hooks and of the registration table (build.py), the
# DolRecomp patch that compiles those hooks, the chassis that runs the original (runtime/core/cpu), the native OS
# whose idle detection detaches a write journal during the original (runtime/core/hle/native_os.c), and the CMake
# files that compile the oracle in (runtime/core/cmake/GcrtDecomp.cmake, GcrtRecomp.cmake for the header of the
# recompiled code, the root CMakeLists.txt). The DolRecomp checkout itself (commit and local changes,
# toolchain.git_head) is hashed too: it generates the code of the original.
ORACLE_HASHED_TOOLS = ["tools/decomp_functions.py", "tools/decomp_common.py", "tools/decomp_globals.py",
                       "tools/symbols.py", "tools/build.py",
                       "tools/patches/dolrecomp", "runtime/core/cpu", "runtime/core/hle/native_os.c",
                       "runtime/core/hle/native_irq.c", "runtime/core/hle/guest_fibers.c",
                       "runtime/core/cmake/GcrtDecomp.cmake", "runtime/core/cmake/GcrtRecomp.cmake", "CMakeLists.txt"]


THREAD_SWITCHING_NATIVES = tc.ROOT / "runtime" / "core" / "hle" / "thread_switching_natives.txt"


def thread_switching_natives(path: Path = THREAD_SWITCHING_NATIVES) -> set[str]:
    """Names of the native replacements that can switch threads (runtime/core/hle/thread_switching_natives.txt)."""
    out = set()
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.split("#", 1)[0].strip()
        if line:
            out.add(line)
    return out


# What decides whether a thread switches while a decompiled function calls guest code: an observation made with other
# versions of these files says nothing about a wait today. All in ORACLE_HASHED_TOOLS, so results read against the
# current sources come from an executable made of the current ones.
THREAD_SWITCHING_SOURCES = ("native_os.c", "native_irq.c", "guest_fibers.c")
OBSERVED_COLUMNS = ("version", "site", "target", "function", "label", "sources", "switching")


def thread_switching_digest() -> str:
    """Digest of THREAD_SWITCHING_SOURCES (runtime/core/hle), line ends normalized."""
    import hashlib
    h = hashlib.sha1()
    for name in THREAD_SWITCHING_SOURCES:
        h.update(name.encode() + b"\0" + (THREAD_SWITCHING_NATIVES.parent / name).read_bytes().replace(b"\r\n", b"\n") + b"\0")
    return h.hexdigest()[:12]


def observed_calls_path(game_cfg: dict) -> Path | None:
    """[decomp] observed_calls (relative to games/<game>/), None if the key is missing."""
    rel = game_cfg.get("decomp", {}).get("observed_calls")
    return game_cfg["_dir"] / rel if rel else None


def read_observed_calls(game_cfg: dict) -> list[dict]:
    """Rows of [decomp] observed_calls, one per (version, call site, target) that the oracle saw, columns
    OBSERVED_COLUMNS (tools/decomp_oracle.py report --record-observed writes them): `function` the row of the functions
    table whose original holds the site, `label` and `sources` the oracle run, `switching` the
    thread_switching_digest() of the runtime that ran it."""
    path = observed_calls_path(game_cfg)
    if path is None or not path.exists():
        return []
    _, columns = config(game_cfg)
    header, out, errors = None, [], []
    for n, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not raw.strip() or raw.startswith("#"):
            continue
        cells = raw.split("\t")
        if header is None:
            header = tuple(cells)
            if header != OBSERVED_COLUMNS:
                raise SystemExit(f"{path}:{n}: columns {', '.join(OBSERVED_COLUMNS)} expected (found {cells})")
            continue
        row = dict(zip(OBSERVED_COLUMNS, cells))
        try:
            if len(cells) != len(OBSERVED_COLUMNS) or not all(cells) or row["version"] not in columns \
                    or not re.fullmatch("[0-9a-f]{12}", row["sources"]):
                raise ValueError
            row["site"], row["target"] = int(row["site"], 16), int(row["target"], 16)
        except ValueError:
            errors.append(f"{path}:{n}: malformed row {raw[:80]!r}")
            continue
        out.append(row)
    if errors:
        raise SystemExit("Table of observed calls refused:\n  " + "\n  ".join(errors))
    return out


def is_indirect_call(word: int) -> bool:
    """bctrl or blrl: a call through a register (a bctr may be a jump table: never an observed call)."""
    return word >> 26 == 19 and word & 1 == 1 and (word >> 1) & 0x3FF in (16, 528)


def observed_call_targets(game_cfg: dict, version: str, dol: Path,
                          allow_stale: bool = False) -> tuple[dict[int, set[int]], set[int]]:
    """({site: targets}, the stale sites) of [decomp] observed_calls for `version`: the targets the oracle saw
    called there without the thread being parked. Seen, not proven: tools/build.py check_thread_switching says what
    that allows (every target is followed, those of a stale site too: they can only refuse). Each row is checked against the program: the site is an indirect call of the original of `function`
    and the target is a known function start of the DOL (a target in a REL is never recorded); a row that does not
    hold refuses the build. That the oracle really ran is not checked here: a row is written by the tool, not by hand. A row made with another thread_switching_digest() is out of date; a site
    with no other row is stale, except with `allow_stale` (an oracle build, the one that records it again)."""
    rows = [r for r in read_observed_calls(game_cfg) if r["version"] == version]
    if not rows:
        return {}, set()
    import symbols as sy  # noqa: E402
    ranges = sy.Image.from_dol(dol).ranges
    table = {f.name: f for f in read_table(game_cfg)}
    known = known_entries(game_cfg, version).sizes
    current = thread_switching_digest()
    out: dict[int, set[int]] = {}
    fresh: set[int] = set()
    errors = []
    for r in rows:
        site, target, f = r["site"], r["target"], table.get(r["function"])
        start = f.addresses.get(version) if f is not None and f.module == "dol" else None
        base, blob = _code_of(ranges, site)
        if start is None or not start <= site < start + f.size_in(version):
            errors.append(f"{site:08X}: not in {r['function']}, a function of the functions table")
        elif blob is None or site % 4 or not is_indirect_call(_word(blob, site - base)):
            errors.append(f"{site:08X} in {r['function']}: not an indirect call")
        elif ("dol", target) not in known:
            errors.append(f"{site:08X}: target {target:08X} is not the start of a known function of the DOL")
        else:
            out.setdefault(site, set()).add(target)
            if allow_stale or r["switching"] == current:
                fresh.add(site)
    if errors:
        raise SystemExit(f"observed calls of {version} refused (record them again: tools/decomp_oracle.py report "
                         "--record-observed):\n  " + "\n  ".join(errors))
    return out, set(out) - fresh


class ProvenTables:
    """Jump tables of a program's code, for switching_reach. `sections`: (start, size, load), `load` giving the memory
    of that module for jump_analysis (code and data, relocated for a REL). A section is only read when the walk meets
    a bctr in it, so a closure without one costs nothing.

    The walk starts at call targets and knows no function bounds, and a build has no function list it can always rely
    on. So each section goes through jump_analysis as ONE span. Its checks only get stricter on the branch targets (all
    of the section's, a superset of the function's). The one that gets looser is that an entry must be inside the
    function: here it must be inside the section. The compare, the bound, the table address and the indexed load are
    proven as for a function, and tests/decomp/run_thread_switch_refusal_test.py checks the result against the census
    per function.

    This relaxed proof serves switching_reach only, and it fails in the dangerous direction: a mis-recognised table
    (the pattern found in dead code or decoded data) would be taken for true with targets outside its function, the
    real callee behind the bctr would be missed, and the site would turn from `partial` into `complete` wrongly. Rerun
    run_thread_switch_refusal_test whenever jump_analysis or _prove_table changes."""

    def __init__(self, sections: list[tuple[int, int, Callable]]):
        self.sections = sections
        self.analysis: dict[int, JumpAnalysis] = {}
        self.memory: dict[int, object] = {}

    def _section(self, site: int) -> tuple[int, int, object] | None:
        for start, size, load in self.sections:
            if start <= site < start + size:
                if start not in self.memory:
                    self.memory[start] = load()
                return start, size, self.memory[start]
        return None

    def entries(self, site: int) -> tuple[int, ...] | None:
        """Targets of the bctr at `site` if its table is proven, by table index; None otherwise."""
        found = self._section(site)
        if found is None:
            return None
        start, size, memory = found
        if start not in self.analysis:
            self.analysis[start] = jump_analysis(memory, start, size)
        table = self.analysis[start].tables.get(site)
        return table.entries if table else None

    def word(self, site: int) -> int | None:
        """The word at `site` as its section's memory gives it (relocated for a REL); None outside the sections."""
        found = self._section(site)
        return found[2].word(site) if found else None


@dataclass
class LocalScan:
    callees: set[int]        # targets of the direct calls and of the jumps that may be tail calls
    indirect: list[int]      # bctrl, bclrl, and bctr without a proven table: their targets are unknown
    unresolved: list[int]    # calls whose target is an unapplied REL relocation (another module): unknown
    outside: list[int]       # addresses reached that are not code the walk can read
    tables: list[int]        # bctr whose proven table was followed


def _local_scan(ranges: list[tuple[int, bytes]], entry: int, rel_bases: set[int], natives: frozenset[int] = frozenset(),
                tables: ProvenTables | None = None) -> LocalScan:
    """Control flow of the code at `entry`, followed through its conditional and unconditional branches until every
    path ends (blr, bctr, rfi, or an address outside the code). A `b` is followed as a jump and also reported as a
    callee (a tail call is a call); a conditional branch to an address of `natives` too, so the native is seen by name.
    Both go on through the guest body of a native, which may not run: the walk may then find more than the native does,
    never less. A bctr with a proven table (`tables`) goes on at each entry. In a REL module (`rel_bases`: start of its
    code sections) a branch is read relocated from `tables` (rel_memory: in the file, a call to the DOL aims at the
    module's `_unresolved`, issue #81), and a branch whose displacement is still 0 is an unapplied relocation (to
    another module, or without `tables`): its target is not known here.

    A blr is taken for a return. That is an assumption: mtlr of a computed value then blr is a jump this walk does not
    see. Counted in the DOL of both versions of the game (RELs not counted): about 4 such sites per version, all in the
    TRK debugger or __OSDBIntegrator."""
    seen: set[int] = set()
    todo = [entry]
    scan = LocalScan(set(), [], [], [], [])
    while todo:
        at = todo.pop()
        while at not in seen:
            base, blob = _code_of(ranges, at)
            if blob is None or at - base + 4 > len(blob):
                scan.outside.append(at)
                break
            seen.add(at)
            w = _word(blob, at - base)
            op, lk = w >> 26, w & 1
            if op in (16, 18) and tables is not None and base in rel_bases:
                w = tables.word(at) or w  # relocated: same opcode and link bit, the target filled in
            if op == 18:
                if (w & 0x03FFFFFC) == 0 and not (w & 2) and base in rel_bases:
                    scan.unresolved.append(at)
                    if not lk:
                        break
                    at += 4
                    continue
                t = _branch_target(w, at)
                scan.callees.add(t)
                if lk:
                    at += 4
                    continue
                todo.append(t)  # a jump inside the function, or a tail call (also a callee above)
                break
            if op == 16:
                t = _branch_target(w, at)
                bo = (w >> 21) & 0x1F
                if lk or t in natives:
                    scan.callees.add(t)
                if not lk:
                    todo.append(t)
                if not lk and (bo & 0x14) == 0x14:  # branch always
                    break
                at += 4
                continue
            if op == 19:
                xo = (w >> 1) & 0x3FF
                bo = (w >> 21) & 0x1F
                if xo in (16, 528):  # bclr, bcctr
                    if lk:
                        scan.indirect.append(at)  # bctrl, bclrl: indirect call
                        at += 4
                        continue
                    if xo == 528:  # bctr: jump table or indirect tail call
                        entries = tables.entries(at) if tables and (bo & 0x14) == 0x14 else None
                        if entries is None:
                            scan.indirect.append(at)
                        else:
                            scan.tables.append(at)
                            todo.extend(entries)
                    if (bo & 0x14) == 0x14:
                        break
                    at += 4
                    continue
                if xo == 50:  # rfi
                    break
            at += 4
    return scan


def switching_reach(ranges: list[tuple[int, bytes]], entries: list[int], hooks: dict[int, str],
                    switching: set[str], rel_bases: set[int] | None = None, tables: ProvenTables | None = None,
                    observed: dict[int, set[int]] | None = None,
                    declared: dict[int, tuple[int, ...]] | None = None) -> dict[int, dict]:
    """For each entry, the static closure of its calls (issue #65). "No callee that waits" is true or unknown, never
    assumed: `closure` is "complete" when every transitive call is known, "partial(n)" with n the distinct places
    where it is not ("sites": indirect calls and bctr without a proven table, plus addresses that are not readable
    code; "unresolved": calls that are an unapplied REL relocation, also counted in n). A complete closure without
    `path` means every call is known and no call reaches a native of `switching`; it does not mean nothing can wait:
    guest code that busy-waits (on a flag, on a DMA) calls no such native. A partial closure says nothing about what it
    could not follow. An unknown call blocks the claim instead of reading as no call, as in REA (MIT, its
    src/domain/functionCallCoverage.ts: the idea, no code).

    {entry: {"path": [address, ..., native name] to a thread-switching native, or None; "closure"; "indirect": distinct
    indirect sites; "sites"; "unresolved"; "tables": bctr followed through a proven table; "observed": {site: targets}
    of the unknown sites `observed` has targets for; "observed_path": the sites on `path` that are such a target}}.

    A hooked address whose name is a native replacement (any name of `hooks` except "decomp", "game", "oracle-block",
    "oracle-call", "extra") is a leaf: its guest body does not run; hle/thread_switching_natives.txt lists those that
    run a guest callback before they return. A decompiled function is followed through its original (functional
    decompilation: the same calls). `tables`: bctr whose table is proven are followed, without it they stay unknown;
    it also gives the relocated branches of the REL code (a call to the DOL is followed to its target).
    `observed`: {site: targets seen at run time}, followed too, but what was seen is not all that can happen: the site
    stays unknown and the function partial, and a path through one is reported as such (`observed_path`).
    `declared`: {site: targets} proven by indirect_call_targets: followed like direct calls, the site is known
    ("declared": the declared sites met). A callable value (an `argument` site, lot 4 M2) gives the targets for the
    closure walked so far (`parent`) and the entry, or None: called again until the closure stops growing, and the
    site stays unknown if the final closure leaves it unknown."""
    rel_bases = rel_bases or set()
    observed = observed or {}
    declared = declared or {}
    followed = ("decomp", "game", "oracle-block", "oracle-call", "extra")
    natives = frozenset(a for a, name in hooks.items() if name not in followed)
    cache: dict[int, LocalScan] = {}
    out: dict[int, dict] = {}
    for entry in entries:
        parent: dict[int, int | None] = {entry: None}
        through: dict[int, int] = {}  # callee reached only through an observed target -> its site
        queue = [entry]
        found = None
        indirect: dict[int, None] = {}
        other: dict[int, None] = {}
        unresolved: dict[int, None] = {}
        table_sites: dict[int, None] = {}
        seen_at: dict[int, list[int]] = {}
        declared_sites: dict[int, None] = {}
        deferred: dict[int, int] = {}  # `argument` site met -> its function (targets depend on the closure, lot 4 M2)
        while True:
            while queue:
                f = queue.pop(0)
                if f != entry and f in natives:
                    if found is None and hooks[f] in switching:
                        found = f
                    continue  # native: its guest body does not run
                if f not in cache:
                    cache[f] = _local_scan(ranges, f, rel_bases, natives, tables)
                scan = cache[f]
                for site in scan.indirect:
                    if site in declared and callable(declared[site]):
                        deferred[site] = f
                    elif site in declared:
                        declared_sites[site] = None
                        for c in declared[site]:
                            if c not in parent:
                                parent[c] = f
                                queue.append(c)
                indirect.update(dict.fromkeys(x for x in scan.indirect if x not in declared))
                other.update(dict.fromkeys(scan.outside))
                unresolved.update(dict.fromkeys(scan.unresolved))
                table_sites.update(dict.fromkeys(scan.tables))
                for c in sorted(scan.callees):
                    if c not in parent:
                        parent[c] = f
                        queue.append(c)
                for site in (x for x in scan.indirect if x not in declared):
                    seen_at[site] = sorted(observed.get(site, ()))
                    for c in seen_at[site]:
                        if c not in parent:
                            parent[c] = f
                            through[c] = site
                            queue.append(c)
            # The `argument` sites met: their targets are the values the callers reached so far pass; a target not yet
            # reached is walked, which may reach more callers: repeated until nothing new (the closure only grows).
            for site, f in deferred.items():
                for c in declared[site](parent, entry) or ():
                    if c not in parent:
                        parent[c] = f
                        queue.append(c)
            if not queue:
                break
        for site, f in deferred.items():
            if declared[site](parent, entry) is None:   # unknown in the final closure: the site stays unknown
                indirect[site] = None
                seen_at[site] = sorted(observed.get(site, ()))
            else:
                declared_sites[site] = None
        path = None
        observed_path: list[int] = []
        if found is not None:
            path = [hooks[found]]
            node = found
            while node is not None:
                if node in through:
                    observed_path.insert(0, through[node])
                node = parent[node]
                if node is not None:
                    path.insert(0, f"{node:08X}")
        sites = sorted(set(indirect) | set(other))
        unknown = len(sites) + len(unresolved)
        out[entry] = {"path": path, "closure": f"partial({unknown})" if unknown else "complete",
                      "indirect": len(indirect), "sites": sites, "unresolved": list(unresolved),
                      "tables": len(table_sites), "observed": {s: t for s, t in seen_at.items() if t},
                      "observed_path": observed_path, "declared": sorted(declared_sites)}
    return out


INDIRECT_KINDS = ("virtual", "unset", "class_table", "stored", "table_walk", "list_walk", "argument",
                  "constant_argument")
NO_CLASS_KINDS = ("unset", "stored", "table_walk", "list_walk", "constant_argument")


def read_indirect_calls(game_cfg: dict) -> list[dict]:
    """Rows of [decomp] indirect_calls (relative to games/<game>/; missing key or file = no row): one indirect call
    site whose targets are declared, its address in each version ([decomp.columns]), `kind` and `class`. Columns:
    name, the address columns, kind, class, reason. Kinds: `virtual` (a virtual call on an object whose static type is
    `class`: the targets are the slot read at the site in the vtables of that class and of every class derived from
    it, tools/rtti_scan.py); `unset` (class "-": a call through a function pointer read from a global that no code
    stores to, so the call never happens: no target); `class_table` (class = the function that registers the class
    tables, [decomp.class_tables.<name>]: a call through a word of a registered table); `stored` (class "-": a call
    through the pointer of a global word, whose targets are every value the program stores there); lot 4 M2:
    `table_walk` and `list_walk` (class "-": a call through a word of the elements of a constant table walked to its
    sentinel, or of the nodes of a list walked from a global head) and `argument` (class = the registering function
    of the class tables whose words the callers may pass: a call through a function pointer received as argument);
    B3: `constant_argument` (class "-": the same call, when every caller of the program passes a constant function or
    passes on its own argument)."""
    rel = game_cfg.get("decomp", {}).get("indirect_calls")
    path = game_cfg["_dir"] / rel if rel else None
    if path is None or not path.exists():
        return []
    _, columns = config(game_cfg)
    header, out, errors = None, [], []
    for n, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not raw.strip() or raw.startswith("#"):
            continue
        cells = raw.split("\t")
        if header is None:
            header = cells
            missing = [c for c in ["name", *columns.values(), "kind", "class", "reason"] if c not in header]
            if missing:
                raise SystemExit(f"{path}:{n}: missing columns {missing} (header: {header})")
            continue
        row = dict(zip(header, cells))
        if len(cells) != len(header):
            errors.append(f"{path}:{n}: {len(cells)} cells, {len(header)} columns")
        elif row["kind"] not in INDIRECT_KINDS:
            errors.append(f"{path}:{n}: kind {row['kind']!r}, expected one of {INDIRECT_KINDS}")
        elif (row["class"] == "-") != (row["kind"] in NO_CLASS_KINDS):
            errors.append(f"{path}:{n}: class {row['class']!r}: a class for `virtual` (the registering function for "
                          f"`class_table` and `argument`), '-' for {', '.join(f'`{k}`' for k in NO_CLASS_KINDS)}")
        else:
            try:
                row["sites"] = {v: int(row[c], 16) for v, c in columns.items()}
            except ValueError:
                errors.append(f"{path}:{n}: an address is not hexadecimal")
                continue
            out.append(row)
    if errors:
        raise SystemExit("indirect calls table:\n  " + "\n  ".join(errors))
    return out


def _site_load(prog, site: int, window: int = 8) -> tuple[int, int] | None:
    """(base register, displacement) of the `lwz r12,D(rB)` that feeds `mtctr r12; bctrl` at `site`, the sequence the
    original compiler emits for a call through a pointer it has just loaded; None for any other code. The load is
    searched at most `window` instructions back; no instruction in between may name r12 in a register field or be a
    branch (conservative: one that only reads r12 refuses too). [hypothesis: no branch lands between the load and the
    call; the compiler's sequence is one basic block]."""
    move, call = prog.word(site - 4), prog.word(site)
    if move != 0x7D8903A6 or call != 0x4E800421:                                    # mtctr r12, bctrl
        return None
    for at in range(site - 8, site - 8 - 4 * window, -4):
        w = prog.word(at)
        if w is None or w >> 26 in (16, 18, 19):
            return None
        if w >> 26 == 32 and (w >> 21) & 31 == 12:                                   # lwz r12, D(rB)
            d = w & 0xFFFF
            return (w >> 16) & 31, d - 0x10000 if d & 0x8000 else d
        if 12 in ((w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31):
            return None
    return None


def _site_load_address(prog, site: int, window: int = 8) -> int | None:
    """Address of the `lwz r12` that _site_load finds for the call at `site`."""
    if _site_load(prog, site, window) is None:
        return None
    return next(at for at in range(site - 8, site - 8 - 4 * window, -4)
                if prog.word(at) >> 26 == 32 and (prog.word(at) >> 21) & 31 == 12)


_NOT_CODE = re.compile(r"//[^\n]*|/\*.*?\*/|\"(?:\\.|[^\"\\\n])*\"", re.S)
VIRTUAL_DECL_RE = re.compile(r"\bGC_VIRTUAL\s*\(\s*(\w+)\s*,\s*(\d+)\s*\)")
VIRTUAL_CALL_RE = re.compile(r"\bGC_VIRTUAL_CALL\s*\(\s*([A-Za-z_]\w*)\s*,\s*(\w+)\s*\)")
EXPORT_RE = re.compile(r"\bGC_DECOMP_EXPORT\s*\(\s*(\w+)\s*,\s*([^,]+),")


def _closing(text: str, start: int, opening: str, closing: str) -> int:
    """Index just past the bracket that closes the one at `start` (len(text) when it is not closed)."""
    depth = 0
    for i in range(start, len(text)):
        depth += (text[i] == opening) - (text[i] == closing)
        if depth == 0:
            return i + 1
    return len(text)


class VirtualSources:
    """What the decompiled source says of a virtual call site (P2 follow-up of the guardian, lot 3 M0): the static
    type of the object of every GC_VIRTUAL_CALL of a given slot in the function that holds the site. Read from
    games/<game>/decomp/src with comments and string literals blanked. The function is the row of the functions table
    whose range holds the site; its source is the definition named by its GC_DECOMP_EXPORT (a member function through
    method_entry<&Class::Method>, or a free function); the slot of a method name is its GC_VIRTUAL(name, slot); the
    static type of `this` is the class of the member function, of another object its declaration `Type* name`,
    `PTR(Type) name` or `ptr<Type> name` in the function or its file. [hypothesis: one declaration per name in a file;
    a name declared twice with two types refuses, as an ambiguous site does.]"""

    def __init__(self, game_cfg: dict):
        src = game_cfg["_dir"] / "decomp" / "src"
        self.files = {p: _NOT_CODE.sub(lambda m: re.sub(r"[^\n]", " ", m.group(0)), p.read_text(encoding="utf-8"))
                      for p in files_below(src) if p.suffix in (".c", ".cpp", ".h")} if src.is_dir() else {}
        self.rows = [f for f in read_table(game_cfg) if f.module == "dol"]
        self.slots: dict[str, set[int]] = {}
        self.exports: dict[str, str] = {}
        for text in self.files.values():
            for name, slot in VIRTUAL_DECL_RE.findall(text):
                self.slots.setdefault(name, set()).add(int(slot))
            for name, expr in EXPORT_RE.findall(text):
                self.exports[name] = expr.strip()

    def classes(self, version: str, site: int, slot: int) -> tuple[set[str], str]:
        """(static types of the objects of the calls of `slot`, where) or (empty set, why none could be read)."""
        holder = [f for f in self.rows if f.addresses.get(version) is not None
                  and f.addresses[version] <= site < f.addresses[version] + f.size_in(version)]
        if len(holder) != 1:
            return set(), f"{len(holder)} rows of the functions table hold the site (one expected)"
        name = holder[0].name
        expr = self.exports.get(name)
        if expr is None:
            return set(), f"{name}: no GC_DECOMP_EXPORT"
        m = re.search(r"method_entry<\s*&\s*(?:\w+::)*?(\w+)::(\w+)\s*>", expr)
        owner, func = (m.group(1), m.group(2)) if m else (None, expr.split("::")[-1])
        head = re.compile((rf"\b{owner}::" if owner else r"(?<![\w:])") + rf"{func}\s*\(")
        found = []
        for path, text in self.files.items():
            for h in head.finditer(text):
                close = _closing(text, h.end() - 1, "(", ")")
                brace = re.match(r"\s*(?:const\s*)?\{", text[close:])
                if brace:
                    body_start = close + brace.end() - 1
                    found.append((path, text, text[h.end():close] + text[body_start:_closing(text, body_start, "{", "}")]))
        if len(found) != 1:
            return set(), f"{name}: {len(found)} definitions of {owner + '::' if owner else ''}{func} (one expected)"
        path, text, body = found[0]
        where = f"{name} ({path.name}, {owner + '::' if owner else ''}{func})"
        types = set()
        for obj, method in VIRTUAL_CALL_RE.findall(body):
            if slot not in self.slots.get(method, ()):
                continue
            if obj == "this":
                types.add(owner or "?this outside a member function")
                continue
            decl = {d for scope in (body, text) for d in re.findall(
                rf"(?:\b(\w+)\s*\*\s*|\b(?:PTR|ptr)\s*[(<]\s*(\w+)\s*[)>]\s*){obj}\b(?!\s*\()", scope)}
            names = {a or b for a, b in decl}
            types.add(names.pop() if len(names) == 1 else f"?{obj} declared as {sorted(names) or 'nothing found'}")
        if not types:
            return set(), f"{where}: no GC_VIRTUAL_CALL of a method of slot {slot}"
        return types, where


# Data flow of one function, for the `class_table` and `stored` indirect calls (lot 3 M1). Values of the general
# registers: ("c", v) a constant (r2 and r13 hold their small-data bases); ("in", r, k) the value register r had at the
# entry, plus k (r1: the stack pointer; r3..r10: the arguments); ("mem", r, k) the word at the entry value of r plus k
# (r other than r1), read before any store whose address is unknown or relative to an argument; ("g", a) a value the
# word at the constant address a held when it was read (lot 4 M2). A stack word of the
# function (address ("in", 1, k)) keeps the value last stored there. Anything else is unknown (absent). Direct
# branches and proven jump tables (jump_analysis) are followed; at a join a value is kept only when every way in
# agrees. A call (bl, bctrl, blrl) forgets r0 and r3..r12 (volatile in the PowerPC EABI) and keeps the stack words;
# a call of a save or restore ladder of the ABI forgets only the registers it restores (register_ladder, lot 4 M2).
# [hypothesis: a callee does not write the caller's stack frame; a store to a constant address never reaches an
# argument structure (the callers checked by the `stored` kind pass stack structures).]
@dataclass
class Flow:
    stores: list[tuple[int, tuple | None, tuple | None]] = field(default_factory=list)  # (at, address, value)
    calls: list[tuple[int, int | None, dict, dict]] = field(default_factory=list)      # (at, target, regs, stack)
    loads: dict[int, tuple | None] = field(default_factory=dict)  # lwz, lwzu -> address read
    bases: dict[int, tuple | None] = field(default_factory=dict)  # lwz, lwzu -> value of the base register
    reached: set[int] = field(default_factory=set)      # instructions reached from the entry
    refused: str = ""                                   # why the flow is not complete ("" = complete)

    def call(self, site: int) -> tuple[int, int | None, dict, dict] | None:
        """The record of the call at `site` with what is known there on EVERY path, or None when the flow does not
        reach it. `calls` holds one record per visit, in the order of the visits: the first one knows a single path,
        the last one the merged state (function_flow visits an instruction again each time its state changes)."""
        return next((c for c in reversed(self.calls) if c[0] == site), None)


_FLOW_VOLATILE = (0, *range(3, 13))
_FLOW_STORE_OTHER = {38, 39, 44, 45, 52, 53, 54, 55}    # stb(u), sth(u), stfs(u), stfd(u)
_FLOW_X31_STORES = frozenset({150, 151, 183, 215, 247, 407, 439, 661, 662, 663, 695, 725, 727, 759, 918, 983})


def _flow_add(v: tuple | None, k: int) -> tuple | None:
    if v is None or v[0] not in ("c", "in"):
        return None
    return ("c", (v[1] + k) & 0xFFFFFFFF) if v[0] == "c" else ("in", v[1], v[2] + k)


def register_ladder(prog, t: int) -> tuple[int, ...] | None:
    """General registers that a call of `t` writes when `t` enters a save or restore ladder of the ABI (_savegpr_N,
    _restgpr_N, _savefpr_N, _restfpr_N: only `stw/lwz/stfd/lfd rN, d(r11)` up to a blr; lot 4 M2): () for a save, the
    restored registers for a restore. None for any other code: a call of it forgets the volatile registers."""
    written: list[int] = []
    for at in range(t, t + 4 * 40, 4):
        w = prog.word(at)
        if w == 0x4E800020:                                             # blr
            return tuple(written) if at > t else None
        if w is None or w >> 26 not in (32, 36, 50, 54) or (w >> 16) & 31 != 11:
            return None
        if w >> 26 == 32:
            written.append((w >> 21) & 31)
    return None


def function_flow(prog, address: int, size: int, sda: dict[int, int], entry: dict | None = None,
                  prune: Callable | None = None) -> Flow:
    """Flow of the function [address, address + size) of `prog` (word(a) -> word or None). `entry`: register values at
    the entry (default: r1 and the arguments as ("in", r, 0), r2/r13 their bases). `prune(site, table, regs)`, with the
    registers at the compare of the table's index: None to follow every entry of a proven table and its bound branch,
    or (entries, bound branch too). Every store and call is
    recorded with the values known there. A refused flow (unproven table, unmodelled instruction) proves nothing."""
    out = Flow()
    end = address + size
    try:
        jumps = jump_analysis(prog, address, size)
    except ValueError as e:
        out.refused = str(e)
        return out
    if entry is None:
        entry = {r: ("in", r, 0) for r in (1, *range(3, 11))} | {r: ("c", b) for r, b in sda.items()}
    states: dict[int, tuple[dict, dict, bool]] = {address: (dict(entry), {}, False)}
    work = [address]

    def flow_to(at: int, regs: dict, stack: dict, clob: bool) -> None:
        old = states.get(at)
        new = (regs, stack, clob) if old is None else (
            {r: v for r, v in old[0].items() if regs.get(r) == v},
            {k: v for k, v in old[1].items() if stack.get(k) == v}, old[2] or clob)
        if new != old:
            states[at] = (dict(new[0]), dict(new[1]), new[2])
            work.append(at)

    while work:
        at = work.pop()
        regs, stack, clob = dict(states[at][0]), dict(states[at][1]), states[at][2]
        out.reached.add(at)
        w = prog.word(at)
        if w is None or not address <= at < end:
            out.refused = f"{at:08X} is outside the function or the image"
            return out
        op, rs, ra, rb, xo = w >> 26, (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31, (w >> 1) & 0x3FF
        imm = w & 0xFFFF
        simm = imm - 0x10000 if imm & 0x8000 else imm
        nexts: list[int] = [at + 4]
        if op == 18:                                                    # b, bl
            t = _branch_target(w, at)
            if w & 1:
                out.calls.append((at, t, dict(regs), dict(stack)))
                ladder = register_ladder(prog, t)
                for r in _FLOW_VOLATILE if ladder is None else ladder:
                    regs.pop(r, None)
            elif address <= t < end:
                nexts = [t]
            else:
                out.calls.append((at, t, dict(regs), dict(stack)))      # tail call
                nexts = []
        elif op == 16:                                                  # bc
            if w & 1:
                out.refused = f"conditional call at {at:08X}"
                return out
            t = _branch_target(w, at)
            nexts = [t] if (w >> 21) & 0x14 == 0x14 else [t, at + 4]
        elif op == 19 and xo in (16, 528):                              # bclr, bcctr
            always = (w >> 21) & 0x14 == 0x14
            if w & 1:                                                   # bctrl, blrl
                out.calls.append((at, None, dict(regs), dict(stack)))
                for r in _FLOW_VOLATILE:
                    regs.pop(r, None)
            elif xo == 528 and at in jumps.tables:
                table = jumps.tables[at]
                chosen = prune(at, table, states[table.compare][0]) if prune and table.compare in states else None
                nexts = list(table.entries if chosen is None else chosen[0])
                if (chosen is None or chosen[1]) and table.default is not None:
                    nexts.append(table.default)
                always = False
                nexts = sorted(set(nexts))
            elif xo == 528 and at in jumps.refused:
                out.refused = f"jump table at {at:08X} not proven: {jumps.refused[at]}"
                return out
            elif xo == 528:
                out.calls.append((at, None, dict(regs), dict(stack)))  # indirect tail call
            if always and not (w & 1):
                nexts = [] if xo in (16, 528) and at not in jumps.tables else nexts
        else:
            written = _gpr_written(w)
            if written is None:
                out.refused = f"instruction {w:08X} at {at:08X} is not modelled"
                return out
            value = None
            base = ("c", 0) if ra == 0 else regs.get(ra)
            if op == 15:                                                # lis, addis
                value = ("c", (base[1] + (imm << 16)) & 0xFFFFFFFF) if base and base[0] == "c" else None
            elif op == 14:                                              # li, addi
                value = _flow_add(base, simm)
            elif op == 24 and regs.get(rs, ("",))[0] == "c":            # ori
                value = ("c", regs[rs][1] | imm)
            elif op == 31 and xo == 444 and rs == rb:                   # mr, mr.
                value = regs.get(rs)
            ea = _flow_add(regs.get(ra), simm) if ra and 32 <= op <= 55 else None
            on_stack = ea is not None and ea[0] == "in" and ea[1] == 1
            if op in (36, 37):                                          # stw, stwu
                out.stores.append((at, ea, regs.get(rs)))
                if on_stack:
                    stack[ea[2]] = regs.get(rs)
                elif ea is None or ea[0] != "c":
                    clob = True
            elif op in _FLOW_STORE_OTHER:
                out.stores.append((at, ea, None))
                if on_stack:
                    for k in [k for k in stack if ea[2] - 8 < k < ea[2] + 8]:
                        del stack[k]
                elif ea is None or ea[0] != "c":
                    clob = True
            elif op == 47:                                              # stmw
                for i, r in enumerate(range(rs, 32)):
                    e = _flow_add(ea, 4 * i)
                    out.stores.append((at, e, regs.get(r)))
                    if e is not None and e[0] == "in" and e[1] == 1:
                        stack[e[2]] = regs.get(r)
                if not on_stack:
                    clob = True
            elif op == 31 and xo in _FLOW_X31_STORES:                   # indexed stores: address not followed
                out.stores.append((at, None, None))
                clob = True
                stack.clear()
            elif op in (32, 33):                                        # lwz, lwzu
                out.loads[at] = ea if out.loads.get(at, ea) == ea else None
                out.bases[at] = regs.get(ra) if out.bases.get(at, regs.get(ra)) == regs.get(ra) else None
                if on_stack:
                    value = stack.get(ea[2])
                elif ea is not None and ea[0] == "in" and not clob:
                    value = ("mem", ea[1], ea[2])
                elif ea is not None and ea[0] == "c":
                    value = ("g", ea[1])                                # a value the global word held (lot 4 M2)
            for r in written:
                regs.pop(r, None)
            if op in (33, 37, 39, 45, 53, 55) and ea is not None:       # update forms: rA = the address
                regs[ra] = ea
            if value is not None:
                regs[rs if op in (32, 33) else (written[0] if written else rs)] = value
        for t in nexts:
            if address <= t < end:
                flow_to(t, regs, stack, clob)
            else:
                out.refused = out.refused or f"branch at {at:08X} leaves the function to {t:08X}"
    return out


class ProgramIndex:
    """What the `class_table` and `stored` proofs ask of the whole program (DOL and RELs, tools/gcimage.py): the
    direct calls to each address, the addresses the code forms (gcimage.code_references), the data words, the
    function bounds of the DOL (known_entries) and the flow of a function (cached)."""

    def __init__(self, game_cfg: dict, version: str, prog, sda: dict[int, int]):
        import gcimage  # noqa: E402
        self.prog, self.sda = prog, sda
        self.formed: dict[int, list[int]] = {}
        gcimage.code_references(prog, sda, sites=self.formed)
        self.calls: dict[int, list[int]] = {}
        for s in prog.code_segments():
            for i in range(0, len(s.data) - 3, 4):
                w = int.from_bytes(s.data[i:i + 4], "big")
                if w >> 26 == 18 and w & 1:
                    self.calls.setdefault(gcimage.branch_target(w, s.addr + i), []).append(s.addr + i)
        self.data_words: set[int] = set()
        for s in prog.data_segments():
            self.data_words.update(int.from_bytes(s.data[i:i + 4], "big") for i in range(0, len(s.data) - 3, 4))
        known = known_entries(game_cfg, version)
        sizes = {}
        for (module, a), by in known.sizes.items():
            got = {s for s in by.values() if s}
            if module == "dol" and len(got) == 1:
                sizes[a] = got.pop()
        self.starts = sorted(sizes)
        self.sizes = sizes
        self.flows: dict[tuple, Flow] = {}
        self.formed_sorted: list[int] = []
        self.preds: dict[int, dict[int, list[int]] | str] = {}
        self.live: dict[tuple[int, int], set[int]] = {}         # _live_code
        self.jumps: dict[int, list[int]] | None = None

    def function_of(self, at: int) -> int | None:
        import bisect
        i = bisect.bisect_right(self.starts, at) - 1
        return self.starts[i] if i >= 0 and at < self.starts[i] + self.sizes[self.starts[i]] else None

    def address_taken(self, f: int) -> bool:
        return f in self.formed or f in self.data_words

    def tail_jumps(self, f: int) -> list[int]:
        """Direct branches without link (b, bc) from outside the function at `f` to its first instruction."""
        if self.jumps is None:
            self.jumps = {}
            for s in self.prog.code_segments():
                for i in range(0, len(s.data) - 3, 4):
                    w = int.from_bytes(s.data[i:i + 4], "big")
                    if w >> 26 in (16, 18) and not w & 1:
                        self.jumps.setdefault(_branch_target(w, s.addr + i), []).append(s.addr + i)
        return [s for s in self.jumps.get(f, []) if not f <= s < f + self.sizes.get(f, 0)]

    def entry_points(self) -> set[int]:
        """Every address control may reach other than from the instruction before it: the target of a direct branch
        (b, bc, with or without link), a formed address (gcimage.code_references) or a data word (B3)."""
        if getattr(self, "_entries", None) is None:
            self._entries = set(self.formed) | self.data_words
            for s in self.prog.code_segments():
                for i in range(0, len(s.data) - 3, 4):
                    w = int.from_bytes(s.data[i:i + 4], "big")
                    if w >> 26 in (16, 18):
                        self._entries.add(_branch_target(w, s.addr + i))
        return self._entries

    def predecessors(self, f: int) -> dict[int, list[int]] | str:
        """{instruction of the function at `f`: the instructions of it control may come from}, or why not known."""
        if f not in self.preds:
            end = f + self.sizes[f]
            out: dict[int, list[int]] | str = {}
            try:
                jumps = jump_analysis(self.prog, f, self.sizes[f])
            except ValueError as e:
                self.preds[f] = str(e)
                return self.preds[f]
            for at in range(f, end, 4):
                w = self.prog.word(at)
                nexts = _successors(w, at, f, end, jumps) if w is not None else f"{at:08X} is not readable code"
                if isinstance(nexts, str):
                    out = nexts
                    break
                for t in nexts:
                    out.setdefault(t, []).append(at)
            self.preds[f] = out
        return self.preds[f]

    def flow(self, f: int, entry: dict | None = None, prune: Callable | None = None, key=None) -> Flow:
        k = (f, key)
        if k not in self.flows:
            self.flows[k] = function_flow(self.prog, f, self.sizes[f], self.sda, entry, prune)
        return self.flows[k]

    def call_at(self, site: int, entry_key=None) -> tuple[int, Flow, tuple | None]:
        """(function, flow, call record) of the direct call at `site`; record None when the flow does not reach it."""
        f = self.function_of(site)
        fl = self.flow(f)
        rec = fl.call(site)
        return f, fl, rec


def _is_function(index: ProgramIndex, v: int) -> bool:
    return v in index.sizes


def _class_table_targets(index: ProgramIndex, game_cfg: dict, version: str, register: str, slot: int,
                         cache: dict) -> tuple[int, ...] | str:
    """Targets of a call through word `slot` of a class table registered by the function `register` (`class_table`
    kind), or the reason they are not proven. See indirect_call_targets."""
    if register not in cache:
        cache[register] = _class_tables(index, game_cfg, version, register)
    tables = cache[register]
    if isinstance(tables, str):
        return tables
    sizes, stored, register_stores, _ = tables
    if slot < 0 or slot % 4:
        return f"word {slot} is not a word offset"
    if slot in register_stores:
        return f"{register} itself writes word {slot:#x} of the table it registers"
    targets: set[int] = set()
    used = [x for x, size in sizes.items() if slot < size]
    if not used:
        return f"no table registered by {register} has a word {slot:#x}"
    for x in used:
        initial = index.prog.word(x + slot)
        for v in {initial, *stored.get(x + slot, set())}:
            if v is None or (v and not _is_function(index, v)):
                return f"word {slot:#x} of the table at {x:08X} may hold {v if v is None else f'{v:08X}'}, not a function"
            if v:
                targets.add(v)
    return tuple(sorted(targets))


def _class_tables(index: ProgramIndex, game_cfg: dict, version: str, register: str) -> tuple | str:
    """({table: size}, {address: constant values stored}, offsets `register` writes itself) of the class tables
    registered by `register`, or why they cannot be established."""
    spec = game_cfg.get("decomp", {}).get("class_tables", {}).get(register)
    if not spec or not all(k in spec for k in ("table", "parent", "size")):
        return f"no [decomp.class_tables.{register}] with the registers table, parent and size"
    r_table, r_parent, r_size = (int(str(spec[k]).lstrip("r")) for k in ("table", "parent", "size"))
    address = _map_address(game_cfg, version, register)
    if address is None or address not in index.sizes:
        return f"{register} is not a function of the {version} map"
    if index.address_taken(address):
        return f"the address of {register} is taken: it may be called indirectly"
    sizes: dict[int, int] = {}
    parents: dict[int, set[int]] = {}
    for site in index.calls.get(address, []):
        f = index.function_of(site)
        if f is None:
            return f"call to {register} at {site:08X} outside the functions of the DOL"
        fl = index.flow(f)
        rec = fl.call(site)
        if fl.refused or rec is None:
            return f"call to {register} at {site:08X}: flow of {f:08X} {fl.refused or 'does not reach it'}"
        t, p, s = (rec[2].get(r) for r in (r_table, r_parent, r_size))
        if not (t and p and s and t[0] == p[0] == s[0] == "c"):
            return f"call to {register} at {site:08X}: table, parent or size not constant ({t}, {p}, {s})"
        if sizes.get(t[1], s[1]) != s[1]:
            return f"table {t[1]:08X} registered twice with two sizes"
        sizes[t[1]] = s[1]
        if p[1]:
            parents.setdefault(p[1], set()).add(s[1])
    for p, child_sizes in parents.items():
        sizes.setdefault(p, min(child_sizes))  # a parent never registered: no larger than its smallest child
    reg_flow = index.flow(address)
    if reg_flow.refused:
        return f"flow of {register}: {reg_flow.refused}"
    register_stores = {a[2] for _, a, _ in reg_flow.stores if a and a[0] == "in" and a[1] in (r_table, r_parent)}
    parent_words = {a[2] for _, a, v in reg_flow.stores if a and a[:2] == ("in", r_table) and v == ("in", r_parent, 0)}
    stored: dict[int, set[int]] = {}
    lo, hi = min(sizes), max(x + s for x, s in sizes.items())
    funcs = {index.function_of(at) for a, sites in index.formed.items() if lo <= a < hi for at in sites}
    if None in funcs:
        return "an address of a class table is formed outside the functions of the DOL"
    for f in sorted(funcs):
        fl = index.flow(f)
        if fl.refused:
            return f"flow of {f:08X}, which forms the address of a class table: {fl.refused}"
        for at, a, v in fl.stores:
            if a and a[0] == "c" and any(x <= a[1] < x + s for x, s in sizes.items()):
                stored.setdefault(a[1], set()).add(v[1] if v and v[0] == "c" else None)
    return sizes, stored, register_stores, parent_words


def _class_table_shape(index: ProgramIndex, site: int, base: int, tables) -> str | None:
    """None when the table pointer of the `class_table` call at `site` (register `base` of its `lwz r12`) is the first
    word of an object, read in the block of the call (`lwz rB,0(rX)`: an object starts with its class table), an
    argument of the function still holding its entry value when every caller passes a registered table
    (_class_table_argument), or the constant address of
    a registered table (`tables`: what _class_tables found), or the parent word of a registered table (the word where
    the registering function stores the parent it is given); otherwise the reason."""
    load = _site_load_address(index.prog, site)
    at = load - 4
    while at >= load - 4 * 16:
        w = index.prog.word(at)
        if w is None or _is_branch(w):
            break
        written = _gpr_written(w)
        if written is None or base in written:
            if w >> 26 == 32 and (w >> 21) & 31 == base and not w & 0xFFFF and (w >> 16) & 31 not in (0, base):
                return None
            if w >> 26 == 32 and (w >> 21) & 31 == base and isinstance(tables, tuple):
                f = index.function_of(site)
                fl = index.flow(f) if f is not None else None
                read = fl.loads.get(at) if fl is not None and not fl.refused else None
                if read and read[0] == "c" and any(read[1] - x in tables[3] for x in tables[0]):
                    return None
            break
        at -= 4
    f = index.function_of(site)
    fl = index.flow(f) if f is not None else None
    state = fl.bases.get(load) if fl is not None and not fl.refused else None
    if state is not None and state[0] == "in" and state[1] in range(3, 11) and state[2] == 0:
        return _class_table_argument(index, f, state[1], tables)
    if state is not None and state[0] == "c" and isinstance(tables, tuple) and state[1] in tables[0]:
        return None
    return f"r{base} is neither the first word of an object read before the call nor an argument ({state})"


def _values_before(index: ProgramIndex, f: int, at: int, r: int, calls: int, live: set[int] | None = None
                   ) -> set[tuple] | str:
    """Every value register r may hold just before the instruction at `at` of the function `f`, one per definition that
    reaches it (function_flow keeps one value per register and loses it where two paths meet), or why they are not
    known: ("c", v), ("in", rA, k) (argument rA + k), ("g", cell) (a small-data word). The value a direct call returns
    is read in the callee, `calls` levels down at most. `live`: the instructions that may run (_live_code); the others
    define nothing."""
    end = f + index.sizes[f]
    preds = index.predecessors(f)
    if isinstance(preds, str):
        return preds
    out: set[tuple] = set()
    seen = {(at, r, 0)}
    todo = [(at, r, 0)]                                          # the value of r before `at`, plus k, is wanted
    while todo:
        at, r, k = todo.pop()
        if at == f:                                             # a path from the entry (a loop may come back to it too)
            if not 3 <= r <= 10:
                return f"r{r} at the entry of {f:08X}"
            out.add(("in", r, k))
        for p in preds.get(at, ()):
            if live is not None and p not in live:
                continue
            w = index.prog.word(p)
            op, rs, ra, rb = w >> 26, (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31
            simm = (w & 0xFFFF) - (0x10000 if w & 0x8000 else 0)
            follow = None
            if _is_branch(w) and op != 17:
                t = _branch_target(w, p) if op == 18 and w & 1 else None
                ladder = register_ladder(index.prog, t) if t is not None else None
                if not w & 1 or r not in (_FLOW_VOLATILE if ladder is None else ladder):
                    follow = (p, r, k)
                elif r != 3 or t is None or ladder is not None:
                    return f"r{r} is written by the call at {p:08X}"
                else:
                    found = _returned_values(index, t, calls - 1)
                    if isinstance(found, str) or any(v[0] == "in" or v[0] == "g" and k for v in found):
                        return f"r3 is what {t:08X}, called at {p:08X}, returns: {found}"
                    out |= {("c", (v[1] + k) & 0xFFFFFFFF) if v[0] == "c" else v for v in found}
            else:
                written = _gpr_written(w)
                if written is None:
                    return f"instruction {w:08X} at {p:08X} is not modelled"
                if r not in written:
                    follow = (p, r, k)
                elif op in (14, 15):                            # li, addi, lis, addis
                    step = k + (simm << 16 if op == 15 else simm)
                    if ra:
                        follow = (p, ra, step)
                    else:
                        out.add(("c", step & 0xFFFFFFFF))
                elif op == 31 and (w >> 1) & 0x3FF == 444 and rs == rb:  # mr
                    follow = (p, rs, k)
                elif op == 32 and ra in index.sda and not k:    # lwz of a small-data word
                    out.add(("g", (index.sda[ra] + simm) & 0xFFFFFFFF))
                else:
                    return f"r{r} is computed at {p:08X} ({w:08X})"
            if follow is not None and follow not in seen:
                if len(seen) > 4 * index.sizes[f]:
                    return f"r{r} is not bounded in {f:08X}"     # a register advanced by a loop
                seen.add(follow)
                todo.append(follow)
    return out


def _returned_values(index: ProgramIndex, t: int, calls: int) -> set[tuple] | str:
    """Values of r3 at every return of the function `t` that may run (_values_before), or why they are not known."""
    if calls < 0 or t not in index.sizes:
        return "not followed"
    live = _live_code(index, t, calls)
    if isinstance(live, str):
        return live
    out: set[tuple] = set()
    for a in sorted(live):
        w = index.prog.word(a)
        op, xo = w >> 26, (w >> 1) & 0x3FF
        if w & 1 or op not in (16, 18, 19):
            continue
        if op == 19 and xo == 528 or op != 19 and not t <= _branch_target(w, a) < t + index.sizes[t]:
            return f"{t:08X} leaves by the jump at {a:08X}"
        if op == 19 and xo == 16:
            found = _values_before(index, t, a, 3, calls, live)
            if isinstance(found, str):
                return found
            out |= found
    return out


def _live_code(index: ProgramIndex, f: int, calls: int) -> set[int] | str:
    """The instructions of the function `f` that may run: all those reached from its entry, but not by the edge that a
    guard (_guard) takes when the word it tests is not 0 if that word is always 0 (a constant, a small-data word the
    program only ever stores 0 to, or what a direct call returns, `calls` levels down at most)."""
    if (f, calls) in index.live:
        return index.live[f, calls]
    preds = index.predecessors(f)
    if isinstance(preds, str):
        return preds
    dead: set[tuple[int, int]] = set()
    nexts: dict[int, list[int]] = {}
    for t, sources in preds.items():
        for at in sources:
            nexts.setdefault(at, []).append(t)
    for at in nexts:
        guard = _guard(index, at, 0, "") if index.prog.word(at) >> 26 == 16 else None
        if guard is None or guard[0] == guard[1] or preds.get(at) != [at - 4]:
            continue
        found = _values_before(index, f, at - 4, (index.prog.word(at - 4) >> 16) & 31, calls)
        if not isinstance(found, str) and found and all(
                v == ("c", 0) or v[0] == "g" and _stored_targets(index, v[1]) == () for v in found):
            dead.add((at, guard[0]))
    live, work = {f}, [f]
    while work:
        at = work.pop()
        for t in nexts.get(at, ()):
            if (at, t) not in dead and t not in live:
                live.add(t)
                work.append(t)
    index.live[f, calls] = live
    return live


def _class_table_argument(index: ProgramIndex, f: int, register: int, tables) -> str | None:
    """None when every call of the function `f`, over the whole program, passes in `register` a registered class table
    (`tables`: what _class_tables found) or 0 (the read of a word of the table at 0 faults: no target); otherwise the
    reason. As `constant_argument`: no function on the way has its address taken or is entered by a jump, and an
    argument passed on is followed to the calls of the function that received it (one at least). A global word may be
    passed when every value the program stores there is one of these too (the default class of a kind of object)."""
    if not isinstance(tables, tuple):
        return tables

    def registered(v: int) -> bool:
        return v == 0 or v in tables[0]
    seen: set[tuple[int, int]] = set()
    todo = [(f, register)]
    while todo:
        h, r = todo.pop()
        if (h, r) in seen:
            continue
        seen.add((h, r))
        if not index.calls.get(h):
            return f"no call of {h:08X}, which receives the table in r{r}, is known"
        if index.address_taken(h) or index.tail_jumps(h):
            return f"{h:08X}, which receives the table in r{r}, may be called otherwise than by a bl"
        for site in index.calls[h]:
            g = index.function_of(site)
            if g is None:
                v = _straight_value(index, site, r)
                values = {v} if v else "not a constant"
            else:
                live = _live_code(index, g, 1)                   # 1: a class search that never finds one
                values = live if isinstance(live, str) else _values_before(index, g, site, r, 1, live)
            where = f"r{r} passed to {h:08X} at {site:08X}"
            if isinstance(values, str):
                return f"{where}: {values}"
            if not values and site in live:                      # no proof; a site outside `live` never runs
                return f"{where}: no value is known"
            for v in sorted(values):
                if v[0] == "in" and v[2] == 0:
                    todo.append((g, v[1]))
                elif v[0] == "g":
                    stored = _stored_values(index, v[1], registered, "a registered class table")
                    if isinstance(stored, str):
                        return f"{where} is the word {v[1]:08X}: {stored}"
                    for setter, a, k in stored[1]:
                        if k != -1:
                            return f"{where} is the word {v[1]:08X}, which {setter:08X} copies from a structure"
                        todo.append((setter, a))
                elif v[0] != "c" or not registered(v[1]):
                    return f"{where} is {f'{v[1]:08X}' if v[0] == 'c' else v}, not a registered class table"
    return None


def _map_address(game_cfg: dict, version: str, name: str) -> int | None:
    path = game_cfg["_dir"] / game_cfg.get("symbols", {}).get("map_dir", "symbols") / f"{version}.map"
    for line in path.read_text(encoding="utf-8").splitlines() if path.exists() else []:
        p = line.split()
        if len(p) == 3 and p[2] == name and not line.startswith("#"):
            return int(p[0], 16)
    return None


def _stored_targets(index: ProgramIndex, cell: int) -> tuple[int, ...] | str:
    """Targets of a call through the pointer of the global word `cell` (`stored` kind), or why they are not proven.
    The structure holding the cell (`near`) starts at the nearest address at or before it that the code forms, and
    ends at the next one after it [hypothesis: an object begins at each address the code forms, the rule dtk's labels
    follow; the code does not reach the cell from an address formed outside the structure]. Every function forming an address of `near`
    is followed (function_flow): each store to the cell must be a constant function, or a word of a structure its
    callers pass (_copied_words); none may store an address of `near` to memory, or give one to a direct call (a copy
    or a registration could write the cell)."""
    found = _stored_values(index, cell, lambda v: _is_function(index, v), "a function")
    if isinstance(found, str):
        return found
    targets, copies = found
    for f, r, k in sorted(copies):
        found = _copied_words(index, f, r, k)
        if isinstance(found, str):
            return found
        targets |= found
    targets.discard(0)
    return tuple(sorted(targets))


def _stored_values(index: ProgramIndex, cell: int, accept: Callable[[int], bool], what: str
                   ) -> tuple[set[int], set[tuple[int, int, int]]] | str:
    """(constant values, {(function, argument register, offset)} whose word is stored; -1: the argument itself) of
    everything the program stores to the global word `cell`, its initial word included, or the reason: see
    _stored_targets. A constant that is not 0 must pass `accept` (`what` names it in the reason)."""
    import bisect
    if not index.formed_sorted:
        index.formed_sorted = sorted(index.formed)
    i = bisect.bisect_right(index.formed_sorted, cell) - 1
    if i < 0:
        return f"no address at or before {cell:08X} is formed by the code"
    after = index.formed_sorted[bisect.bisect_right(index.formed_sorted, cell):][:1]
    near = range(index.formed_sorted[i], after[0] if after else cell + 4)
    funcs = {index.function_of(at) for a in index.formed_sorted[i:] if a < near.stop for at in index.formed[a]}
    if None in funcs:
        return f"an address near {cell:08X} is formed outside the functions of the DOL"
    targets: set[int] = set()
    copies: set[tuple[int, int, int]] = set()     # (function, argument register, offset) whose word is stored
    for f in sorted(funcs):
        fl = index.flow(f)
        if fl.refused:
            return f"flow of {f:08X}, which forms an address near {cell:08X}: {fl.refused}"
        for at, target, regs, _ in fl.calls:
            given = [r for r in range(3, 11) if regs.get(r) and regs[r][0] == "c" and regs[r][1] in near]
            if not given:
                continue
            # A callee given an address near the cell may write the cell (a copy, a registration). Accepted only for
            # an indirect call through a pointer read near the cell, the register left over from reading it
            # [hypothesis: a function read from the structure does not write the structure through that register].
            load = _site_load_address(index.prog, at) if target is None else None
            read = fl.loads.get(load) if load is not None else None
            if not (read and read[0] == "c" and read[1] in near):
                return f"the call at {at:08X} is given the address {regs[given[0]][1]:08X}, near the cell, in r{given[0]}"
        for at, a, v in fl.stores:
            if v and v[0] == "c" and v[1] in near:
                return f"{at:08X} stores the address {v[1]:08X} near the cell: it may be written through it"
            if a != ("c", cell):
                continue
            if v and v[0] == "c" and (v[1] == 0 or accept(v[1])):
                targets.add(v[1])
            elif v and v[0] == "mem" and v[1] in range(3, 11):
                copies.add((f, v[1], v[2]))
            elif v and v[0] == "in" and v[1] in range(3, 11) and v[2] == 0:
                copies.add((f, v[1], -1))                # the argument itself
            else:
                return f"{at:08X} stores {v} to the cell: not {what}"
    initial = index.prog.word(cell)
    if initial and not accept(initial):
        return f"the initial word of the cell, {initial:08X}, is not {what}"
    targets.add(initial or 0)
    return targets, copies


def _copied_words(index: ProgramIndex, f: int, r: int, k: int) -> set[int] | str:
    """Word k of the structure whose address the callers of `f` pass in register r (k = -1: the value of r itself):
    every caller must pass a stack structure whose word k holds a constant function (or that constant function),
    unless the call is never reached given the constant arguments of the callers' own callers (a switch on an
    argument, _argument_prune)."""
    if index.address_taken(f):
        return f"the address of {f:08X} is taken: its callers are not all known"
    if not index.calls.get(f):
        return f"no call of {f:08X}, whose r{r} is stored, is known"
    out: set[int] = set()
    for site in index.calls.get(f, []):
        h = index.function_of(site)
        if h is None:
            return f"call to {f:08X} at {site:08X} outside the functions of the DOL"
        prune = _argument_prune(index, h)
        if isinstance(prune, str):
            return prune
        fl = index.flow(h, prune=prune, key="pruned" if prune else None)
        if fl.refused:
            return f"flow of {h:08X}, which calls {f:08X}: {fl.refused}"
        rec = fl.call(site)
        if rec is None:
            continue                                     # never reached: the switch case is never selected
        p = rec[2].get(r)
        if k == -1:
            if not (p and p[0] == "c" and (p[1] == 0 or _is_function(index, p[1]))):
                return f"call to {f:08X} at {site:08X}: r{r} is {p}, not a constant function"
            out.add(p[1])
            continue
        if not (p and p[0] == "in" and p[1] == 1):
            return f"call to {f:08X} at {site:08X}: r{r} is {p}, not a stack structure"
        v = rec[3].get(p[2] + k)
        if not (v and v[0] == "c" and (v[1] == 0 or _is_function(index, v[1]))):
            return f"call to {f:08X} at {site:08X}: word {k:#x} of the structure is {v}, not a function"
        out.add(v[1])
    return out


def _argument_prune(index: ProgramIndex, h: int) -> Callable | None | str:
    """For a function `h` whose address is not taken: a prune for function_flow that follows, at a proven jump table
    indexed by an argument still holding its entry value, only the entries of the constants every caller passes."""
    if index.address_taken(h):
        return None
    values: dict[int, set[int] | None] = {r: set() for r in range(3, 11)}
    for site in index.calls.get(h, []):
        g = index.function_of(site)
        fl = index.flow(g) if g is not None else None
        rec = fl.call(site) if fl and not fl.refused else None
        for r in range(3, 11):
            v = rec[2].get(r) if rec else None
            if values[r] is not None and v and v[0] == "c":
                values[r].add(v[1])
            else:
                values[r] = None
    if not index.calls.get(h):
        return None

    def prune(site: int, table, regs: dict):
        v = regs.get(table.index_register)
        if not (v and v[0] == "in" and v[2] == 0 and values.get(v[1]) is not None):
            return None
        chosen = values[v[1]]
        return [table.entries[i] for i in sorted(chosen) if i < len(table.entries)], any(
            i >= len(table.entries) for i in chosen)
    return prune


_LOAD_OPS = frozenset({32, 33, 34, 35, 40, 41, 42, 43, 48, 49, 50, 51})    # lwz(u) lbz(u) lhz(u) lha(u) lfs(u) lfd(u)
_STORE_OPS = frozenset({36, 37, 38, 39, 44, 45, 52, 53, 54, 55})          # stw(u) stb(u) sth(u) stfs(u) stfd(u)


def _successors(w: int, at: int, start: int, end: int, jumps: JumpAnalysis) -> list[int] | str:
    """Next instructions of the instruction `w` at `at` inside the function [start, end); a call goes on after it."""
    op, xo = w >> 26, (w >> 1) & 0x3FF
    if op == 18 and not w & 1:
        t = _branch_target(w, at)
        return [t] if start <= t < end else []                          # a tail call leaves
    if op == 16:
        if w & 1:
            return f"conditional call at {at:08X}"
        t = _branch_target(w, at)
        return [t] if (w >> 21) & 0x14 == 0x14 else [t, at + 4]
    if op == 19 and xo in (16, 528):
        if w & 1:
            return [at + 4]
        if xo == 528 and at in jumps.tables:
            table = jumps.tables[at]
            return sorted(set(table.entries) | ({table.default} if table.default is not None else set()))
        if xo == 528 and at in jumps.refused:
            return f"jump table at {at:08X} not proven"
        return [at + 4] if (w >> 21) & 0x14 != 0x14 else []
    if op == 19 and xo == 50:                                           # rfi
        return []
    return [at + 4]


def _guard(index: ProgramIndex, at: int, base: int, walk: str) -> tuple[int, int] | None:
    """(edge taken when the tested word is not 0, the other edge) of the guard ending with the conditional branch at
    `at`: `cmpwi/cmplwi crN, rX, 0` then `beq/bne` on crN, right before it, with rX = `base` for a list, or rX loaded
    by `lwz rX, C(base)` just before the compare for a table (its C is checked by the caller: _walk_guard_word)."""
    w, cmp = index.prog.word(at), index.prog.word(at - 4)
    if w is None or cmp is None or w >> 26 != 16 or w & 3:
        return None
    if cmp >> 26 not in (10, 11) or cmp & 0xFFFF or (cmp >> 21) & 1:   # cmpli / cmpi with 0, 32 bits
        return None
    field, tested = (cmp >> 23) & 7, (cmp >> 16) & 31
    bo, bi = (w >> 21) & 31, (w >> 16) & 31
    if bi != 4 * field + 2 or bo not in (4, 12):                        # bne / beq on that field
        return None
    if walk == "list" and tested != base:
        return None
    if walk == "table":
        load = index.prog.word(at - 8)
        if load is None or load >> 26 != 32 or (load >> 21) & 31 != tested or (load >> 16) & 31 != base:
            return None
    taken, fall = _branch_target(w, at), at + 4
    return (taken, fall) if bo == 4 else (fall, taken)


def _walk_guard_word(index: ProgramIndex, at: int) -> int:
    d = index.prog.word(at - 8) & 0xFFFF
    return d - 0x10000 if d & 0x8000 else d


def _walk(index: ProgramIndex, site: int, base: int, walk: str) -> tuple | str:
    """Proof that the indirect call at `site`, through `lwz r12,D(rB)` with rB = `base`, reads its pointer from an
    element of a walk (lot 4 M2). `walk` "table": rB is set once to a constant address T (`lis rX,hi; addi rB,rX,lo`,
    the init) and advanced by `addi rB,rB,S` (S > 0); "list": rB is set from a global word (`lwz rB,G`, the head) and
    advanced by `lwz rB,K(rB)` (the next pointer). The walk is guarded: a step and the call are reached only from an
    element whose guard passed (table: `lwz rG,C(rB); cmpwi rG,0; bne/beq`, the sentinel; list: `cmplwi rB,0`), and
    never with another value of rB (the caller's, a restored one). While rB holds an element, it is only a load base, a
    compared register or the step: never stored, copied, or a store base. Returns ("table", T, S, C, inits) or
    ("list", G, K, inits), or the reason. [hypothesis: rB, a nonvolatile register (r14..r31), keeps its value across a
    call, as the EABI requires; no branch of the function lands between the load and the compare of a guard (checked)
    nor elsewhere than its instructions (direct branches and proven tables only).]"""
    f = index.function_of(site)
    if f is None:
        return "no function of the DOL holds the site"
    if not 14 <= base <= 31:
        return f"r{base} is volatile"
    size = index.sizes[f]
    end = f + size
    try:
        jumps = jump_analysis(index.prog, f, size)
    except ValueError as e:
        return str(e)
    fl = index.flow(f)
    if fl.refused:
        return f"flow of {f:08X}: {fl.refused}"
    words = {a: index.prog.word(a) for a in range(f, end, 4)}
    if any(w is None for w in words.values()):
        return f"{f:08X} is not readable code"
    landing = set()
    for a, w in words.items():
        succ = _successors(w, a, f, end, jumps)
        if isinstance(succ, str):
            return succ
        landing.update(t for t in succ if t != a + 4)
    inits: dict[int, int] = {}       # init instruction -> start (table: T; list: the global word G)
    steps: dict[int, int] = {}       # step instruction -> S (table) or K (list)
    for a, w in words.items():
        op, rd, ra = w >> 26, (w >> 21) & 31, (w >> 16) & 31
        simm = (w & 0xFFFF) - 0x10000 if w & 0x8000 else w & 0xFFFF
        if walk == "table" and op == 14 and rd == base and ra == base and simm > 0:
            steps[a] = simm
        elif walk == "table" and op == 14 and rd == base and ra not in (0, base):
            for b in range(a - 4, max(f, a - 4 * 8) - 4, -4):
                p = words[b]
                if _is_branch(p) or b + 4 in landing:
                    break
                written = _gpr_written(p)
                if written is None or ra in written:
                    if p >> 26 == 15 and (p >> 21) & 31 == ra and not (p >> 16) & 31:
                        inits[a] = ((p & 0xFFFF) << 16) + simm & 0xFFFFFFFF
                    break
        elif walk == "list" and op == 32 and rd == base and ra == base:
            steps[a] = simm
        elif walk == "list" and op == 32 and rd == base and fl.loads.get(a) and fl.loads[a][0] == "c":
            inits[a] = fl.loads[a][1]
    if not inits:
        return f"no {walk} start of r{base} in {f:08X}"
    if walk == "table" and len(set(steps.values())) != 1:
        return f"steps of r{base} {sorted(set(steps.values()))}: one positive step expected"
    # Abstract run of rB: states (holds an element of the walk, its guard passed since it was set).
    states: dict[int, frozenset] = {f: frozenset({(False, False)})}
    work = [f]
    guards: dict[int, tuple[int, int]] = {}
    for a in words:
        g = _guard(index, a, base, walk) if words[a] >> 26 == 16 else None
        if g is not None:
            if a in landing or walk == "table" and a - 4 in landing:  # entering at the test itself is fine
                return f"a branch lands inside the guard at {a:08X}"
            guards[a] = g
    while work:
        a = work.pop()
        now = states[a]
        w = words[a]
        op, rs, ra, rb = w >> 26, (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31
        element = any(e for e, _ in now)
        if a in inits:
            after = frozenset({(True, False)})
        elif a in steps:
            if now != {(True, True)}:
                return f"the step at {a:08X} is reached from {sorted(now)}, not only from a checked element"
            after = frozenset({(True, False)})
        else:
            if element:
                if op in _STORE_OPS and (ra == base or rs == base and op < 44) or op == 47 and rs <= base:
                    return f"{a:08X} stores r{base} or through it while it holds an element"
                if op not in _LOAD_OPS and op not in (10, 11, 16, 17, 18, 19, 46) and (
                        base in (rs, ra) or op == 31 and rb == base):
                    return f"{a:08X} uses r{base} while it holds an element"
            written = _gpr_written(w)
            ladder = register_ladder(index.prog, _branch_target(w, a)) if op == 18 and w & 1 else None
            if written is None and op not in (16, 18, 19):
                return f"instruction {w:08X} at {a:08X} is not modelled"
            after = frozenset({(False, False)}) if base in (written or ()) or ladder and base in ladder else now
        if a == site and after != {(True, True)}:
            return f"the call is reached from {sorted(after)}, not only from a checked element"
        succ = _successors(w, a, f, end, jumps)
        for t in succ:
            out = after
            if a in guards:
                out = frozenset((e, c or (e and t == guards[a][0])) for e, c in after)
            if not f <= t < end:
                continue
            old = states.get(t, frozenset())
            if not out <= old:
                states[t] = old | out
                work.append(t)
    if site not in states:
        return "the call is never reached"
    if walk == "table":
        checks = {_walk_guard_word(index, a) for a in guards}
        if len(checks) != 1:
            return f"guards read words {sorted(checks)}: one sentinel word expected"
        return "table", set(inits.values()), next(iter(steps.values())), checks.pop(), set(inits)
    return "list", set(inits.values()), set(steps.values()), set(inits)


def _table_walk_targets(index: ProgramIndex, site: int, base: int, d: int) -> tuple[int, ...] | str:
    """Targets of a call through word `d` of the elements of a constant table walked to its sentinel (`table_walk`
    kind, _walk): the words d of the elements before the first whose sentinel word is 0. The table is read only: no
    address inside it is formed by the code except at the walk's start, none is held by a data word, and the walk
    never stores through rB (_walk)."""
    import bisect
    found = _walk(index, site, base, "table")
    if isinstance(found, str):
        return found
    _, starts, step, check, inits = found
    if len(starts) != 1:
        return f"two table starts {sorted(f'{t:08X}' for t in starts)}"
    t = starts.pop()
    targets, n = set(), 0
    while True:
        sentinel = index.prog.word(t + step * n + check)
        if sentinel is None or n > 4096:
            return f"no sentinel word 0 in the table at {t:08X} (element {n})"
        if not sentinel:
            break
        v = index.prog.word(t + step * n + d)
        if v is None or v and not _is_function(index, v):
            return f"word {d:#x} of element {n} of the table at {t:08X} is {v}, not a function"
        if v:
            targets.add(v)
        n += 1
    hi = max(t + step * n + check + 4, t + step * max(n - 1, 0) + d + 4)
    if not index.formed_sorted:
        index.formed_sorted = sorted(index.formed)
    for a in index.formed_sorted[bisect.bisect_left(index.formed_sorted, t):bisect.bisect_left(index.formed_sorted, hi)]:
        if set(index.formed[a]) - inits:
            return f"the address {a:08X} inside the table is formed at {[f'{x:08X}' for x in index.formed[a]]}"
    if any(t <= w < hi for w in index.data_words):
        return f"a data word points inside the table [{t:08X}, {hi:08X})"
    return tuple(sorted(targets))


def _list_walk_targets(index: ProgramIndex, site: int, base: int) -> tuple[int, ...] | str:
    """Targets of a call through a word of the nodes of a list walked from a global head (`list_walk` kind, _walk):
    none when the program only ever stores 0 to the head and it starts at 0 (_stored_targets gives no function), so
    the walk stops at its first guard. A head that may hold a node is refused (its nodes are not followed)."""
    found = _walk(index, site, base, "list")
    if isinstance(found, str):
        return found
    for head in sorted(found[1]):
        stored = _stored_targets(index, head)
        if isinstance(stored, str):
            return f"head {head:08X}: {stored}"
        if stored:
            return f"head {head:08X} may hold {[f'{x:08X}' for x in stored]}: its nodes are not followed"
    return ()


class ArgumentTargets:
    """Targets of a call through a function pointer that its function `holder` receives in register `register` and
    keeps (`argument` kind, lot 4 M2), seen from one decompiled function: the values its callers pass, among the
    callers reached by that function's closure (a call made while it runs comes from a function of its closure; the
    holder's address is never taken, so every call of it is a direct `bl` of the program). A caller that passes its
    own argument is followed to its callers the same way (its address never taken), except the decompiled function
    itself (its arguments come from anywhere). A value is a constant function (0: no call), a global word
    (_stored_targets), or word D of a class table read from an object (`lwz rC,0(rX); lwz rV,D(rC)`, the
    `class_table` targets of `register_function`); anything else leaves the site unknown in that closure.
    __call__(within, entry) -> targets, or None when unknown; resolve() also says why."""

    def __init__(self, index: ProgramIndex, game_cfg: dict, version: str, holder: int, register: int,
                 register_function: str, class_cache: dict):
        self.index, self.cfg, self.version = index, game_cfg, version
        self.holder, self.register, self.register_function, self.class_cache = holder, register, register_function, class_cache
        self.sources: dict[tuple[int, int], list[tuple[int, str, object]]] = {}

    def _sources(self, h: int, r: int) -> list[tuple[int, str, object]]:
        """(caller function, "targets" | "pass" | "unknown", targets | register | reason) for each call of h."""
        key = (h, r)
        if key in self.sources:
            return self.sources[key]
        index = self.index
        out: list[tuple[int, str, object]] = []
        if index.address_taken(h) or index.tail_jumps(h):
            out.append((-1, "unknown", f"{h:08X} may be called otherwise than by a bl"))
        for site in index.calls.get(h, []):
            g = index.function_of(site)
            if g is None:
                out.append((-1, "unknown", f"call of {h:08X} at {site:08X} outside the functions of the DOL"))
                continue
            fl = index.flow(g)
            rec = fl.call(site)
            if fl.refused or rec is None:
                out.append((g, "unknown", f"flow of {g:08X}: {fl.refused or 'does not reach the call'}"))
                continue
            v = rec[2].get(r)
            if v and v[0] == "c" and (v[1] == 0 or _is_function(index, v[1])):
                out.append((g, "targets", {v[1]} - {0}))
            elif v and v[0] == "in" and 3 <= v[1] <= 10 and v[2] == 0:
                out.append((g, "pass", v[1]))
            elif v and v[0] == "g":
                found = _stored_targets(index, v[1])
                out.append((g, "unknown", found) if isinstance(found, str) else (g, "targets", set(found)))
            else:
                d = _class_word_at(index, site, r)
                found = (_class_table_targets(index, self.cfg, self.version, self.register_function, d,
                                              self.class_cache) if d is not None else f"r{r} is {v} at {site:08X}")
                out.append((g, "unknown", found) if isinstance(found, str) else (g, "targets", set(found)))
        self.sources[key] = out
        return out

    def resolve(self, within, entry: int) -> tuple[tuple[int, ...] | None, str]:
        """(targets, "") or (None, why they are unknown) for the closure `within` of the decompiled function `entry`."""
        return self._resolve(self.holder, self.register, set(within), entry, set())

    def _resolve(self, h: int, r: int, within: set, entry: int, seen: set) -> tuple[tuple[int, ...] | None, str]:
        if h == entry:
            return None, f"the argument r{r} of the decompiled function itself"
        out: set[int] = set()
        for g, kind, value in self._sources(h, r):
            if g != -1 and g not in within:
                continue
            if kind == "unknown":
                return None, value
            if kind == "targets":
                out |= value
            elif (g, value) not in seen:
                sub, why = self._resolve(g, value, within, entry, seen | {(h, r)})
                if sub is None:
                    return None, why
                out.update(sub)
        return tuple(sorted(out)), ""

    def __call__(self, within, entry: int) -> tuple[int, ...] | None:
        return self.resolve(within, entry)[0]


def _class_word_at(index: ProgramIndex, site: int, r: int, window: int = 12) -> int | None:
    """D when register r at the call `site` was last written by `lwz r,D(rC)` with rC last written by `lwz rC,0(rX)`
    (word D of the class table of the object rX, the shape of a `class_table` call), in the block before the call."""
    want, d = r, None
    for at in range(site - 4, site - 4 - 4 * window, -4):
        w = index.prog.word(at)
        if w is None or _is_branch(w):
            return None
        written = _gpr_written(w)
        if written is None or want in written:
            if w >> 26 != 32 or (w >> 21) & 31 != want:
                return None
            base, disp = (w >> 16) & 31, w & 0xFFFF
            if d is None:
                if base == 0:
                    return None
                d, want = disp, base
                continue
            return d if disp == 0 and base not in (0, want) else None
    return None


def _straight_value(index: ProgramIndex, site: int, r: int, window: int = 16) -> tuple | None:
    """("c", v) when register r at `site` holds v whatever the way in, else None. The run of instructions that ends at
    `site` has no branch and nothing enters it but its first instruction (ProgramIndex.entry_points: the walk back
    stops at an entry point, kept as the first instruction, or after a branch); r is built inside it by li, lis,
    addi, addis, ori or mr from nothing known before the run. For a call outside the functions of the DOL, whose
    bounds are not known (a REL), `constant_argument` kind, B3."""
    entries, prog = index.entry_points(), index.prog
    start = site
    while site - start < 4 * window and start not in entries:
        w = prog.word(start - 4)
        if w is None or _is_branch(w):
            break
        start -= 4
    regs: dict[int, int] = {}
    for at in range(start, site, 4):
        w = prog.word(at)
        op, rd, ra, rb = w >> 26, (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31
        simm = (w & 0xFFFF) - (0x10000 if w & 0x8000 else 0)
        if op in (14, 15):                                          # addi, addis (li, lis when rA is 0)
            k = simm << 16 if op == 15 else simm
            v = k if ra == 0 else (regs[ra] + k if ra in regs else None)
            dest = rd
        elif op == 24:                                              # ori
            v, dest = (regs[rd] | (w & 0xFFFF)) if rd in regs else None, ra
        elif op == 31 and (w >> 1) & 0x3FF == 444 and rd == rb:     # mr (or rA,rS,rS)
            v, dest = regs.get(rd), ra
        else:
            written = _gpr_written(w)
            if written is None:
                regs.clear()
            for x in written or ():
                regs.pop(x, None)
            continue
        if v is None:
            regs.pop(dest, None)
        else:
            regs[dest] = v & 0xFFFFFFFF
    return ("c", regs[r]) if r in regs else None


def _constant_argument_targets(index: ProgramIndex, holder: int, register: int) -> tuple[int, ...] | str:
    """Targets of a call through the function pointer that `holder` receives in `register` (`constant_argument` kind,
    B3), over the whole program, whatever function is decompiled: every direct call of the holder passes a constant
    function (or 0: no call) or passes on an argument its own function received, followed the same way to every
    call of that function. Each function on the way has its address never taken and is entered by no jump, so its
    callers are its bl (DOL and RELs). The value at a call is read from the flow of the calling function in the DOL,
    or from the straight run before the call outside it (_straight_value). Anything else refuses, with the reason."""
    out: set[int] = set()
    seen: set[tuple[int, int]] = set()
    todo = [(holder, register)]
    while todo:
        h, r = todo.pop()
        if (h, r) in seen:
            continue
        seen.add((h, r))
        if index.address_taken(h) or index.tail_jumps(h):
            return f"{h:08X} may be called otherwise than by a bl (address taken or entered by a jump)"
        if not index.calls.get(h):
            return f"no call of {h:08X}, which receives the function in r{r}, is known"
        for site in index.calls.get(h, []):
            g = index.function_of(site)
            if g is None:
                v = _straight_value(index, site, r)
            else:
                fl = index.flow(g)
                rec = fl.call(site)
                if fl.refused or rec is None:
                    return f"flow of {g:08X}: {fl.refused or 'does not reach the call'} at {site:08X}"
                v = rec[2].get(r)
            if v and v[0] == "c" and (v[1] == 0 or _is_function(index, v[1])):
                out.add(v[1])
            elif g is not None and v and v[0] == "in" and 3 <= v[1] <= 10 and v[2] == 0:
                todo.append((g, v[1]))
            else:
                return f"r{r} passed to {h:08X} at {site:08X} is {v}: neither a constant function nor an argument"
    return tuple(sorted(out - {0}))


def indirect_call_targets(game_cfg: dict, version: str, dol: Path, layout: list[dict]
                          ) -> dict[int, "tuple[int, ...] | ArgumentTargets"]:
    """{site: targets} of the indirect calls of [decomp] indirect_calls for `version`, each proven from the program
    (DOL and RELs, tools/gcimage.py) or refused with its reason (SystemExit), never taken on trust:
    - `virtual`: the site loads slot k of a vtable (`_site_load`, D = 8 + 4k: word 0 is the type descriptor, word 1
      the `this` offset); the targets are slot k of every vtable of `class` and of the classes whose base list holds
      it (tools/rtti_scan.py). Refused: the code is not that sequence, the class is unknown, a vtable has no slot k, or
      a target is outside the DOL (the RELs are placed by tools/gcimage.py, not by this build's layout). Refused too
      when `class` is not the static type of the object of the calls of slot k in the decompiled source of the
      function holding the site (VirtualSources): a class too narrow would leave targets out.
    - `unset`: the site loads a pointer from a global G relative to r13/r2; every instruction of the program that forms
      G is a `lwz` (no store, no address taken: gcimage.code_references), and G's initial word is 0. Then the pointer
      is always null and the call never runs. [hypothesis: an address built another way (ori, a computed offset) is
      not seen by code_references].
    - `class_table` (lot 3 M1): the site reads word D of a class table: the first word of an object (`lwz rB,0(rX)`
      just before), an argument in which every caller passes a table (_class_table_argument), the constant address of
      a table, or a table's parent word. The tables
      are those the function named in `class` registers ([decomp.class_tables.<name>]: every call of it gives a
      constant table, parent and size; its address is never taken) and their parents; the targets are word D of
      every table that has it: its initial word and every constant the code stores there (function_flow of each
      function that forms an address of a table). Refused: a word that may hold something else than a function, a
      word the registering function writes itself, a site of another shape. [hypothesis: an object's first word is
      the class table it was created with; a table word is written only by constant stores to the table's address
      and by the registration's copy of the parent's words, which the union over all tables covers.]
    - `stored` (lot 3 M1): the site reads a word at a constant address (the cell); the targets are the cell's
      initial word and every value the program stores there (_stored_targets): constant functions, or the words a
      setter copies from the structure or the value its callers pass, followed to every caller (a caller in a switch
      case that the callers' constant arguments never select is not counted: _argument_prune). Lot 4 M2: when the
      `lwz r12` shape is refused (r12 tested before the call), the value r12 holds at the call in the flow, a word
      read at a constant address (("g", cell)).
    - `table_walk`, `list_walk` (lot 4 M2): _table_walk_targets, _list_walk_targets (the walk proven by _walk).
    - `argument` (lot 4 M2): r12 at the call holds the value an argument register had at the entry of the function
      holding the site (function_flow), whose address is never taken and which no branch enters but a bl; the targets
      depend on the decompiled function whose closure is walked: an ArgumentTargets (callable), resolved by
      switching_reach.
    - `constant_argument` (B3): the same shape as `argument`, but the targets are fixed for the whole program
      (_constant_argument_targets): every call of the holder passes a constant function or its caller's own
      argument, followed to that caller's calls; no decompiled function is assumed to come from anywhere.
      [hypothesis, as for `unset`: an address built another way than code_references sees (a computed offset) is
      neither a way into a straight run nor a call of the holder.]"""
    rows = read_indirect_calls(game_cfg)
    if not rows:
        return {}
    import gcimage  # noqa: E402
    import rtti_scan  # noqa: E402
    rel_base = game_cfg.get("recomp", {}).get("rel_base", gcimage.DEFAULT_REL_BASE)
    prog = gcimage.Program.load(dol, [m["path"] for m in layout], int(str(rel_base), 0))
    sda = rtti_scan.sda_bases(prog)
    scan = None
    sources = None
    refs: dict[int, list[int]] | None = None
    index: ProgramIndex | None = None
    class_cache: dict = {}
    out: dict[int, tuple[int, ...]] = {}
    errors = []
    for row in rows:
        site = row["sites"][version]
        where = f"{row['name']} at {site:08X} ({row['kind']})"
        load = _site_load(prog, site)
        if load is None and row["kind"] not in ("argument", "stored", "constant_argument"):
            errors.append(f"{where}: not `lwz r12,D(rB); mtctr r12; bctrl`")
            continue
        base, d = load or (None, None)
        if row["kind"] in ("table_walk", "list_walk", "argument", "constant_argument") and index is None:
            index = ProgramIndex(game_cfg, version, prog, sda)
        if row["kind"] == "table_walk":
            found = _table_walk_targets(index, site, base, d)
            if isinstance(found, str):
                errors.append(f"{where}: {found}")
            else:
                out[site] = found
        elif row["kind"] == "list_walk":
            found = _list_walk_targets(index, site, base)
            if isinstance(found, str):
                errors.append(f"{where}: {found}")
            else:
                out[site] = found
        elif row["kind"] == "argument" or row["kind"] == "constant_argument":
            f = index.function_of(site)
            fl = index.flow(f) if f is not None else None
            rec = fl.call(site) if fl and not fl.refused else None
            v = rec[2].get(12) if rec and rec[1] is None else None
            if not (v and v[0] == "in" and 3 <= v[1] <= 10 and v[2] == 0):
                errors.append(f"{where}: r12 at the call is {v}, not an argument the function received "
                              f"({fl.refused if fl is not None else 'no function holds the site'})")
            elif index.address_taken(f) or index.tail_jumps(f):
                errors.append(f"{where}: the address of {f:08X} is taken or it is entered by a jump: its callers "
                              "are not all known")
            elif row["kind"] == "constant_argument":
                found = _constant_argument_targets(index, f, v[1])
                outside = [x for x in found if prog.seg(x) is None or prog.seg(x).module != 0] \
                    if not isinstance(found, str) else []
                if isinstance(found, str) or outside:
                    errors.append(f"{where}: {found if isinstance(found, str) else 'targets outside the DOL'} "
                                  f"{[f'{x:08X}' for x in outside] if outside else ''}".rstrip())
                else:
                    out[site] = found
            elif row["class"] not in game_cfg.get("decomp", {}).get("class_tables", {}):
                errors.append(f"{where}: no [decomp.class_tables.{row['class']}]")
            else:
                out[site] = ArgumentTargets(index, game_cfg, version, f, v[1], row["class"], class_cache)
        elif row["kind"] == "virtual":
            if scan is None:
                scan = rtti_scan.Scan(prog, sda)
            if row["class"] not in scan.classes or d < 8 or d % 4:
                errors.append(f"{where}: class {row['class']} not found, or displacement {d} is not a vtable slot")
                continue
            slot = (d - 8) // 4
            if sources is None:
                sources = VirtualSources(game_cfg)
            types, said = sources.classes(version, site, slot)
            if types != {row["class"]}:
                errors.append(f"{where}: class {row['class']}, but the source gives "
                              f"{sorted(types) or 'nothing'} for slot {slot}: {said}")
                continue
            family = [n for n, c in scan.classes.items() if n == row["class"] or row["class"] in c["bases"]]
            vtables = [a for n in family for a in scan.classes[n]["vtables"]]
            short = [f"{a:08X}" for a in vtables if len(scan.vtables[a]["slots"]) <= slot]
            targets = {scan.vtables[a]["slots"][slot] for a in vtables if len(scan.vtables[a]["slots"]) > slot}
            outside = [t for t in targets if not t or prog.seg(t) is None or prog.seg(t).module != 0]
            if not vtables or short or outside:
                errors.append(f"{where}: slot {slot} of {', '.join(family)}: vtables {len(vtables)}, without the slot "
                              f"{short}, targets outside the DOL or pure {[f'{t:08X}' for t in outside]}")
                continue
            out[site] = tuple(sorted(targets))
        elif row["kind"] in ("class_table", "stored"):
            if index is None:
                index = ProgramIndex(game_cfg, version, prog, sda)
            if row["kind"] == "class_table":
                found = _class_table_targets(index, game_cfg, version, row["class"], d, class_cache)
                shape = _class_table_shape(index, site, base, class_cache.get(row["class"]))
                found = shape or found
            else:
                f = index.function_of(site)
                fl = index.flow(f) if f is not None else None
                load = _site_load_address(prog, site)
                cell = fl.loads.get(load) if fl is not None and not fl.refused and load is not None else None
                if load is None and fl is not None and not fl.refused:
                    # Lot 4 M2: a load the shape check refuses (a test of r12 between): the value of r12 at the call.
                    rec = fl.call(site)
                    held = rec[2].get(12) if rec and rec[1] is None else None
                    cell = ("c", held[1]) if held and held[0] == "g" else None
                found = (_stored_targets(index, cell[1]) if cell and cell[0] == "c"
                         else f"the pointer is not read from a constant address ({cell}; "
                              f"{fl.refused if fl is not None else 'no function holds the site'})")
            if isinstance(found, str):
                errors.append(f"{where}: {found}")
                continue
            outside = [t for t in found if prog.seg(t) is None or prog.seg(t).module != 0]
            if outside:
                errors.append(f"{where}: targets outside the DOL {[f'{t:08X}' for t in outside]}")
                continue
            out[site] = found
        else:
            if base not in sda:
                errors.append(f"{where}: r{base} is not a small-data base register")
                continue
            if refs is None:
                refs = {}
                gcimage.code_references(prog, sda, sites=refs)
            g = (sda[base] + d) & 0xFFFFFFFF
            other = [a for a in refs.get(g, []) if prog.word(a) >> 26 != 32]
            if other or prog.word(g):
                errors.append(f"{where}: global {g:08X} is stored to or its address taken at "
                              f"{[f'{a:08X}' for a in other]}, or its initial word is not 0")
                continue
            out[site] = ()
    if errors:
        raise SystemExit(f"indirect calls of {version} not proven (keep the rows that reach them disabled):\n  "
                         + "\n  ".join(errors))
    return out


def files_below(root: Path) -> list[Path]:
    """Every file below `root`, sorted by its relative path as a case-sensitive string (Path ordering is
    case-insensitive on Windows only: sorting by the string gives the same order, so the same hash, everywhere)."""
    return sorted((p for p in Path(root).rglob("*") if p.is_file()), key=lambda p: p.relative_to(root).as_posix())


def dolrecomp_state() -> str:
    """Commit and local changes of the DolRecomp checkout (external/DolRecomp), "?" if there is none."""
    return tc.git_head(tc.EXTERNAL / "DolRecomp")


def oracle_hash_inputs(game_cfg: dict, negative: Path | None = None) -> list[tuple[str, Path]]:
    """(name, file) of every file oracle_sources_hash reads, in hash order."""
    roots = [game_cfg["_dir"] / "decomp" / "src", tc.ROOT / "runtime" / "core" / "decomp"]
    tests = game_cfg["_dir"] / "decomp" / "oracle_tests"
    if tests.is_dir():
        roots.append(tests)  # oracle test functions (rows enabled only by --decomp-enable of an oracle build)
    if negative:
        roots.append(Path(negative))
    out: list[tuple[str, Path]] = []
    for root in roots:
        out += [(p.relative_to(root).as_posix(), p) for p in files_below(root)]
    for rel in ORACLE_HASHED_TOOLS:
        path = tc.ROOT / rel
        if path.is_dir():
            out += [(p.relative_to(tc.ROOT).as_posix(), p) for p in files_below(path)]
        elif path.is_file():
            out.append((rel, path))
        else:
            raise SystemExit(f"oracle_sources_hash: {rel} not found (ORACLE_HASHED_TOOLS, tools/decomp_functions.py)")
    return out


def known_size_lines(game_cfg: dict) -> list[str]:
    """One line per known function start of each version, with the sizes its sources give (known_entries: symbol maps,
    transposition reports, gap tables). They decide what the oracle is told of a callee's stack arguments
    (stack_reads_of_program). The sizes as read, not the text of the files: a comment, a name or a similarity that
    changes says nothing about a verdict. A version whose sources are missing has one line that says so (its build is
    refused by known_entries itself)."""
    out = []
    for v in sorted(v["game_id"] for v in game_cfg.get("versions", [])):
        try:
            sizes = known_entries(game_cfg, v).sizes
        except SystemExit:
            out.append(f"{v} no symbol sources")
            continue
        for (module, address), by in sorted(sizes.items()):
            out.append(f"{v} {module} {address:08X} {','.join(f'{s:X}' for s in sorted({s for s in by.values() if s}))}")
    return out


def hash_shared_inputs(h, game_cfg: dict, dolrecomp: str) -> None:
    """Adds to `h` the inputs of an oracle verdict that are not files: `dolrecomp` (dolrecomp_state), the functions
    that never return, the known sizes (known_size_lines) and the globals table. Also read by tools/decomp_proof.py
    common_hash."""
    h.update(b"dolrecomp " + dolrecomp.encode() + b"\n")
    # Functions that never return ([decomp.no_return]): they decide the assertion blocks of the report.
    for name, per_version in sorted((game_cfg.get("decomp", {}).get("no_return") or {}).items()):
        h.update(f"no_return {name} {sorted((per_version or {}).items())}\n".encode())
    h.update("\n".join(["known sizes", *known_size_lines(game_cfg), ""]).encode())
    # The globals table (tools/decomp_globals.py): the addresses the decompiled code reads and writes.
    import decomp_globals  # noqa: E402
    gpath = decomp_globals.table_path(game_cfg)
    if gpath is not None and gpath.exists():
        h.update(b"globals\0" + gpath.read_bytes().replace(b"\r\n", b"\n") + b"\0")


def oracle_sources_hash(game_cfg: dict, negative: Path | None = None) -> str:
    """SHA-1 of what an oracle verdict is about: the decompiled sources (games/<game>/decomp/src, every file), the
    oracle and gateway code (runtime/core/decomp), the wrong variants of a negative build, the tools and runtime
    files that decide the block analysis, the block hooks and how the original runs (ORACLE_HASHED_TOOLS), the state
    of the DolRecomp checkout (dolrecomp_state), the known function sizes (known_size_lines), the globals table
    ([decomp] globals, tools/decomp_globals.py),
    and the name, module, addresses and size of every row of the functions table (not its status columns, which the
    promotion writes).
    Line ends are normalized (a checkout with CRLF gives the same hash). tools/build.py --oracle compiles it into the
    oracle executable (header of its jsonl files); tools/decomp_oracle.py report --promote refuses results whose hash
    is not the current one."""
    import hashlib
    h = hashlib.sha1()
    for name, path in oracle_hash_inputs(game_cfg, negative):
        h.update(name.encode() + b"\0")
        h.update(path.read_bytes().replace(b"\r\n", b"\n") + b"\0")
    hash_shared_inputs(h, game_cfg, dolrecomp_state())
    _, columns = config(game_cfg)
    for f in read_table(game_cfg):
        h.update(f.hash_line(sorted(columns)).encode() + b"\n")
    return h.hexdigest()


FORCED_SECTIONS = (("run", "force"), ("stage", "start"))


def forced_entries(game_cfg: dict, version: str) -> dict[int, list[str]]:
    """{function entry: [where]} of the GCRT_FORCE_ARG items that tools/run.py passes for `version` (game.toml
    [run.force]: fixed random seed of every scenario; [stage.start]: --stage). Item syntax (runtime/core/hle/os_report.c):
    "ADDRESS[@RETURN]:TARGET...", ADDRESS hexadecimal. The runtime installs these items before the game's replacements
    (runtime/core/boot/boot.c: gcrt_hle_install_defaults, then game->install) and gcrt_hle_register refuses a second
    function at one address: a decompiled function at a forced entry would be refused at startup, and the gateway
    stops the executable (runtime/core/decomp/gc_abi.cpp, install)."""
    out: dict[int, list[str]] = {}
    for section, key in FORCED_SECTIONS:
        for item in (game_cfg.get(section, {}).get(key, {}) or {}).get(version, []) or []:
            head = str(item).split(":", 1)[0].split("@", 1)[0].strip()
            try:
                address = int(head, 16)
            except ValueError:
                raise SystemExit(f"game.toml [{section}.{key}] {version}: item {item!r} does not start with a "
                                 "hexadecimal function address (GCRT_FORCE_ARG syntax ADDRESS[@RETURN]:TARGET=VALUE)")
            out.setdefault(address, []).append(f'[{section}.{key}] "{item}"')
    return out


def resolve(game_cfg: dict, version: str, disc_root: Path, layout: list[dict],
            blocks: dict[int, tuple[list[int], list[int]]] | None = None,
            fpu: dict[int, list[int]] | None = None, calls: dict[int, list[int]] | None = None,
            asserts: dict[int, list[int]] | None = None,
            words: dict[int, list[int]] | None = None,
            after_no_return: dict[int, list[int]] | None = None) -> list[tuple[int, Function]]:
    """Enabled functions of `version` with their guest address, after the code checks. `layout`: tools/build.py
    rel_layout (virtual addresses of the RELs). `blocks`: if given, filled with {guest address: code_blocks()}, with
    the functions of [decomp.no_return] (a block reached only after a call to one of them is unreachable, not
    required; `after_no_return`, if given, is filled with {guest address: after_no_return_blocks()}).
    `fpu`: if given, filled with {guest address: fpu_instructions()} (empty list: no floating-point instruction).
    `calls`, `asserts`: if given, filled with {guest address: call_sites()} and {guest address: assertion_blocks()}
    (oracle builds). `words`: if given, filled with {guest address: instruction words of the original} (FunctionWords,
    with its jump tables; graph of its paths, tools/decomp_path_cost.py). A table-shaped bctr that jump_analysis does
    not prove refuses the function: neither the block hooks nor the graph could see its cases."""
    import symbols as sy  # noqa: E402  (generic tool of the repository)
    functions = read_table(game_cfg)
    if not functions:
        return []
    dol = sy.Image.from_dol(disc_root / game_cfg["code"]["dol"])
    rels = {m["name"]: m for m in layout}
    out: list[tuple[int, Function]] = []
    errors: list[str] = []
    known = known_entries(game_cfg, version) if any(f.enabled for f in functions) else None
    forced = forced_entries(game_cfg, version)
    no_return = no_return_addresses(game_cfg, version)
    memories: dict[str, object] = {}
    for f in functions:
        if not f.enabled:
            continue
        addr, size = f.addresses[version], f.size_in(version)
        assert addr is not None  # read_table refuses an enabled function with an absent address
        located = _locate(f, addr, dol, rels)
        # Guest address of the entry (a REL row gives an offset in its module); a DOL row whose code check fails is
        # still checked here, the clash depends only on the address.
        entry = located[1] if not isinstance(located, str) else (addr if f.module == "dol" else None)
        if entry in forced:
            errors.append(f"{f.name} ({version} {f.module} {entry:08X}): this entry is forced by game.toml "
                          f"{', '.join(forced[entry])}; the runtime installs GCRT_FORCE_ARG items first, so the "
                          "decompiled function would be refused at startup and the executable would stop. Move the "
                          "forced point (another function the game calls at the same moment, e.g. the caller) or "
                          "disable the row")
        if isinstance(located, str):
            errors.append(located)
            continue
        ranges, guest = located
        reason = check_sources(game_cfg, version, f, addr, known) or check_code(ranges, guest, size)
        analysis = JumpAnalysis()
        if not reason and has_indirect_jump(ranges, guest, size):
            if f.module not in memories:
                memories[f.module] = module_memory(game_cfg, disc_root, f.module, rels)
            analysis = jump_analysis(memories[f.module], guest, size)
            if analysis.refused:
                site, why = sorted(analysis.refused.items())[0]
                reason = f"jump table of the bctr at {site:08X} not proven: {why}"
        if reason:
            errors.append(f"{f.name} ({version} {f.module} {addr:08X}, size 0x{size:X}): {reason}")
        if blocks is not None:
            blocks[guest] = code_blocks(ranges, guest, size, analysis.tables, no_return)
        if after_no_return is not None:
            after_no_return[guest] = after_no_return_blocks(ranges, guest, size, no_return, analysis.tables)
        if fpu is not None:
            fpu[guest] = fpu_instructions(ranges, guest, size)
        if calls is not None:
            calls[guest] = call_sites(ranges, guest, size)
        if asserts is not None:
            asserts[guest] = assertion_blocks(ranges, guest, size, no_return, analysis.tables)
        if words is not None and not reason:
            base, blob = _code_of(ranges, guest)
            words[guest] = FunctionWords([_word(blob, guest - base + 4 * i) for i in range(size // 4)], analysis)
        out.append((guest, f))
    addresses = [a for a, _ in out]
    for a in sorted({a for a in addresses if addresses.count(a) > 1}):
        errors.append(f"two functions at {a:08X}: {', '.join(f.name for b, f in out if b == a)}")
    if errors:
        raise SystemExit(f"Decompiled functions refused for {version}:\n  " + "\n  ".join(errors))
    return sorted(out, key=lambda e: e[0])


MAX_STACK_WORDS, STACK_WORDS_UNKNOWN = 8, 15  # runtime/core/decomp/gc_abi.h max_stack_words, stack_words_unknown


def stack_words_read(words: list[int]) -> int:
    """Number of words of stack arguments (from 8(r1) on entry) the original (its instruction `words`) reads, up to the
    last one: loads relative to r1, moved once by the prologue (stwu r1,-N(r1)). STACK_WORDS_UNKNOWN for a function that
    takes the address of that area (variadic: its C++ version gets it from gc::abi::variable_arguments), for a frame
    allocated by stwux (too large for stwu, not followed) and for more words than the gateway passes."""
    frame = count = 0
    for word in words:
        op, rt, ra = word >> 26, (word >> 21) & 31, (word >> 16) & 31
        offset = (word & 0xFFFF) - ((word & 0x8000) << 1)
        if ra != 1:
            continue
        if op == 37 and rt == 1 and not frame:  # stwu r1, -N(r1)
            frame = -offset
            continue
        if op == 31 and (word >> 1) & 0x3FF == 183 and rt == 1:  # stwux r1, r1, rB
            return STACK_WORDS_UNKNOWN
        start = offset - frame - 8
        if start < 0:
            continue
        if op == 14 and rt != 1:  # addi: va_start
            return STACK_WORDS_UNKNOWN
        if op in (32, 34, 40, 42, 48, 50):  # lwz, lbz, lhz, lha, lfs, lfd (two words)
            count = max(count, start // 4 + (2 if op == 50 else 1))
    return count if count <= MAX_STACK_WORDS else STACK_WORDS_UNKNOWN


def stack_reads_of_program(game_cfg: dict, version: str, disc_root: Path) -> dict[int, int]:
    """{address: stack_words_read()} of every function of the DOL whose size is known in `version` (one that is not in
    the result, a function of a REL included, is not known to the oracle: gc_oracle_stack.h)."""
    import symbols as sy  # noqa: E402
    ranges = sy.Image.from_dol(disc_root / game_cfg["code"]["dol"]).ranges
    out = {}
    for (module, address), by_source in known_entries(game_cfg, version).sizes.items():
        sizes = {s for s in by_source.values() if s}
        base, blob = _code_of(ranges, address)
        if module == "dol" and len(sizes) == 1 and blob is not None:
            size = min(sizes.pop(), base + len(blob) - address)
            out[address] = stack_words_read([_word(blob, address - base + i) for i in range(0, size - 3, 4)])
    return out


def registry_source(version: str, entries: list[tuple[int, Function]], oracle: bool = False,
                    records: dict[str, str] | None = None,
                    blocks: dict[int, tuple[list[int], list[int]]] | None = None, sources_hash: str = "",
                    fpu: dict[int, list[int]] | None = None, calls: dict[int, list[int]] | None = None,
                    asserts: dict[int, list[int]] | None = None, globals: list[str] | None = None,
                    costs: dict[str, int] | None = None, paths: list[str] | None = None,
                    path_names: dict[int, str] | None = None, no_return: list[int] | None = None,
                    file_starts: list[int] | None = None, paired: dict[int, int] | None = None,
                    stack_words: dict[int, int] | None = None, stack_reads: dict[int, int] | None = None) -> str:
    """C++ registration table of `version` (build folder only: it holds addresses). `oracle`: oracle build
    (tools/build.py --oracle), the table also gives the oracle each function's size, its basic blocks (`blocks`,
    code_blocks(): reachable starts, then unreachable ones marked by bit 0) and the hash of the sources
    (`sources_hash`, oracle_sources_hash()); `records`: export record to use instead of a function's own (negative
    test of the oracle: name -> record name). `fpu`: fpu_instructions() of each function (resolve); a function whose
    original holds a floating-point instruction is registered with gc::abi::registration_uses_fpu, so that the gateway
    lets the original run when MSR[FP] = 0 (runtime/core/decomp/gc_abi.h). Without `fpu`, every function is flagged
    (the safe side: declining only lets the original run). `globals`: lines of tools/decomp_globals.py table_source
    (the address array of the game globals in `version`, k_globals / k_global_count), installed by
    gc::set_global_table before the functions; None: no globals table. `costs`: {function name: guest cycles per
    call in `version`, 1/256 cycle} (read_guest_costs), registration::guest_cost_256ths; a missing name is 0 (nothing
    charged: tools/build.py refuses that for a production build unless --allow-no-guest-cost). `paths`: C++ lines of
    the path graphs (tools/decomp_path_cost.py registry_lines) and `path_names` {guest address: graph name}
    (registration::path of a function whose original's cost depends on its path, gc_path.h). `no_return`: oracle
    builds, guest addresses in `version` of the functions that do not return (no_return_addresses), given to the
    oracle by gcrt_decomp_oracle_no_return (a synthetic case ends at a call to one of them). `file_starts`: oracle
    builds, the addresses where an enabled function goes on in another file of the generated code
    (decomp_path_cost.file_starts_for), given by gcrt_decomp_oracle_file_starts (each heads a cost group). `paired`:
    paired_saves_of() these functions (registration::paired_fprs), one entry each; None: nothing given back (tests).
    `stack_words`: stack_words_read() of these functions, in registration::flags: the gateway stops at start when the
    C++ parameters leave out words the original reads; None: not checked (tests). `stack_reads`: oracle builds,
    stack_reads_of_program(), given to the oracle by gcrt_decomp_oracle_stack_reads."""
    records = records or {}
    blocks = blocks or {}
    # Oracle builds: call_sites() (the oracle records the calls made at these instructions) and assertion_blocks()
    # (bit 1 of a block start) of each function.
    calls = calls or {}
    asserts = asserts or {}
    lines = [f"// Registration table of the decompiled functions for {version}: generated by tools/decomp_functions.py",
             "// (tools/build.py) from the game's functions table. Build folder only, never in Git.",
             '#include "decomp/gc_abi.h"', '#include "decomp/gc_abi_c.h"']
    if globals is not None:
        lines += ['#include "decomp/gc_mem.h"', "", "#include <cstddef>", "#include <cstdint>"]
    lines.append("")
    for _, f in entries:
        lines.append(f"extern const ::gc::abi::export_record gc_decomp_export_{records.get(f.name, f.name)};")
    if oracle:
        lines += ["", 'extern "C" void gcrt_decomp_oracle_configure(struct GcrtCpu* g, const char* version, '
                      "const unsigned* addresses, const unsigned* sizes, const char* const* names, unsigned count, "
                      "const unsigned* block_first, const unsigned* blocks, const unsigned* call_first, const unsigned* calls, "
                      "const char* sources_hash);",
                  'extern "C" void gcrt_decomp_oracle_no_return(const unsigned* addresses, unsigned count);',
                  'extern "C" void gcrt_decomp_oracle_stack_reads(const unsigned* pairs, unsigned count);',
                  'extern "C" void gcrt_decomp_oracle_file_starts(const unsigned* addresses, unsigned count);']
    lines += ["", "namespace {"]
    if globals is not None:
        lines += globals
    if paths:
        lines += paths
    if entries:
        lines.append("const ::gc::abi::registration k_table[] = {")
        for a, f in entries:
            uses_fpu = bool(fpu.get(a)) if fpu is not None else True
            flags = "::gc::abi::registration_uses_fpu" if uses_fpu else "::gc::abi::registration_none"
            if stack := (stack_words or {}).get(a, 0):
                flags += f" | ({stack}u << ::gc::abi::flag_stack_words_shift)"
            first = f"first floating-point instruction {fpu[a][0]:08X}" if fpu and fpu.get(a) else (
                "no floating-point instruction" if fpu is not None else "not scanned")
            cost = (costs or {}).get(f.name, 0)
            graph = (path_names or {}).get(a)
            pairs = paired[a] if paired is not None else 0
            path = f", &{graph}" if graph else ", nullptr" if pairs else ""
            path += f", 0x{pairs:08X}u" if pairs else ""
            note = "; cost by path, mean" if graph else "; guest cost"
            lines.append(f"    {{0x{a:08X}u, &gc_decomp_export_{records.get(f.name, f.name)}, {flags}, {cost}u{path}}}, "
                         f"// {first}{note} {cost / GUEST_COST_FRACTION:.4f} cycles")
        lines += ["};", "constexpr unsigned k_count = sizeof(k_table) / sizeof(k_table[0]);"]
        if oracle:
            lines.append("const unsigned k_addresses[] = {" + ", ".join(f"0x{a:08X}u" for a, _ in entries) + "};")
            lines.append("const unsigned k_sizes[] = {" + ", ".join(f"0x{f.size_in(version):X}u" for _, f in entries) + "};")
            lines.append("const char* const k_names[] = {" + ", ".join(f'"{f.name}"' for _, f in entries) + "};")
            # Basic blocks of each function (code_blocks): k_blocks[k_block_first[i] .. k_block_first[i + 1]), the
            # starts of the reachable blocks (bit 1 set for an assertion block), then the unreachable ones with bit 0
            # set (those reached only after a call that does not return among them: the oracle refuses one that runs).
            flat: list[int] = []
            first = []
            for a, _ in entries:
                first.append(len(flat))
                reach, dead = blocks.get(a, ([a], []))
                marked = set(asserts.get(a, []))
                flat += [b | (2 if b in marked else 0) for b in reach] + [d | 1 for d in dead]
            first.append(len(flat))
            lines.append("const unsigned k_block_first[] = {" + ", ".join(str(x) for x in first) + "};")
            lines.append("const unsigned k_blocks[] = {" + ", ".join(f"0x{x:08X}u" for x in flat) + "};")
            # Call instructions of each function (call_sites), same layout (a final 0 keeps the array non-empty).
            cflat: list[int] = []
            cfirst = []
            for a, _ in entries:
                cfirst.append(len(cflat))
                cflat += calls.get(a, [])
            cfirst.append(len(cflat))
            lines.append("const unsigned k_call_first[] = {" + ", ".join(str(x) for x in cfirst) + "};")
            lines.append("const unsigned k_calls[] = {" + ", ".join(f"0x{x:08X}u" for x in cflat + [0]) + "};")
            # Functions that do not return (a final 0 keeps the array non-empty; the count leaves it out).
            nr = sorted(no_return or [])
            lines.append("const unsigned k_no_return[] = {" + ", ".join(f"0x{x:08X}u" for x in nr + [0]) + "};")
            lines.append(f"constexpr unsigned k_no_return_count = {len(nr)};")
            # Generated file starts inside the functions (same layout).
            fs = sorted(file_starts or [])
            lines.append("const unsigned k_file_starts[] = {" + ", ".join(f"0x{x:08X}u" for x in fs + [0]) + "};")
            lines.append(f"constexpr unsigned k_file_start_count = {len(fs)};")
            reads = sorted((stack_reads or {}).items())
            lines.append("const unsigned k_stack_reads[] = {" + ", ".join(f"0x{a:08X}u, {n}" for a, n in reads + [(0, 0)])
                         + "};")
            lines.append(f"constexpr unsigned k_stack_read_count = {len(reads)};")
    else:
        lines += ["const ::gc::abi::registration* const k_table = nullptr;", "constexpr unsigned k_count = 0;"]
    lines += ["} // namespace", "",
              'extern "C" void gcrt_decomp_install_generated(struct GcrtCpu* g) {']
    if globals is not None:
        # Before the functions: a decompiled function may run as soon as its hook is installed.
        lines.append("    ::gc::set_global_table(k_globals, k_global_count);")
    if oracle and entries:
        lines.append(f'    gcrt_decomp_oracle_configure(g, "{version}", k_addresses, k_sizes, k_names, k_count, '
                     f'k_block_first, k_blocks, k_call_first, k_calls, "{sources_hash}");')
        lines.append("    gcrt_decomp_oracle_no_return(k_no_return, k_no_return_count);")
        lines.append("    gcrt_decomp_oracle_file_starts(k_file_starts, k_file_start_count);")
        lines.append("    gcrt_decomp_oracle_stack_reads(k_stack_reads, k_stack_read_count);")
    lines += ["    gcrt_decomp_install_table(g, k_table, k_count);", "}", ""]
    return "\n".join(lines)


def write_if_changed(path: Path, text: str) -> bool:
    if path.exists() and path.read_text(encoding="utf-8") == text:
        return False
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8", newline="\n")
    return True


def _layout(game_cfg: dict, disc_root: Path) -> list[dict]:
    import build  # noqa: E402  (tools/build.py: rel_layout)
    code = game_cfg.get("code", {})
    rel_dir = disc_root / code["rel_dir"] if code.get("rel_dir") else None
    rels = sorted(rel_dir.rglob("*.rel")) if rel_dir and rel_dir.exists() else []
    rc = game_cfg.get("recomp", {})
    base = build.parse_int(rc["rel_base"]) if "rel_base" in rc else 0x80500000
    return build.rel_layout(rels, base) if rels else []


def manifest_disc(path: Path) -> Path:
    """Extracted disc named by the manifest `path` of tools/extract.py."""
    import json
    disc = json.loads(path.read_text(encoding="utf-8")).get("disc_root")
    if not disc:
        raise SystemExit(f"{path} has no disc_root: extract the disc again (tools/extract.py)")
    return Path(disc)


def main() -> int:
    parser = argparse.ArgumentParser(description="Checks and resolves the table of decompiled functions.")
    parser.add_argument("game")
    parser.add_argument("action", choices=["check", "list"])
    parser.add_argument("--version", action="append", help="version ID (repeatable; default: all)")
    parser.add_argument("--parity", action="store_true", help="check: compare the masked code between the versions")
    parser.add_argument("--strict", action="store_true", help="check --parity: exit 1 on what the warnings of an enabled "
                        "row say, except a disc not extracted")
    parser.add_argument("--table", type=Path, help="table of functions to read instead of the configured one")
    args = parser.parse_args()
    if args.parity and args.action != "check":
        parser.error("--parity goes with check")
    if args.strict and not args.parity:
        parser.error("--strict goes with check --parity")
    game_cfg = tc.load_game(args.game)
    if args.table:
        game_cfg = dict(game_cfg, decomp=dict(game_cfg["decomp"], functions=str(args.table.resolve())))
    versions = args.version or [v["game_id"] for v in game_cfg["versions"]]
    functions = read_table(game_cfg)
    print(f"{len(functions)} functions in the table, "
          f"{sum(f.enabled for f in functions)} enabled")
    parity = None
    if args.parity:
        import decomp_proof  # noqa: E402  (imports this file: not at the top)
        discs = {}
        for version in (v["game_id"] for v in game_cfg["versions"]):
            manifest = tc.GENERATED / args.game / version / "manifest.json"
            discs[version] = manifest_disc(manifest) if manifest.exists() else None
        parity = decomp_proof.parity_report(game_cfg, discs)
        print("\n".join(decomp_proof.parity_lines(parity)))
        if args.strict and parity["not_extracted"]:
            print(f"--strict: {parity['not_extracted']} enabled rows not compared: disc not extracted, not refused")
        if args.strict:
            print("\n".join(f"--strict refused: {line}" for line in parity["refused"]) or "--strict: nothing refused")
    for version in versions:
        manifest = tc.GENERATED / args.game / version / "manifest.json"
        if not manifest.exists():
            raise SystemExit(f"{manifest} missing: extract the disc first (tools/extract.py)")
        disc_root = manifest_disc(manifest)
        fpu: dict[int, list[int]] = {}
        entries = resolve(game_cfg, version, disc_root, _layout(game_cfg, disc_root), fpu=fpu)
        print(f"{version}: {len(entries)} functions resolved, code checks passed")
        if args.action == "list":
            for a, f in entries:
                fp = f"fpu={len(fpu[a])}@{fpu[a][0]:08X}" if fpu.get(a) else "fpu=0"
                print(f"  {a:08X} {f.size_in(version):#06x} {f.module:8} {f.status:10} {fp:16} {f.name}")
    return 1 if args.strict and parity["refused"] else 0


if __name__ == "__main__":
    sys.exit(main())
