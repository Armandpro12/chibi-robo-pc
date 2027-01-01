"""Plan of the decompilation oracle's "extra" executables: which decompiled callers to disable so that every decompiled
function they hide gets compared, in as few executables as possible. Generic: the game's parameters come from
games/<game>/game.toml; nothing here names a game.

Why. In an oracle executable a decompiled function G is compared only when it is called while no compared function is
running: inside the recorded call of a compared decompiled function F, G's original runs without comparison, and F's
decompiled version replays G instead of running it (runtime/core/decomp/gc_oracle.cpp: the entry of G with s_depth and
s_call_active runs the original; oracle_replay_call). So G is hidden by every enabled decompiled F whose original
reaches it, directly or through other code. Testers build "extra" executables where such callers are disabled; this
tool chooses them instead of a hand-written sed on the functions table.

Graph. The static closure of calls that tools/build.py computes for every enabled function (check_thread_switching,
issue #65): tools/decomp_functions.py switching_reach over the DOL and the RELs, with the proven jump tables and the
proven targets of the declared indirect calls (indirect_call_targets), the native replacements (signature_scan hooks)
as leaves, and decompiled functions followed through their originals. switching_reach returns only a path to a
thread-switching native, not what the closure reached, so `closure` below repeats its walk (same scans, same order,
same rules; observed run-time targets not used) and returns the reached addresses. That source was chosen over the
planning graph of tools/decomp_graph.py because it is the one the build refuses with, so it is what an oracle
executable is made of; decomp_graph leaves every jump table and declared indirect call unknown.
  ancestors(G) = the enabled functions F != G whose closure reaches G's entry. A function whose original calls itself
  is not its own ancestor: its outermost call is compared.

Plan. Targets: every enabled function whose plan ancestors (below) are not empty, or the --targets given among them,
minus, with --main-label, those the main executable already compared (also called outside a compared caller), minus
the uncoverable ones (below).
  plan_ancestors(G) = ancestors(G) minus kept(G), the functions G's original calls directly. Those are in a cycle with
  G, and G's decompiled version calls them with GC_CALL, which needs them registered (gc_abi.h: a call to a function
  disabled in the build shows in the caller's comparison as a call to address 0): they stay enabled. An ancestor that
  G reaches only through other code or through a pointer (often a virtual call the closure follows to every class: an
  over-approximation) is disabled.
  With kept(G) enabled, G is compared only on a call that enters it while no kept function runs (a compared caller
  runs G's original, gc_oracle.cpp above): through a way in that avoids kept(G). outside_entry looks for one, walking
  G's callers backwards over the whole program (tools/decomp_functions.py ProgramIndex: the bl and the branches to
  its entry, DOL and RELs; native replacements are no callers, their guest body does not run), around kept(G): a
  caller chain ending at a function nothing calls (an entry point), or at a function whose callers are not all known
  (address taken, a call from outside the known functions: those of the DOL and the enabled REL functions). Found:
  G is "entered from outside" [hypothesis until --check-label measures it]. None: every way into G passes through
  kept(G), so G is UNCOVERABLE: not compared in the main executable, and no extra can expose it, since disabling a
  kept function breaks G's own direct call to it. Measured case: two enabled functions calling each other directly,
  B called only by A, A called from recompiled code: A compared on those calls, B never (0 compared calls, in every
  version). Such a target is reported, not planned, and makes the exit code 1.
An extra executable k makes the targets S_k comparable by disabling D_k = union of their plan ancestors; it is valid
iff no target of S_k is in D_k. Two targets conflict iff one is in the other's plan ancestors, so the fewest extras is a
colouring of that conflict graph. `best_plan`: the layered plan (strongly connected components of the targets in
topological order, ancestors first, each member at level base + rank by name, base = the highest end of a component
above it; exact by Mirsky's theorem when the relation is transitive), DSatur when it does fewer, and an exact lower
bound, the largest clique of conflicts (Bron-Kerbosch): a plan of that size is a minimum, reported "optimal".
Deterministic. Kept by construction and checked on every plan (check_plan): every target in an extra, no extra
disabling its own target, and no function left enabled calling a disabled one directly (any other caller of a disabled
function is itself an ancestor of the same target, so disabled too). What keeps an extra buildable:
  * the closure check of tools/build.py looks at each enabled function's own closure, which is the same with or
    without the rows an extra disables (decompiled functions are walked through either way): disabling never adds a
    refusal;
  * tools/build.py decomp_excluded_sources leaves out a source whose exports are all disabled; calls between units go
    through guest code (the companions bind them), so a left-out source breaks no link. The plan lists the sources an
    extra leaves out besides those of the main executable.
build.py has no option to disable a row: an extra is built from a copy of the table where the rows of D_k are set to
`disabled` (oracle columns `-`), as the testers did with sed. --write-tables writes those copies; the commands are
printed, never run.

Check (--check-label L1,L2,...): from the stored results of a batch (tests/<game>/oracle/<label>/<ID>/, read with
tools/decomp_oracle.py read_results), for each hidden function (uncoverable ones included): the labels whose executable
exposed it (registered, and none of its plan ancestors registered, nor, for an uncoverable one, its kept functions:
what each executable disabled is read from the functions it registers), the compared calls (game and synthetic cases)
in each, and whether it was compared at least once. Exit code 1 if a target never was. A label is evidence only for
the code it was built from: each one, and the one of --main-label, is read against the current hashes, as
tools/decomp_oracle.py report does, and a label that report would refuse to promote (another sources hash, other
synthetic cases, a run cut short...) stops the tool with code 2 before any plan. An extra executable passes: the
sources hash does not cover the status column its table changed.

Limits [hypothesis until an extra measures it]: hiding is dynamic; a target exposed statically is compared only if a
scenario calls it; a caller that the oracle cannot compare (not comparable) hides nothing, and a target reached outside
every compared caller is compared in the main executable already (--main-label removes those). A closure that is
partial (a row enabled by --decomp-enable with an unknown indirect site) may hide more than computed: listed.
outside_entry errs towards "entered from outside": an address the code builds another way than
gcimage.code_references sees is no way in it knows, and a call site outside the known functions (REL code outside
the enabled REL functions) counts as an entry. ProgramIndex places the REL sections its own way (tools/gcimage.py:
packed from the module base), the graph at the addresses of the build (tools/build.py rel_layout: module base plus
the section's file offset); version_graph translates between the two, code section by code section.

Usage:
  py -3 tools/decomp_extras.py [--game G] [--versions ID,..] [--table FILE] [--indirect-calls FILE]
        [--decomp-enable NAME,..] [--targets NAME,..] [--main-label L] [--bench-root DIR] [--tag T]
        [--write-tables DIR] [--json FILE]
  py -3 tools/decomp_extras.py --check-label L1,L2,.. [same options]
Exit code: 0 plan made / every target compared; 1 a target never compared (--check-label), an uncoverable target, or a
plan check failed; 2 refused (unknown target, label that is no evidence for the current code). Read-only, except
--write-tables and --json (files in the given place).
"""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import decomp_functions as df  # noqa: E402
import toolchain as tc  # noqa: E402


