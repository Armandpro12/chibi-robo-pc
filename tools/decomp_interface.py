"""Interface of every function of a DOL as its machine code shows it (generic): argument registers read before being
written, words of stack arguments read, result registers that callers read. Used by tools/decomp_callees.py (route
`callers`) to compare a function between two versions; read-only, no command line.

Registers: r3 to r10 and f1 to f8, one bit each (REGISTERS). Backward liveness over the whole program, to a fixed point:
  - a call reads what its callee reads and loses them all (PowerPC EABI: they are volatile), except a call to a save or
    restore helper of the prologue and epilogue, which loses none (it starts by an access relative to r11);
  - the result registers are those that a caller reads after its call, or gives back as its own result. They are found
    once the reads are known, so a register that a function gives back untouched is a result, not a read;
  - a bctr reaches every block that nothing else reaches (the cases of its jump table, see tools/decomp_proof.py); with
    no such block it is a call through a pointer.
What the code does not show is kept apart, in a second set (`possible`), instead of being guessed: a call through a
pointer or to code of no known function, and an instruction not decoded here, may read every register; the prologue of a
variadic function, which stores r3 to r10 and f1 to f8 whatever it was given, may read them. A function called through a
pointer only shows the results that its direct callers read.
Opcode tables: tools/decomp_grid.py.
"""

from __future__ import annotations

from collections import defaultdict
from dataclasses import dataclass

import decomp_globals as dg
import decomp_grid as grid
import decomp_proof as dp

REGISTERS = [f"r{n}" for n in range(3, 11)] + [f"f{n}" for n in range(1, 9)]
ALL = (1 << len(REGISTERS)) - 1
BOTH = ALL | ALL << len(REGISTERS)  # low half: certain, high half: possible
RESULTS = 1 << REGISTERS.index("r3") | 1 << REGISTERS.index("r4") | 1 << REGISTERS.index("f1")
STACK_LOADS = frozenset({14, 32, 34, 40, 42, 46, 48, 50, 56})  # addi: the address of the area is taken
# Extended opcodes of 31 that decomp_grid does not list, by the operands they read or write.
X31_NO_REGISTER = frozenset({598, 854, 566})
X31_READS_AB = frozenset({86, 54, 246, 278, 470, 1014, 982, 758, 306, 4})
X31_READS_S = frozenset({467, 144, 146, 210})
X31_WRITES_D = frozenset({19, 83, 339, 371, 595})


def doubled(mask: int) -> int:
    return mask | mask << len(REGISTERS)


def names(mask: int) -> list[str]:
    return [r for i, r in enumerate(REGISTERS) if mask >> i & 1]


def _gpr(*registers: int) -> int:
    return sum(1 << (r - 3) for r in set(registers) if 3 <= r <= 10)


def _fpr(*registers: int) -> int:
    return sum(1 << (r + 7) for r in set(registers) if 1 <= r <= 8)


