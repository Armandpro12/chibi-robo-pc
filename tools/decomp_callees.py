"""Opens a CALL to a recompiled function whose address in a version is only deduced (level `sized` of <ID>-gaps.tsv),
one pair of functions at a time, on a proof (generic; parameters in games/<game>/game.toml, [decomp]).

tools/decomp_globals.py refuses a row of kind `function` whose address is not an established function start. This tool
examines one pair (reference function, its `sized` address in the version) and says accepted or refused, with every
reason. An accepted pair can be recorded in the proof file; decomp_globals.py then accepts the row, after examining the
pair again. The proof opens the call and nothing else: the callee stays `sized` in every count, neither enabled nor
verified, and a wrong target seen by the oracle withdraws the pair (delete its line).

There are two routes; the proof file says which one a pair took, and the pair is examined again by that one.

Route `body`: the two codes are the same. A pair is accepted when all of this holds:
  level     the gap file gives this target address to this reference address, at level `sized`, and the pair is not in
            [decomp.callees_closed] (reference addresses, by version: pairs that a review keeps closed)
  callers   in every reference function of the DOL that calls the callee and whose own pair is `strong` or `graph`, the
            calls to it that align with an instruction of the target code go to exactly the target address, and no other
            aligned call goes there. At least one such caller; one contradiction refuses. A caller whose pair was found
            by the transposition with the same code can refuse too, but never counts as a proof. Alignment: difflib on
            the instructions without their immediates; a call that aligns with nothing is counted, not used
  body      both codes have the same number of instructions, and each one is the same, except
              - the target of a branch out of the function: it must be the known pair of the reference target. A target
                without a known pair, or whose pair is itself only deduced, is listed in the verdict and in the proof
              - the fields that hold an address (tools/decomp_proof.py compared_words): they must be a reference that
                tools/decomp_globals.py sees in both codes, into the same section, to the same row of the globals table
                when it has one, and, through r2, to the same value
              - the offset of a field of an object whose layout differs (below)
            Anything else refuses. Same instructions and registers also means the same arguments read, the same stack
            and the same return

Objects whose layout differs ([decomp] layout_shifts, relative to games/<game>/, in Git): columns LAYOUT_COLUMNS. A line
gives, for the object of a row of the globals table and a range of offsets of the reference version, the one difference
expected in the version, with its justification. An instruction whose offsets differ is explained only when its base
register is followed, in both codes, to an address inside that object, and the two offsets differ by exactly what the
table says; offset outside the table, base not followed or another difference: refused. An instruction whose base is
followed to the object is checked the same way when its offsets are EQUAL.
A register is followed as a constant (address_flow): lis, addi, addis, ori, mr and the update forms, over every path; a
call drops the volatile registers, memory and the stack are not followed. An argument has a value on entry when every
call of the function in every caller kept by the `callers` rule gives it, in both versions (the same rule gives a caller
its own arguments); a caller with the same code that gives another constant drops it.

Route `callers`: the two codes really differ, and the callers alone give the address. All of this is required, `level` above
included (a pair of [decomp.callees_closed] stays closed):
  sites     every function of the DOL that calls the reference address, or whose counterpart calls the target address, is
            compared with its counterpart when both make the same number of calls (direct ones, tail calls and calls
            through a pointer), call by call: a call to one address must face a call to the other one, both ways. One
            contradiction refuses. At least MIN_SITES sites, counted in callers whose own address is established, one of
            them in a `strong` or `graph` caller. A caller whose own address is only deduced can refuse, never counts
  others    a caller that makes another number of calls is listed and never counts, but its instructions are aligned with
            those of its counterpart as in the `callers` rule above: a call to one address that faces anything but a call
            to the other one refuses, and at least one must face it. A call that faces nothing is counted in the note. A
            caller without a counterpart refuses, since it cannot show that call. The code of each REL module, relocated,
            is read in the same way, whole; without the extracted disc the note says that the modules are not read
  interface both codes read the same argument registers and the same words of stack arguments, and their callers read the
            same results (tools/decomp_interface.py, which says what it cannot see); a register that code not followed
            may read refuses
  matched   (condition 4) at least one caller is written and `matched` in both versions in the table of byte matching
            (decomp/matching.tsv, tools/mwcc_match.py diff --record), its unit naming the callee with exactly these two
            addresses in matching.toml. The table is read as recorded: record it again after a change of source. Until such a caller
            exists the pair is refused with "condition 4 not met yet". There is no circle: mwcc_match.py takes the
            address from matching.toml, so a caller can be matched while its call is still closed here
A caller opened by this route becomes `verified` only if the oracle of the version really ran and compared each of these
calls, not in a synthetic case: tools/decomp_oracle.py report refuses the others (opened_sites, unproven_calls).

What an accepted pair does not say: that the callee behaves the same (its writable data and its callees are not
compared), that a data address without a row in the globals table is the right one (counted in the note), nor what the
callers that are not kept, or that call through a pointer, give as arguments. The route `body` does not read the calls from
REL modules. By the route `callers`, the differences between the two bodies are not examined at all.

Proof file ([decomp] callee_proofs, relative to games/<game>/, in Git): header COLUMNS, one line per pair and version:
addresses, route, number of call sites that prove the address, SHA-256 of each code, callers used, note. No byte and no instruction of the game. A digest that no longer
matches closes the call again.

Usage: py -3 tools/decomp_callees.py <game> examine [<reference address> ...] [--version ID]   (default: every sized
                                                            pair; exit code 0 when all the pairs given are accepted)
       py -3 tools/decomp_callees.py <game> record <reference address> ... [--version ID]      (adds the accepted pairs)
       py -3 tools/decomp_callees.py <game> check        (every line of the proof file; exit code 1 if one is not valid)
"""