# --- pure part (no disc): ancestors, plan, checks ----------------------------------------------------------------------

def ancestors(reach: dict[str, set[str]]) -> dict[str, set[str]]:
    """{G: enabled functions F != G whose closure reaches G}, for every G of `reach` (reach: {F: enabled names its
    closure reaches, itself included if it calls itself})."""
    out: dict[str, set[str]] = {g: set() for g in reach}
    for f, reached in reach.items():
        for g in reached:
            if g != f and g in out:
                out[g].add(f)
    return out


def plan_ancestors(reach: dict[str, set[str]], direct: dict[str, set[str]]) -> dict[str, set[str]]:
    """{G: the ancestors an extra disables to expose G}: every ancestor except kept(G), those G calls directly. G's
    original calls those in a cycle with G (G -> X -> ... -> G), and its decompiled version calls them with GC_CALL,
    which needs them registered (gc_abi.h: a call to a disabled function shows as a call to address 0): they stay
    enabled, and G is compared only if a way into it avoids them (outside_entry, classify). An ancestor G reaches only
    through other code or a call through a pointer (often a virtual call the closure follows to every class) is
    disabled: G reaches its guest address either way."""
    anc = ancestors(reach)
    return {g: a - direct.get(g, set()) for g, a in anc.items()}


def kept(reach: dict[str, set[str]], direct: dict[str, set[str]]) -> dict[str, set[str]]:
    """{G: kept(G)} for every G that has some: the ancestors of G that G's original calls directly (a cycle)."""
    anc = ancestors(reach)
    return {g: a & direct.get(g, set()) for g, a in anc.items() if a & direct.get(g, set())}


def outside_entry(target, keep: set, callers_of) -> tuple[list, str] | None:
    """A way into `target` that avoids every function of `keep`, or None when every way passes through `keep`.
    `callers_of(n)` gives (the functions that call n or branch to its entry, None) or (anything, the reason n's
    callers are not all known). Walks callers backwards from `target` (breadth first, by sorted name), around `keep`;
    returns ([n, ..., target], why n is a way in): n's callers are not all known, or nothing calls n (an entry point,
    or never called). Generic nodes (names in tests, addresses in the game's graph)."""
    via = {target: None}
    todo = [target]
    while todo:
        n = todo.pop(0)
        found, unknown = callers_of(n)
        if unknown or not found:
            chain = [n]
            while via[chain[-1]] is not None:
                chain.append(via[chain[-1]])
            return chain, unknown or "nothing calls it (an entry point, or never called)"
        for c in sorted(found):
            if c not in keep and c not in via:
                via[c] = n
                todo.append(c)
    return None