def registers_of(w: int) -> tuple[int, int] | None:
    """(read, written) masks of an instruction that is not a branch, None if it is not decoded."""
    op, d, a, b, c = w >> 26, (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31, (w >> 6) & 31
    xo, base = (w >> 1) & 0x3FF, _gpr(a) if a else 0  # rA = 0 means no register in an address
    update = _gpr(a)
    if op in grid.LOADS:
        return base, _gpr(d) | (update if op & 1 else 0)
    if op in grid.STORES:
        return base | _gpr(d), update if op & 1 else 0
    if op in grid.FLOAT_LOADS or op in grid.PSQ_LOADS:
        return base, _fpr(d) | (update if op & 1 else 0)
    if op in grid.FLOAT_STORES or op in grid.PSQ_STORES:
        return base | _fpr(d), update if op & 1 else 0
    if op in (46, 47):  # lmw, stmw
        many = _gpr(*range(d, 32))
        return (base, many) if op == 46 else (base | many, 0)
    if op in (14, 15):
        return base, _gpr(d)
    if op in (7, 8, 12, 13):
        return _gpr(a), _gpr(d)
    if op in (3, 10, 11):
        return _gpr(a), 0
    if op == 20:  # rlwimi
        return _gpr(d, a), _gpr(a)
    if op in (21, *range(24, 30)):
        return (0, 0) if w == 0x60000000 else (_gpr(d), _gpr(a))
    if op == 23:
        return _gpr(d, b), _gpr(a)
    if op == 19:  # condition register logic, isync
        return 0, 0
    if op == 31:
        updated = update if xo & 0x20 else 0  # the update forms of the indexed accesses
        if xo in grid.X_LOADS:
            return base | _gpr(b), _gpr(d) | (updated if xo in (55, 119, 311, 375) else 0)
        if xo in grid.X_STORES:
            return base | _gpr(b, d), updated if xo in (183, 247, 439) else 0
        if xo in grid.X_FLOAT_LOADS:
            return base | _gpr(b), _fpr(d) | (updated if xo in (567, 631) else 0)
        if xo in grid.X_FLOAT_STORES or xo == 983:
            return base | _gpr(b) | _fpr(d), updated if xo in (695, 759) else 0
        if xo in (0, 32):
            return _gpr(a, b), 0
        if xo in grid.X_RA_SB:
            return (0 if xo == 316 and d == b else _gpr(d, b)), _gpr(a)  # xor rA, rS, rS: zero
        if xo in grid.X_RA_S:
            return _gpr(d), _gpr(a)
        if xo in X31_NO_REGISTER:
            return 0, 0
        if xo in X31_READS_AB:
            return base | _gpr(b), 0
        if xo in X31_READS_S:
            return _gpr(d), 0
        if xo in X31_WRITES_D:
            return 0, _gpr(d)
        if xo & 0x1FF in grid.X_RD_AB:
            return _gpr(a, b), _gpr(d)
        if xo & 0x1FF in grid.X_RD_A:
            return _gpr(a), _gpr(d)
        return None
    if op in (4, 59, 63):
        if op == 4 and xo & 63 in (6, 7, 38, 39):  # psq_lx, psq_stx, psq_lux, psq_stux
            moved, address = update if xo & 32 else 0, base | _gpr(b)
            return (address | _fpr(d), moved) if xo & 1 else (address, _fpr(d) | moved)
        if op == 4 and xo == 1014:  # dcbz_l
            return base | _gpr(b), 0
        if op == 63 and xo in (38, 64, 70, 134, 583, 711):  # FPSCR moves, mcrfs
            return (_fpr(b) if xo == 711 else 0), (_fpr(d) if xo == 583 else 0)
        x_form, a_form = (grid.PAIRED_X_FORM, grid.PAIRED_A_FORM) if op == 4 else (grid.FLOAT_X_FORM, grid.FLOAT_A_FORM)
        if op != 59 and xo in x_form:
            used, writes = x_form[xo], xo not in ((0, 32, 64, 96) if op == 4 else (0, 32))
        elif xo & 31 in a_form:
            used, writes = a_form[xo & 31], True
        else:
            return None
        return _fpr(*(r for letter, r in (("a", a), ("b", b), ("c", c)) if letter in used)), _fpr(d) if writes else 0
    return None


def stack_reads(words: list[int]) -> set[tuple[int, int]] | None:
    """{(offset from the first word of the stack arguments, opcode)} of what the code reads there, relative to r1, moved
    once by the prologue (as tools/decomp_functions.py stack_words_read, which only counts the words). None: a frame
    allocated by stwux, not followed."""
    frame, out = 0, set()
    for w in words:
        op, d, a = w >> 26, (w >> 21) & 31, (w >> 16) & 31
        if a != 1:
            continue
        offset = dg._sext16(w & 0xFFFF) if op != 56 else (w & 0xFFF) - ((w & 0x800) << 1)
        if op == 37 and d == 1 and not frame:
            frame = -offset
        elif op == 31 and (w >> 1) & 0x3FF == 183 and d == 1:
            return None
        elif op in STACK_LOADS and offset - frame >= 8 and not (op == 14 and d == 1):
            out.add((offset - frame - 8, op))
    return out


@dataclass
class Flow:
    """Blocks of a function: (what runs backward, following blocks, ends the function). An item is a (read, kept) pair
    of masks, or the callee of a call (None through a pointer)."""
    blocks: dict[int, tuple[list, list[int], bool]]
    callees: set[int]
    helper: bool


@dataclass(frozen=True)
class Interface:
    reads: int             # argument registers read
    possible: int          # those that code not followed may read as well
    results: int           # result registers read by callers
    stack: frozenset | None


class Program:
    """Every function of one version. `sizes`: {address: size} of the known functions of the DOL."""

    def __init__(self, lay: dg.Layout, sizes: dict[int, int]):
        self.lay, self.sizes = lay, sizes
        self.flows: dict[int, Flow] = {}
        for start in sorted(sizes):
            self._add(start, sizes[start])
        starts = sorted(sizes)
        for target in {t for f in list(self.flows.values()) for t in f.callees} - self.flows.keys():
            owner = max((s for s in starts if s <= target), default=None)  # an entry inside a helper
            if owner is not None and target < owner + sizes[owner]:
                self._add(target, owner + sizes[owner] - target)
        self.reads: dict[int, int] = defaultdict(int)
        self.results: dict[int, int] = defaultdict(int)
        self._solve(self.reads)
        self._solve(self.results)

    def interface(self, address: int) -> Interface:
        words = dg._words(self.lay.text, address, self.sizes[address])
        shift, stack = len(REGISTERS), stack_reads(words)
        reads = self.reads[address]
        return Interface(reads & ALL, reads >> shift & ~reads & ALL, self.results[address] & ALL,
                         None if stack is None else frozenset(stack))

    def _add(self, start: int, size: int) -> None:
        words = dg._words(self.lay.text, start, size)
        if words:
            self.flows[start] = flow_of(words, start)

    def _solve(self, wanted: dict[int, int]) -> None:
        """The reads (from the callees to the callers), then the results (from the callers to the callees)."""
        callers = defaultdict(set)
        for a, f in self.flows.items():
            for t in f.callees:
                callers[t].add(a)
        todo, waiting = sorted(self.flows, reverse=True), set(self.flows)
        while todo:
            a = todo.pop()
            waiting.discard(a)
            reads, results = self._live(a, self.results[a])
            again = set()
            for t, mask in ({a: reads} if wanted is self.reads else results).items():
                if wanted[t] | mask != wanted[t]:
                    wanted[t] |= mask
                    again |= callers[t] if wanted is self.reads else {t}
            for t in (again & self.flows.keys()) - waiting:
                waiting.add(t)
                todo.append(t)

    def _live(self, address: int, results: int) -> tuple[int, dict[int, int]]:
        """(registers alive on entry, {callee: registers alive after a call to it}) with what is known so far; `results`
        are alive at the exit."""
        blocks = self.flows[address].blocks
        before = dict.fromkeys(blocks, 0)
        after_call: dict[int, int] = defaultdict(int)
        changed = True
        while changed:
            changed = False
            for start in sorted(blocks, reverse=True):
                items, following, leaves = blocks[start]
                live = results if leaves else 0
                for j in following:
                    live |= before[j]
                for item in items:
                    if isinstance(item, tuple):
                        live = item[0] | live & item[1]
                    elif item in self.flows:
                        after_call[item] |= live & doubled(RESULTS)
                        live = live if self.flows[item].helper else self.reads[item]
                    else:
                        live = ALL << len(REGISTERS)
                if live != before[start]:
                    before[start] = live
                    changed = True
        return before[0], after_call


def variadic_stores(words: list[int]) -> set[int]:
    """The stores by which the prologue of a variadic function keeps its registers: stw r3 to r10 in a row, relative to
    r1, and the stfd of f1 to f8 just before them."""
    for i in range(len(words) - 7):
        if all(words[i + k] >> 16 == 36 << 10 | (3 + k) << 5 | 1 for k in range(8)):
            return {*range(i, i + 8), *(j for j in range(max(0, i - 9), i) if words[j] >> 26 == 54
                                        and (words[j] >> 16) & 31 == 1)}
    return set()


def flow_of(words: list[int], start: int) -> Flow:
    n, size = len(words), 4 * len(words)
    following: dict[int, list[int]] = {}
    jumps = []

    def reach(todo: list[int]) -> None:
        while todo:
            i = todo.pop()
            if i not in following:
                following[i] = dp.successors(words[i], i, n, start, size)
                if words[i] >> 26 == 19 and (words[i] >> 1) & 0x3FF == 528 and not words[i] & 1:
                    jumps.append(i)
                todo += following[i]

    reach([0])
    cases: list[int] = []
    for i in range(1, n) if jumps else ():  # the cases of a jump table: nothing falls into them, no path reaches them
        if i not in following and words[i] and i not in dp.successors(words[i - 1], i - 1, n, start, size):
            cases.append(i)
            reach([i])
    for i in jumps:
        following[i] = following[i] + cases
    leaders = {0} | {j for i, js in following.items() if js != [i + 1] for j in js}
    blocks, callees, stores = {}, set(), variadic_stores(words)
    for first in leaders:
        last = first
        while following[last] == [last + 1] and last + 1 not in leaders:
            last += 1
        items: list = []
        leaves = False
        for i in range(last, first - 1, -1):
            w = words[i]
            op, xo = w >> 26, (w >> 1) & 0x3FF
            if op in (16, 18):
                target = dg._branch_target(w, start + 4 * i)
                if w & 1 or not start <= target < start + size:
                    items.append(target)
                    callees.add(target)
                    leaves |= not w & 1
            elif op == 19 and xo in (16, 528):
                if w & 1 or (xo == 528 and not cases):
                    items.append(None)
                leaves |= not w & 1 and not (xo == 528 and cases)
            else:
                known = registers_of(w)
                read, written = known if known is not None else (0, 0)
                use, keep = doubled(read), BOTH & ~doubled(written)
                if known is None:
                    use = ALL << len(REGISTERS)
                elif i in stores:
                    use = read << len(REGISTERS)
                if items and isinstance(items[-1], tuple):
                    use, keep = use | items[-1][0] & keep, items[-1][1] & keep
                    items.pop()
                items.append((use, keep))
        blocks[first] = items, following[last], leaves
    helper = words[0] >> 26 in range(32, 56) and (words[0] >> 16) & 31 == 11
    return Flow(blocks, callees, helper)