from __future__ import annotations

import argparse
import difflib
import hashlib
import struct
import sys
from collections import Counter, defaultdict
from dataclasses import dataclass, field
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import decomp_common as dc  # noqa: E402
import decomp_globals as dg  # noqa: E402
import decomp_interface as di  # noqa: E402
import decomp_proof as dp  # noqa: E402
import toolchain as tc  # noqa: E402

LEVEL = "sized"
BODY, CALLERS = ROUTES = ("body", "callers")
MIN_SITES = 2
COLUMNS = ["name", "version", "ref_addr", "target_addr", "route", "sites", "ref_sha256", "target_sha256", "callers",
           "note"]
LAYOUT_COLUMNS = ["global", "version", "ref_start", "ref_end", "shift", "reason"]
FILE_HEADER = """\
# Calls to recompiled functions opened by a proof (tools/decomp_callees.py, which says what is proven and writes this
# file): the address in the version is deduced (`sized` in <ID>-gaps.tsv). Only the call is open: the function counts as
# `sized`, neither enabled nor verified. Names, addresses and digests only, no game data.
"""
IMMEDIATE_OPS = frozenset({14, 15, 24, 25, *range(32, 56)})
ARGUMENTS = range(3, 11)
MASK = 0xFFFFFFFF


@dataclass
class Verdict:
    ref: int
    target: int
    route: str = BODY
    sites: int = 0                                    # calls that prove the address
    reasons: list[str] = field(default_factory=list)  # empty: accepted
    callers: list[int] = field(default_factory=list)  # strong or graph callers whose aligned calls all agree
    listed: list[str] = field(default_factory=list)   # branch targets without an established pair
    shifted: int = 0                                  # offsets that differ, explained by the layout table
    notes: list[str] = field(default_factory=list)
    digests: tuple[str, str] = ("", "")

    @property
    def accepted(self) -> bool:
        return not self.reasons

    @property
    def note(self) -> str:
        return "; ".join(self.notes + ([f"listed: {', '.join(self.listed)}"] if self.listed else []))


def _tsv(path: Path, columns: list[str], key: str) -> list[tuple[str, dict[str, str]]]:
    """[(place, cells)] of a table of game.toml `key`: this exact header, comments left out."""
    if not path.is_file():
        raise SystemExit(f"game.toml [decomp] {key}: {path} not found")
    lines = [(f"{path.name}:{n}", raw.split("\t")) for n, raw in
             enumerate(path.read_text(encoding="utf-8").splitlines(), 1) if raw.strip() and not raw.startswith("#")]
    if not lines or lines[0][1] != columns:
        raise SystemExit(f"{path}: columns {columns} expected")
    for where, cells in lines[1:]:
        if len(cells) != len(columns):
            raise SystemExit(f"{where}: {len(cells)} cells, {len(columns)} columns")
    return [(where, dict(zip(columns, cells))) for where, cells in lines[1:]]


def proofs_path(game_cfg: dict) -> Path | None:
    rel = game_cfg.get("decomp", {}).get("callee_proofs")
    return game_cfg["_dir"] / rel if rel else None


def read_proofs(game_cfg: dict) -> dict[tuple[str, int], dict[str, str]]:
    """{(version, reference address): line} of the proof file ({} without the key)."""
    path = proofs_path(game_cfg)
    out: dict[tuple[str, int], dict[str, str]] = {}
    for where, row in _tsv(path, COLUMNS, "callee_proofs") if path else []:
        try:
            key = (row["version"], int(row["ref_addr"], 16))
            int(row["target_addr"], 16)
        except ValueError:
            raise SystemExit(f"{where}: unreadable address")
        if row["route"] not in ROUTES:
            raise SystemExit(f"{where}: route {row['route']!r} unknown ({', '.join(ROUTES)})")
        if key in out:
            raise SystemExit(f"{where}: {row['version']} {row['ref_addr']} listed twice")
        out[key] = row
    return out


def read_shifts(game_cfg: dict, version: str) -> dict[str, list[tuple[int, int, int]]]:
    """{global: [(first offset, end, difference)]} of the layout table for `version`."""
    rel = game_cfg.get("decomp", {}).get("layout_shifts")
    out: dict[str, list[tuple[int, int, int]]] = defaultdict(list)
    for where, row in _tsv(game_cfg["_dir"] / rel, LAYOUT_COLUMNS, "layout_shifts") if rel else []:
        if row["version"] != version:
            continue
        try:
            start, end, shift = int(row["ref_start"], 16), int(row["ref_end"], 16), int(row["shift"])
        except ValueError:
            raise SystemExit(f"{where}: unreadable number")
        if start >= end or not row["reason"].strip():
            raise SystemExit(f"{where}: empty range or no reason")
        if any(start < e and s < end for s, e, _ in out[row["global"]]):
            raise SystemExit(f"{where}: overlaps another range of {row['global']}")
        out[row["global"]].append((start, end, shift))
    return out


def closed_pairs(game_cfg: dict, version: str) -> set[int]:
    """Reference addresses of the pairs of [decomp.callees_closed]."""
    return {int(a, 16) for a in game_cfg.get("decomp", {}).get("callees_closed", {}).get(version, [])}