def classify(reach: dict[str, set[str]], direct: dict[str, set[str]], outside: dict[str, str | None]) -> dict:
    """What the plan and the check use, from the graph and outside_entry's verdicts (`outside`: {G with kept: the way
    in found, or None}): hidden (names with an ancestor), plan (plan ancestors), uncoverable ({G: kept(G)}, every way
    into G through kept(G)), expose ({G: the enabled functions none of which may be registered for G to be compared:
    its plan ancestors, and also kept(G) if G is uncoverable})."""
    anc = ancestors(reach)
    plan_anc = plan_ancestors(reach, direct)
    keep = kept(reach, direct)
    unc = {g: k for g, k in keep.items() if g in outside and outside[g] is None}
    return {"hidden": {n for n, a in anc.items() if a}, "plan": plan_anc, "uncoverable": unc,
            "expose": {g: (anc[g] if g in unc else plan_anc[g]) for g in anc}}


def _components(nodes: list[str], edges: dict[str, set[str]]) -> list[list[str]]:
    """Strongly connected components (Tarjan, iterative), in reverse topological order of the condensation."""
    index: dict[str, int] = {}
    low: dict[str, int] = {}
    on: set[str] = set()
    stack: list[str] = []
    out: list[list[str]] = []
    counter = 0
    for root in nodes:
        if root in index:
            continue
        work = [(root, iter(sorted(edges[root])))]
        index[root] = low[root] = counter
        counter += 1
        stack.append(root)
        on.add(root)
        while work:
            v, it = work[-1]
            advanced = False
            for w in it:
                if w not in index:
                    index[w] = low[w] = counter
                    counter += 1
                    stack.append(w)
                    on.add(w)
                    work.append((w, iter(sorted(edges[w]))))
                    advanced = True
                    break
                if w in on:
                    low[v] = min(low[v], index[w])
            if advanced:
                continue
            work.pop()
            if work:
                low[work[-1][0]] = min(low[work[-1][0]], low[v])
            if low[v] == index[v]:
                comp = []
                while True:
                    w = stack.pop()
                    on.discard(w)
                    comp.append(w)
                    if w == v:
                        break
                out.append(sorted(comp))
    return out


def plan(targets: set[str], anc: dict[str, set[str]]) -> list[list[str]]:
    """Groups of targets, one per extra executable, fewest possible when ancestry is transitive (module docstring)."""
    nodes = sorted(targets)
    # Edge a -> b: a hides b (a is an ancestor of b), both targets.
    edges = {a: {b for b in nodes if b != a and a in anc[b]} for a in nodes}
    comps = _components(nodes, edges)[::-1]          # topological order: ancestors first
    comp_of = {n: i for i, c in enumerate(comps) for n in c}
    preds: dict[int, set[int]] = {i: set() for i in range(len(comps))}
    for a in nodes:
        for b in edges[a]:
            if comp_of[a] != comp_of[b]:
                preds[comp_of[b]].add(comp_of[a])
    base: dict[int, int] = {}
    level: dict[str, int] = {}
    for i, c in enumerate(comps):
        base[i] = max((base[p] + len(comps[p]) for p in preds[i]), default=0)
        for rank, n in enumerate(c):
            level[n] = base[i] + rank
    groups: list[list[str]] = [[] for _ in range(max(level.values(), default=-1) + 1)]
    for n in nodes:
        groups[level[n]].append(n)
    return groups


def disabled_for(group: list[str], anc: dict[str, set[str]]) -> set[str]:
    out: set[str] = set()
    for g in group:
        out |= anc[g]
    return out


def conflicts(targets: set[str], anc: dict[str, set[str]]) -> dict[str, set[str]]:
    """Targets that cannot share an extra with each target: one disables the other."""
    return {a: {b for b in targets if b != a and (a in anc[b] or b in anc[a])} for a in targets}


def max_clique(targets: set[str], anc: dict[str, set[str]]) -> int:
    """Size of the largest set of targets pairwise in conflict (Bron-Kerbosch with pivot, exact): no plan has fewer
    extras. Small graphs only (tens of targets)."""
    adj = conflicts(targets, anc)
    best = 0

    def expand(r: int, p: set[str], x: set[str]) -> None:
        nonlocal best
        if not p and not x:
            best = max(best, r)
            return
        if r + len(p) <= best:
            return
        pivot = max(sorted(p | x), key=lambda u: len(adj[u] & p))
        for v in sorted(p - adj[pivot]):
            expand(r + 1, p & adj[v], x & adj[v])
            p = p - {v}
            x = x | {v}

    expand(0, set(targets), set())
    return best


def dsatur(targets: set[str], anc: dict[str, set[str]]) -> list[list[str]]:
    """Greedy colouring of the conflict graph (DSatur: most constrained target first, ties by degree then name)."""
    adj = conflicts(targets, anc)
    colour: dict[str, int] = {}
    while len(colour) < len(targets):
        left = sorted(t for t in targets if t not in colour)
        v = max(left, key=lambda u: (len({colour[w] for w in adj[u] if w in colour}), len(adj[u]), [-ord(c) for c in u]))
        used = {colour[w] for w in adj[v] if w in colour}
        colour[v] = next(c for c in range(len(targets)) if c not in used)
    groups: list[list[str]] = [[] for _ in range(max(colour.values(), default=-1) + 1)]
    for t in sorted(targets):
        groups[colour[t]].append(t)
    return groups


