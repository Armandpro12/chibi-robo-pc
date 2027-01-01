"""Table of the game globals that decompiled code reads or writes (generic; parameters in games/<game>/game.toml,
[decomp]).

Decompiled code never holds a guest address (docs: "never a raw guest RAM address in decompiled code"). A global is
named by an identifier; its address in the running version comes from a table installed at start-up
(gc::set_global_table, runtime/core/decomp/gc_mem.h, which knows only "address table indexed by identifier"). This
tool reads that table (`[decomp] globals`, a TSV file in games/<game>/), checks every address in the DOL of each
version, and writes the identifier header and the address array of the version being built (build folder only).
Only names, addresses and sizes are in the table: never the contents of the data.

Columns (tab-separated; header line first, `#` lines are comments):
  id        C++ identifier of the global in decompiled code (enum value of `global_id`), or "-" for a row that is
            only documented and checked (a constant written as a literal in the code has no identifier)
  name      descriptive or CodeWarrior-style name (free text without tabs)
  <version columns of [decomp.columns]>   guest address in that version, or "-" when not established there (an empty
            cell is refused). A global
            of a REL module is "<module>:<8 hex digits>", its offset in the module's section that the `section` column
            names (the same module in every version): the module is only placed when it is loaded, at the address
            tools/build.py rel_layout gives it (guest_rows turns the cell into that address)
  size      size in bytes (hexadecimal, with or without 0x), the same in every version
  section   DOL section of the address in every version: a name of [decomp.dol_sections] or of
            [decomp] dol_bss_sections (e.g. .data, .sbss, .sdata2); for a REL global, a name of
            [decomp.rel_sections]
  kind      data      a variable (any data or BSS section); in an initialized section its bytes must be the same
                      in every version, except words that are pointers into the DOL in both versions (relocated
                      pointers: a code pointer must pair through the transposition, a data pointer is masked)
            const     a constant (initialized section): the same bytes in every version, no masking
            vtable    a virtual table (initialized section): slot by slot, the same word, or code pointers that pair
                      through the transposition, or pointers to the same row of this table, or masked data pointers
            callback  a code address (a function taken by its address): a known function start of the version that
                      pairs with the reference address through the transposition (tools/decomp_common.py)
            function  a guest function the decompiled code calls (gc::guest_function, runtime/core/decomp/gc_mem.h):
                      checked as a callback; its used_by functions reference it by a branch (bl or b) to its start
                      (size: 4, its first instruction). Lot 2 (D2-7a): the first decompiled functions that call
                      recompiled or native code need its address in each version, never written in the code.
                      A deduced address (level `sized` of <ID>-gaps.tsv) is refused, unless tools/decomp_callees.py
                      has a proof for that pair, examined again here; `check` counts these rows apart.
  used_by   functions whose ORIGINAL code references the global: names of the functions table, or reference-version
            addresses (hexadecimal) of functions known to the symbol sources; "," separated; "-" for none (only
            rule 5 then ties the row to the original).
            A function of a REL module: its name in the functions table, or "<module>:<8 hex digits>" (reference
            version's offset in the module's code) when both <ID>-rel.tsv maps name it
  status    verified (role and name cross-checked in both versions) or hypothesis (name or role not certain); both
            are built: the address checks below are applied to every row
  evidence  free text

Checks, for each version (`check_version`; tools/build.py refuses to build when one fails):
  1. the identifier is a C identifier, unique, not a placeholder ("todo..."); no two rows overlap;
  2. [address, address + size) lies inside the row's section, as the DOL of that version lays it out (sections named
     by [decomp.dol_sections]; the BSS range minus the data sections inside it, in address order, named by
     [decomp] dol_bss_sections). The section names are checked against the small-data bases of the boot code
     (tools/dol2elf.py find_sda_bases): r13 - 0x8000 must be the start of .sdata and r2 - 0x8000 that of .sdata2;
  3. the contents, compared with the reference version, by kind (above). A row whose reference address is "-" says
     that only the other version has the data: nothing to compare it with, so its neighbours are checked instead
     (_check_only_here). Between the nearest rows of the section that have both addresses (else the ends of the
     section), the version must be longer by exactly the sizes of such rows, and, outside the BSS, the bytes around them
     must be those of the reference, as in a row of kind data;
  4. for every function of used_by: its original code in that version references an address inside the row
     (r13/r2 + displacement, an absolute address built by lis then a D-form instruction, as the code scanner below
     finds them), and the references fall at the same instruction offsets in every version (so the two addresses
     are the same global of the same function, the displacements compared per version). A function whose size in the
     version is declared different (`pal_size` and the like, [decomp.size_columns]) cannot have the same offsets: its
     references must be as many, in the same order, at the same offset in the global, and each one must be aligned with
     its counterpart, in a run of equal instructions of the two codes, addresses masked (aligned_references). For a
     row of kind function, the references are the branches (bl, b, bc with or without link) whose target is the row's address;
  5. every row, with or without used_by, must be referenced by the original at its start: some instruction of that
     version's code forms or branches to the row's START address, or a data word holds it (referenced_addresses; issue
     #86). An address
     inside the row is not enough: a row shifted by a few bytes nearly always covers the start of the next object.
     What this rule still accepts: a row moved onto the start of ANOTHER referenced object of the same section whose
     contents pass rule 3 and that no other row covers. Moved by the same amount in every version, that is common;
     moved in one version only, rare (identical bytes, or a pointer that rule 3 masks). The rule proves that an object
     starts there, not that it is the one the row names: only used_by ties the row to a use (rule 4); prefer it.
  The rules are the same for a REL global, on the module's image as OSLink leaves it (sections at their rel_layout
  addresses, relocations applied): its references are looked for in its own module, whose code alone can reach it (a
  module that imports another one is refused: its relocations to it are not applied here). Two rules are stricter:
  a word that points into the module is compared as a pointer even when it is the same number in both versions; and a code pointer pairs through the names of the <ID>-rel.tsv maps, so a pointer to a
  function without a name there is refused.
  A row with an address that fails a check refuses the version; a row without an address in a version ("-") is
  absent there (address 0 in the array: gc::global faults if it is used). tools/build.py also refuses a version where
  an enabled function of the functions table lists, in used_by, a row absent there, or where a built source names an
  identifier absent there, unless the name is only in lines that `#if VERSION == N` (exactly this form, with its #else
  and #endif) leaves out of that version (source_identifiers).

Usage: py -3 tools/decomp_globals.py <game> check [--version ID ...]
       py -3 tools/decomp_globals.py <game> propose <function> [...]   (name of the functions table or reference
                                                                       address: candidate rows, US and PAL paired
                                                                       by instruction position; DOL only, for a
                                                                       REL unit see mwcc_match.py globals-rows)
"""

from __future__ import annotations

import argparse
import re
import struct
import sys
from dataclasses import dataclass, field, replace
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import decomp_common as dc  # noqa: E402
import toolchain as tc  # noqa: E402

IDENT = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")
PLACEHOLDER = re.compile(r"^todo", re.IGNORECASE)
ABSENT = ("", "-")
KINDS = ("data", "const", "vtable", "callback", "function")
CODE_KINDS = ("callback", "function")  # rows whose address is a function start (a code section)
STATUSES = ("verified", "hypothesis")
SDA_SPAN = 0x8000  # a signed 16-bit displacement reaches [base - 0x8000, base + 0x8000)