def read_matched(game_cfg: dict, ref: str, version: str) -> dict[tuple[int, int], set[tuple[int, int]]]:
    """{addresses of a function byte-matched in both versions: address pairs that its unit names} (DOL units), addresses
    being (reference version, version): decomp/matching.tsv and matching.toml."""
    import mwcc_match as mm  # noqa: E402
    if not (game_cfg["_dir"] / "matching.toml").is_file():
        return {}
    cfg = mm.load(game_cfg["_dir"].name, str(game_cfg["_dir"] / "matching.toml"))
    status: dict[tuple[str, str, str], set[str]] = defaultdict(set)
    path = game_cfg["_dir"] / "decomp" / "matching.tsv"
    for line in path.read_text(encoding="utf-8").splitlines() if path.is_file() else []:
        cells = line.split("\t")
        if not line.startswith("#") and len(cells) > 3:
            status[cells[1], cells[2], cells[0]].add(cells[3])
    out: dict[tuple[int, int], set[tuple[int, int]]] = defaultdict(set)
    for unit in mm.dol_units(cfg):
        places = [mm.locations(cfg, unit, v) for v in (ref, version)]
        ours, theirs = ({**p["externals"], **p["functions"]} for p in places)
        named = {(a, theirs[n]) for n, a in ours.items()}
        for symbol, a in places[0]["functions"].items():
            b = places[1]["functions"][symbol]
            if a and b and all(status.get((v, f"{x:08X}", symbol)) == {"matched"} for v, x in ((ref, a), (version, b))):
                out[a, b] |= named
    return out


def digest(words: list[int]) -> str:
    return hashlib.sha256(struct.pack(f">{len(words)}I", *words)).hexdigest()


def shape(word: int) -> int:
    """`word` without its immediate or branch displacement: what aligns two versions of a caller."""
    op = word >> 26
    return word & (0xFC000003 if op == 18 else 0xFFFF0003 if op == 16 else
                   0xFFFF0000 if op in IMMEDIATE_OPS else 0xFFFFFFFF)


def constants_after(word: int, known: dict[int, int]) -> dict[int, int]:
    """Registers whose value is known after `word`, from those known before it."""
    op, rd, ra, imm = word >> 26, (word >> 21) & 31, (word >> 16) & 31, word & 0xFFFF
    base = 0 if ra == 0 else known.get(ra)
    new: tuple[int, int | None] | None = None
    if op == 14:
        new = rd, None if base is None else base + dg._sext16(imm)
    elif op == 15:
        new = rd, None if base is None else base + (imm << 16)
    elif op == 24:
        new = ra, None if rd not in known else known[rd] | imm
    elif op == 31 and (word >> 1) & 0x3FF == 444 and rd == (word >> 11) & 31:  # mr
        new = ra, known.get(rd)
    elif op in dg.UPDATE_FORMS and ra in known:
        new = ra, known[ra] + dg._sext16(imm)
    out = {r: v for r, v in known.items() if r not in dg.gpr_written(word)}
    if word & 1 and (op in (16, 18) or (op == 19 and (word >> 1) & 0x3FF in (16, 528))):
        out = {r: v for r, v in out.items() if r not in dg.CALL_CLOBBERED}
    if new is not None:
        out.pop(new[0], None)
        if new[1] is not None:
            out[new[0]] = new[1] & MASK
    return out


def address_flow(words: list[int], start: int, entry: dict[int, int]) -> list[dict[int, int]]:
    """Before each word, the registers whose value is known on every path. Nothing is known in a function that jumps
    through a table (its edges are not proven here), nor in code that no path reaches."""
    n = len(words)
    if any(w >> 26 == 19 and (w >> 1) & 0x3FF == 528 and not w & 1 for w in words):
        return [{}] * n
    before: list[dict[int, int] | None] = [None] * n
    before[0] = dict(entry)
    todo = [0]
    while todo:
        i = todo.pop()
        out = constants_after(words[i], before[i])
        for j in dp.successors(words[i], i, n, start, 4 * n):
            old = before[j]
            merged = out if old is None else {r: v for r, v in old.items() if out.get(r) == v}
            if merged != old:
                before[j] = merged
                todo.append(j)
    return [b or {} for b in before]


def calls_in_order(words: list[int], start: int) -> list[int | None]:
    """Target of each call of a function, None through a pointer: bl, blrl, bctrl, and the branches out of the function."""
    out: list[int | None] = []
    for i, w in enumerate(words):
        op = w >> 26
        if op in (16, 18):
            target = dg._branch_target(w, start + 4 * i)
            if w & 1 or not start <= target < start + 4 * len(words):
                out.append(target)
        elif op == 19 and (w >> 1) & 0x3FF in (16, 528) and w & 1:
            out.append(None)
    return out


