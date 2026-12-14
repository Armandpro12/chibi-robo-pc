"""Twin functions: functions of the decompilation scope with the same machine code, per version (read-only).

A twin is written once (one shared implementation, one exported wrapper per address). Counting every copy as its own
decompiled function would inflate the progress, so tools/decomp_progress.py also reports, apart, how many verified
functions have a twin (twin_counts below).

Scope: the inventory of tools/decomp_progress.py (functions of the reference version; the other versions' addresses
from the transposition, the gap file and the REL matcher), categories to decompile only ([decomp] excluded and
rel-excluded are left out). A function is only compared with functions of the same size, in the same version.

Levels (a group = functions whose key is equal; N0 groups refine N1c groups, which refine N1 groups):
  N0   same words, every outgoing branch replaced by its absolute target, every relocated field of a REL by its target
       (module, section, addend): same code and same targets, so the same behaviour.
  N1c  strict twins: as N0, except that a branch or relocation to a function of the scope counts as that function's
       N1c class (fixed point, starting from N1): same code, same data, callees twins of each other. One C++ function
       without parameter serves the whole group.
  N1   compared words of tools/decomp_proof.py (keep_masks of tools/symbols.py: branch targets, lis/addi|lwz pairs,
       r2/r13 displacements masked), REL relocated fields masked too: same shape, addresses may differ (a template or
       a parameter per global). Blind spot: a version that swaps two such addresses keeps the same N1 group.
Words of code are never printed: names, addresses, sizes and counts only.

Usage:
  py -3 tools/decomp_twins.py <game> [--root CHECKOUT] [--version ID[,ID]] [--top N] [--json]
  py -3 tools/decomp_twins.py --self-test

  --root   checkout holding generated/ and external/ (default: this one)
  --top    largest groups listed per level and version (default 10)
Exit codes: 0 report printed (or self-test passed); 1 self-test failed; 2 usage error or an input missing.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import struct
import sys
from collections import Counter, defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

LEVELS = ("N0", "N1c", "N1")
RETURN = 0x4E800020  # blr


def digest(key) -> str:
    return hashlib.sha1(repr(key).encode()).hexdigest()[:16]


def branch_target(w: int, at: int) -> int | None:
    """Target of a b/bl/bc/bcl word at `at`, else None."""
    op = w >> 26
    if op == 18:
        d = w & 0x03FFFFFC
        d -= 0x04000000 if d & 0x02000000 else 0
    elif op == 16:
        d = w & 0xFFFC
        d -= 0x10000 if d & 0x8000 else 0
    else:
        return None
    return d & 0xFFFFFFFF if w & 2 else (at + d) & 0xFFFFFFFF


def n0_words(words: list[int], start: int, size: int, space: str, relocs: dict[int, list]) -> tuple:
    """N0 key: a relocated word becomes (word, its relocations); an outgoing relative branch (word with its
    displacement cleared, (space, absolute target)); a branch inside the function stays as it is. `space`: "dol" or
    the REL module name (addresses are then offsets in its code section)."""
    out = []
    for i, w in enumerate(words):
        at = start + 4 * i
        rl = tuple(relocs.get(at, ())) + tuple(relocs.get(at + 2, ()))
        if rl:
            out.append((w, rl))
            continue
        t = branch_target(w, at)
        if t is not None and not (w & 2) and not (start <= t < start + size):
            out.append((w & 0xFC000003 if w >> 26 == 18 else w & 0xFFFF0003, (space, t)))
        else:
            out.append(w)
    return tuple(out)


def rel_relocations(data: bytes, names: dict[int, str]) -> tuple[dict[int, list], int]:
    """({offset in the code section: [(type, target)]}, code section index) of a Dolphin OS module (.rel; same format
    as tools/decomp_functions.py rel_memory). Target: ("dol", address) or (module name, section, addend)."""
    be32 = lambda o: struct.unpack_from(">I", data, o)[0]  # noqa: E731
    nsec, secoff = be32(0x0C), be32(0x10)
    code_sec = next(i for i in range(nsec) if be32(secoff + 8 * i) & 1 and be32(secoff + 8 * i + 4))
    out: dict[int, list] = defaultdict(list)
    impoff, impsize = be32(0x28), be32(0x2C)
    for k in range(impsize // 8):
        wanted, offset = be32(impoff + 8 * k), be32(impoff + 8 * k + 4)
        where, here = None, 0
        while offset + 8 <= len(data):
            step, kind, section, addend = struct.unpack_from(">HBBI", data, offset)
            offset += 8
            here += step
            if kind == 203:                       # R_DOLPHIN_END
                break
            if kind == 202:                       # R_DOLPHIN_SECTION: next relocations apply to `section`
                where, here = section, 0
                continue
            if kind == 201 or where != code_sec:  # R_DOLPHIN_NOP
                continue
            target = ("dol", addend) if wanted == 0 else (names.get(wanted, str(wanted)), section, addend)
            out[here].append((kind, target))
    return dict(out), code_sec


def mask_relocated(words: list[int], start: int, relocs: dict[int, list]) -> list[int]:
    """`words` with every field a REL relocation writes cleared (N1: the target may differ)."""
    out = []
    for i, w in enumerate(words):
        at = start + 4 * i
        for kind, _t in relocs.get(at, ()):
            w &= {1: 0, 10: 0xFC000003, 2: 0xFC000003, 11: 0xFFFF0003}.get(kind, 0xFFFF0000)
        for _kind, _t in relocs.get(at + 2, ()):
            w &= 0xFFFF0000
        out.append(w)
    return out


def target_ident(token, code_secs: dict[str, int], starts: dict):
    """Function of the scope that the N0 token of a word reaches (outgoing branch or relocation), else None."""
    if not isinstance(token, tuple):
        return None
    _w, t = token
    if isinstance(t, tuple) and len(t) == 2 and isinstance(t[0], str):
        return starts.get(t)                       # (space, target) of a branch
    for _kind, target in t:
        if target[0] == "dol":
            hit = starts.get(("dol", target[1]))
        else:
            hit = starts.get((target[0], target[2])) if target[1] == code_secs.get(target[0]) else None
        if hit is not None:
            return hit
    return None


def n1c_classes(recs: list[tuple], code_secs: dict[str, int]) -> dict:
    """ident -> N1c class: coarsest partition refining N1 in which N0 tokens are equal, a call target standing for
    the class of the function it reaches (fixed point). recs: (ident, address, size, N1 key, N0 key, space)."""
    starts = {(space, addr): ident for ident, addr, _s, _n1, _n0, space in recs}
    cls = {r[0]: r[3] for r in recs}
    while True:
        new = {}
        for ident, _a, _s, n1, n0, _space in recs:
            key = tuple(("F", cls[t]) if (t := target_ident(tok, code_secs, starts)) is not None else tok for tok in n0)
            new[ident] = digest((n1, key))
        settled = len(set(new.values())) == len(set(cls.values()))
        cls = new
        if settled:
            return cls


def version_groups(cfg: dict, fns: list, vid: str, sizes: dict[int, int]) -> tuple[dict[str, list[list]], Counter]:
    """({level: groups of at least two (ident, address, size)}, functions not measured by reason) in version `vid`.
    cfg, fns: tools/decomp_progress.py load_config and build_inventory (map_version applied to `vid`); sizes: its
    version_sizes(cfg, vid). ident = (module, reference address or offset). Raises FileNotFoundError when the
    extracted disc of `vid` is missing."""
    import decomp_proof as dp  # noqa: E402
    import symbols as sy  # noqa: E402
    code = cfg["game"]["code"]
    disc = cfg["root"] / "generated" / cfg["slug"] / vid / "disc"
    dol_path = disc / code["dol"]
    if not dol_path.is_file():
        raise FileNotFoundError(f"{dol_path} missing: extract the {vid} disc (tools/extract.py)")
    dol = sy.Image.from_dol(dol_path)
    rel_files = {p.stem: p for p in (disc / code.get("rel_dir", "rel")).glob("*.rel")}
    names = {struct.unpack_from(">I", p.read_bytes(), 0)[0]: n for n, p in rel_files.items()}
    rels, code_secs = {}, {}
    for name, p in rel_files.items():
        img, _info = sy.Image.from_rel(p)
        relocs, code_secs[name] = rel_relocations(p.read_bytes(), names)
        rels[name] = (img, relocs)
    excluded = cfg["excluded"] | {"rel-excluded"}
    keys: dict[str, dict[str, list]] = {lv: defaultdict(list) for lv in LEVELS}
    missing: Counter = Counter()
    recs = []
    for f in fns:
        if f.category in excluded:
            continue
        addr = f.addr.get(vid)
        if addr is None and vid in f.gated:
            addr = f.gated[vid][0]
        if addr is None:
            missing["no address"] += 1
            continue
        # shortcut: a size the symbol files do not establish in this version is taken from the reference version,
        # as tools/decomp_progress.py counts bytes; a wrong one only makes the key differ (fewer twins, never more).
        size = f.size if vid == cfg["ref"] else sizes.get(f.ref, f.size)
        if f.module == "dol":
            img, relocs, space = dol, {}, "dol"
        elif f.module in rels:
            (img, relocs), space = rels[f.module], f.module
        else:
            missing["no module file"] += 1
            continue
        words = img.words(addr, size // 4)
        if not words:
            missing["outside the code"] += 1
            continue
        ident = (f.module, f.ref)
        n1 = digest(tuple(mask_relocated(dp.compared_words(words, addr, size), addr, relocs)))
        n0 = n0_words(words, addr, size, space, relocs)
        entry = (ident, addr, size)
        keys["N0"][digest(n0)].append(entry)
        keys["N1"][n1].append(entry)
        recs.append((ident, addr, size, n1, n0, space))
    cls = n1c_classes(recs, code_secs)
    for ident, addr, size, *_ in recs:
        keys["N1c"][cls[ident]].append((ident, addr, size))
    groups = {}
    for lv, table in keys.items():
        gs = [g for g in table.values() if len(g) > 1]
        gs.sort(key=lambda g: (-(len(g) - 1) * g[0][2], -len(g)))
        groups[lv] = gs
    return groups, missing


def twin_members(groups: dict[str, list[list]]) -> dict[str, set]:
    """{level: idents that have at least one twin}."""
    return {lv: {e[0] for g in gs for e in g} for lv, gs in groups.items()}


def report(cfg: dict, fns: list, versions: list[str], sizes_of, top: int) -> dict:
    out = {"game": cfg["slug"], "levels": list(LEVELS), "versions": {}}
    by_ident = {(f.module, f.ref): f for f in fns}
    for vid in versions:
        groups, missing = version_groups(cfg, fns, vid, sizes_of(vid))
        v = {"not_measured": dict(missing), "levels": {}}
        for lv in LEVELS:
            gs = groups[lv]
            v["levels"][lv] = {
                "groups": len(gs), "functions_in_groups": sum(len(g) for g in gs),
                "saved_functions": sum(len(g) - 1 for g in gs), "saved_bytes": sum((len(g) - 1) * g[0][2] for g in gs),
                "groups_across_modules": sum(1 for g in gs if len({e[0][0] for e in g}) > 1),
                "largest": [{"members": len(g), "size": g[0][2],
                             "names": sorted({by_ident[e[0]].name for e in g})[:4],
                             "addresses": [f"{e[1]:08X}" if e[0][0] == "dol" else f"{e[0][0]}:{e[1]:X}"
                                           for e in g][:6]} for g in gs[:top]]}
        out["versions"][vid] = v
    return out


def print_report(out: dict) -> None:
    print(f"Twin functions: {out['game']} (functions of the decompilation scope with the same machine code)")
    for vid, v in out["versions"].items():
        print(f"\n{vid}: not measured {v['not_measured'] or 'none'}")
        for lv, x in v["levels"].items():
            print(f"  {lv:4s} {x['groups']:5d} groups, {x['functions_in_groups']:5d} functions in them, "
                  f"{x['saved_functions']:5d} written once ({x['saved_bytes']} B), "
                  f"{x['groups_across_modules']} across modules")
            for g in x["largest"]:
                print(f"       {g['members']:4d} x {g['size']:#6x} B  {', '.join(g['addresses'])}  "
                      f"{', '.join(g['names'])}")


def self_test() -> int:
    """Hand-written words: N0 keys, N1c fixed point, REL masks."""
    checks = []
    bl = lambda at, to: 0x48000001 | ((to - at) & 0x03FFFFFC)  # noqa: E731
    # Two calls to the same target from two places: same N0 key; to two targets: different keys.
    checks.append(n0_words([bl(0x80002000, 0x80001000), RETURN], 0x80002000, 8, "dol", {})
                  == n0_words([bl(0x80003000, 0x80001000), RETURN], 0x80003000, 8, "dol", {}))
    checks.append(n0_words([bl(0x80002000, 0x80001000), RETURN], 0x80002000, 8, "dol", {})
                  != n0_words([bl(0x80003000, 0x80001100), RETURN], 0x80003000, 8, "dol", {}))
    # A branch inside the function stays as it is.
    checks.append(n0_words([0x48000008, 0x60000000, RETURN], 0x80002000, 12, "dol", {})[0] == 0x48000008)
    # N1c: A1 and A2 call B1 and B2, two N1c twins (same code, no call): A1 and A2 are twins at N1c, not at N0.
    b1, b2 = (("dol", 0x80001000), 0x80001000), (("dol", 0x80001100), 0x80001100)
    a1, a2 = (("dol", 0x80002000), 0x80002000), (("dol", 0x80003000), 0x80003000)
    recs = [(i, at, 8, "n1-" + kind, n0_words(ws, at, 8, "dol", {}), "dol") for (i, at), kind, ws in (
        (b1, "leaf", [0x38600001, RETURN]), (b2, "leaf", [0x38600001, RETURN]),
        (a1, "caller", [bl(0x80002000, 0x80001000), RETURN]), (a2, "caller", [bl(0x80003000, 0x80001100), RETURN]))]
    cls = n1c_classes(recs, {})
    checks.append(cls[b1[0]] == cls[b2[0]] and cls[a1[0]] == cls[a2[0]] and cls[a1[0]] != cls[b1[0]])
    checks.append(recs[2][4] != recs[3][4])
    # Red: when B2 differs from B1, A1 and A2 are no longer N1c twins.
    recs[1] = (b2[0], 0x80001100, 8, "n1-leaf", n0_words([0x38600002, RETURN], 0x80001100, 8, "dol", {}), "dol")
    cls = n1c_classes(recs, {})
    checks.append(cls[a1[0]] != cls[a2[0]])
    # REL: a relocated branch field is masked for N1; a relocated low half too.
    checks.append(mask_relocated([0x48000001], 0, {0: [(10, ("dol", 0x80001000))]}) == [0x48000001])
    checks.append(mask_relocated([0x3863ABCD], 0, {2: [(4, ("m", 1, 8))]}) == [0x38630000])
    n = sum(checks)
    print(f"self-test: {n}/{len(checks)} {'PASS' if n == len(checks) else 'FAIL'}")
    return 0 if n == len(checks) else 1


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("game", nargs="?")
    ap.add_argument("--root", type=Path, help="checkout holding generated/ and external/ (default: this one)")
    ap.add_argument("--version", help="comma-separated version IDs (default: all of game.toml)")
    ap.add_argument("--top", type=int, default=10, help="largest groups listed per level and version (default 10)")
    ap.add_argument("--json", action="store_true", help="JSON output")
    ap.add_argument("--self-test", action="store_true", help="checks on hand-written words, no input needed")
    ns = ap.parse_args()
    if ns.self_test:
        return self_test()
    if not ns.game:
        ap.error("give the game, or --self-test")
    import decomp_progress as dpg  # noqa: E402
    import toolchain as tc  # noqa: E402
    try:
        cfg = dpg.load_config(ns.game, (ns.root or tc.ROOT).resolve())
    except (dpg.ConfigError, KeyError, ValueError) as e:
        print(f"error: {e}", file=sys.stderr)
        return 2
    all_ids = [v for v, _ in cfg["versions"]]
    versions = ns.version.split(",") if ns.version else all_ids
    if set(versions) - set(all_ids):
        print(f"error: unknown version(s) {', '.join(sorted(set(versions) - set(all_ids)))}", file=sys.stderr)
        return 2
    warnings: list[str] = []
    fns = dpg.build_inventory(cfg, warnings)
    if fns is None:
        print("error: function inventory missing:\n  " + "\n  ".join(warnings), file=sys.stderr)
        return 2
    for vid in all_ids:
        if vid != cfg["ref"]:
            dpg.map_version(cfg, fns, vid, warnings)
    try:
        out = report(cfg, fns, versions, lambda vid: dpg.version_sizes(cfg, vid), ns.top)
    except FileNotFoundError as e:
        print(f"error: {e}", file=sys.stderr)
        return 2
    if ns.json:
        print(json.dumps(out, indent=1))
    else:
        print_report(out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