# D-form instructions (primary opcode) that address memory or form an address as d(rA): addi (14), the integer and
# floating-point loads and stores, with their update forms.
DFORM = frozenset({14, *range(32, 56)})
UPDATE_FORMS = frozenset({33, 35, 37, 39, 41, 43, 45, 49, 51, 53, 55})  # lwzu lbzu stwu stbu lhzu lhau sthu lfsu...
# Instructions that write a general-purpose register, from the FL_OUT_D / FL_OUT_A flags of Dolphin's opcode tables
# (Source/Core/Core/PowerPC/PPCTables.cpp, s_primary_table, s_table31 indexed by the 10-bit extended opcode, s_table4_3
# by the 6-bit one), plus lmw (rD to r31) and lswi/lswx (several registers from rD on), which Dolphin does not flag.
GPR_OUT_D = frozenset({7, 8, 12, 13, 14, 15, 32, 33, 34, 35, 40, 41, 42, 43})
GPR_OUT_A = frozenset({20, 21, 23, 24, 25, 26, 27, 28, 29, 33, 35, 37, 39, 41, 43, 45, 49, 51, 53, 55, 57, 61})
X31_OUT_D = frozenset({8, 10, 11, 19, 20, 23, 40, 55, 75, 83, 87, 104, 119, 136, 138, 200, 202, 232, 234, 235, 266,
                       279, 310, 311, 339, 343, 371, 375, 459, 491, 520, 522, 534, 552, 595, 616, 648, 650, 659, 712,
                       714, 744, 746, 747, 778, 790, 971, 1003})
X31_OUT_A = frozenset({24, 26, 28, 55, 60, 119, 124, 183, 247, 284, 311, 316, 375, 412, 439, 444, 476, 536, 567, 631,
                       695, 759, 792, 824, 922, 954})
X31_STRING_LOADS = frozenset({533, 597})  # lswx, lswi
X4_OUT_A = frozenset({38, 39})            # psq_lux, psq_stux (opcode 4, 6-bit extended opcode)
ACCESS_SIZE = {32: 4, 33: 4, 34: 1, 35: 1, 36: 4, 37: 4, 38: 1, 39: 1, 40: 2, 41: 2, 42: 2, 43: 2, 44: 2, 45: 2,
               46: 4, 47: 4, 48: 4, 49: 4, 50: 8, 51: 8, 52: 4, 53: 4, 54: 8, 55: 8}
MNEMONIC = {14: "addi", 32: "lwz", 33: "lwzu", 34: "lbz", 35: "lbzu", 36: "stw", 37: "stwu", 38: "stb", 39: "stbu",
            40: "lhz", 41: "lhzu", 42: "lha", 43: "lhau", 44: "sth", 45: "sthu", 46: "lmw", 47: "stmw", 48: "lfs",
            49: "lfsu", 50: "lfd", 51: "lfdu", 52: "stfs", 53: "stfsu", 54: "stfd", 55: "stfdu"}


REL_ADDRESS = re.compile(r"([A-Za-z_][A-Za-z0-9_]*):([0-9A-Fa-f]{8})")


@dataclass(frozen=True, eq=False)
class RelPlace:
    """Place of a global of a REL module: an offset in one of its sections (the row's `section`), not a guest address.
    Comparing it with an integer raises, as sorting or formatting it as one does: a reader that only knows DOL
    addresses stops on the row instead of passing over it. guest_rows gives the guest address."""
    module: str
    offset: int

    def __str__(self) -> str:
        return f"{self.module}:{self.offset:08X}"

    def __eq__(self, other: object) -> bool:
        if isinstance(other, int):
            raise TypeError(f"{self} is a place in a REL module, not a guest address (decomp_globals.guest_rows)")
        return isinstance(other, RelPlace) and (self.module, self.offset) == (other.module, other.offset)

    def __hash__(self) -> int:
        return hash((self.module, self.offset))


def shown(address: int | RelPlace) -> str:
    return str(address) if isinstance(address, RelPlace) else f"{address:08X}"


def parse_address(cell: str) -> int | RelPlace:
    """Address cell of the table; ValueError if it is neither a hexadecimal address nor <module>:<8 hex digits>."""
    m = REL_ADDRESS.fullmatch(cell)
    return RelPlace(m.group(1), int(m.group(2), 16)) if m else int(cell, 16)


@dataclass
class Row:
    id: str            # "" = no identifier
    name: str
    addresses: dict[str, int | RelPlace | None]
    size: int
    section: str
    kind: str
    used_by: list[str]
    status: str
    evidence: str
    line: int

    @property
    def module(self) -> str | None:
        """REL module of the global (as read from the table), None for the DOL."""
        return next((a.module for a in self.addresses.values() if isinstance(a, RelPlace)), None)


@dataclass
class Ref:
    """One reference of a function's original code to a global address."""
    offset: int        # instruction offset from the function start
    address: int       # target address
    how: str           # "r13", "r2", "abs"
    text: str          # e.g. "lwz r13-0x6530"
    group: int = -1    # absolute references from the same lis (one object reached through one base): same group
    width: int = 0     # bytes accessed (0: addi, an address only)


@dataclass
class Layout:
    """Sections of one version's DOL: name -> (start, end, bytes or None for BSS), and the small-data bases. With REL
    modules (layout), their sections too, named "<module>:<section>"."""
    sections: dict[str, tuple[int, int, bytes | None]]
    r13: int | None
    r2: int | None
    text: list[tuple[int, bytes]] = field(default_factory=list)

    def section_of(self, address: int) -> str | None:
        for name, (lo, hi, _) in self.sections.items():
            if lo <= address < hi:
                return name
        return None

    def read(self, address: int, size: int) -> bytes | None:
        for lo, hi, blob in self.sections.values():
            if blob is not None and lo <= address and address + size <= hi:
                return blob[address - lo:address - lo + size]
        return None

    def place(self, address: int) -> int | RelPlace:
        """`address` as a cell of the table gives it: itself in the DOL, module and offset in a REL section."""
        name = self.section_of(address) or ""
        return RelPlace(name.split(":")[0], address - self.sections[name][0]) if ":" in name else address

    def part(self, module: str | None) -> "Layout":
        """The layout of `module` alone, or of the DOL alone (None)."""
        sections = {n: s for n, s in self.sections.items() if (n.split(":")[0] if ":" in n else None) == module}
        starts = {lo for lo, _, _ in sections.values()}
        return Layout(sections, self.r13, self.r2, [t for t in self.text if t[0] in starts])


# ---------------------------------------------------------------------------------------------------------------
# Reading
# ---------------------------------------------------------------------------------------------------------------

def table_path(game_cfg: dict) -> Path | None:
    rel = game_cfg.get("decomp", {}).get("globals")
    return game_cfg["_dir"] / rel if rel else None


def version_columns(game_cfg: dict) -> dict[str, str]:
    """{version ID: column name}: the address columns of the functions table ([decomp.columns])."""
    columns = dict(game_cfg.get("decomp", {}).get("columns", {}))
    versions = {v["game_id"] for v in game_cfg.get("versions", [])}
    if set(columns) != versions:
        raise SystemExit(f"game.toml [decomp.columns]: one column per version expected ({sorted(versions)}), "
                         f"got {sorted(columns)}")
    return columns


