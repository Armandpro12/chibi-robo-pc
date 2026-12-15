"""Cost by path of decompiled functions (generic; no game here): graph of an original's conditional branches with the
guest cycles DolRecomp charges along each edge.

Why: on the cycle clock a decompiled function is charged the guest cycles its recompiled original would have spent
(runtime/core/decomp/gc_abi.h, "Guest time"). When that cost depends on the original's path, a mean is exact only on
average; runtime/core/decomp/gc_path.h charges instead the cycles of the path the decompiled code marks. This tool
makes the graph that walk follows, from two sources and never by hand:

  * the original's instructions (its words in the disc image): the conditional branches and where each path goes;
  * the code DolRecomp generated for it (the recompiler folder of the build): the charge of each cost group, the
    `ctx->downcount -= N;` that follows the `label_<address>:` of the group's head. Cycles are charged only there
    (DolRecomp src/backend/emitter.c, emit_group_charge), so the cycles of a path are the sum of the charges of the
    instructions it runs.

Graph: an entry edge, then one node per conditional branch reached (bc, bclr), each with a "taken" and a "not taken"
edge: the cycles charged until the next conditional branch, and that branch's index or RETURN (blr, a taken bclr, a
tail branch out of the function). Unconditional branches inside the function are followed; a call (bl, bctrl) goes
on to the next instruction (the callee is charged where it runs: the cost is exclusive, as the oracle measures it).
The bctr of a proven jump table (tools/decomp_functions.py jump_analysis, given by FunctionWords or `tables`) becomes
one node per entry but the last, at the bctr's address, each asking "is it this entry?": `taken` goes to that case,
`not_taken` to the next node, the last node's to the last entry (gc::path::jump_table walks them; the graph format is
the same). DolRecomp's bctr leaves its chunk through the dispatcher, without a charge: a case runs from the target's
label, with the charges from there on. Refused (ValueError): any other indirect jump (bcctr without link), a
conditional call, rfi, a straight-line loop, a path that runs off the end of the function, an instruction absent from
the generated code.

Outlined loops: DolRecomp moves a straight loop (no end of block before its backward b/bc, loads, stores and
arithmetic only) into `static void loop_<head>(CPUState*)` (src/backend/c_cfg.c c_function_cfg_build, `loop_ends`;
src/backend/emitter.c emit_counted_loop). That function charges once per turn, at the head only (emit_group_charge of
the head's group: the cycles up to the next leader); the function's own `label_<head>:` calls it without a charge
(emit_function, `continue` after the call), and its body after the head keeps its own labels and charges, run only
when a branch enters the loop past its head (a `for` tested at the bottom: `b` to the test). So the graph follows the
loop as part of the function, an instruction of the loop being charged as the path runs it: from the head, the head's
charge of `loop_<head>` and nothing else to the backward branch; entered past the head, the charges of the function's
labels. The backward branch is a node like any other (taken: a turn from the head).

Call sites (issue #68): the graph also lists the original's reachable call sites (bl, bcl, bcctrl, and the branches
out of the function: tail calls), each with its target (0 for bcctrl), the cycles charged after it until the next
conditional branch or the return (`after`, 0 for a tail call) and that branch (`next`), and the edge it lies on: the
conditional branch whose outcome starts the edge (`from_node`, ENTRY for the entry edge) and that outcome (`taken`).
A call instruction on several edges (code after a join) has one entry per edge. The gateway matches a guest call of
the decompiled code by its target and the walk's current edge, and charges before it the walk's cycles minus `after`:
the original's cycles up to the call instruction (runtime/core/decomp/gc_path.h). Matching by the next branch alone
was wrong when two calls of one target on two edges join the same branch with different `after` (review of issue
#68). A call site whose continuation cannot be followed (it runs off the function: a call that does not return at
its end) has no entry, and a call there has no known prefix.

Usage (diagnostic): py -3 tools/decomp_path_cost.py <game> --version <ID> [--function NAME ...]
prints, for each enabled function of the game's table, its constant cost or its graph (path-dependent).
       py -3 tools/decomp_path_cost.py <game> --version <ID> --address HEX --size HEX [--module NAME]
does the same for any function, in the table or not (--module: a REL, the address being the offset in its code).
"""