class Examiner:
    """Pairs of functions between the reference version and `version`."""

    def __init__(self, game_cfg: dict, version: str, lays: dict[str, dg.Layout], fns: dg.Functions,
                 rows: list[dg.Row]):
        self.game_cfg, self.version, self.ref, self.lays, self.fns = game_cfg, version, fns.ref, lays, fns
        self.known = fns.known(version)
        self.closed = closed_pairs(game_cfg, version)
        rows = [r for r in rows if isinstance(r.addresses.get(self.ref), int)
                and isinstance(r.addresses.get(version), int)]
        self.by_ref = {r.addresses[self.ref]: r for r in rows}
        self.by_target = {r.addresses[version]: r for r in rows}
        self.objects = []  # (reference address, target address, size, ranges) of the objects of the layout table
        for name, ranges in read_shifts(game_cfg, version).items():
            row = next((r for r in rows if r.id == name), None)
            if row is None:
                raise SystemExit(f"layout_shifts: {name} is not a row of the globals table with both addresses")
            self.objects.append((row.addresses[self.ref], row.addresses[version], row.size, ranges))
        self._callers: dict[int, set[int]] | None = None
        self._kept: dict[tuple[int, int], Verdict] = {}
        self._arguments: dict[tuple[int, int], tuple[dict[int, int], dict[int, int]]] = {}
        self._calls: dict[int, tuple[list, list | None, bool, bool]] | None = None
        self._programs: dict[str, di.Program] = {}
        self._modules: dict[str, dg.Layout] | None = None
        self._matched: dict[tuple[int, int], set[tuple[int, int]]] | None = None

    def words(self, version: str, address: int, size: int) -> list[int] | None:
        return dg._words(self.lays[version].text, address, size)

    def branches(self, version: str, address: int, size: int) -> dict[int, int]:
        return {r.offset: r.address for r in dg.branch_references(self.lays[version], address, size)}

    # callers

    def callers_of(self, callee: int) -> list[int]:
        """Reference functions of the DOL that branch to `callee` from outside it."""
        if self._callers is None:
            self._callers = defaultdict(set)
            for t in self.known.trans.values():
                if t.ref_size and self.words(self.ref, t.ref, t.ref_size) is not None:
                    for target in self.branches(self.ref, t.ref, t.ref_size).values():
                        self._callers[target].add(t.ref)
        return sorted(self._callers[callee] - {callee})

    def caller_range(self, caller: int) -> tuple[int, int, bool] | None:
        """(target address, size, strong or graph) of a caller with an established pair, None for the others."""
        gap = self.known.gaps_by_ref.get(caller)
        if gap is not None:
            return (gap.target, gap.size, True) if gap.level in dc.ESTABLISHED_LEVELS and gap.size else None
        t = self.known.trans.get(caller)
        return (t.target, t.ref_size, False) if t is not None and t.target and t.identical else None

    def check_callers(self, ref: int, target: int) -> Verdict:
        """The `callers` rule alone, for any pair of functions."""
        if (ref, target) in self._kept:
            return self._kept[ref, target]
        v = self._kept[ref, target] = Verdict(ref, target)
        skipped = unaligned = 0
        for caller in self.callers_of(ref):
            place = self.caller_range(caller)
            ref_size = self.known.trans[caller].ref_size
            theirs = self.words(self.version, *place[:2]) if place else None
            if theirs is None:
                skipped += 1
                continue
            ours = self.words(self.ref, caller, ref_size)
            out, back = self.branches(self.ref, caller, ref_size), self.branches(self.version, *place[:2])
            matcher = difflib.SequenceMatcher(None, [shape(w) for w in ours], [shape(w) for w in theirs], autojunk=False)
            aligned = {4 * (a + i): 4 * (b + i) for a, b, n in matcher.get_matching_blocks() for i in range(n)}
            calls = [o for o, t in out.items() if t == ref]
            wrong = [(o, back[aligned[o]]) for o in calls if o in aligned and back[aligned[o]] != target]
            wrong += [(o, target) for o, p in aligned.items() if o in out and out[o] != ref and back[p] == target]
            if wrong:
                v.reasons.append(f"caller {caller:08X}+0x{wrong[0][0]:X} contradicts the address: its {self.version} "
                                 f"counterpart calls {wrong[0][1]:08X}")
                continue
            agreeing = sum(o in aligned for o in calls)
            unaligned += len(calls) - agreeing
            if place[2] and agreeing:
                v.callers.append(caller)
                v.sites += agreeing
        if not v.callers:
            v.reasons.append("no strong or graph caller proves the address")
        v.notes.append(f"{len(v.callers)} callers agree, {unaligned} calls not aligned, {skipped} callers not established")
        return v

    # values of the arguments

    def given(self, caller: int, callee: tuple[int, int], follow: bool) -> tuple[list[dict], list[dict]]:
        """Registers known at each call of `callee` (both addresses) in `caller`: the reference version's calls, the
        target's. `follow`: use the caller's own arguments."""
        address, size, _ = self.caller_range(caller)
        entries = self.arguments(caller, address) if follow else ({}, {})
        out = []
        for version, at, length, wanted, entry in (
                (self.ref, caller, self.known.trans[caller].ref_size, callee[0], entries[0]),
                (self.version, address, size, callee[1], entries[1])):
            flow = address_flow(self.words(version, at, length), at, entry)
            out.append([flow[o // 4] for o, t in self.branches(version, at, length).items() if t == wanted])
        return out[0], out[1]

    def arguments(self, ref: int, target: int) -> tuple[dict[int, int], dict[int, int]]:
        """Values on entry (reference version, target version) of the argument registers of a pair of functions."""
        if (ref, target) in self._arguments:
            return self._arguments[ref, target]
        self._arguments[ref, target] = {}, {}  # a cycle of callers knows nothing
        kept = self.check_callers(ref, target)
        if kept.reasons:
            return {}, {}
        given = [self.given(c, (ref, target), follow=True) for c in kept.callers]
        others = [self.given(c, (ref, target), follow=False) for c in self.callers_of(ref)
                  if c not in kept.callers and self.caller_range(c)]
        out: tuple[dict[int, int], dict[int, int]] = {}, {}
        for r in ARGUMENTS:
            values = [{site.get(r) for sites in given for site in sites[side]} for side in (0, 1)]
            if any(len(x) != 1 or None in x for x in values):
                continue
            if any(site.get(r, x) != x for sites in others for side in (0, 1) for x in values[side]
                   for site in sites[side]):
                continue
            for side in (0, 1):
                out[side][r] = next(iter(values[side]))
        self._arguments[ref, target] = out
        return out

    # body

    def check_branch(self, v: Verdict, offset: int, ours: int, theirs: int) -> None:
        want, how = dc.paired_address(ours, self.known.trans, self.known.gaps_by_ref)
        pair = f"{ours:08X}>{theirs:08X}"
        if want is not None:
            if want != theirs:
                v.reasons.append(f"+0x{offset:X}: branch to {theirs:08X}, {want:08X} expected for {ours:08X}")
            elif dc.is_gated(how) and f"{pair} ({how[4:]})" not in v.listed:
                v.listed.append(f"{pair} ({how[4:]})")
            return
        other = dg._pairs(self.fns, self.version, theirs)
        if other is not None:
            v.reasons.append(f"+0x{offset:X}: branch to {theirs:08X}, the pair of {other[0]:08X}, not of {ours:08X}")
        elif f"{pair} (no known pair)" not in v.listed:
            v.listed.append(f"{pair} (no known pair)")

    def field_state(self, ours: int | None, theirs: int | None) -> str | None:
        """What the layout table says of two addresses formed by the same instruction: "" they are the same field of an
        object of the table, None the reference address is in none, else why they are not."""
        for a, b, size, ranges in self.objects:
            inside = theirs is not None and b <= theirs < b + size
            if ours is None or not a <= ours < a + size:
                if inside:
                    return "its base is an object of the layout table in one version only"
                continue
            if not inside:
                return "its base is an object of the layout table in one version only"
            offset, shift = ours - a, (theirs - b) - (ours - a)
            expected = next((d for start, end, d in ranges if start <= offset < end), None)
            if expected is None:
                return f"field 0x{offset:X} is outside the layout table" if shift else None
            return "" if shift == expected else f"field 0x{offset:X} moves by {shift:+d}, {expected:+d} expected"
        return None

    def check_body(self, v: Verdict, size: int, target_size: int) -> None:
        ours, theirs = self.words(self.ref, v.ref, size), self.words(self.version, v.target, target_size)
        if not ours or not theirs:
            v.reasons.append("code not readable")
            return
        v.digests = digest(ours), digest(theirs)
        if size != target_size:
            v.reasons.append(f"different sizes: 0x{size:X} and 0x{target_size:X}")
            return
        a, b = self.lays[self.ref], self.lays[self.version]
        refs = {r.offset: r for r in dg.references(a, v.ref, size)}
        there = {r.offset: r for r in dg.references(b, v.target, size)}
        used = ({r.group for r in refs.values()}, {r.group for r in there.values()})
        jumps, jumps_there = self.branches(self.ref, v.ref, size), self.branches(self.version, v.target, size)
        entries = self.arguments(v.ref, v.target)
        flow, flow_there = address_flow(ours, v.ref, entries[0]), address_flow(theirs, v.target, entries[1])
        shown = zip(dp.compared_words(ours, v.ref, size), dp.compared_words(theirs, v.target, size))
        moved: Counter[int] = Counter()
        why: Counter[str] = Counter()
        changed: list[int] = []
        unnamed = 0
        for i, (x, y) in enumerate(shown):
            o, op, ra = 4 * i, ours[i] >> 26, (ours[i] >> 16) & 31
            same_shape = ours[i] >> 16 == theirs[i] >> 16
            state = None
            if op in dg.DFORM and ra != 0 and same_shape:
                first, second = dg._sext16(ours[i] & 0xFFFF), dg._sext16(theirs[i] & 0xFFFF)
                base, base_there = flow[i].get(ra), flow_there[i].get(ra)
                state = self.field_state(None if base is None else (base + first) & MASK,
                                         None if base_there is None else (base_there + second) & MASK)
            if state:
                why[state] += 1
            if x != y:
                if state == "":
                    v.shifted += 1
                elif same_shape and op in IMMEDIATE_OPS:
                    moved[dg._sext16(theirs[i] & 0xFFFF) - dg._sext16(ours[i] & 0xFFFF)] += 1
                    if state is None:
                        why["base register not followed to an object of the layout table"] += 1
                else:
                    changed.append(o)
            elif o in jumps and not v.ref <= jumps[o] < v.ref + size:
                self.check_branch(v, o, jumps[o], jumps_there[o])
            elif o in jumps:
                if jumps[o] - v.ref != jumps_there[o] - v.target:
                    v.reasons.append(f"+0x{o:X}: branches inside the function to different places")
            elif o in refs or o in there:
                unnamed += self.check_reference(v, refs.get(o), there.get(o), state == "")
            elif ours[i] != theirs[i] and state != "" and not (op == 15 and o in used[0] and o in used[1]):
                v.reasons.append(f"+0x{o:X}: a hidden field differs and is not a reference seen in both codes")
        if changed:
            v.reasons.append(f"{len(changed)} instructions differ, first at +0x{changed[0]:X}")
        if moved:
            v.reasons.append(f"{sum(moved.values())} immediates that are not addresses differ without explanation ("
                             + ", ".join(f"{n} by {d:+d}" for d, n in sorted(moved.items())) + ")")
        v.reasons += [f"{n} instructions: {text}" for text, n in why.items()]
        v.notes.append(f"{v.shifted} field offsets explained by the layout table")
        v.notes.append(f"{unnamed} data references without a row in the globals table")

    def check_reference(self, v: Verdict, r: dg.Ref | None, s: dg.Ref | None, same_field: bool) -> int:
        """1 for a data address that nothing pairs, else 0."""
        if r is None or s is None or r.how != s.how:
            v.reasons.append(f"+0x{(r or s).offset:X}: not the same kind of reference in both codes")
            return 0
        a, b = self.lays[self.ref], self.lays[self.version]
        if a.section_of(r.address) != b.section_of(s.address):
            v.reasons.append(f"+0x{r.offset:X}: references into different sections")
        elif r.how == "r2" and r.width and a.read(r.address, r.width) != b.read(s.address, s.width):
            v.reasons.append(f"+0x{r.offset:X}: a constant differs")
        row, other = self.by_ref.get(r.address), self.by_target.get(s.address)
        if row is not other:
            v.reasons.append(f"+0x{r.offset:X}: {s.address:08X} is not the {self.version} address that the globals "
                             f"table gives to {r.address:08X}")
        return int(row is None and other is None and not same_field and not (r.how == "r2" and r.width))

    # route `callers`

    def facing(self, v: Verdict, name: str, ours: tuple[dg.Layout, int, int], theirs: tuple[dg.Layout, int, int]) -> str:
        """Rule `others` for two codes (layout, address, size) that cannot be compared call by call. Text for the note."""
        codes = [[shape(w) for w in dg._words(lay.text, at, size)] for lay, at, size in (ours, theirs)]
        out, back = ({r.offset: r.address for r in dg.branch_references(*code)} for code in (ours, theirs))
        matcher = difflib.SequenceMatcher(None, *codes, autojunk=False)
        aligned = [(4 * (a + i), 4 * (b + i)) for a, b, n in matcher.get_matching_blocks() for i in range(n)]
        wrong = [(o, p) for o, p in aligned if (out.get(o) == v.ref) != (back.get(p) == v.target)]
        faced = sum(out.get(o) == v.ref for o, _ in aligned) - len(wrong)
        found = [list(calls.values()).count(at) for calls, at in ((out, v.ref), (back, v.target))]
        if wrong:
            o, p = wrong[0]
            v.reasons.append(f"caller {name}, not comparable, contradicts the address: +0x{o:X} calls {out.get(o, 0):08X}, "
                             f"its {self.version} counterpart {back.get(p, 0):08X}")
        elif not found[1]:
            v.reasons.append(f"caller {name}, not comparable, never calls {v.target:08X} in {self.version}")
        elif not faced:
            v.reasons.append(f"caller {name}, not comparable: no call to the pair faces another one")
        return f"{name} ({found[0]} and {found[1]} calls to the pair, {faced} face to face)"

    def modules(self) -> dict[str, dg.Layout] | None:
        """Layout of each version with its REL modules, relocated; None without both extracted discs."""
        if self._modules is None:
            code, self._modules = self.game_cfg["code"], {}
            roots = {v: dg._disc_root(self.game_cfg, v, required=False) for v in (self.ref, self.version)}
            if code.get("rel_dir") and all(r and (r / code["rel_dir"]).is_dir() for r in roots.values()):
                self._modules = {v: dg.layout(self.game_cfg, r / code["dol"],
                                              {p.stem for p in (r / code["rel_dir"]).rglob("*.rel")})
                                 for v, r in roots.items()}
        return self._modules or None

    def check_modules(self, v: Verdict) -> str:
        """Rule `others` for the REL modules. Text for the note."""
        lays = self.modules()
        if lays is None:
            return "REL modules NOT READ (discs not extracted): their calls are not checked"
        code = [{n: (lay, lo, (hi - lo) & ~3) for n, (lo, hi, _) in lay.sections.items() if n.endswith(":.text")}
                for lay in (lays[self.ref], lays[self.version])]
        shown = []
        for name in sorted(code[0].keys() | code[1].keys()):
            calls = [name in c and any(r.address == at for r in dg.branch_references(*c[name]))
                     for c, at in zip(code, (v.ref, v.target))]
            if any(calls) and not all(name in c for c in code):
                v.reasons.append(f"module {name} calls the pair and is in one version only")
            elif any(calls):
                shown.append(self.facing(v, name, code[0][name], code[1][name]))
        return f"REL modules: {', '.join(shown) or 'no call'}"

    def calls(self) -> dict[int, tuple[list, list | None, bool, bool]]:
        """{reference function of the DOL: (its calls in order, those of its counterpart or None without one, is its
        address in the version established, is it strong or graph)}."""
        if self._calls is None:
            self._calls = {}
            for t in self.known.trans.values():
                ours = self.words(self.ref, t.ref, t.ref_size) if t.ref_size else None
                if ours is None:
                    continue
                target, how = dc.paired_address(t.ref, self.known.trans, self.known.gaps_by_ref)
                size = self.size(self.version, target) if target else None
                theirs = self.words(self.version, target, size) if size else None
                gap = self.known.gaps_by_ref.get(t.ref)
                self._calls[t.ref] = (calls_in_order(ours, t.ref), calls_in_order(theirs, target) if theirs else None,
                                      not dc.is_gated(how), gap is not None and gap.level in dc.ESTABLISHED_LEVELS)
        return self._calls

    def size(self, version: str, address: int) -> int | None:
        sizes = {s for s in self.fns.known(version).sizes.get(("dol", address), {}).values() if s}
        return sizes.pop() if len(sizes) == 1 else None

    def interface(self, version: str, address: int) -> di.Interface:
        if version not in self._programs:
            sizes = {a: self.size(version, a) for module, a in self.fns.known(version).sizes if module == "dol"}
            self._programs[version] = di.Program(self.lays[version], {a: s for a, s in sizes.items() if s})
        return self._programs[version].interface(address)

    def matched(self) -> dict[tuple[int, int], set[tuple[int, int]]]:
        if self._matched is None:
            self._matched = read_matched(self.game_cfg, self.ref, self.version)
        return self._matched

    def check_sites(self, v: Verdict) -> None:
        """Rules `sites` and `others`."""
        strong = deduced = 0
        others = []
        for caller, (ours, theirs, established, kept) in sorted(self.calls().items()):
            if caller == v.ref or not (v.ref in ours or (theirs and v.target in theirs)):
                continue
            if theirs is None:
                v.reasons.append(f"caller {caller:08X} has no counterpart to show the call")
            elif len(ours) != len(theirs):
                target = dc.paired_address(caller, self.known.trans, self.known.gaps_by_ref)[0]
                others.append(self.facing(
                    v, f"{caller:08X}", (self.lays[self.ref], caller, self.known.trans[caller].ref_size),
                    (self.lays[self.version], target, self.size(self.version, target))))
            else:
                wrong = [(a, b) for a, b in zip(ours, theirs) if (a == v.ref) != (b == v.target)]
                if wrong:
                    v.reasons.append(f"caller {caller:08X} contradicts the address: "
                                     + " faces ".join(f"{x:08X}" if x is not None else "a pointer" for x in wrong[0]))
                elif not established:
                    deduced += ours.count(v.ref)
                else:
                    v.sites += ours.count(v.ref)
                    v.callers.append(caller)
                    strong += ours.count(v.ref) if kept else 0
        if v.sites < MIN_SITES:
            v.reasons.append(f"{v.sites} comparable call sites, {MIN_SITES} needed")
        if not strong:
            v.reasons.append("no comparable call site in a strong or graph caller")
        v.notes.append(f"{v.sites} sites in {len(v.callers)} callers, {strong} of them in strong or graph callers, "
                       f"{deduced} more in callers of a deduced address")
        v.notes.append(f"callers not comparable: {', '.join(others) or 'none'}")
        v.notes.append(self.check_modules(v))

    def check_interface(self, v: Verdict) -> None:
        ours, theirs = self.interface(self.ref, v.ref), self.interface(self.version, v.target)
        shown = [f"reads {' '.join(di.names(i.reads)) or 'nothing'}, perhaps {' '.join(di.names(i.possible)) or 'nothing'}, "
                 f"stack {'not followed' if i.stack is None else ' '.join(f'+0x{o:X}' for o, _ in sorted(i.stack)) or 'none'}, "
                 f"results {' '.join(di.names(i.results)) or 'none'}" for i in (ours, theirs)]
        if ours != theirs:
            v.reasons.append(f"different interfaces: {self.ref} {shown[0]}; {self.version} {shown[1]}")
        elif ours.stack is None:
            v.reasons.append("stack arguments not followed")
        if ours.possible or theirs.possible:
            v.reasons.append("code that is not followed may read other registers: " + " ".join(
                di.names(ours.possible | theirs.possible)))
        v.notes.append(shown[0])

    def check_matched(self, v: Verdict) -> None:
        found = [a for (a, b), named in sorted(self.matched().items()) if (v.ref, v.target) in named and a != v.ref
                 and a in self.calls() and v.ref in self.calls()[a][0] and v.target in (self.calls()[a][1] or [])
                 and dc.paired_address(a, self.known.trans, self.known.gaps_by_ref)[0] == b]
        if not found:
            v.reasons.append("condition 4 not met yet: no written caller is matched in both versions with this address")
        v.notes.append(f"matched callers: {', '.join(f'{a:08X}' for a in found) or 'none'}")

    # verdict

    def examine(self, ref: int, target: int, route: str = BODY) -> Verdict:
        v = Verdict(ref, target, route)
        gap = self.known.gaps_by_ref.get(ref)
        if gap is None or gap.level != LEVEL or gap.target != target:
            v.reasons.append(f"not the {LEVEL} address that the gap file gives to {ref:08X}")
        if ref in self.closed:
            v.reasons.append("closed by [decomp.callees_closed]")
        if route == BODY:
            kept = self.check_callers(ref, target)
            v.reasons, v.callers, v.sites, v.notes = v.reasons + kept.reasons, kept.callers, kept.sites, list(kept.notes)
        else:
            self.check_sites(v)
            self.check_matched(v)
        t, size = self.known.trans.get(ref), self.size(self.version, target)
        if t is None or not t.ref_size or size is None:
            v.reasons.append("size not established by the symbol sources")
        elif route == BODY:
            self.check_body(v, t.ref_size, size)
        else:
            v.digests = digest(self.words(self.ref, ref, t.ref_size)), digest(self.words(self.version, target, size))
            self.check_interface(v)
        return v

    def opened(self, proofs: dict, ref: int, target: int) -> bool:
        """Is the call open: a line of the proof file for this pair, whose digests are those of both codes today, and a
        pair that is still accepted."""
        row = proofs.get((self.version, ref))
        if row is None or int(row["target_addr"], 16) != target:
            return False
        v = self.examine(ref, target, row["route"])
        return v.accepted and v.digests == (row["ref_sha256"], row["target_sha256"])


def opened_sites(game_cfg: dict, version: str, table: list) -> dict[str, dict[int, list[int]]]:
    """{function of `table` (rows of the functions table): {target address: addresses of its instructions that call it}},
    for the calls that a proof of the route `callers` opens in `version`. A function of a REL module has the addresses of
    the build, as in the results of the oracle."""
    targets = {int(p["target_addr"], 16) for (v, _), p in read_proofs(game_cfg).items() if v == version
               and p["route"] == CALLERS}
    table = [f for f in table if f.addresses.get(version) is not None] if targets else []
    if not table:
        return {}
    lay = dg.layout(game_cfg, dg._disc_root(game_cfg, version) / game_cfg["code"]["dol"],
                    {f.module for f in table if f.module != "dol"})
    out: dict[str, dict[int, list[int]]] = {}
    for f in table:
        start = f.addresses[version] + (0 if f.module == "dol" else lay.sections[f"{f.module}:.text"][0])
        for r in dg.branch_references(lay, start, f.size_in(version)):
            if r.address in targets and r.address != start:
                out.setdefault(f.name, {}).setdefault(r.address, []).append(start + r.offset)
    return out


def opened_without_reference(game_cfg: dict, proofs: dict, version: str, lay: dg.Layout, known, ref: int,
                             target: int) -> bool:
    """Same question in a build without the reference disc (decomp_globals.check_build): only the target code can be
    read. Checked: the level, the address, its digest, [decomp.callees_closed], and what the route asks and can be read
    here: `body`, two codes of the same size; `callers`, a caller matched in both versions that names the pair and calls
    the target address."""
    row, gap = proofs.get((version, ref)), known.gaps_by_ref.get(ref)
    if row is None or gap is None or (gap.target, gap.level) != (target, LEVEL) or int(row["target_addr"], 16) != target:
        return False
    if ref in closed_pairs(game_cfg, version) or (row["route"] == BODY and gap.size != gap.ref_size):
        return False
    if row["route"] == CALLERS:
        def calls_it(caller: int, at: int) -> bool:
            sizes = {s for s in known.sizes.get(("dol", at), {}).values() if s}
            return (caller != ref and dc.paired_address(caller, known.trans, known.gaps_by_ref)[0] == at and len(sizes) == 1
                    and any(r.address == target for r in dg.branch_references(lay, at, sizes.pop())))
        matched = read_matched(game_cfg, dg.Functions(game_cfg).ref, version)
        if not any((ref, target) in named and calls_it(*pair) for pair, named in matched.items()):
            return False
    words = dg._words(lay.text, target, gap.size)
    return bool(words) and digest(words) == row["target_sha256"]


def load(game_cfg: dict, version: str) -> Examiner:
    fns = dg.Functions(game_cfg)
    lays = {v: dg.layout(game_cfg, dg._disc_root(game_cfg, v) / game_cfg["code"]["dol"]) for v in (fns.ref, version)}
    return Examiner(game_cfg, version, lays, fns, dg.read_table(game_cfg))


def write_proofs(game_cfg: dict, proofs: dict) -> None:
    lines = ["\t".join(COLUMNS)] + ["\t".join(proofs[k][c] for c in COLUMNS) for k in sorted(proofs)]
    proofs_path(game_cfg).write_text(FILE_HEADER + "\n".join(lines) + "\n", encoding="utf-8", newline="\n")


def proof_line(ex: Examiner, v: Verdict) -> dict[str, str]:
    return dict(zip(COLUMNS, (ex.known.trans[v.ref].name or f"fn_{v.ref:08X}", ex.version, f"{v.ref:08X}",
                              f"{v.target:08X}", v.route, str(v.sites), *v.digests, ",".join(f"{c:08X}" for c in v.callers), v.note)))


def main() -> int:
    parser = argparse.ArgumentParser(description="Examines the calls to functions whose address is only deduced.")
    parser.add_argument("game")
    parser.add_argument("action", choices=["examine", "record", "check"])
    parser.add_argument("addresses", nargs="*", help="reference addresses (hexadecimal)")
    parser.add_argument("--version", help="version whose addresses are deduced (default: every one but the reference)")
    args = parser.parse_args()
    game_cfg = tc.load_game(args.game)
    if args.action == "record" and not args.addresses:
        parser.error("record: give the pairs to record")
    if args.action != "examine" and proofs_path(game_cfg) is None:
        parser.error("game.toml has no [decomp] callee_proofs")
    reference = dg.Functions(game_cfg).ref
    versions = [args.version] if args.version else [v["game_id"] for v in game_cfg["versions"]
                                                    if v["game_id"] != reference]
    if reference in versions:
        parser.error(f"{reference} is the reference version: its addresses are not deduced")
    proofs = read_proofs(game_cfg) if args.action != "examine" else {}
    failed = False
    for version in versions:
        ex = load(game_cfg, version)
        if args.action == "check":
            for (vid, ref), row in sorted(proofs.items()):
                if vid == version:
                    valid = ex.opened(proofs, ref, int(row["target_addr"], 16))
                    failed |= not valid
                    print(f"{version} {ref:08X} {row['route']} {'valid' if valid else 'NOT VALID: the call is closed'}")
            opened = opened_sites(game_cfg, version, list(ex.fns.table.values()))
            print(f"{version}: verified only if its oracle ran and compared these calls: "
                  f"{', '.join(f'{n} ({ex.fns.table[n].status})' for n in opened) or 'none'}")
            continue
        pairs = [int(a, 16) for a in args.addresses] or [r for r, g in sorted(ex.known.gaps_by_ref.items())
                                                         if g.level == LEVEL]
        accepted: Counter[str] = Counter()
        same = 0
        for ref in pairs:
            gap = ex.known.gaps_by_ref.get(ref)
            if gap is None:
                print(f"{version} {ref:08X} refused: not in the gap file")
                continue
            for route in ROUTES:
                v = ex.examine(ref, gap.target, route)
                print(f"{version} {ref:08X} {v.target:08X} {route} {'ACCEPTED' if v.accepted else 'refused'}: "
                      f"{'; '.join([*v.reasons, v.note])}")
                if v.accepted:
                    accepted[route] += 1
                    same += route == BODY and not v.shifted
                    if args.action == "record":
                        proofs[version, ref] = proof_line(ex, v)
                    break
        failed |= accepted.total() != len(pairs)
        print(f"{version}: {accepted[BODY]} accepted by the body ({same} without the layout table), {accepted[CALLERS]} by "
              f"the callers, {len(pairs) - accepted.total()} refused")
    if args.action == "record":
        write_proofs(game_cfg, proofs)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