def read_table(game_cfg: dict) -> list[Row]:
    """Rows of the globals table ([] if the game has none). Refuses a malformed table, or a table named by game.toml
    ([decomp] globals) that does not exist (SystemExit): read as empty, it would let a build pass without the checks
    and give every global the address 0."""
    path = table_path(game_cfg)
    if path is None:
        return []
    if not path.exists():
        raise SystemExit(f"{path}: globals table named by game.toml ([decomp] globals) not found")
    columns = version_columns(game_cfg)
    header = None
    rows: list[Row] = []
    errors: list[str] = []
    for n, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not raw.strip() or raw.startswith("#"):
            continue
        cells = raw.split("\t")
        if header is None:
            header = cells
            need = ["id", "name", *columns.values(), "size", "section", "kind", "used_by", "status", "evidence"]
            missing = [c for c in need if c not in header]
            if missing:
                raise SystemExit(f"{path}:{n}: missing columns {missing} (header: {header})")
            continue
        if len(cells) != len(header):
            errors.append(f"{path.name}:{n}: {len(cells)} cells, {len(header)} columns")
            continue
        r = dict(zip(header, cells))
        ident = r["id"].strip()
        ident = "" if ident in ABSENT else ident
        addresses: dict[str, int | RelPlace | None] = {}
        for version, column in columns.items():
            value = r[column].strip()
            if not value:
                errors.append(f"{path.name}:{n}: {column} is empty: write - for a version without an address")
            try:
                addresses[version] = None if value in ABSENT else parse_address(value)
            except ValueError:
                errors.append(f"{path.name}:{n}: {column} {value!r} is not a hexadecimal address")
                addresses[version] = None
        if len({getattr(a, "module", None) for a in addresses.values() if a is not None}) > 1:
            errors.append(f"{path.name}:{n}: the addresses are not all in the same module")
        try:
            size = int(r["size"], 16)
        except ValueError:
            errors.append(f"{path.name}:{n}: size {r['size']!r} is not hexadecimal")
            size = 0
        if size <= 0:
            errors.append(f"{path.name}:{n}: size must be positive")
        kind, status = r["kind"].strip(), r["status"].strip().lower()
        if kind not in KINDS:
            errors.append(f"{path.name}:{n}: kind {kind!r} (expected one of {', '.join(KINDS)})")
        if status not in STATUSES:
            errors.append(f"{path.name}:{n}: status {r['status']!r} (expected one of {', '.join(STATUSES)})")
        used = [u.strip() for u in r["used_by"].split(",") if u.strip() and u.strip() not in ABSENT]
        rows.append(Row(ident, r["name"].strip(), addresses, size, r["section"].strip(), kind, used, status,
                        r["evidence"].strip(), n))
    seen: dict[str, int] = {}
    for row in rows:
        if not row.id:
            continue
        if not IDENT.match(row.id):
            errors.append(f"{path.name}:{row.line}: id {row.id!r} is not a C identifier")
        elif PLACEHOLDER.match(row.id) or row.id.startswith("__"):
            errors.append(f"{path.name}:{row.line}: id {row.id!r} is a placeholder or a reserved name: give the "
                          f"global a meaningful name")
        if row.id in seen:
            errors.append(f"{path.name}:{row.line}: id {row.id} already used line {seen[row.id]}")
        seen[row.id] = row.line
    if errors:
        raise SystemExit("Table of globals refused:\n  " + "\n  ".join(errors))
    return rows


def identifiers(rows: list[Row]) -> list[Row]:
    """Rows with an identifier, in table order: the enum value of a row is its position in this list."""
    return [r for r in rows if r.id]


# ---------------------------------------------------------------------------------------------------------------
# DOL and REL layout
# ---------------------------------------------------------------------------------------------------------------

def add_modules(lay: Layout, game_cfg: dict, disc_root: Path, modules: set[str]) -> None:
    """Adds the sections of the REL `modules` to `lay`: at the addresses of the build (tools/build.py rel_layout),
    relocated as OSLink does (decomp_functions.rel_memory), named by [decomp.rel_sections]. Refuses a module that is
    not on the disc, whose sections do not fit the names, or with a relocation that rel_memory does not apply (it
    would be read as the zero the file holds)."""
    import gcinfo  # noqa: E402
    import decomp_functions as df  # noqa: E402
    names = {int(i): n for i, n in game_cfg.get("decomp", {}).get("rel_sections", {}).items()}
    on_disc = {m["name"]: m for m in df._layout(game_cfg, disc_root)}
    applied = {"ADDR32", "ADDR16_LO", "ADDR16_HI", "ADDR16_HA", "REL24", "REL14"}
    for module in sorted(modules):
        m = on_disc.get(module)
        if m is None:
            raise SystemExit(f"Globals table: no REL module {module} on the disc (modules: "
                             f"{', '.join(sorted(on_disc)) or 'none'})")
        for imp in gcinfo.describe_rel(m["path"].read_bytes())["imports"]:
            other = sorted(t for t in imp["types"] if t not in applied)
            if imp["module"] not in (0, m["id"]) or other:
                raise SystemExit(f"Globals table: {module} has relocations to module {imp['module']} "
                                 f"({', '.join(other or imp['types'])}) that are not applied: not handled")
        blobs = dict(df.rel_memory(m["path"], m).ranges)
        for index, start, size, executable, _ in m["sections"]:
            name = names.get(index)
            kind = "code" if executable else "data" if start in blobs else "bss"
            if name is None or {".text": "code", ".bss": "bss"}.get(name, "data") != kind:
                raise SystemExit(f"game.toml [decomp.rel_sections]: section {index} of {module} ({kind}) is named "
                                 f"{name or 'nothing'}")
            lay.sections[f"{module}:{name}"] = (start, start + size, blobs.get(start))
            if executable:
                lay.text.append((start, blobs[start]))


def guest_row(row: Row, lays: dict[str, Layout]) -> Row:
    """`row` with guest addresses in the versions of `lays` (their layouts hold its module) and the section name of
    those layouts. A place in a section the module does not have: no address there. A DOL row is returned as is."""
    if row.module is None:
        return row
    section = f"{row.module}:{row.section}"
    addresses = {v: lays[v].sections[section][0] + a.offset
                 if a is not None and v in lays and section in lays[v].sections else None
                 for v, a in row.addresses.items()}
    return replace(row, section=section, addresses=addresses)


def guest_rows(game_cfg: dict, version: str, rows: list[Row]) -> list[Row]:
    """`rows` with the guest addresses of `version`, for a tool that reads or writes guest memory of the build: the
    REL rows at their rel_layout address (needs the extracted disc), the DOL rows as they are."""
    modules = {r.module for r in rows if r.module is not None}
    if not modules:
        return rows
    lay = layout(game_cfg, _disc_root(game_cfg, version) / game_cfg["code"]["dol"], modules)
    out = [guest_row(r, {version: lay}) for r in rows]
    for row, placed in zip(rows, out):
        if row.addresses.get(version) is not None and placed.addresses.get(version) is None:
            raise SystemExit(f"Globals table: {row.id or row.name}: {row.module} has no section {row.section}")
    return out


def layout(game_cfg: dict, dol_path: Path, modules: set[str] = frozenset()) -> Layout:
    """Sections of a DOL, named by [decomp.dol_sections] and [decomp] dol_bss_sections, and its small-data bases; and
    those of the REL `modules` of the same disc (add_modules).
    Refuses a configuration that does not fit this DOL (SystemExit)."""
    import gcinfo  # noqa: E402
    import dol2elf  # noqa: E402  (find_sda_bases: r13 and r2 as the boot code sets them)
    d = game_cfg.get("decomp", {})
    names = dict(d.get("dol_sections", {}))
    bss_names = list(d.get("dol_bss_sections", []))
    if not names:
        raise SystemExit("game.toml: [decomp.dol_sections] is required for the globals table")
    data = dol_path.read_bytes()
    info = gcinfo.describe_dol(data)
    segs = {s["name"]: s for s in info["segments"]}
    unknown = sorted(set(names) - set(segs))
    if unknown:
        raise SystemExit(f"[decomp.dol_sections]: {', '.join(unknown)} not in {dol_path.name}")
    sections: dict[str, tuple[int, int, bytes | None]] = {}
    for slot, s in sorted(segs.items(), key=lambda kv: kv[1]["addr"]):
        name = names.get(slot, slot)
        sections[name] = (s["addr"], s["addr"] + s["size"], data[s["offset"]:s["offset"] + s["size"]])
    # BSS range minus the data sections inside it, in address order.
    lo, hi = info["bss"], info["bss"] + info["bss_size"]
    pieces, cur = [], lo
    for s in sorted(segs.values(), key=lambda s: s["addr"]):
        a, b = s["addr"], s["addr"] + s["size"]
        if b <= cur or a >= hi:
            continue
        if a > cur:
            pieces.append((cur, a))
        cur = max(cur, b)
    if cur < hi:
        pieces.append((cur, hi))
    if bss_names and len(pieces) != len(bss_names):
        raise SystemExit(f"[decomp] dol_bss_sections names {len(bss_names)} BSS pieces, {dol_path.name} has "
                         f"{len(pieces)} ({', '.join(f'{a:08X}-{b:08X}' for a, b in pieces)})")
    for i, (a, b) in enumerate(pieces):
        sections[bss_names[i] if bss_names else f"bss{i}"] = (a, b, None)
    bases = dol2elf.find_sda_bases(dol2elf.DolImage(data))
    out = Layout(sections, bases.get(13), bases.get(2),
                 [(s["addr"], data[s["offset"]:s["offset"] + s["size"]])
                  for s in info["segments"] if s["name"].startswith("text")])
    # The small-data bases point 0x8000 past the start of .sdata / .sdata2 (CodeWarrior's _SDA_BASE_ /
    # _SDA2_BASE_): a configuration that names other sections .sdata / .sdata2 is refused.
    for reg, base, want in ((13, out.r13, ".sdata"), (2, out.r2, ".sdata2")):
        if want in sections and (base is None or sections[want][0] + SDA_SPAN != base):
            raise SystemExit(f"[decomp.dol_sections] of {dol_path.name}: r{reg} = "
                             f"{'not found' if base is None else f'{base:08X}'} in the boot code, but {want} starts "
                             f"at {sections[want][0]:08X}: expected r{reg} = start + 0x8000")
    if modules:
        add_modules(out, game_cfg, dol_path.parents[len(Path(game_cfg["code"]["dol"]).parts) - 1], modules)
    return out