from __future__ import annotations

import argparse
import re
import sys
from dataclasses import dataclass, field
from pathlib import Path

RETURN = 0xFFFFFFFF  # gc_path.h path_return
ENTRY = 0xFFFFFFFF   # gc_path.h path_entry: Call.from_node of a call on the entry edge

LABEL = re.compile(r"^label_([0-9A-F]{8}):")
CHARGE = re.compile(r"ctx->downcount -= (\d+);")
COMMENT = re.compile(r"^\s*// ([0-9A-F]{8}): ")
OUTLINED_LOOP = re.compile(r"^static void loop_([0-9A-F]{8})\(")
CHUNK_BASE = re.compile(r"_([0-9A-F]{8})\.c$")


@dataclass
class Edge:
    cycles: int
    next: int  # node index or RETURN


@dataclass
class Node:
    address: int
    taken: Edge
    not_taken: Edge


@dataclass
class Call:
    address: int
    target: int  # 0: indirect (bcctrl)
    after: int   # cycles charged after the call instruction until `next`
    next: int    # node index or RETURN
    from_node: int = ENTRY  # the edge the call lies on: node whose outcome starts it, or ENTRY
    taken: bool = False     # that outcome (False for the entry edge)


class Charges(dict):
    """{instruction address: cycles charged at its label} (GeneratedCode.charges), with `outlined_loops` {head address:
    address of its backward branch}: the loops DolRecomp ran in a `loop_<head>` function (module doc), and
    `file_starts`: the instructions after the entry where the function goes on in another generated file (each heads a
    cost group there, which its instructions do not show: the oracle is given them, tools/build.py)."""

    def __init__(self, *args, outlined_loops: dict[int, int] | None = None, **kwargs):
        super().__init__(*args, **kwargs)
        self.outlined_loops = dict(outlined_loops or {})
        self.file_starts: list[int] = []


@dataclass
class Graph:
    address: int
    entry: Edge
    nodes: list[Node] = field(default_factory=list)
    calls: list[Call] = field(default_factory=list)
    call_errors: list[str] = field(default_factory=list)  # call sites without entry (continuation not followed)

    def has_cycle(self) -> bool:
        state = [0] * len(self.nodes)  # 0 unseen, 1 on the stack, 2 done

        def visit(i: int) -> bool:
            state[i] = 1
            for e in (self.nodes[i].taken, self.nodes[i].not_taken):
                if e.next != RETURN and (state[e.next] == 1 or (state[e.next] == 0 and visit(e.next))):
                    return True
            state[i] = 2
            return False

        return any(state[i] == 0 and visit(i) for i in range(len(self.nodes)))

    def totals(self) -> set[int]:
        """Distinct costs of the paths from the entry to a return (acyclic graph only)."""
        memo: dict[int, set[int]] = {}

        def from_node(i: int) -> set[int]:
            if i == RETURN:
                return {0}
            if i not in memo:
                memo[i] = {e.cycles + t for e in (self.nodes[i].taken, self.nodes[i].not_taken)
                           for t in from_node(e.next)}
            return memo[i]

        return {self.entry.cycles + t for t in from_node(self.entry.next)}

    def constant(self) -> int | None:
        """The cost of every path when they all cost the same (no loop, one total), else None (path-dependent)."""
        if self.has_cycle():
            return None
        t = self.totals()
        return next(iter(t)) if len(t) == 1 else None

    def walk(self, outcomes: list[bool]) -> int | None:
        """Cycles of the path given by the outcomes of its conditional branches, None if they do not end on a return
        (the walk of gc_path.h, for tests)."""
        cycles, node = self.entry.cycles, self.entry.next
        for taken in outcomes:
            if node == RETURN:
                return None
            e = self.nodes[node].taken if taken else self.nodes[node].not_taken
            cycles += e.cycles
            node = e.next
        return cycles if node == RETURN else None

    def prefix(self, outcomes: list[bool], target: int) -> int | None:
        """Cycles charged before the first guest call to `target` on the walk's edge, the outcomes of the conditional
        branches before it being `outcomes`: the call site of that target and edge with the largest `after` (the
        first one in the original's order), as gc_abi.cpp match_call_site / call_prefix (for tests); None if no call
        site of the target lies on the walk's edge."""
        cycles, node = self.entry.cycles, self.entry.next
        edge = (ENTRY, False)
        for taken in outcomes:
            if node == RETURN:
                return None
            e = self.nodes[node].taken if taken else self.nodes[node].not_taken
            edge = (node, taken)
            cycles += e.cycles
            node = e.next
        best = None
        for c in self.calls:
            if (c.from_node, c.taken) == edge and c.next == node and c.target in (target, 0):
                if best is None or c.after > best.after:
                    best = c
        return None if best is None else cycles - best.after