def best_plan(targets: set[str], anc: dict[str, set[str]]) -> tuple[list[list[str]], int]:
    """(groups, lower bound): the layered plan (ancestors first), or DSatur's if it needs fewer extras; the lower bound
    is the largest clique of conflicts, so a plan of that size is a minimum. Deterministic."""
    groups = plan(targets, anc)
    lower = max_clique(targets, anc)
    if len(groups) > lower:
        other = dsatur(targets, anc)
        if len(other) < len(groups):
            groups = other
    return groups, lower


def check_plan(groups: list[list[str]], targets: set[str], anc: dict[str, set[str]], direct: dict[str, set[str]],
               enabled: set[str]) -> list[str]:
    """Problems of a plan: a target in no group; a group that disables one of its own targets; a function left enabled
    whose original calls a disabled one directly (its decompiled GC_CALL would show as a call to address 0, gc_abi.h).
    Only a target whose ancestors include functions it reaches itself (a cycle) can be left in that position: any other
    caller of a disabled function is an ancestor of the same target, so disabled too."""
    problems = []
    covered = {g for group in groups for g in group}
    for t in sorted(targets - covered):
        problems.append(f"target {t} is in no extra executable")
    for k, group in enumerate(groups, 1):
        off = disabled_for(group, anc)
        for t in sorted(set(group) & off):
            problems.append(f"extra {k}: target {t} is disabled by the same executable")
        for e in sorted(enabled - off):
            hit = sorted(direct.get(e, set()) & off)
            if hit:
                problems.append(f"extra {k}: {e} stays enabled and calls disabled {', '.join(hit)} directly")
    return problems


def exposed(name: str, registered: set[str], anc: dict[str, set[str]]) -> bool:
    """`name` can be compared in an executable registering `registered`: it is built, and none of its ancestors is."""
    return name in registered and not (anc.get(name, set()) & registered)


# --- the game's graph ----------------------------------------------------------------------------------------------------

def closure(entry: int, scan, natives: frozenset[int], declared: dict,
            observed: dict[int, set[int]] | None = None) -> tuple[set[int], int]:
    """(addresses reached, unknown places) of the static closure of `entry`: the walk of
    tools/decomp_functions.py switching_reach (same order and rules), keeping what it reached. `observed`: targets
    the oracle saw at sites without a proof, followed while the site stays unknown.
    `scan(address)` gives the cached _local_scan of an address."""
    parent: dict[int, int | None] = {entry: None}
    queue = [entry]
    deferred: dict[int, int] = {}
    unknown: set[int] = set()
    unresolved: set[int] = set()
    while True:
        while queue:
            f = queue.pop(0)
            if f != entry and f in natives:
                continue  # native: its guest body does not run
            s = scan(f)
            for site in s.indirect:
                if site in declared and callable(declared[site]):
                    deferred[site] = f
                elif site in declared:
                    for c in declared[site]:
                        if c not in parent:
                            parent[c] = f
                            queue.append(c)
                else:
                    unknown.add(site)
                    for c in sorted((observed or {}).get(site, ())):
                        if c not in parent:
                            parent[c] = f
                            queue.append(c)
            unknown.update(s.outside)
            unresolved.update(s.unresolved)
            for c in sorted(s.callees):
                if c not in parent:
                    parent[c] = f
                    queue.append(c)
        for site, f in deferred.items():
            for c in declared[site](parent, entry) or ():
                if c not in parent:
                    parent[c] = f
                    queue.append(c)
        if not queue:
            break
    for site in deferred:
        if declared[site](parent, entry) is None:
            unknown.add(site)
    return set(parent), len(unknown) + len(unresolved)