# ---------------------------------------------------------------------------------------------------------------
# Code scanner
# ---------------------------------------------------------------------------------------------------------------

def _words(text: list[tuple[int, bytes]], address: int, size: int) -> list[int] | None:
    for base, blob in text:
        if base <= address and address + size <= base + len(blob):
            o = address - base
            return list(struct.unpack_from(f">{size // 4}I", blob, o))
    return None


def _sext16(v: int) -> int:
    return v - 0x10000 if v & 0x8000 else v


def gpr_written(w: int) -> tuple[int, ...] | range:
    """General-purpose registers the instruction word `w` writes (its rD and/or rA field, see GPR_OUT_D above)."""
    op, rd, ra = w >> 26, (w >> 21) & 31, (w >> 16) & 31
    if op == 46:                                  # lmw: rD to r31
        return range(rd, 32)
    if op == 31:
        xo = (w >> 1) & 0x3FF
        if xo in X31_STRING_LOADS:                # the count wraps past r31: every register, to stay on the safe side
            return range(32)
        d, a = xo in X31_OUT_D, xo in X31_OUT_A
    elif op == 4:
        d, a = False, ((w >> 1) & 0x3F) in X4_OUT_A
    else:
        d, a = op in GPR_OUT_D, op in GPR_OUT_A
    return tuple(r for r, written in ((rd, d), (ra, a)) if written)


def references(lay: Layout, address: int, size: int) -> list[Ref]:
    """References of the code [address, address + size) to global addresses: d(r13), d(r2), and absolute addresses
    built by `lis rX, hi` then a D-form instruction on rX (addi, load, store, with update forms followed). The scan is
    linear (branches are not followed): a register set by lis stays known until an instruction writes it
    (gpr_written: add, mulli, a load... issue #73) or another lis does [hypothesis: enough for the compiler's
    lis/addi and lis/lwz pairs, which are adjacent or close; a base reached through a branch is not seen]."""
    words = _words(lay.text, address, size)
    if words is None:
        raise SystemExit(f"{address:08X}+0x{size:X}: outside the code sections")
    out: list[Ref] = []
    hi: dict[int, int] = {}
    group: dict[int, int] = {}
    for i, w in enumerate(words):
        op, rd, ra, imm = w >> 26, (w >> 21) & 31, (w >> 16) & 31, w & 0xFFFF
        if op == 15 and ra == 0:  # lis rD, imm
            hi[rd] = (imm << 16) & 0xFFFFFFFF
            group[rd] = 4 * i
            continue
        if op not in DFORM:
            for r in gpr_written(w):
                hi.pop(r, None)
            continue
        mnem, updated = MNEMONIC[op], None
        if ra in (2, 13):
            base = lay.r13 if ra == 13 else lay.r2
            if base is not None:
                d = _sext16(imm)
                out.append(Ref(4 * i, (base + d) & 0xFFFFFFFF, f"r{ra}",
                               f"{mnem} r{ra}{'-' if d < 0 else '+'}0x{abs(d):X}", -1, ACCESS_SIZE.get(op, 0)))
        elif ra != 0 and ra in hi:
            target = (hi[ra] + _sext16(imm)) & 0xFFFFFFFF
            out.append(Ref(4 * i, target, "abs", f"lis+{mnem} {target:08X}", group[ra], ACCESS_SIZE.get(op, 0)))
            if op in UPDATE_FORMS:
                updated = target  # the base register now holds the effective address
        for r in gpr_written(w):
            hi.pop(r, None)
        if updated is not None:
            hi[ra] = updated
    return out


def _branch_target(w: int, at: int) -> int:
    """Target of the branch `w` (b, bl: opcode 18; bc, bcl: opcode 16; relative or absolute) found at `at`."""
    if w >> 26 == 18:
        off = w & 0x03FFFFFC
        off = off - (1 << 26) if off & 0x02000000 else off
    else:
        off = _sext16(w & 0xFFFC)
    return (off if w & 2 else at + off) & 0xFFFFFFFF


def branch_references(lay: Layout, address: int, size: int) -> list[Ref]:
    """Branches of the code [address, address + size) out of it or inside it (b, bl, bc, bcl; absolute or relative):
    one Ref per branch, its target as the address (rule 4 of a row of kind function)."""
    words = _words(lay.text, address, size)
    if words is None:
        raise SystemExit(f"{address:08X}+0x{size:X}: outside the code sections")
    out: list[Ref] = []
    for i, w in enumerate(words):
        op = w >> 26
        if op not in (16, 18):
            continue
        target = _branch_target(w, address + 4 * i)
        mnem = ("bl" if w & 1 else "b") if op == 18 else ("bcl" if w & 1 else "bc")
        out.append(Ref(4 * i, target, "branch", f"{mnem} {target:08X}", -1, 4))
    return out


def aligned_references(ours: list[int], theirs: list[int], start: int, there: int, mine: list[tuple[int, int]],
                       reference: list[tuple[int, int]]) -> bool:
    """Rule 4 between two codes of different lengths (`ours` at `start`, `theirs` at `there`): are their references,
    lists of (instruction offset, offset in the global), the same ones? As many, in the same order, at the same offset in the
    global, each one facing its counterpart in an equal run of the two masked codes (difflib). A run of one
    instruction proves nothing: a masked call is equal to any other call."""
    import difflib
    import symbols as sy  # noqa: E402
    if [at for _, at in mine] != [at for _, at in reference]:
        return False
    a, b = sy.masked(theirs, there, 4 * len(theirs)), sy.masked(ours, start, 4 * len(ours))
    facing = {4 * (x + i): 4 * (y + i) for x, y, n in difflib.SequenceMatcher(None, a, b, autojunk=False)
              .get_matching_blocks() if n > 1 for i in range(n)}
    return all(facing.get(old) == new for (new, _), (old, _) in zip(mine, reference))


CALL_CLOBBERED = (0, *range(3, 13))  # the volatile registers of the PowerPC EABI (r2 and r13 are the bases)
BLR = 0x4E800020


def referenced_addresses(lay: Layout, starts: set[int]) -> set[int]:
    """Every address the original refers to (rule 5): the effective address of each D-form instruction whose base is
    known (r13, r2, or a register built by lis and followed through addi and the update forms: the strings of a unit
    are often reached as pool base + offset, which `references` does not follow), the target of each branch, and each
    aligned word of the initialized data sections. The scan is linear, so what a register holds is forgotten where it
    could be another function's: at each function start (`starts`) and after each blr; a call drops the volatile
    registers. The high half alone (lis) is not a reference."""
    out: set[int] = set()
    texts = {base for base, _ in lay.text}
    for base, blob in lay.text:
        known: dict[int, int] = {}
        for i, (w,) in enumerate(struct.iter_unpack(">I", blob[:len(blob) & ~3])):
            at = base + 4 * i
            if at in starts:
                known.clear()
            op, rd, ra, imm = w >> 26, (w >> 21) & 31, (w >> 16) & 31, _sext16(w & 0xFFFF)
            if op == 15 and ra == 0:  # lis rD, imm
                known[rd] = (imm << 16) & 0xFFFFFFFF
                continue
            target = None
            if op in DFORM and ra != 0:
                held = {13: lay.r13, 2: lay.r2}.get(ra, known.get(ra))
                if held is not None:
                    target = (held + imm) & 0xFFFFFFFF
                    out.add(target)
            elif op in (16, 18):
                out.add(_branch_target(w, at))
            if w & 1 and (op in (16, 18) or (op == 19 and (w >> 1) & 0x3FF in (16, 528))):  # bl, bcl, bclrl, bcctrl
                for r in CALL_CLOBBERED:
                    known.pop(r, None)
            if w == BLR:
                known.clear()
            for r in gpr_written(w):
                known.pop(r, None)
            if target is not None and (op == 14 or op in UPDATE_FORMS):
                known[rd if op == 14 else ra] = target
    for lo, _, blob in lay.sections.values():
        if blob is not None and lo not in texts:
            skip = -lo % 4
            out.update(w for (w,) in struct.iter_unpack(">I", blob[skip:skip + ((len(blob) - skip) & ~3)]))
    return out