def _signed(value: int, bits: int) -> int:
    return value - (1 << bits) if value & (1 << (bits - 1)) else value


def _target(word: int, at: int) -> int:
    if word >> 26 == 18:
        off = _signed(word & 0x03FFFFFC, 26)
    else:
        off = _signed(word & 0xFFFC, 16)
    return (off & 0xFFFFFFFF) if (word & 2) else (at + off) & 0xFFFFFFFF


def build_graph(words: list[int], address: int, charges: dict[int, int],
                tables: dict[int, tuple[int, ...]] | None = None,
                loops: dict[int, int] | None = None) -> Graph:
    """Graph of the function whose instructions are `words` (starting at `address`), with the cycle charges of its
    cost-group heads (`charges`: {instruction address: N}). `tables`: {bctr: targets by index}, by default those of
    `words` when it is a FunctionWords. `loops`: {head: backward branch} of the loops DolRecomp outlined, by default
    those of `charges` when it is a Charges. ValueError if the code is not supported (module doc)."""
    n = len(words)
    end = address + 4 * n
    tables = getattr(words, "jump_tables", {}) if tables is None else tables
    refusals = getattr(words, "jump_refusals", {})
    loops = getattr(charges, "outlined_loops", {}) if loops is None else loops

    def inside(t: int) -> bool:
        return address <= t < end and (t - address) % 4 == 0

    loop_last: dict[int, int] = {}  # head index -> index of the backward branch, for the loops of this function
    for head, back in loops.items():
        if not (inside(head) and inside(back) and head < back):
            continue  # another function's loop (charges of a wider range)
        w = words[(back - address) // 4]
        if w >> 26 not in (16, 18) or w & 1 or _target(w, back) != head:
            raise ValueError(f"{head:08X}: DolRecomp's loop_{head:08X} does not end on a branch back to its head")
        loop_last[(head - address) // 4] = (back - address) // 4

    # Kind of each instruction: ("go", index) straight or unconditional branch; ("ret",) end of the path;
    # ("cond", taken target index or None for a return or a tail branch); ("jump", target indexes by entry).
    kinds: list[tuple] = []
    for i, w in enumerate(words):
        at = address + 4 * i
        op, lk = w >> 26, w & 1
        always = ((w >> 21) & 0x14) == 0x14
        if op == 18:
            t = _target(w, at)
            if lk:
                kinds.append(("go", i + 1))
            elif inside(t):
                kinds.append(("go", (t - address) // 4))
            else:
                kinds.append(("ret",))  # tail branch to another function
        elif op == 16:
            t = _target(w, at)
            if lk:
                if not always:
                    raise ValueError(f"{at:08X}: conditional call (bcl) not supported")
                kinds.append(("go", i + 1))
            elif always:
                kinds.append(("go", (t - address) // 4) if inside(t) else ("ret",))
            else:
                kinds.append(("cond", (t - address) // 4 if inside(t) else None))
        elif op == 19 and ((w >> 1) & 0x3FF) == 16:  # bclr
            if lk:
                raise ValueError(f"{at:08X}: bclrl not supported")
            kinds.append(("ret",) if always else ("cond", None))
        elif op == 19 and ((w >> 1) & 0x3FF) == 528:  # bcctr
            if not lk and at in tables:
                cases = tuple((t - address) // 4 for t in tables[at])
                kinds.append(("jump", cases) if len(cases) > 1 else ("go", cases[0]))
                continue
            if not lk:
                why = f": {refusals[at]}" if at in refusals else ""
                raise ValueError(f"{at:08X}: indirect jump (bcctr) not supported{why}")
            if not always:
                raise ValueError(f"{at:08X}: conditional call (bcctrl) not supported")
            kinds.append(("go", i + 1))
        elif op == 19 and ((w >> 1) & 0x3FF) == 50:
            raise ValueError(f"{at:08X}: rfi not supported")
        else:
            kinds.append(("go", i + 1))

    graph = Graph(address, Edge(0, RETURN))
    index: dict[tuple[int, int], int] = {}  # (instruction, entry of its jump table, 0 otherwise) -> node
    todo: list[tuple[int, int]] = []
    reached: set[int] = set()  # instructions on some path from the entry

    def node_of(i: int, entry: int = 0) -> int:
        if (i, entry) not in index:
            index[(i, entry)] = len(graph.nodes)
            graph.nodes.append(Node(address + 4 * i, Edge(0, RETURN), Edge(0, RETURN)))
            todo.append((i, entry))
        return index[(i, entry)]

    def follow(i: int, path: list[int] | None = None) -> Edge:
        """Edge from instruction i; `path` receives the indices of the instructions it runs, in order."""
        cycles, seen = 0, set()
        turn = (-1, -1)  # (head, backward branch) of the outlined loop this edge runs from its head, else (-1, -1)
        while True:
            if not 0 <= i < n:
                raise ValueError(f"{address:08X}: a path runs off the end of the function")
            if i in seen:
                raise ValueError(f"{address + 4 * i:08X}: loop without a conditional branch")
            seen.add(i)
            reached.add(i)
            if path is not None:
                path.append(i)
            if i in loop_last:
                turn = (i, loop_last[i])
            elif not turn[0] < i <= turn[1]:
                turn = (-1, -1)
            # Inside loop_<head>, past the head: no charge (the head's charge covers the turn, module doc).
            cycles += 0 if turn[0] < i <= turn[1] else charges.get(address + 4 * i, 0)
            k = kinds[i]
            if k[0] == "go":
                i = k[1]
            elif k[0] == "ret":
                return Edge(cycles, RETURN)
            else:
                return Edge(cycles, node_of(i))

    # The instructions each edge runs, keyed by the edge (from_node, taken): its call sites lie on it.
    edge_paths: dict[tuple[int, bool], list[int]] = {(ENTRY, False): []}
    graph.entry = follow(0, edge_paths[(ENTRY, False)])
    while todo:
        i, entry = todo.pop()
        k = index[(i, entry)]
        node = graph.nodes[k]
        target = kinds[i][1]
        edge_paths[(k, True)] = []
        edge_paths[(k, False)] = []
        if kinds[i][0] == "jump":
            node.taken = follow(target[entry], edge_paths[(k, True)])
            more = entry + 2 < len(target)
            node.not_taken = (Edge(0, node_of(i, entry + 1)) if more
                              else follow(target[-1], edge_paths[(k, False)]))
            continue
        node.taken = follow(target, edge_paths[(k, True)]) if target is not None else Edge(0, RETURN)
        node.not_taken = follow(i + 1, edge_paths[(k, False)])
    edges_of: dict[int, list[tuple[int, bool]]] = {}
    for key in sorted(edge_paths):
        for j in edge_paths[key]:
            edges_of.setdefault(j, []).append(key)
    # Call sites of the reachable code (module doc), one entry per edge they lie on. Every instruction after a
    # reachable call is reachable, and so is the conditional branch its continuation reaches: following it adds no
    # node.
    nodes_before = len(graph.nodes)
    for i in sorted(reached):
        w = words[i]
        at = address + 4 * i
        op, lk = w >> 26, w & 1
        always = ((w >> 21) & 0x14) == 0x14
        xo = (w >> 1) & 0x3FF
        if op == 18 or op == 16:
            t = _target(w, at)
            if not lk and inside(t):
                continue  # a branch inside the function
            if not lk:
                # A branch out of the function (tail call), conditional or not: the path ends there. A conditional
                # one is the taken edge of its own node; an unconditional one ends the edges that run it.
                on = [(index[(i, 0)], True)] if op == 16 and not always else edges_of.get(i, [])
                for f, tk in on:
                    graph.calls.append(Call(at, t, 0, RETURN, f, tk))
                continue
            target = t
        elif op == 19 and xo == 528 and lk:
            target = 0
        else:
            continue
        try:
            e = follow(i + 1)
        except ValueError as exc:
            graph.call_errors.append(f"{at:08X}: {exc}")
            continue
        for f, tk in edges_of.get(i, []):
            graph.calls.append(Call(at, target, e.cycles, e.next, f, tk))
    if len(graph.nodes) != nodes_before:
        raise ValueError(f"{address:08X}: a call's continuation reached an unknown conditional branch")
    return graph


class GeneratedCode:
    """Cost-group charges of the code DolRecomp generated in a recompiler folder (tools/build.py recomp_dir):
    `charges(address, size)` -> {head address: N} for [address, address + size)."""

    def __init__(self, recomp_dir: Path):
        self.files = sorted(recomp_dir.rglob("*.c"))
        if not self.files:
            raise ValueError(f"{recomp_dir}: no generated code")
        self._parsed: dict[Path, tuple[dict[int, int], set[int], set[int]]] = {}

    def _parse(self, path: Path) -> tuple[dict[int, int], set[int], dict[int, int]]:
        if path not in self._parsed:
            charges: dict[int, int] = {}
            seen: set[int] = set()
            outlined: dict[int, int] = {}  # loop_<head> -> its last instruction (the backward branch)
            loop = None  # head of the loop_ function being read
            cur = None
            for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
                m = LABEL.match(line)
                if m:
                    cur = int(m.group(1), 16)
                    if loop is not None and cur != loop:
                        raise ValueError(f"{path.name}: label_{cur:08X} inside loop_{loop:08X}")
                    continue
                m = OUTLINED_LOOP.match(line)
                if m:
                    loop = int(m.group(1), 16)
                    outlined[loop] = loop
                    continue
                if loop is not None and line.startswith("}"):
                    loop = None
                    continue
                m = COMMENT.match(line)
                if m:
                    seen.add(int(m.group(1), 16))
                    if loop is not None:
                        outlined[loop] = max(outlined[loop], int(m.group(1), 16))
                    cur = None  # the head's charge comes before its first instruction
                    continue
                if cur is not None:
                    c = CHARGE.search(line)
                    if c:
                        if charges.get(cur, int(c.group(1))) != int(c.group(1)):
                            raise ValueError(f"{path.name}: two charges at {cur:08X}")
                        charges[cur] = int(c.group(1))
                        cur = None
            self._parsed[path] = (charges, seen, outlined)
        return self._parsed[path]

    def _candidates(self, address: int) -> list[Path]:
        based = []
        for f in self.files:
            m = CHUNK_BASE.search(f.name)
            if m and int(m.group(1), 16) <= address:
                based.append((int(m.group(1), 16), f))
        based.sort(reverse=True)
        return [f for _, f in based[:2]] + [f for f in self.files if f not in {g for _, g in based[:2]}]

    def charges(self, address: int, size: int) -> Charges:
        """A function DolRecomp cut between chunk files (its code goes on in the next file) takes each instruction's
        charge from the file that holds it: the charges the recompiled code actually runs. The head of an outlined loop
        has the charge of its `loop_` function (its own label has none), listed in `outlined_loops` (module doc)."""
        wanted = set(range(address, address + size, 4))
        out = Charges()
        missing = wanted
        start = None
        while missing:
            first = address if start is None else min(missing)
            for f in self._candidates(first):
                charges, seen, outlined = self._parse(f)
                if first not in seen:
                    continue
                part = missing & seen
                if start is not None:
                    out.file_starts.append(first)
                out.outlined_loops.update({h: b for h, b in outlined.items() if h in part})
                out.update({a: c for a, c in charges.items() if a in part})
                missing = missing - part
                start = start or f
                break
            else:
                if start is None:
                    raise ValueError(f"{address:08X}: not found in the generated code")
                raise ValueError(f"{address:08X}: instructions {first:08X}... not in {start.name} nor in another "
                                 f"generated file")
        return out


def file_starts_for(recomp_dir: Path, words: dict[int, list[int]],
                    errors: dict[int, str] | None = None) -> list[int]:
    """Sorted Charges.file_starts of the functions `words` ({address: instruction words}) of one build: where a
    function goes on in another generated file. A function this tool cannot read has none; its reason goes into
    `errors` if given, else it raises."""
    code = GeneratedCode(recomp_dir)
    out: list[int] = []
    for a, w in words.items():
        try:
            out += code.charges(a, 4 * len(w)).file_starts
        except ValueError as e:
            if errors is None:
                raise
            errors[a] = str(e)
    return sorted(set(out))


def graphs_for(recomp_dir: Path, words: dict[int, list[int]],
               errors: dict[int, str] | None = None) -> dict[int, Graph]:
    """{guest address: Graph} of the functions `words` ({address: instruction words}) of one build. A function this
    tool cannot read (ValueError: module doc) has no graph; its reason goes into `errors` if given, else it raises."""
    code = GeneratedCode(recomp_dir)
    out: dict[int, Graph] = {}
    for a, w in words.items():
        try:
            out[a] = build_graph(w, a, code.charges(a, 4 * len(w)))
        except ValueError as e:
            if errors is None:
                raise
            errors[a] = str(e)
    return out


def registry_lines(graphs: dict[int, Graph], wanted: list[int]) -> tuple[list[str], dict[int, str]]:
    """C++ lines of the path graphs of `wanted` (path-dependent functions) for the registration table, and {address:
    name of the graph} (registration::path)."""
    lines: list[str] = []
    names: dict[int, str] = {}

    def edge(e: Edge) -> str:
        nxt = "::gc::abi::path_return" if e.next == RETURN else f"{e.next}u"
        return f"{{{e.cycles}u, {nxt}}}"

    for a in wanted:
        g = graphs[a]
        name = f"k_path_{a:08X}"
        nodes = calls = "nullptr"  # no zero-length array in C++
        if g.nodes:
            lines.append(f"const ::gc::abi::path_node {name}_nodes[] = {{")
            for nd in g.nodes:
                lines.append(f"    {{0x{nd.address:08X}u, {edge(nd.taken)}, {edge(nd.not_taken)}}},")
            lines.append("};")
            nodes = f"{name}_nodes"
        if g.calls:
            lines.append(f"const ::gc::abi::path_call {name}_calls[] = {{")
            for c in g.calls:
                nxt = "::gc::abi::path_return" if c.next == RETURN else f"{c.next}u"
                frm = "::gc::abi::path_entry" if c.from_node == ENTRY else f"{c.from_node}u"
                lines.append(f"    {{0x{c.address:08X}u, 0x{c.target:08X}u, {c.after}u, {nxt}, {frm}, "
                             f"{'true' if c.taken else 'false'}}},")
            lines.append("};")
            calls = f"{name}_calls"
        lines.append(f"const ::gc::abi::path_graph {name} = {{{edge(g.entry)}, {len(g.nodes)}u, {nodes}, "
                     f"{len(g.calls)}u, {calls}}};")
        names[a] = name
    return lines, names


def describe(name: str, g: Graph) -> str:
    def on(c: Call) -> str:
        return "entry" if c.from_node == ENTRY else f"{c.from_node}{'t' if c.taken else 'n'}"
    calls = "".join(f"\n  call {c.address:08X} -> {c.target:08X} on {on(c)} after {c.after}->"
                    f"{'R' if c.next == RETURN else c.next}" for c in g.calls) + "".join(f"\n  call without prefix {e}" for e in g.call_errors)
    c = g.constant()
    if c is not None:
        return f"{name} {g.address:08X} constant {c}" + calls
    out = [f"{name} {g.address:08X} path-dependent{' (loop)' if g.has_cycle() else ''}"
           + ("" if g.has_cycle() else f" {min(g.totals())}..{max(g.totals())}")
           + f" entry {g.entry.cycles}->{'R' if g.entry.next == RETURN else g.entry.next}"]
    for i, nd in enumerate(g.nodes):
        def e(x: Edge) -> str:
            return f"{x.cycles}->{'R' if x.next == RETURN else x.next}"
        out.append(f"  {i}: {nd.address:08X} taken {e(nd.taken)} not {e(nd.not_taken)}")
    return "\n".join(out) + calls


def main() -> int:
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import decomp_functions  # noqa: E402
    import toolchain as tc  # noqa: E402
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("game")
    p.add_argument("--version", required=True)
    p.add_argument("--function", action="append", default=[], help="only these names (repeatable)")
    p.add_argument("--recomp-dir", help="recompiler folder (default: generated/<game>/<version>/recomp)")
    p.add_argument("--address", help="any function: its address (hexadecimal), or its offset in the code of --module")
    p.add_argument("--size", help="its size (hexadecimal), with --address")
    p.add_argument("--module", default="dol", help="its module, with --address (default: dol)")
    args = p.parse_args()
    import json
    game_cfg = tc.load_game(args.game)
    manifest = tc.GENERATED / args.game / args.version / "manifest.json"
    if not manifest.exists():
        raise SystemExit(f"{manifest} missing: extract the disc first (tools/extract.py)")
    disc_root = Path(json.loads(manifest.read_text(encoding="utf-8"))["disc_root"])
    words: dict[int, list[int]] = {}
    recomp = Path(args.recomp_dir) if args.recomp_dir else tc.GENERATED / args.game / args.version / "recomp"
    if args.address:
        if not args.size:
            raise SystemExit("--address needs --size")
        a, w = decomp_functions.any_function_words(game_cfg, disc_root, args.module, int(args.address, 16),
                                                   int(args.size, 16), decomp_functions._layout(game_cfg, disc_root))
        for site, targets in sorted(w.jump_tables.items()):
            print(f"jump table at {site:08X}: {len(targets)} entries, "
                  f"{len(set(targets))} distinct targets: {' '.join(f'{t:08X}' for t in targets)}")
        print(describe(f"{args.address}", build_graph(w, a, GeneratedCode(recomp).charges(a, 4 * len(w)))))
        return 0
    entries = decomp_functions.resolve(game_cfg, args.version, disc_root,
                                       decomp_functions._layout(game_cfg, disc_root), words=words)
    errors: dict[int, str] = {}
    graphs = graphs_for(recomp, words, errors)
    for a, f in entries:
        if args.function and f.name not in args.function:
            continue
        print(describe(f.name, graphs[a]) if a in graphs else f"{f.name} {a:08X} no graph: {errors[a]}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