def version_graph(game: str, game_cfg: dict, version: str) -> dict:
    """{"reach": {name: enabled names reached}, "partial": {name: unknown places}, "address": {name: entry}} of the
    enabled functions of `version`, from the extracted disc (generated/<game>/<ID>/manifest.json)."""
    import build  # noqa: E402  (tools/build.py: signature_scan, read-only here)
    import symbols as sy  # noqa: E402
    manifest = tc.GENERATED / game / version / "manifest.json"
    if not manifest.exists():
        raise SystemExit(f"{version}: not extracted ({manifest} missing)")
    disc_root = df.manifest_disc(manifest)
    dol = disc_root / game_cfg["code"]["dol"]
    layout = df._layout(game_cfg, disc_root)
    hooks = dict(build.signature_scan(dol, layout)["hooks"])
    entries = df.resolve(game_cfg, version, disc_root, layout)
    hooks.update({a: "decomp" for a, _ in entries})
    declared = df.indirect_call_targets(game_cfg, version, dol, layout)
    observed, _ = df.observed_call_targets(game_cfg, version, dol, allow_stale=True)
    # Code and proven jump tables as tools/build.py closure_reach gives them to switching_reach.
    ranges = list(sy.Image.from_dol(dol).ranges)
    sections = [(addr, len(blob), lambda: df.dol_memory(dol)) for addr, blob in ranges]
    rel_bases = set()
    for m in layout:
        for (_, addr, _, ex, blob) in m["sections"]:
            if ex and blob:
                ranges.append((addr, blob))
                rel_bases.add(addr)
                sections.append((addr, len(blob), lambda m=m: df.rel_memory(m["path"], m)))
    tables = df.ProvenTables(sections)
    followed = ("decomp", "game", "oracle-block", "oracle-call", "extra")  # switching_reach: walked through
    natives = frozenset(a for a, n in hooks.items() if n not in followed)
    cache: dict[int, object] = {}

    def scan(a: int):
        if a not in cache:
            cache[a] = df._local_scan(ranges, a, rel_bases, natives, tables)
        return cache[a]

    name_at = {a: f.name for a, f in entries}
    reach: dict[str, set[str]] = {}
    direct: dict[str, set[str]] = {}
    partial: dict[str, int] = {}
    for a, f in entries:
        reached, unknown = closure(a, scan, natives, declared, observed)
        reach[f.name] = {name_at[x] for x in reached if x in name_at and (x != a or a in scan(a).callees)}
        # Direct calls and tail branches of the original: the decompiled version makes them with GC_CALL
        # (gc::abi::call<&Fn>), which needs Fn registered in the build; a call through a pointer (call_address) or
        # through other guest code reaches the guest address of a disabled function and is fine.
        direct[f.name] = {name_at[x] for x in scan(a).callees if x in name_at and x != a}
        if unknown:
            partial[f.name] = unknown
    address = {f.name: a for a, f in entries}
    # Ways into the functions that keep a direct callee enabled (a cycle): whole-program callers, only when needed.
    outside: dict[str, str | None] = {}
    keep = kept(reach, direct)
    if keep:
        import gcimage  # noqa: E402
        import rtti_scan  # noqa: E402
        rel_base = game_cfg.get("recomp", {}).get("rel_base", gcimage.DEFAULT_REL_BASE)
        prog = gcimage.Program.load(dol, [m["path"] for m in layout], int(str(rel_base), 0))
        index = df.ProgramIndex(game_cfg, version, prog, rtti_scan.sda_bases(prog))
        # gcimage places each REL section at its own address (the code section at the module base), the graph at
        # rel_layout's (base + the section's file offset): (graph start, graph end, gcimage - graph) per code section.
        shifts = [(a, a + len(blob), prog.modules[m["id"]].sections[i].addr - a)
                  for m in layout for (i, a, _, ex, blob) in m["sections"] if ex and blob]

        def to_index(a: int) -> int:
            return next((a + d for lo, hi, d in shifts if lo <= a < hi), a)

        def from_index(a: int) -> int:
            return next((a - d for lo, hi, d in shifts if lo + d <= a < hi + d), a)

        rel_bounds = [(a, a + f.size_in(version)) for a, f in entries if f.module != "dol"]  # ProgramIndex knows the DOL's only

        def function_of(at: int) -> int | None:
            return next((lo for lo, hi in rel_bounds if lo <= at < hi), None) or index.function_of(at)

        def callers_of(n: int) -> tuple[set[int], str | None]:
            if index.address_taken(to_index(n)):
                return set(), f"the address of {n:08X} is taken"
            out = set()
            for site in index.calls.get(to_index(n), []) + index.tail_jumps(to_index(n)):
                site = from_index(site)
                c = function_of(site)
                if c is None:
                    return set(), f"{n:08X} is called from {site:08X}, outside the known functions"
                if c != n and c not in natives:  # a native's guest body does not run
                    out.add(c)
            return out, None

        for g, k in sorted(keep.items()):
            found = outside_entry(address[g], {address[x] for x in k}, callers_of)
            outside[g] = None if found is None else " <- ".join(
                f"{name_at.get(x, '')}{'@' if x in name_at else ''}{x:08X}" for x in reversed(found[0])) + f": {found[1]}"
    return {"reach": reach, "direct": direct, "partial": partial, "address": address, "outside": outside}


# --- tables, sources, commands -------------------------------------------------------------------------------------------

def game_config(game: str, table: str | None, indirect: str | None, enable: list[str]) -> dict:
    cfg = tc.load_game(game)
    d = dict(cfg.get("decomp", {}))
    if table:
        d["functions"] = str(Path(table).resolve())
    if indirect:
        d["indirect_calls"] = str(Path(indirect).resolve())
    cfg = dict(cfg, decomp=d)
    if enable:
        cfg["_decomp_enable"] = list(enable)
    return cfg


def excluded_sources(game_cfg: dict, enabled: set[str]) -> list[str]:
    """Sources a build with `enabled` leaves out: tools/build.py decomp_excluded_sources (re-implemented read-only:
    every compiled source whose GC_DECOMP_EXPORT names are all rows not enabled)."""
    import build  # noqa: E402
    import decomp_common  # noqa: E402
    rows = {f.name for f in df.read_table(game_cfg)}
    src = game_cfg["_dir"] / "decomp" / "src"
    out = []
    for path in decomp_common.compiled_sources(src):
        names = build.DECOMP_EXPORT.findall(path.read_text(encoding="utf-8"))
        if names and all(n in rows and n not in enabled for n in names):
            out.append(path.relative_to(game_cfg["_dir"]).as_posix())
    return out