# ---------------------------------------------------------------------------------------------------------------
# Function ranges (used_by)
# ---------------------------------------------------------------------------------------------------------------

class Functions:
    """Address and size, in each version, of a used_by function: a row of the functions table, or a reference
    address known to the symbol sources (size and pairing as tools/decomp_functions.py establishes them). A function
    of a REL module has its guest address in a layout that holds the module."""

    def __init__(self, game_cfg: dict):
        import decomp_functions as df  # noqa: E402
        self.cfg = game_cfg
        self.df = df
        self.table = {f.name: f for f in df.read_table(game_cfg)}
        self.ref = game_cfg.get("decomp", {}).get("reference") or game_cfg.get("symbols", {}).get("reference")
        self._known: dict[str, object] = {}

    def known(self, version: str):
        if version not in self._known:
            self._known[version] = self.df.known_entries(self.cfg, version)
        return self._known[version]

    def module_of(self, name: str) -> str | None:
        """REL module of the used_by function `name`, None for the DOL."""
        f, m = self.table.get(name), REL_ADDRESS.fullmatch(name)
        return (f.module if f.module != "dol" else None) if f is not None else m.group(1) if m else None

    def rel_counterpart(self, module: str, offset: int, source: str, target: str) -> int | None:
        """Offset in `target` of the function at `offset` of `module` in `source`: the function to which the
        <ID>-rel.tsv maps of both versions give the same non-automatic name (rule of decomp_functions.check_pairing).
        None if there is none, or more than one."""
        if source == target:
            return offset
        import symbols as sy  # noqa: E402
        names = self.known(target if source == self.ref else source).rel_names
        name = names[source].get((module, offset))
        if not name or sy.AUTO_RE.match(name):
            return None
        found = [o for (m, o), n in names[target].items() if m == module and n == name]
        return found[0] if len(found) == 1 else None

    def _rel_range(self, name: str, module: str, version: str, lay: Layout | None) -> tuple[int, int] | str:
        f = self.table.get(name)
        if f is not None:
            offset, size = f.addresses.get(version), f.size_in(version)
            if offset is None:
                return f"{name} has no {version} address in the functions table"
        else:
            ref_offset = int(name.split(":")[1], 16)
            listed = next((t.name for t in self.table.values()
                           if t.module == module and t.addresses.get(self.ref) == ref_offset), None)
            if listed:  # the readers of used_by look for names of the functions table (decomp_oracle.globals_users)
                return f"{name} is {listed} in the functions table: write that name"
            offset = self.rel_counterpart(module, ref_offset, self.ref, version)
            if offset is None:
                return (f"{self.ref} {name} has no established {version} offset (the <ID>-rel.tsv maps must give both "
                        f"the same non-automatic name)")
            sizes = {s for s in self.known(version).sizes.get((module, offset), {}).values() if s}
            if len(sizes) != 1:
                return (f"{version} {module}:{offset:08X}: size not established by the symbol sources "
                        f"({sorted(sizes) or 'none'})")
            size = sizes.pop()
        code = lay.sections.get(f"{module}:.text") if lay else None
        if code is None:
            return f"{name} is in module {module}, which is not in the layout read here"
        return code[0] + offset, size

    def range(self, name: str, version: str, lay: Layout | None = None) -> tuple[int, int] | str:
        """(address, size) of `name` in `version`, or the reason it is not established. `lay`: the version's layout,
        needed for a function of a REL module."""
        module = self.module_of(name)
        if module is not None:
            return self._rel_range(name, module, version, lay)
        f = self.table.get(name)
        if f is not None:
            a = f.addresses.get(version)
            return (a, f.size_in(version)) if a is not None else f"{name} has no {version} address in the functions table"
        try:
            ref_addr = int(name, 16)
        except ValueError:
            return f"{name} is neither a row of the functions table nor a {self.ref} address"
        k = self.known(version)
        if version == self.ref:
            addr = ref_addr
        else:
            addr, how = dc.paired_address(ref_addr, k.trans, k.gaps_by_ref)
            if addr is None or dc.is_gated(how):
                return f"{self.ref} {ref_addr:08X} has no established {version} address ({how})"
        sizes = {s for s in k.sizes.get(("dol", addr), {}).values() if s}
        if len(sizes) != 1:
            return f"{version} {addr:08X}: size not established by the symbol sources ({sorted(sizes) or 'none'})"
        return addr, sizes.pop()


# ---------------------------------------------------------------------------------------------------------------
# Checks
# ---------------------------------------------------------------------------------------------------------------

@dataclass
class Result:
    """Outcome of the checks of one version."""
    version: str
    addresses: dict[str, int]                 # id -> address (established rows with an identifier)
    absent: set[str]                          # ids without an address in this version
    errors: list[str]
    notes: list[str]
    by_proof: list[str] = field(default_factory=list)  # callees of a deduced address, open by tools/decomp_callees.py


def _pairs(fns: Functions, version: str, code: int | RelPlace) -> tuple[int | RelPlace, str] | None:
    """(reference-version address, how) of the function starting at `code` in `version`, by the transposition; for a
    function of a REL module, by the names of the <ID>-rel.tsv maps."""
    k = fns.known(version)
    if isinstance(code, RelPlace):
        if (code.module, code.offset) not in k.sizes:
            return None
        offset = fns.rel_counterpart(code.module, code.offset, version, fns.ref)
        return None if offset is None else (RelPlace(code.module, offset), "rel map")
    if version == fns.ref:
        return (code, "reference") if ("dol", code) in k.sizes else None
    for ref_addr, t in k.trans.items():
        if t.target == code:
            want, how = dc.paired_address(ref_addr, k.trans, k.gaps_by_ref)
            if want == code and not dc.is_gated(how):
                return ref_addr, how
    for ref_addr, g in k.gaps_by_ref.items():
        if g.target == code and g.level in dc.ESTABLISHED_LEVELS:
            return ref_addr, f"gap-{g.level}"
    return None


def _check_contents(row: Row, version: str, lays: dict[str, Layout], rows: list[Row], fns: Functions,
                    addr: dict[str, int]) -> str | None:
    """Rule 3 for `version` against the reference version (None: identical or explained word by word)."""
    ref = fns.ref
    if version == ref or row.kind in CODE_KINDS:
        return None  # a callback or a function is checked by the transposition (code may differ by relocations)
    a, b = row.addresses[ref], row.addresses[version]
    if a is None:
        return _check_only_here(row, version, lays, rows, fns)
    if lays[version].sections[row.section][2] is None:
        return None
    return _compare(row.kind, row.section, a, b, row.size, version, lays, rows, fns)


def _check_only_here(row: Row, version: str, lays: dict[str, Layout], rows: list[Row], fns: Functions) -> str | None:
    """Rule 3 for a row that says that the reference version does not have the data ("-"): what is around it must be
    what the reference has, with nothing in its place."""
    ref = fns.ref
    if row.section not in lays[ref].sections:
        return f"no section {row.section} in {ref} to compare the neighbours with"
    here = [r for r in rows if r.section == row.section and r.addresses.get(version) is not None]
    both = [(r.addresses[ref], r.addresses[version], r.id or r.name) for r in here if r.addresses.get(ref) is not None]
    (ref_lo, ref_hi, blob), (lo, hi, _) = lays[ref].sections[row.section], lays[version].sections[row.section]
    b = row.addresses[version]
    a0, b0, before = max((x for x in both if x[1] <= b), key=lambda x: x[1], default=(ref_lo, lo, "the section's start"))
    a1, b1, after = min((x for x in both if x[1] > b), key=lambda x: x[1], default=(ref_hi, hi, "the section's end"))
    only = sorted((r.addresses[version], r.size) for r in here
                  if r.addresses.get(ref) is None and b0 <= r.addresses[version] < b1)
    if (b1 - b0) - (a1 - a0) != sum(size for _, size in only):
        return (f"no {ref} address, but its neighbours do not show data that only {version} has: from {before} to {after}, "
                f"0x{b1 - b0:X} bytes in {version}, 0x{a1 - a0:X} in {ref}, and 0x{sum(z for _, z in only):X} in the rows "
                f"without a {ref} address")
    if blob is None:
        return None
    for start, size in [*only, (b1, 0)]:  # the bytes before each of these rows, then those after the last one
        if start < b0:
            return f"overlaps another row without a {ref} address"
        why = _compare("data", row.section, a0, b0, start - b0, version, lays, rows, fns)
        if why:
            return f"no {ref} address, and its neighbours differ: from {b0:08X} ({ref} {a0:08X}), {why}"
        a0, b0 = a0 + start - b0, start + size
    return None


def _compare(kind: str, section: str, a: int, b: int, size: int, version: str, lays: dict[str, Layout],
             rows: list[Row], fns: Functions) -> str | None:
    """Rule 3: `size` bytes at `a` in the reference version and at `b` in `version`, by kind."""
    ref = fns.ref
    x, y = lays[ref].read(a, size), lays[version].read(b, size)
    if x is None or y is None:
        return "contents not readable"
    if kind == "const":
        if x != y:
            diff = next(i for i in range(size) if x[i] != y[i])
            return f"contents differ from {ref} at +0x{diff:X} (kind const: same bytes required)"
        return None
    if size % 4 or a % 4 or b % 4:
        if x != y:
            return f"contents differ from {ref} (unaligned row: compared byte by byte)"
        return None
    for off in range(0, size, 4):
        wa, wb = struct.unpack_from(">I", x, off)[0], struct.unpack_from(">I", y, off)[0]
        sa, sb = lays[ref].section_of(wa), lays[version].section_of(wb)
        if ":" not in section:  # the DOL's data holds no pointer into a module
            sa, sb = (None if s and ":" in s else s for s in (sa, sb))
        if wa == wb and not (sb and ":" in sb):  # the same number in a module may be two different places
            continue
        if sa is None or sb is None:
            return f"word +0x{off:X} differs from {ref} ({wa:08X} / {wb:08X}) and is not a pointer in both versions"
        # A pointer to another row of the table: the same row in both versions.
        same_row = [r for r in rows if r.addresses.get(ref) == wa and r.addresses.get(version) == wb]
        if same_row:
            continue
        if sa != sb:
            return f"word +0x{off:X}: pointers into different sections ({sa} / {sb})"
        if lays[ref].sections[sa][0] in [lo for lo, _ in lays[ref].text]:
            paired = _pairs(fns, version, lays[version].place(wb))
            if paired is None or paired[0] != lays[ref].place(wa):
                return (f"word +0x{off:X}: code pointer {wb:08X} does not pair with {ref} {wa:08X} through the "
                        f"transposition")
            continue
        if kind == "vtable" and off > 0:
            pass  # a data pointer in a vtable slot other than the type descriptor: masked like any data pointer
    return None


def check_version(game_cfg: dict, version: str, dol_path: Path, ref_dol_path: Path | None = None,
                  rows: list[Row] | None = None, fns: Functions | None = None,
                  compare_reference: bool = True) -> Result:
    """Rules 1 to 5 of the header for `version`. `ref_dol_path`: the reference version's DOL (contents and
    instruction positions are compared with it); None when `version` is the reference. `compare_reference` False
    (build without the reference disc, check_build): the comparisons with the reference (rule 3 and the instruction
    positions of rule 4) are skipped, the other rules still apply."""
    rows = read_table(game_cfg) if rows is None else rows
    fns = fns or Functions(game_cfg)
    ref = fns.ref
    modules = {m for r in rows for m in (r.module, *(fns.module_of(u) for u in r.used_by)) if m is not None}
    lays = {version: layout(game_cfg, dol_path, modules)}
    compare = version != ref and compare_reference
    if compare:
        if ref_dol_path is None:
            raise SystemExit(f"check_version({version}): the {ref} DOL is needed to compare with the reference")
        lays[ref] = layout(game_cfg, ref_dol_path, modules)
    lay = lays[version]
    table, rows = rows, [guest_row(r, lays) for r in rows]  # as written, and with guest addresses for the checks
    errors: list[str] = []
    notes: list[str] = []
    addresses: dict[str, int] = {}
    absent: set[str] = set()
    placed: list[tuple[int, int, Row]] = []
    referenced: dict[str | None, set[int]] = {}  # rule 5, by module, computed for the first row that needs it
    by_proof: list[str] = []
    examiner = None

    def proven(there: int | RelPlace | None, here: int | RelPlace) -> bool:
        """Is the call to this deduced address open (tools/decomp_callees.py)?"""
        nonlocal examiner
        import decomp_callees as callees  # noqa: E402  (not at the top: it imports this module)
        if version == ref or not isinstance(there, int) or not isinstance(here, int):
            return False
        proofs = callees.read_proofs(game_cfg)
        if (version, there) not in proofs:
            return False
        if not compare:
            return callees.opened_without_reference(game_cfg, proofs, version, lay, fns.known(version), there, here)
        examiner = examiner or callees.Examiner(game_cfg, version, lays, fns, table)
        return examiner.opened(proofs, there, here)

    for source, row in zip(table, rows):
        where = f"{row.id or row.name} (line {row.line})"
        cell, a = source.addresses.get(version), row.addresses.get(version)
        if cell is None:
            if row.id:
                absent.add(row.id)
            continue
        if a is None:
            errors.append(f"{where} {version} {shown(cell)}: section {source.section!r} unknown in {source.module} "
                          f"(sections: {', '.join(n.split(':')[1] for n in lay.part(source.module).sections)})")
            continue
        reasons: list[str] = []
        if row.section not in lay.sections:
            reasons.append(f"section {row.section!r} unknown (sections: {', '.join(lay.sections)})")
        else:
            lo, hi, blob = lay.sections[row.section]
            if not (lo <= a and a + row.size <= hi):
                reasons.append(f"{a:08X}+0x{row.size:X} is not inside {row.section} ({lo:08X}-{hi:08X}; the "
                               f"address is in {lay.section_of(a) or 'no section'})")
            is_text = lo in [t for t, _ in lay.text]
            if row.kind in CODE_KINDS and not is_text:
                reasons.append(f"kind {row.kind} in {row.section}, not a code section")
            if row.kind not in CODE_KINDS and is_text:
                reasons.append(f"kind {row.kind} in the code section {row.section}")
            if row.kind in ("const", "vtable") and blob is None:
                reasons.append(f"kind {row.kind} in the BSS section {row.section}")
        if not reasons and row.kind in CODE_KINDS:
            paired = _pairs(fns, version, cell)
            if paired is None and row.kind == "function" and proven(source.addresses.get(ref), cell):
                by_proof.append(row.id or row.name)
            elif paired is None:
                reasons.append(f"{shown(cell)} is not an established function start of {version}")
            elif version != ref and paired[0] != source.addresses.get(ref):
                reasons.append(f"{shown(cell)} is the {version} address of {ref} {shown(paired[0])}, not of "
                               f"{shown(source.addresses.get(ref) or 0)}")
        if not reasons and (compare or version == ref):
            why = _check_contents(row, version, lays, rows, fns, addresses)
            if why:
                reasons.append(why)
        if not reasons:
            for user in row.used_by:
                here = fns.range(user, version, lay)
                if isinstance(here, str):
                    reasons.append(f"used_by {user}: {here}")
                    continue
                scan = branch_references if row.kind == "function" else references
                refs = [r for r in scan(lay, *here) if a <= r.address < a + row.size]
                if not refs:
                    reasons.append(f"used_by {user}: its {version} code ({here[0]:08X}+0x{here[1]:X}) references no "
                                   f"address of {a:08X}+0x{row.size:X}")
                    continue
                if compare:
                    there = fns.range(user, ref, lays[ref])
                    ra = row.addresses.get(ref)
                    if isinstance(there, str) or ra is None:
                        reasons.append(f"used_by {user}: no {ref} counterpart to compare instruction positions")
                        continue
                    ref_refs = [r for r in scan(lays[ref], *there) if ra <= r.address < ra + row.size]
                    mine = [(r.offset, r.address - a) for r in refs]
                    theirs = [(r.offset, r.address - ra) for r in ref_refs]
                    f = fns.table.get(user)
                    resized = f is not None and f.size_in(version) != f.size_in(ref)
                    if mine != theirs and not (resized and aligned_references(
                            _words(lay.text, *here), _words(lays[ref].text, *there), here[0], there[0], mine, theirs)):
                        reasons.append(f"used_by {user}: the references differ from {ref} (instruction offset, "
                                       f"offset in the global: {version} {mine}, {ref} {theirs})")
                        continue
                    notes.append(f"{where}: {user} {version} {', '.join(r.text for r in refs)} = {ref} "
                                 f"{', '.join(r.text for r in ref_refs)} "
                                 f"({'same instruction offsets' if mine == theirs else 'aligned instructions'})")
        if not reasons:
            module = source.module
            if module not in referenced:
                first = 0 if module is None else lay.sections[f"{module}:.text"][0]
                starts = {first + x for m, x in fns.known(version).sizes if m == (module or "dol")}
                referenced[module] = referenced_addresses(lay.part(module), starts)
            if a not in referenced[module]:
                reasons.append(f"{'' if row.used_by else 'no used_by, and '}nothing in the original {version} "
                               f"references {a:08X} (no instruction forms it or branches to it, no data word holds it)")
        if reasons:
            at = f"{a:08X}" if source.module is None else f"{cell} ({a:08X})"
            errors.append(f"{where} {version} {at}: " + "; ".join(reasons))
            continue
        placed.append((a, a + row.size, row))
        if row.id:
            addresses[row.id] = a
    placed.sort(key=lambda p: p[0])
    for (a0, a1, r0), (b0, _, r1) in zip(placed, placed[1:]):
        if b0 < a1:
            errors.append(f"{r0.id or r0.name} and {r1.id or r1.name} overlap in {version} ({a0:08X}-{a1:08X}, "
                          f"{b0:08X})")
    return Result(version, addresses, absent, errors, notes, by_proof)