def table_text(path: Path, columns: dict[str, str], oracle_columns: list[str], disabled: set[str]) -> str:
    """The functions table with the rows of `disabled` set to status disabled and their oracle columns to "-"."""
    lines = path.read_text(encoding="utf-8").splitlines(keepends=True)
    header = None
    out = []
    for raw in lines:
        if not raw.strip() or raw.startswith("#"):
            out.append(raw)
            continue
        end = raw[len(raw.rstrip("\r\n")):]
        cells = raw.rstrip("\r\n").split("\t")
        if header is None:
            header = cells
            out.append(raw)
            continue
        if cells[header.index("name")] in disabled:
            cells[header.index("status")] = "disabled"
            for c in oracle_columns:
                cells[header.index(c)] = "-"
        out.append("\t".join(cells) + end)
    return "".join(out)


def read_labels(bench: Path, game: str, labels: list[str], versions: list[str], rows: list,
                kinds: dict[str, str]) -> tuple[dict, dict[str, list[str]]]:
    """({label: {version: None (no folder), or {"registered": names, "compared": {name: calls and synthetic cases}}}},
    {label: problems}) of stored oracle results, read with the arguments of tools/decomp_oracle.py cmd_report: the
    current hashes of the checkout, the addresses of the table, each label against the functions its own executable
    registers."""
    import decomp_oracle as do  # noqa: E402
    cfg = tc.load_game(game)
    current = {"sources": df.oracle_sources_hash(cfg), "synthetic": do.synthetic_hash(cfg),
               "synthetic_content": do.synthetic_content_hash(cfg)}
    out: dict = {label: {} for label in labels}
    problems: dict[str, list[str]] = {}
    for label in labels:
        for v in versions:
            addresses = {f.name: f.addresses[v] for f in rows if f.module == "dol" and f.addresses.get(v) is not None}
            registered: dict = {}
            agg, found = do.read_results(bench, game, [label], v, current, None, addresses, kinds, None, registered,
                                         allow_absent=True)
            if found:
                problems.setdefault(label, []).extend(found)
            names = registered.get(label)
            out[label][v] = None if names is None else {
                "registered": set(names),
                "compared": {n: a["compared"] + a["synthetic_compared"] for n, a in agg.items()}}
    return out, problems


# --- main --------------------------------------------------------------------------------------------------------------------

def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0],
                                 epilog=__doc__[__doc__.index("Usage:"):],
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--game")
    ap.add_argument("--versions", help="comma-separated (default: every version of game.toml)")
    ap.add_argument("--table", help="functions table to plan for (default: the one of game.toml)")
    ap.add_argument("--indirect-calls", help="declared indirect calls table (default: the one of game.toml)")
    ap.add_argument("--decomp-enable", default="", metavar="NAME,...",
                    help="rows the main oracle executable enables with tools/build.py --decomp-enable")
    ap.add_argument("--targets", default="", metavar="NAME,...",
                    help="plan only for these functions (default: every enabled function a decompiled caller hides)")
    ap.add_argument("--main-label", help="drop the targets this label (main executable) compared at least once")
    ap.add_argument("--check-label", metavar="L1,L2,...",
                    help="check that the stored results of these labels compared every target")
    ap.add_argument("--bench-root", help="checkout holding tests/<game>/oracle (default: the main checkout)")
    ap.add_argument("--tag", default="TAG", help="tag of the main executable; extras are <tag>x1, <tag>x2, ...")
    ap.add_argument("--write-tables", metavar="DIR", help="write the table of each extra there (functions-x<k>.tsv)")
    ap.add_argument("--json", metavar="FILE", help="write the plan (or the check) as JSON")
    args = ap.parse_args()

    import decomp_common as dc  # noqa: E402
    import decomp_oracle as do  # noqa: E402
    game = do.game_name(args.game)
    enable = [n for n in args.decomp_enable.split(",") if n]
    game_cfg = game_config(game, args.table, args.indirect_calls, enable)
    versions = do.versions_of(game_cfg, args.versions)
    rows = df.read_table(game_cfg)
    enabled = {f.name for f in rows if f.enabled}
    wanted = {n for n in args.targets.split(",") if n}
    unknown = sorted(wanted - {f.name for f in rows})
    if unknown:
        print(f"refused: --targets not in the table: {', '.join(unknown)}", file=sys.stderr)
        return 2
    bench = Path(args.bench_root).resolve() if args.bench_root else do.main_checkout()
    kinds = {f.name: f.kind for f in rows}
    labels = [x for x in (args.check_label or "").split(",") if x]
    named = sorted({*labels, *filter(None, [args.main_label])})
    results, refused = read_labels(bench, game, named, versions, rows, kinds) if named else ({}, {})
    for label, found in refused.items():
        print(f"refused: label {label} is no evidence for the current code (rule of tools/decomp_oracle.py report): "
              f"{found[0]}{f' (and {len(found) - 1} more)' if len(found) > 1 else ''}", file=sys.stderr)
    if refused:
        return 2

    graphs = {v: version_graph(game, game_cfg, v) for v in versions}
    report: dict = {"game": game, "table": str(df.config(game_cfg)[0]), "enabled": len(enabled), "versions": {}}
    status = 0
    anc_all: dict[str, set[str]] = {n: set() for n in enabled}
    expose_all: dict[str, set[str]] = {n: set() for n in enabled}
    direct_all: dict[str, set[str]] = {n: set() for n in enabled}
    targets_all: set[str] = set()
    classes = {v: classify(graphs[v]["reach"], graphs[v]["direct"], graphs[v]["outside"]) for v in versions}
    for v in versions:
        g = graphs[v]
        cl = classes[v]
        hidden, anc, unc = cl["hidden"], cl["plan"], cl["uncoverable"]
        cycle_only = sorted(n for n in hidden if not anc[n] and n not in unc)
        targets = {n for n in hidden if anc[n] and n not in unc and (not wanted or n in wanted)}
        uncoverable = {n for n in unc if not wanted or n in wanted}
        compared_main: dict[str, int] = {}
        if args.main_label:
            compared_main = (results[args.main_label][v] or {"compared": {}})["compared"]
            targets = {t for t in targets if not compared_main.get(t)}
            uncoverable = {t for t in uncoverable if not compared_main.get(t)}
        groups, lower = best_plan(targets, anc)
        problems = check_plan(groups, targets, anc, g["direct"], enabled)
        for n in enabled:
            anc_all[n] |= anc.get(n, set())
            expose_all[n] |= cl["expose"].get(n, set())
            direct_all[n] |= g["direct"].get(n, set())
        targets_all |= targets
        report["versions"][v] = {
            "hidden": sorted(hidden), "cycle_only": cycle_only, "targets": sorted(targets), "extras": groups, "lower_bound": lower,
            "optimal": len(groups) == lower,
            "partial_closures": g["partial"], "problems": problems,
            "wanted_not_hidden": sorted(wanted - hidden) if wanted else [],
            "ancestors": {t: sorted(anc[t]) for t in sorted(targets)},
            "entered_from_outside": {n: w for n, w in sorted(g["outside"].items()) if w is not None},
            "uncoverable": {t: {"kept": sorted(unc[t]), "ancestors": sorted(cl["expose"][t])} for t in sorted(uncoverable)},
            "main_compared": {t: compared_main.get(t, 0) for t in sorted(hidden)} if args.main_label else None}
        if problems or uncoverable:
            status = 1
    # One table per extra serves every version (one status column): the plan of the union of the versions' ancestors.
    groups, _ = best_plan(targets_all, anc_all)
    problems = check_plan(groups, targets_all, anc_all, direct_all, enabled)
    if problems:
        status = 1
    same = all(report["versions"][v]["extras"] == groups for v in versions)
    extras = []
    path, columns = df.config(game_cfg)
    oracle_cols = list(dc.oracle_columns(game_cfg.get("decomp", {})).values())
    main_out = set(excluded_sources(game_cfg, enabled))
    installed = df.config(tc.load_game(game))[0]  # the table tools/build.py reads
    report["installed_table"] = installed.relative_to(tc.ROOT).as_posix()
    for k, group in enumerate(groups, 1):
        off = disabled_for(group, anc_all)
        left = enabled - off
        also = sorted(n for n in enabled - set(group) - off
                      if anc_all[n] and not (expose_all[n] & left))
        extra = {"tag": f"{args.tag}x{k}", "targets": group, "disable": sorted(off), "also_exposed": also,
                 "enabled": len(left), "excluded_sources": sorted(set(excluded_sources(game_cfg, left)) - main_out),
                 "decomp_enable": [n for n in enable if n not in off]}
        if args.write_tables:
            out = Path(args.write_tables) / f"functions-x{k}.tsv"
            out.parent.mkdir(parents=True, exist_ok=True)
            out.write_text(table_text(path, columns, oracle_cols, off), encoding="utf-8", newline="")
            extra["table_file"] = str(out.resolve())
        extras.append(extra)
    report["plan"] = {"extras": extras, "same_in_every_version": same, "problems": problems}

    if args.check_label:
        report["check"] = {}
        for v in versions:
            hidden, anc, unc = classes[v]["hidden"], classes[v]["expose"], classes[v]["uncoverable"]
            targets = (hidden & wanted) if wanted else hidden
            per_label = {lb: ({"absent": True} if results[lb][v] is None else
                              dict(results[lb][v], disabled=sorted(enabled - results[lb][v]["registered"])))
                         for lb in labels}
            rows_out = {}
            for t in sorted(targets):
                exp = [lb for lb, d in per_label.items() if not d.get("absent") and exposed(t, d["registered"], anc)]
                cmp_ = {lb: d["compared"].get(t, 0) for lb, d in per_label.items()
                        if not d.get("absent") and d["compared"].get(t, 0)}
                state = "compared" if cmp_ else ("exposed_not_reached" if exp else "never_exposed")
                rows_out[t] = {"state": state, "exposed_in": exp, "compared_in": cmp_, "uncoverable": t in unc,
                               "hidden_in": [lb for lb, d in per_label.items() if not d.get("absent")
                                             and t in d["registered"] and lb not in exp],
                               "ancestors": sorted(anc[t])}
                if state != "compared":
                    status = max(status, 1)
            report["check"][v] = {
                "labels": {lb: ({"absent": True} if d.get("absent") else
                                {"disabled": d["disabled"],
                                 "exposes": sorted(t for t in targets if exposed(t, d["registered"], anc))})
                           for lb, d in per_label.items()},
                "targets": rows_out}

    print_report(report, args)
    if args.json:
        Path(args.json).write_text(json.dumps(report, indent=1, sort_keys=True, default=sorted), encoding="utf-8")
    return status