def check_build(game_cfg: dict, version: str, disc_root: Path, enabled: list, sources: list[Path]) -> Result:
    """Checks of one version for tools/build.py: rules 1-5, plus every used_by function enabled in this build
    (rows of the functions table, `enabled`) and every identifier named by a built source (`global_id::<id>` in
    `sources`) must have an address in this version. Refuses the build (SystemExit) otherwise."""
    rows = read_table(game_cfg)
    fns = Functions(game_cfg)
    dol = disc_root / game_cfg["code"]["dol"]
    ref_dol = None
    compare = True
    if version != fns.ref:
        ref_root = _disc_root(game_cfg, fns.ref, required=False)
        ref_dol = ref_root / game_cfg["code"]["dol"] if ref_root else None
        if ref_dol is None or not ref_dol.exists():
            # Fallback (a contributor with only this version's disc): the version is checked on its own; the
            # comparison with the reference (contents, instruction positions) is left to a build that has both discs.
            compare = False
            print(f"== WARNING: {fns.ref} disc not extracted: the globals of {version} are checked without the "
                  f"comparison with {fns.ref} (contents and instruction positions); a build with both discs makes "
                  f"it (tools/extract.py {game_cfg['_dir'].name} --version {fns.ref})")
    res = check_version(game_cfg, version, dol, ref_dol, rows, fns, compare_reference=compare)
    res.errors += use_errors(game_cfg, version, rows, {f.name for f in enabled}, sources, res.absent)
    if res.errors:
        raise SystemExit(f"Globals table refused for {version}:\n  " + "\n  ".join(res.errors))
    return res


def use_errors(game_cfg: dict, version: str, rows: list, names: set[str], sources: list[Path],
               absent: set[str]) -> list[str]:
    """What `version` misses among the rows used by the enabled functions `names` and the identifiers that `sources`
    name, for a build and for `check`. A name under an #if of another macro than VERSION counts: the preprocessor is not
    run."""
    errors = []
    for row in rows:
        if row.addresses.get(version) is None:
            users = sorted(set(row.used_by) & names)
            if users:
                errors.append(f"{row.id or row.name} has no {version} address, but {', '.join(users)} (enabled) "
                              f"uses it")
    import build  # noqa: E402  (not at the top: build.py imports this module)
    needed = source_identifiers(sources, build.decomp_version_number(game_cfg["_dir"].name, version))
    for ident, files in sorted(needed.items()):
        if ident in absent:
            errors.append(f"global_id::{ident} (in {', '.join(files)}) has no {version} address")
    for ident, files in sorted(source_identifiers(sources).items()):  # in every version: a name must be a row
        if ident not in {r.id for r in rows}:
            errors.append(f"global_id::{ident} (in {', '.join(files)}) is not a row of the globals table")
    return errors


SOURCE_ID = re.compile(r"\bglobal_id::([A-Za-z_][A-Za-z0-9_]*)")


VERSION_IF = re.compile(r"\s*#\s*if\s+VERSION\s*==\s*(\d+)\s*")
DIRECTIVE = re.compile(r"\s*#\s*(\w+)")
VERSION_CHANGED = re.compile(r"^\s*#\s*(?:define|undef)\s+VERSION\b", re.M)


def lines_left_out(text: str, version_number: str) -> set[int]:
    """Numbers (from 0) of the lines of `text` that `#if VERSION == N`, its #else and its #endif leave out of the version
    whose VERSION macro is `version_number`. Only this exact form counts: the lines under any other condition (#elif
    included) are kept, and so is the whole file when its directives are not understood (not balanced, continued on the
    next line, VERSION changed): the safe side, a name then needs its address."""
    from decomp_progress import strip_comments  # noqa: E402  (a directive in a comment is not one)
    code = strip_comments(text)
    if not version_number or VERSION_CHANGED.search(code):
        return set()
    out: set[int] = set()
    open_ifs: list[bool | None] = []  # for each #if: does it leave out the lines read now? None: not understood
    lines = code.split("\n")
    for n, line in enumerate(lines):
        m = DIRECTIVE.match(line)
        if m and n and text.split("\n")[n - 1].rstrip().endswith("\\"):
            return set()
        word = m.group(1) if m else ""
        if word in ("if", "ifdef", "ifndef"):
            v = VERSION_IF.fullmatch(line)
            open_ifs.append(int(v.group(1)) != int(version_number) if v else None)
        elif word in ("else", "elif", "elifdef", "elifndef", "endif"):
            if not open_ifs:
                return set()
            state = open_ifs.pop()
            if word == "else":
                open_ifs.append(None if state is None else not state)
            elif word != "endif":
                open_ifs.append(None)
        elif any(open_ifs):
            out.add(n)
    return set() if open_ifs else out


def source_identifiers(sources: list[Path], version_number: str = "") -> dict[str, list[str]]:
    """{identifier: [file names]} of the `global_id::<id>` written in `sources`; with `version_number` (the VERSION macro
    of a version), without the lines `#if VERSION == N` leaves out of that version (lines_left_out)."""
    out: dict[str, list[str]] = {}
    for src in sources:
        text = src.read_text(encoding="utf-8")
        skipped = lines_left_out(text, version_number)
        for n, line in enumerate(text.split("\n")):
            for ident in SOURCE_ID.findall(line) if n not in skipped else ():
                names = out.setdefault(ident, [])
                if src.name not in names:
                    names.append(src.name)
    return out