def print_report(r: dict, args) -> None:
    print(f"{r['game']}: {r['enabled']} enabled functions ({r['table']})")
    for v, d in r["versions"].items():
        print(f"  {v}: {len(d['hidden'])} hidden by a decompiled caller, {len(d['uncoverable'])} uncoverable, "
              f"{len(d['targets'])} targets -> "
              f"{len(d['extras'])} extra executable(s); largest set of targets in mutual conflict {d['lower_bound']}"
              f"{' (optimal)' if d['optimal'] else ' (NOT proven optimal)'}")
        if d["cycle_only"]:
            print(f"    hidden only by functions they call directly (a cycle; not planned, compared on the way in that "
                  f"avoids them [hypothesis until --check-label]): {', '.join(d['cycle_only'])}")
        for n in d["cycle_only"]:
            print(f"      {n}: way in {d['entered_from_outside'].get(n, '-')}")
        for t, x in d["uncoverable"].items():
            print(f"    UNCOVERABLE {t}: every way in passes through {', '.join(x['kept'])}, which it calls directly "
                  f"(kept enabled): never compared, and no extra can expose it")
        if d["partial_closures"]:
            print(f"    partial closures (may hide more): {', '.join(sorted(d['partial_closures']))}")
        if d["wanted_not_hidden"]:
            print(f"    --targets not hidden by any enabled caller: {', '.join(d['wanted_not_hidden'])}")
        for p in d["problems"]:
            print(f"    PROBLEM {p}")
    p = r["plan"]
    print(f"Plan ({'identical in every version' if p['same_in_every_version'] else 'union of the versions: plans differ'}"
          f"): main executable {args.tag} (every row as in the table) + {len(p['extras'])} extra(s)")
    for x in p["extras"]:
        print(f"  {x['tag']}: makes comparable {', '.join(x['targets'])}")
        print(f"    disables {len(x['disable'])}: {', '.join(x['disable'])}")
        if x["also_exposed"]:
            print(f"    also exposes (not targets): {', '.join(x['also_exposed'])}")
        if x["excluded_sources"]:
            print(f"    sources left out (besides those of the main executable): {', '.join(x['excluded_sources'])}")
    for q in p["problems"]:
        print(f"  PROBLEM {q}")
    if p["extras"]:
        print("Commands (not run; from the checkout root, one extra at a time"
              f"{'' if args.write_tables else '; <DIR>: give --write-tables DIR to write the tables'}):")
        for k, x in enumerate(p["extras"], 1):
            table = x.get("table_file", f"<DIR>/functions-x{k}.tsv")
            enable = f" --decomp-enable {','.join(x['decomp_enable'])}" if x["decomp_enable"] else ""
            print(f"  cp \"{table}\" {r['installed_table']}")
            for v in r["versions"]:
                print(f"  py -3 tools/build.py --version {v} --tag {x['tag']} --pgo off --oracle{enable} {r['game']}")
            print(f"  git checkout -- {r['installed_table']}")
            print(f"  py -3 tools/decomp_oracle.py --game {r['game']} run --exe "
                  f"\"build/{r['game']}-{{version}}-Release-{x['tag']}/bin/{r['game']}.exe\" --label {x['tag']}-o1")
    for v, c in r.get("check", {}).items():
        print(f"Check {v}:")
        for lb, d in c["labels"].items():
            if d.get("absent"):
                print(f"  {lb}: no results for {v}")
                continue
            print(f"  {lb}: disables {len(d['disabled'])} of the table's enabled rows; exposes "
                  f"{', '.join(d['exposes']) or 'no target'}")
        missing = {t: x for t, x in c["targets"].items() if x["state"] != "compared"}
        print(f"  targets: {len(c['targets'])}, compared at least once: {len(c['targets']) - len(missing)}")
        if missing:
            print(f"  never compared: {', '.join(t + (' (UNCOVERABLE)' if x['uncoverable'] else '') for t, x in missing.items())}")
        for t, x in c["targets"].items():
            where = ", ".join(f"{lb} {n}" for lb, n in x["compared_in"].items()) or "-"
            print(f"    {x['state']:20s} {t}: compared in {where}; exposed in {', '.join(x['exposed_in']) or '-'}"
                  f"{' (UNCOVERABLE)' if x['uncoverable'] else ''}")


if __name__ == "__main__":
    sys.exit(main())