def _disc_root(game_cfg: dict, version: str, required: bool = True) -> Path | None:
    """Folder of the extracted disc of `version` (its manifest). Missing: SystemExit, or None if not `required`."""
    import json
    manifest = tc.GENERATED / game_cfg["_dir"].name / version / "manifest.json"
    if not manifest.exists():
        if not required:
            return None
        raise SystemExit(f"{manifest} missing: extract the {version} disc first (tools/extract.py); the globals of "
                         f"every version are compared with the reference version")
    return Path(json.loads(manifest.read_text(encoding="utf-8"))["disc_root"])


# ---------------------------------------------------------------------------------------------------------------
# Generation (build folder only)
# ---------------------------------------------------------------------------------------------------------------

def header_source(rows: list[Row]) -> str:
    """decomp_globals.h: the identifiers only (no address), the same for every version."""
    lines = ["// Identifiers of the game globals (tools/decomp_globals.py, from the globals table): generated by",
             "// tools/build.py into the build folder. Names only; the addresses of the version being built are in",
             "// decomp_registry.cpp (gc::set_global_table).",
             "#pragma once", "#include <cstdint>", "",
             "enum class global_id : std::uint32_t {"]
    for i, row in enumerate(identifiers(rows)):
        lines.append(f"    {row.id} = {i}, // {row.name}, {row.section}, 0x{row.size:X} bytes")
    lines += ["};", ""]
    return "\n".join(lines)


def table_source(version: str, rows: list[Row], res: Result) -> list[str]:
    """Lines of decomp_registry.cpp: the address array of `version`, indexed by identifier (0 = absent)."""
    ids = identifiers(rows)
    values = [f"0x{res.addresses[r.id]:08X}u" if r.id in res.addresses else "0u" for r in ids]
    out = [f"// Addresses of the game globals in {version} (tools/decomp_globals.py), indexed by global_id."]
    out.append("const std::uint32_t k_globals[] = {" + ", ".join(values + ["0u"]) + "}; // final 0: never empty")
    out.append(f"constexpr std::size_t k_global_count = {len(ids)};")
    return out


# ---------------------------------------------------------------------------------------------------------------
# propose
# ---------------------------------------------------------------------------------------------------------------

def propose(game_cfg: dict, function: str) -> list[str]:
    """Candidate rows for the globals that `function`'s original code references, paired between the reference
    version and the others by instruction position."""
    fns = Functions(game_cfg)
    if fns.module_of(function) is not None:
        raise SystemExit(f"propose {function}: a function of a REL module (see mwcc_match.py globals-rows)")
    rows = [r for r in read_table(game_cfg) if r.module is None]  # a DOL function refers to no module
    columns = version_columns(game_cfg)
    versions = [fns.ref] + [v for v in columns if v != fns.ref]
    lays = {v: layout(game_cfg, _disc_root(game_cfg, v) / game_cfg["code"]["dol"]) for v in versions}
    ranges = {v: fns.range(function, v) for v in versions}
    for v, r in ranges.items():
        if isinstance(r, str):
            raise SystemExit(f"propose {function}: {r}")
    refs = {v: references(lays[v], *ranges[v]) for v in versions}
    out = [f"# {function}: " + ", ".join(f"{v} {ranges[v][0]:08X}+0x{ranges[v][1]:X}" for v in versions)]
    by_offset = {v: {r.offset: r for r in refs[v]} for v in versions}
    ref_words = _words(lays[fns.ref].text, *ranges[fns.ref])
    # One candidate per object: the absolute references made from the same lis (fields of one object reached through
    # one base register), or each small-data address.
    groups: dict[tuple, list[Ref]] = {}
    for r in refs[fns.ref]:
        groups.setdefault(("abs", r.group) if r.how == "abs" else (r.how, r.address), []).append(r)
    placed: set[int] = set()
    for members in groups.values():
        start = min(r.address for r in members)
        end = max(r.address + max(r.width, 1) for r in members)
        cells, texts, notes = [], [], []
        for v in versions:
            paired = [by_offset[v].get(r.offset) for r in members]
            if any(x is None or x.how != members[0].how for x in paired):
                cells.append("-")
                notes.append(f"no {v} counterpart at the same instruction offsets")
                continue
            vstart = min(x.address for x in paired)
            if [x.address - vstart for x in paired] != [r.address - start for r in members]:
                cells.append("-")
                notes.append(f"{v}: the offsets inside the object differ")
                continue
            # Same instructions with the displacement masked: the pairing is positional.
            same = all(((_words(lays[v].text, ranges[v][0] + r.offset, 4) or [0])[0] ^ ref_words[r.offset // 4])
                       & 0xFFFF0000 == 0 for r in members)
            if not same:
                notes.append(f"{v}: the instructions differ beyond the displacement")
            cells.append(f"{vstart:08X}")
            texts.append(f"{', '.join(x.text for x in paired)} ({v})")
        evidence = (f"{function} +" + ", +".join(f"0x{r.offset:X}" for r in members) + ": " + " / ".join(texts)
                    + "; positional pairing, same instructions with the displacement masked [hypothesis]"
                    + "".join(f"; {n}" for n in notes))
        if lays[fns.ref].section_of(start) is None:
            out.append(f"# not an address of the DOL (a constant built by lis, written as a literal): {evidence}")
            continue
        existing = [x for x in rows if x.addresses.get(fns.ref) is not None
                    and x.addresses[fns.ref] < end and start < x.addresses[fns.ref] + x.size]
        if existing:
            out.append(f"# already in the table: {existing[0].id or existing[0].name} (line {existing[0].line}); "
                       f"{evidence}")
            continue
        if start in placed:
            out.append(f"# same address as above: {evidence}")
            continue
        placed.add(start)
        sec = lays[fns.ref].section_of(start) or "?"
        kind = "callback" if sec in (".text", ".init") else ("const" if sec in (".rodata", ".sdata2") else "data")
        size = end - start if any(r.width for r in members) else 0
        out.append("	".join(["todo_name", "?", *cells, f"{size:X}" if size else "?", sec, kind, function,
                              "hypothesis", evidence]))
    return out


def main() -> int:
    parser = argparse.ArgumentParser(description="Checks the globals table and proposes rows for a function.")
    parser.add_argument("game")
    parser.add_argument("action", choices=["check", "propose"])
    parser.add_argument("functions", nargs="*", help="propose: names of the functions table or reference addresses")
    parser.add_argument("--version", action="append", help="check: version ID (repeatable; default: all)")
    parser.add_argument("-v", "--verbose", action="store_true", help="check: print the instruction comparisons")
    args = parser.parse_args()
    game_cfg = tc.load_game(args.game)
    if args.action == "propose":
        if not args.functions:
            parser.error("propose: give at least one function")
        for f in args.functions:
            print("\n".join(propose(game_cfg, f)))
        return 0
    rows = read_table(game_cfg)
    fns = Functions(game_cfg)
    versions = args.version or [v["game_id"] for v in game_cfg["versions"]]
    import build  # noqa: E402  (not at the top: build.py imports this module)
    sources = build.decomp_built_sources(args.game, game_cfg)
    enabled = {name for name, f in fns.table.items() if f.enabled}
    failed = False
    ref_dol = _disc_root(game_cfg, fns.ref) / game_cfg["code"]["dol"]
    print(f"{len(rows)} rows, {len(identifiers(rows))} with an identifier")
    for v in versions:
        res = check_version(game_cfg, v, _disc_root(game_cfg, v) / game_cfg["code"]["dol"],
                            None if v == fns.ref else ref_dol, rows, fns)
        res.errors += use_errors(game_cfg, v, rows, enabled, sources, res.absent)
        print(f"{v}: {len(res.addresses)} identifiers placed, {len(res.absent)} absent, {len(res.errors)} refused")
        if v != fns.ref:
            print(f"  {len(res.by_proof)} calls to a deduced address open by a proof"
                  + (f" (still `sized`): {', '.join(res.by_proof)}" if res.by_proof else ""))
        for e in res.errors:
            print(f"  REFUSED {e}")
        if args.verbose:
            for n in res.notes:
                print(f"  {n}")
        failed |= bool(res.errors)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
