"""Required case kinds and value grids of the decompilation oracle (tools/decomp_oracle.py cases, report).

One idea comes from REA (MIT; only the idea, this is our own code): the kinds of case a function must show are a list
derived from what the function is, not a matter of who thought of a value.

The oracle's promotion rule asks for block coverage. A block can run on friendly values only: anomaly A19 (a copy that
reads while it writes) was found by overlap cases added for another reason, not by a list. This module turns the list
into something a tool checks. From the machine code of the original (never from the decompiled source: a shape must
not depend on the code under test) it derives the SHAPE of a leaf function, then the kinds of case that shape requires:

  null            a pointer argument tested before any access through it: the argument is 0
  sentinel        a pointer argument compared with a constant before any access: the argument is that constant
  bound           a scalar argument compared with N: N-1, N, N+1
  field_bound     a value loaded through a pointer argument and compared with N: N-1, N, N+1 in memory
  relation        a scalar argument compared with such a value: the argument is the value -1, +0, +1
  float           a floating-point argument: +0, -0, denormal, +inf, -inf, QNaN, SNaN
  float_ps        the same, in the second half of the register, for an argument a paired-single operation reads
  float_field     the same seven values, in memory, for a float loaded through a pointer argument
  overlap_before  two pointer arguments, one written: the source starts before the destination and overlaps it
  overlap_after   the same, the source starts after the destination

Grid (`cases --grid`): for each case of the function's hand-written file (the TEMPLATE,
games/<game>/decomp/oracle_cases, whose values are invented: it gives the nested pointers a generated state could not
guess) each value of each required kind replaces what the template sets, one at a time. A function with no hand-written
case gets a bare template (zeroed area, pointers apart). Beyond the required kinds it adds: overlap_same (both pointers
equal), nan_pair (two NaN arguments, in both orders: which one wins) and the `_d` values, which only a double-precision
register can hold (a denormal, a QNaN and an SNaN no single-precision load gives): gc_float.h says it does not follow
those, so they are expected to differ and a caller that cannot produce them makes the state impossible, not an error.

The values are invented or come from the immediate operands of the compare instructions: never tables or strings of
the game. The output goes under build/ and is never tracked: tracked cases would change the hash of the synthetic
cases (tools/decomp_oracle.py synthetic_hash) and turn a difference on an impossible state into a refused promotion,
which is a change of what `verified` means. Hence a grid run has its own label (`run --grid DIR`), its results never
promote, and `report --grid-label L` reads them apart. A difference is sorted by what it touches, not only by its case
label: a line of grid_triage.tsv names the registers (and their bits) allowed to differ, and anything else on that label
is a real difference. Given to `report`, a grid can only refuse: an open difference refuses its function and makes the
exit code non-zero, a sorted one refuses nothing. A grid is not required: without --grid-label none of this runs.

Limits. The shape is a walk of the paths of the original with a small abstract value per register: an address built
another way, or a compare hidden in arithmetic (a subfic + cntlzw sequence), is not seen, so a shape is a lower bound of
what is required. A psq_l is taken for two floats in memory (quantization registers at their float default [hypothesis]:
a function that sets a GQR to an integer format loads something else). An instruction the walk does not know, or a bctr,
gives no shape (unknown): the function is listed, nothing is guessed. A case cannot set a game global, and it runs only
at the function's first call: the scenario must call the function. A decompiled access outside guest RAM stops the run
(gc_abi.cpp memory_fault): the generator only writes a pointer it can prove valid, 0 where it is tested first, or a
template's own value; it never puts a bound or a pattern in a field the walk saw used as an address.

Generic: no game here, everything comes from the functions table, the code and the template files.
"""
from __future__ import annotations

import json
import re
from collections import Counter, defaultdict
from dataclasses import dataclass, field
from pathlib import Path

ARG_GPRS = range(3, 11)
ARG_FPRS = range(1, 9)
FULL = 0xFFFFFFFF
MAX_AREA = 0x400
WALK_LIMIT = 200_000
WIDEN_AFTER = 32  # visits of one address after which a loop's changing values are forgotten
DEFAULT_OUT = "build/oracle-grid"
# First line of every case file this module writes: the oracle's case reader skips it as a comment (gc_oracle.cpp, '#'
# starts a comment), and a file that carries it is generated, never a hand-written case of oracle_cases.
GENERATED_HEADER = "# generated"

# Register images (double-precision bits) and memory images (single-precision bits) of the float kinds. Invented:
# the IEEE classes themselves, with a payload that a single can hold (bit 29 of the double fraction) for the NaNs.
FLOAT_REGISTER = [("pzero", "0000000000000000"), ("nzero", "8000000000000000"), ("denormal", "36A0000000000000"),
                  ("ndenormal", "B6A0000000000000"), ("pinf", "7FF0000000000000"), ("ninf", "FFF0000000000000"),
                  ("qnan", "7FF8000020000000"), ("snan", "7FF0000020000000")]
# Only a double-precision register holds these: reported apart (gc_float.h, limits).
FLOAT_REGISTER_DOUBLE = [("denormal_d", "0000000000000001"), ("qnan_d", "7FF8000000000001"),
                         ("snan_d", "7FF0000000000001")]
FLOAT_MEMORY = [("pzero", 0x00000000), ("nzero", 0x80000000), ("denormal", 0x00000001), ("ndenormal", 0x80000001),
                ("pinf", 0x7F800000), ("ninf", 0xFF800000), ("qnan", 0x7FC00000), ("snan", 0x7F800001)]
FLOAT_CLASSES = ("pzero", "nzero", "denormal", "pinf", "ninf", "qnan", "snan")
NAN_FIRST, NAN_SECOND = "7FF8000040000000", "7FF0000060000000"  # two NaNs with different payloads, for nan_pair


def _signed(value: int, bits: int) -> int:
    return value - (1 << bits) if value & (1 << (bits - 1)) else value


def rotate_mask(mb: int, me: int) -> int:
    """The mask of rlwinm: bits mb..me, bit 0 being the most significant, wrapping when mb > me."""
    first, last = 0xFFFFFFFF >> mb, (0xFFFFFFFF << (31 - me)) & 0xFFFFFFFF
    return (first & last) if mb <= me else (first | last)


# --- shape of an original ---------------------------------------------------------------------------------------------

class UnknownInstruction(Exception):
    """An instruction the walk does not model: the function gets no shape."""


@dataclass
class Shape:
    """What the walk of an original found. Offsets are from the argument's value at entry."""
    leaf: bool = True
    unknown: str | None = None
    # {argument: (offset, size, store)}
    accesses: dict[int, set[tuple[int, int, bool]]] = field(default_factory=lambda: defaultdict(set))
    indexed: set[int] = field(default_factory=set)      # pointers also reached with a computed offset
    tested: set[int] = field(default_factory=set)       # tested against 0 before any access on that path
    late_test: set[int] = field(default_factory=set)    # tested only after an access through it
    # (N, mask) an argument, or a field (argument, offset, size), is compared with
    constants: dict[int, set[tuple[int, int]]] = field(default_factory=lambda: defaultdict(set))
    field_constants: dict[tuple[int, int, int], set[tuple[int, int]]] = field(default_factory=lambda: defaultdict(set))
    chased: set[tuple[int, int]] = field(default_factory=set)        # (arg, off): a field used as an address
    unguarded: set[tuple[int, int]] = field(default_factory=set)     # the same, used without a test against 0 first
    # (scalar argument, pointer argument, offset, size, mask): a scalar compared with a loaded value
    relations: set[tuple[int, int, int, int, int]] = field(default_factory=set)
    float_args: set[int] = field(default_factory=set)
    paired_args: set[int] = field(default_factory=set)  # float arguments read by a paired-single operation
    float_fields: set[tuple[int, int, int]] = field(default_factory=set)  # (arg, off, size)
    gpr_args: set[int] = field(default_factory=set)     # argument registers read before any write
    late_constants: set[int] = field(default_factory=set)  # arguments compared after an access through them


Value = tuple | None
# Abstract value of a register: ("a", n, delta, mask) argument n + delta, then masked; ("f", n, off, size, mask,
# tested) loaded through argument n, `tested` once compared with 0; ("d", n) computed from argument n (an index);
# ("i", n) argument n + an index; ("x", n, off) loaded through a field; ("c", v) a constant; None unknown.


LOADS = {32: 4, 33: 4, 34: 1, 35: 1, 40: 2, 41: 2, 42: 2, 43: 2}
STORES = {36: 4, 37: 4, 38: 1, 39: 1, 44: 2, 45: 2}
FLOAT_LOADS = {48: 4, 49: 4, 50: 8, 51: 8}
FLOAT_STORES = {52: 4, 53: 4, 54: 8, 55: 8}
X_LOADS = {23: 4, 55: 4, 87: 1, 119: 1, 279: 2, 311: 2, 343: 2, 375: 2, 20: 4, 534: 4, 790: 2}
X_STORES = {151: 4, 183: 4, 215: 1, 247: 1, 407: 2, 439: 2, 150: 4, 662: 4, 918: 2}
X_FLOAT_LOADS = {535: 4, 567: 4, 599: 8, 631: 8}
X_FLOAT_STORES = {663: 4, 695: 4, 727: 8, 759: 8}
X_RD_AB = {266, 10, 138, 40, 8, 136, 235, 75, 11, 491, 459}
X_RD_A = {104, 202, 234, 200, 232}
X_RA_SB = {28, 60, 444, 412, 316, 124, 476, 284, 24, 536, 792}
X_RA_S = {824, 26, 954, 922}
X_RD_ONLY = {19, 339, 371, 83}
X_NONE = {467, 144, 146, 598, 854, 86, 54, 982, 278, 246, 1014}
FLOAT_A_FORM = {18: "ab", 20: "ab", 21: "ab", 22: "b", 24: "b", 25: "ac", 26: "b", 23: "abc", 28: "abc", 29: "abc",
                30: "abc", 31: "abc"}
FLOAT_X_FORM = {0: "ab", 32: "ab", 12: "b", 14: "b", 15: "b", 40: "b", 72: "b", 136: "b", 264: "b"}
# Primary opcode 4: the paired-single operations (A-form by the low 5 bits of the extended opcode, then X-form).
PAIRED_A_FORM = {**FLOAT_A_FORM, 10: "abc", 11: "abc", 12: "ac", 13: "ac", 14: "abc", 15: "abc"}
PAIRED_X_FORM = {0: "ab", 32: "ab", 64: "ab", 96: "ab", 40: "b", 72: "b", 136: "b", 264: "b", 528: "ab", 560: "ab",
                 592: "ab", 624: "ab"}
PSQ_LOADS, PSQ_STORES = (56, 57), (60, 61)


class Walker:
    """One path-sensitive walk of a function: a worklist of (pc, registers, written FPRs, arguments accessed)."""

    def __init__(self, words: list[int], address: int):
        self.words = words
        self.address = address
        self.end = address + 4 * len(words)
        self.shape = Shape()

    def run(self) -> Shape:
        start = tuple(("a", n, 0, FULL) if n in ARG_GPRS else None for n in range(32))
        todo = [(self.address, start, frozenset(), frozenset(), frozenset())]
        seen = set()
        steps = 0
        visits: Counter = Counter()
        while todo:
            state = todo.pop()
            visits[state[0]] += 1
            if visits[state[0]] > WIDEN_AFTER:
                state = (state[0], tuple(widened(v) for v in state[1])) + state[2:]
            if state in seen:
                continue
            seen.add(state)
            steps += 1
            if steps > WALK_LIMIT:
                self.shape.unknown = "too many paths"
                return self.shape
            try:
                todo += self.step(*state)
            except UnknownInstruction as e:
                self.shape.unknown = str(e)
                return self.shape
        return self.shape

    def read_gpr(self, regs, written, n):
        """An argument register read: remembered as an argument if nothing wrote it on this path."""
        if n in ARG_GPRS and n not in written:
            self.shape.gpr_args.add(n)
        return regs[n]

    def access(self, base: Value, off: int, size: int, store: bool, fp: bool,
               accessed: frozenset) -> tuple[Value, frozenset]:
        """An access through `base` + off: (value a load gives, arguments accessed so far)."""
        if not base:
            return None, accessed
        kind = base[0]
        if kind == "a" and base[3] == FULL:
            n, delta = base[1], base[2]
            self.shape.accesses[n].add((delta + off, size, store))
            if fp and not store:
                self.shape.float_fields.add((n, delta + off, size))
            return ("f", n, delta + off, size, FULL, False), accessed | {n}
        if kind == "i":
            self.shape.indexed.add(base[1])
            return None, accessed | {base[1]}
        if kind == "f":
            self.shape.chased.add((base[1], base[2]))
            if not base[5]:
                self.shape.unguarded.add((base[1], base[2]))
            return ("x", base[1], base[2]), accessed
        if kind == "x":
            return ("x", base[1], base[2]), accessed
        return None, accessed

    def compare_constant(self, value: Value, imm: int, accessed: frozenset) -> None:
        if not value:
            return
        if value[0] == "a":
            n, delta, mask = value[1], value[2], value[3]
            if imm == 0 and delta == 0 and mask == FULL:
                (self.shape.late_test if n in accessed else self.shape.tested).add(n)
            self.shape.constants[n].add((((imm - delta) & FULL), mask))
            if n in accessed:
                self.shape.late_constants.add(n)
        elif value[0] == "f":
            self.shape.field_constants[(value[1], value[2], value[3])].add((imm & FULL, value[4]))

    def compare_registers(self, a: Value, b: Value, accessed: frozenset) -> None:
        if not a or not b:
            return
        if a[0] == "c" or b[0] == "c":
            constant, other = (a, b) if a[0] == "c" else (b, a)
            self.compare_constant(other, constant[1], accessed)
        elif a[0] == "a" and b[0] == "f":
            self.shape.relations.add((a[1], b[1], b[2], b[3], b[4]))
        elif a[0] == "f" and b[0] == "a":
            self.shape.relations.add((b[1], a[1], a[2], a[3], a[4]))

    def step(self, pc, regs, fp_written, gpr_written, accessed):
        if not self.address <= pc < self.end:
            return []
        w = self.words[(pc - self.address) // 4]
        prim, rd, ra, rb = w >> 26, (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31
        simm, uimm = _signed(w & 0xFFFF, 16), w & 0xFFFF
        xo, rc = (w >> 1) & 1023, w & 1
        next_pc = pc + 4
        new = list(regs)
        written = set(gpr_written)

        def define(n, value):
            new[n] = value
            written.add(n)

        def read(n):
            return self.read_gpr(regs, gpr_written, n)

        def read_fpr(n):
            if n in ARG_FPRS and n not in fp_written:
                self.shape.float_args.add(n)

        def read_paired(n):
            read_fpr(n)
            if n in ARG_FPRS and n not in fp_written:
                self.shape.paired_args.add(n)

        def state(at, acc=None, fps=None):
            return (at, tuple(new), fps if fps is not None else fp_written, frozenset(written),
                    acc if acc is not None else accessed)

        if prim == 18:
            target = (pc + _signed(w & 0x3FFFFFC, 26)) & FULL if not (w & 2) else w & 0x3FFFFFC
            if w & 1 or not self.address <= target < self.end:
                self.shape.leaf = False
                return []
            return [state(target)]
        if prim == 16:
            target = (pc + _signed(w & 0xFFFC, 16)) & FULL if not (w & 2) else w & 0xFFFC
            if w & 1 or not self.address <= target < self.end:
                self.shape.leaf = False
                return []
            always = ((w >> 21) & 0x14) == 0x14
            return [state(target)] if always else [state(target), state(next_pc)]
        if prim == 19:
            if xo == 16:
                if w & 1:
                    self.shape.leaf = False
                    return []
                always = ((w >> 21) & 0x14) == 0x14
                return [] if always else [state(next_pc)]
            if xo == 528:
                if w & 1:
                    self.shape.leaf = False
                    return []
                raise UnknownInstruction(f"bcctr at {pc:08X}")
            if xo in (0, 33, 129, 193, 225, 257, 289, 417, 449, 150):
                return [state(next_pc)]
            raise UnknownInstruction(f"op 19/{xo} at {pc:08X}")
        if prim == 3:  # twi
            return [state(next_pc)]
        if prim in (7, 8):
            value = read(ra)
            define(rd, ("d", value[1]) if value and value[0] in ("a", "d") else None)
        elif prim in (10, 11):
            imm = uimm if prim == 10 else simm
            value = read(ra)
            self.compare_constant(value, imm, accessed)
            if value and value[0] == "f" and imm == 0:
                define(ra, value[:5] + (True,))
                written.discard(ra)
        elif prim in (12, 13, 14, 15):
            add = (simm << 16) if prim == 15 else simm
            if prim in (14, 15) and ra == 0:
                define(rd, ("c", add & FULL))
            else:
                value = read(ra)
                if value and value[0] == "a" and value[3] == FULL:
                    define(rd, ("a", value[1], value[2] + add, FULL))
                elif value and value[0] == "c":
                    define(rd, ("c", (value[1] + add) & FULL))
                elif value and value[0] in ("d", "i"):
                    define(rd, value)
                else:
                    define(rd, None)
                if prim == 13:
                    self.compare_constant(new[rd], 0, accessed)
        elif prim == 20:
            read(rd), read(ra)
            define(ra, None)
        elif prim == 21:
            value = read(rd)
            sh, mb, me = (w >> 11) & 31, (w >> 6) & 31, (w >> 1) & 31
            if value and value[0] in ("a", "f") and sh == 0:
                mask = rotate_mask(mb, me)
                define(ra, masked(value, mask))
            elif value and value[0] in ("a", "d"):
                define(ra, ("d", value[1]))
            else:
                define(ra, None)
        elif prim == 23:
            value = read(rd)
            read(rb)
            define(ra, ("d", value[1]) if value and value[0] in ("a", "d") else None)
        elif prim in (24, 25, 26, 27, 28, 29):
            value = read(rd)
            imm = uimm << 16 if prim in (25, 27, 29) else uimm
            if prim in (28, 29) and value and value[0] in ("a", "f"):
                define(ra, masked(value, imm))
            elif prim in (24, 25) and imm == 0:
                define(ra, value)
            elif prim == 24 and value and value[0] == "c":
                define(ra, ("c", value[1] | imm))
            else:
                define(ra, None)
        elif prim in LOADS or prim in STORES:
            size = LOADS.get(prim) or STORES[prim]
            store = prim in STORES
            base = read(ra) if ra else None
            if store:
                read(rd)
            value, acc = self.access(base, simm, size, store, False, accessed)
            if prim & 1 and ra:  # update forms
                define(ra, ("a", base[1], base[2] + simm, FULL) if base and base[0] == "a" else None)
            if not store:
                define(rd, value)
            return [state(next_pc, acc)]
        elif prim in (46, 47):
            if prim == 46:
                for n in range(rd, 32):
                    define(n, None)
        elif prim in FLOAT_LOADS or prim in FLOAT_STORES:
            size = FLOAT_LOADS.get(prim) or FLOAT_STORES[prim]
            store = prim in FLOAT_STORES
            base = read(ra) if ra else None
            if store:
                read_fpr(rd)
            _, acc = self.access(base, simm, size, store, True, accessed)
            if prim & 1 and ra:
                define(ra, ("a", base[1], base[2] + simm, FULL) if base and base[0] == "a" else None)
            return [state(next_pc, acc, fp_written if store else fp_written | {rd})]
        elif prim in PSQ_LOADS or prim in PSQ_STORES:
            store = prim in PSQ_STORES
            size = 4 if w & 0x8000 else 8  # W: one float, or a pair
            off = _signed(w & 0xFFF, 12)
            base = read(ra) if ra else None
            if store:
                read_paired(rd)
            _, acc = self.access(base, off, size, store, False, accessed)
            if not store and base and base[0] == "a" and base[3] == FULL:
                for i in range(0, size, 4):
                    self.shape.float_fields.add((base[1], base[2] + off + i, 4))
            if prim & 1 and ra:
                define(ra, ("a", base[1], base[2] + off, FULL) if base and base[0] == "a" else None)
            return [state(next_pc, acc, fp_written if store else fp_written | {rd})]
        elif prim == 4:
            xo5 = (w >> 1) & 31
            frc = (w >> 6) & 31
            if xo == 1014:  # dcbz_l
                return [state(next_pc)]
            if xo5 in PAIRED_A_FORM:
                uses, defines = PAIRED_A_FORM[xo5], True
            elif xo in PAIRED_X_FORM:
                uses, defines = PAIRED_X_FORM[xo], xo not in (0, 32, 64, 96)
            else:
                raise UnknownInstruction(f"paired-single op {xo} at {pc:08X}")
            for letter, reg in (("a", ra), ("b", rb), ("c", frc)):
                if letter in uses:
                    read_paired(reg)
            return [state(next_pc, None, fp_written | {rd} if defines else fp_written)]
        elif prim in (59, 63):
            xo5 = (w >> 1) & 31
            frc = (w >> 6) & 31
            if xo5 in FLOAT_A_FORM and (prim == 59 or xo5 >= 18):
                uses = FLOAT_A_FORM[xo5]
                defines = True
            elif prim == 63 and xo in FLOAT_X_FORM:
                uses = FLOAT_X_FORM[xo]
                defines = xo not in (0, 32)
            elif prim == 63 and xo in (38, 70, 134, 583, 711):
                uses, defines = "", xo == 583
            else:
                raise UnknownInstruction(f"floating-point op {prim}/{xo} at {pc:08X}")
            for letter, reg in (("a", ra), ("b", rb), ("c", frc)):
                if letter in uses:
                    read_fpr(reg)
            return [state(next_pc, None, fp_written | {rd} if defines else fp_written)]
        elif prim == 31:
            if xo in (0, 32):
                self.compare_registers(read(ra), read(rb), accessed)
            elif xo in X_LOADS or xo in X_STORES or xo in X_FLOAT_LOADS or xo in X_FLOAT_STORES:
                store = xo in X_STORES or xo in X_FLOAT_STORES
                fp = xo in X_FLOAT_LOADS or xo in X_FLOAT_STORES
                size = {**X_LOADS, **X_STORES, **X_FLOAT_LOADS, **X_FLOAT_STORES}[xo]
                a, b = read(ra) if ra else None, read(rb)
                base = None
                for one in (a, b):
                    if one and one[0] == "a" and one[3] == FULL and not base:
                        base = ("i", one[1])
                    elif one and one[0] == "i":
                        base = one
                value, acc = self.access(base, 0, size, store, fp, accessed)
                if store and not fp:
                    read(rd)
                if store and fp:
                    read_fpr(rd)
                if not store and not fp:
                    define(rd, value)
                return [state(next_pc, acc, fp_written | {rd} if fp and not store else fp_written)]
            elif xo in X_RD_AB:
                a, b = read(ra), read(rb)
                if xo in (266, 10):  # add: a pointer and an index, or a value and a constant
                    def pointer(p, q):
                        if p and p[0] == "a" and p[3] == FULL:
                            if q and q[0] == "c":
                                return ("a", p[1], p[2] + _signed(q[1], 32), FULL)
                            if q and (q[0] in ("d", "a", "f")):
                                return ("i", p[1])
                        return None
                    define(rd, pointer(a, b) or pointer(b, a) or (("i", a[1]) if a and a[0] == "i" else None))
                else:
                    source = a if a and a[0] in ("a", "d") else (b if b and b[0] in ("a", "d") else None)
                    define(rd, ("d", source[1]) if source else None)
            elif xo in X_RD_A:
                a = read(ra)
                define(rd, ("d", a[1]) if a and a[0] in ("a", "d") else None)
            elif xo in X_RA_SB:
                s, b = read(rd), read(rb)
                if xo == 444 and rd == rb:  # mr
                    tested = bool(rc and s and s[0] == "f")
                    define(ra, s[:5] + (True,) if tested else s)
                    if rc:
                        self.compare_constant(s, 0, accessed)
                else:
                    source = s if s and s[0] in ("a", "d") else (b if b and b[0] in ("a", "d") else None)
                    define(ra, ("d", source[1]) if source else None)
            elif xo in X_RA_S:
                s = read(rd)
                if xo in (954, 922):  # extsb, extsh: the compare still bounds the same value
                    define(ra, s)
                else:
                    define(ra, ("d", s[1]) if s and s[0] in ("a", "d") else None)
            elif xo in X_RD_ONLY:
                define(rd, None)
            elif xo in X_NONE:
                pass
            else:
                raise UnknownInstruction(f"op 31/{xo} at {pc:08X}")
        else:
            raise UnknownInstruction(f"op {prim} at {pc:08X}")
        return [state(next_pc)]


def masked(value: tuple, mask: int) -> tuple:
    """An argument or a loaded value after an AND with `mask`."""
    return value[:3] + (value[3] & mask,) if value[0] == "a" else value[:4] + (value[4] & mask, value[5])


def widened(value: Value) -> Value:
    """The value a loop may be stepping: constants and offsets are forgotten, an argument plus an offset is an index."""
    if value and value[0] == "c":
        return None
    if value and value[0] == "a" and value[2]:
        return ("i", value[1])
    return value


def shape_of(words: list[int], address: int) -> Shape:
    return Walker(words, address).run()


# --- required kinds ---------------------------------------------------------------------------------------------------

@dataclass(frozen=True)
class Required:
    """One requirement: `kind`, its target and, for a value kind, the value a case must show."""
    kind: str
    target: str
    value: str = ""

    def __str__(self) -> str:
        return f"{self.kind}:{self.target}" + (f"={self.value}" if self.value else "")


def pointers(shape: Shape) -> set[int]:
    return set(shape.accesses) | shape.indexed


def ranges_of(shape: Shape, n: int) -> tuple[int, int, bool]:
    """(first offset, end offset, stores through it) of the direct accesses of pointer n."""
    accesses = shape.accesses.get(n, set())
    return (min(o for o, _, _ in accesses), max(o + s for o, s, _ in accesses), any(st for _, _, st in accesses))


def overlap_pairs(shape: Shape) -> list[tuple[int, int]]:
    """(destination, source) of each pair of pointer arguments with direct accesses, one of them written through.
    A pointer reached with a computed offset has no range: left out."""
    direct = sorted(n for n in shape.accesses if n not in shape.indexed)
    out = []
    for i, a in enumerate(direct):
        for b in direct[i + 1:]:
            a_stores, b_stores = ranges_of(shape, a)[2], ranges_of(shape, b)[2]
            if a_stores:
                out.append((a, b))
            elif b_stores:
                out.append((b, a))
    return out


def bound_values(n: int) -> list[int]:
    return [(n - 1) & FULL, n & FULL, (n + 1) & FULL]


def field_values(c: int, mask: int, size: int) -> list[int]:
    """N-1, N, N+1 as a field of `size` bytes holds them, under the mask of the compare."""
    limit = (1 << (8 * size)) - 1
    return sorted({v & mask & limit for v in bound_values(c)})


def scalar_bounds(shape: Shape, n: int) -> list[tuple[int, int]]:
    return sorted(shape.constants.get(n, ()))


def sentinels(shape: Shape, n: int) -> list[int]:
    """Constants a pointer argument is compared with before any access through it (never 0, never masked)."""
    if n in shape.late_constants:
        return []
    return sorted(c for c, mask in shape.constants.get(n, ()) if c and mask == FULL)


def required_kinds(shape: Shape) -> list[Required]:
    if not shape.leaf or shape.unknown:
        return []
    out: list[Required] = []
    ptrs = pointers(shape)
    for n in sorted(shape.tested & ptrs):
        out.append(Required("null", f"r{n}"))
    for n in sorted(ptrs):
        for c in sentinels(shape, n):
            out.append(Required("sentinel", f"r{n}", f"{c:08X}"))
    for n in sorted(shape.constants):
        if n in ptrs:
            continue
        for c, mask in scalar_bounds(shape, n):
            for v in bound_values(c):
                out.append(Required("bound", f"r{n}&{mask:08X}", f"{v & mask:08X}"))
    for (n, off, size), constants in sorted(shape.field_constants.items()):
        if (n, off) in shape.chased:
            continue
        for c, mask in sorted(constants):
            for v in field_values(c, mask, size):
                out.append(Required("field_bound", f"r{n}+{off:X}/{size}&{mask:08X}", f"{v:08X}"))
    for s, n, off, size, mask in sorted(shape.relations):
        if s in ptrs or (n, off) in shape.chased:
            continue
        for d in (-1, 0, 1):
            out.append(Required("relation", f"r{s}~r{n}+{off:X}/{size}&{mask:08X}", f"{d:+d}"))
    for n in sorted(shape.float_args):
        for c in FLOAT_CLASSES:
            out.append(Required("float", f"f{n}", c))
    for n in sorted(shape.paired_args):
        for c in FLOAT_CLASSES:
            out.append(Required("float_ps", f"p{n}", c))
    for n, off, size in sorted(shape.float_fields):
        for c in FLOAT_CLASSES:
            out.append(Required("float_field", f"r{n}+{off:X}/{size}", c))
    for dst, src in overlap_pairs(shape):
        out.append(Required("overlap_before", f"r{dst}<-r{src}"))
        out.append(Required("overlap_after", f"r{dst}<-r{src}"))
    return out


# --- templates --------------------------------------------------------------------------------------------------------

@dataclass
class Number:
    relative: bool
    value: int

    def text(self) -> str:
        if not self.relative:
            return f"{self.value:016X}" if self.value > FULL else f"{self.value & FULL:08X}"
        return "S" if not self.value else f"S{'+' if self.value > 0 else '-'}{abs(self.value):X}"


def parse_number(text: str) -> Number:
    if text.startswith("S"):
        return Number(True, 0 if text == "S" else int(text[2:], 16) * (-1 if text[1] == "-" else 1))
    return Number(False, int(text, 16))


@dataclass
class Template:
    label: str
    area: int = 0x100
    regs: dict[str, Number] = field(default_factory=dict)  # "r3" -> value (fN, pN: hexadecimal bits, not relative)
    mem: list[tuple[int, int, Number]] = field(default_factory=list)  # applied in order, a later line wins
    has_calls: bool = False
    reserve: str | None = None

    def copy(self) -> "Template":
        return Template(self.label, self.area, dict(self.regs), list(self.mem), self.has_calls, self.reserve)

    def base(self, n: int) -> int | None:
        """Offset from S of the pointer in rN, None if the template does not set it relative to S."""
        value = self.regs.get(f"r{n}")
        return value.value if value and value.relative else None

    def bytes_at(self) -> dict[int, tuple]:
        """{offset: byte, or (bit shift, Number) of a relative value}, after every mem line."""
        out: dict[int, tuple] = {}
        for off, size, number in self.mem:
            for i in range(size):
                out[off + i] = (number.text(), size - 1 - i)
        return out

    def word_at(self, off: int, size: int) -> int:
        """The value at `off`: 0 for an unset byte; a relative value counts as 0 (only constants are bounded)."""
        value = 0
        last: dict[int, int] = {}
        for at, sz, number in self.mem:
            for i in range(sz):
                last[at + i] = 0 if number.relative else (number.value >> (8 * (sz - 1 - i))) & 0xFF
        for i in range(size):
            value = (value << 8) | last.get(off + i, 0)
        return value

    def set_memory(self, off: int, size: int, value: int) -> bool:
        if off < 0 or off + size > MAX_AREA:
            return False
        self.mem.append((off, size, Number(False, value)))
        self.area = max(self.area, min(MAX_AREA, (off + size + 3) & ~3))
        return True

    def key(self) -> tuple:
        last: dict[int, tuple] = {}
        for off, size, number in self.mem:
            for i in range(size):
                last[off + i] = (number.relative, number.value, size, i) if number.relative else \
                    (0, (number.value >> (8 * (size - 1 - i))) & 0xFF)
        last = {k: v for k, v in last.items() if v != (0, 0)}
        return (tuple(sorted((k, v.text()) for k, v in self.regs.items())), tuple(sorted(last.items())), self.reserve)


LINE = re.compile(r"^(r|f|p)(\d+)\s*=\s*(\S+)$")


def parse_templates(text: str, function: str) -> list[Template]:
    """The cases of `function` in a hand-written file (grammar: gc_oracle.cpp, "Synthetic cases")."""
    out: list[Template] = []
    current: Template | None = None
    for raw in text.splitlines():
        line = raw.split("#", 1)[0].strip()
        if not line:
            continue
        words = line.split()
        if words[0] == "case":
            current = Template(words[2]) if len(words) >= 3 and words[1] == function else None
        elif current is None:
            continue
        elif words[0] == "area":
            current.area = int(words[1], 16)
        elif words[0] == "mem":
            current.mem.append((parse_number(words[1]).value, int(words[2], 0), parse_number(words[3])))
        elif words[0] == "call":
            current.has_calls = True
        elif words[0] == "reserve":
            current.reserve = words[1]
        elif words[0] == "end":
            out.append(current)
            current = None
        else:
            m = LINE.match(line)
            if m:
                current.regs[m[1] + m[2]] = parse_number(m[3])
    return out


def bare_template(shape: Shape) -> Template:
    """A zeroed area with each pointer apart from the others, each scalar 1."""
    t = Template("bare")
    cursor = 0x10
    for n in sorted(shape.gpr_args):
        if n in pointers(shape):
            accesses = shape.accesses.get(n, set())
            low = min((o for o, _, _ in accesses), default=0)
            high = max((o + s for o, s, _ in accesses), default=0x10)
            t.regs[f"r{n}"] = Number(True, cursor - low)
            cursor += (high - low + 0x13) & ~0xF
        else:
            t.regs[f"r{n}"] = Number(False, 1)
    t.area = min(MAX_AREA, max(0x100, (cursor + 0xFF) & ~0xFF))
    return t


# --- the grid ---------------------------------------------------------------------------------------------------------

def pattern_byte(offset: int) -> int:
    """Invented bytes, different from their neighbours, whose words read as ordinary floats."""
    return 0x41 + (offset * 3) % 61


def addresses_hold(shape: Shape, t: Template, skip: int | None = None) -> bool:
    """True when the template gives every field used as an address without a test (skip: the argument the case nulls)
    a pointer of its own: a case that moves the function to another path must not reach an address nothing set (the
    decompiled version would stop the run)."""
    relative = {}
    for off, _, number in t.mem:
        relative[off] = number.relative
    for n, off in shape.unguarded:
        base = t.base(n)
        if n != skip and base is not None and not relative.get(base + off, False):
            return False
    return True


def protected_offsets(shape: Shape, n: int) -> set[int]:
    """Offsets from pointer n an overlap pattern must keep: fields used as addresses or compared (their value chooses
    the path, and an address must stay valid)."""
    out = set()
    for arg, off in shape.chased:
        if arg == n:
            out.update(range(off, off + 4))
    for (arg, off, size) in shape.field_constants:
        if arg == n:
            out.update(range(off, off + size))
    for s, arg, off, size, _ in shape.relations:
        if arg == n:
            out.update(range(off, off + size))
    return out


def overlap_shifts(shape: Shape, dst: int, src: int) -> list[int]:
    """Values of (source pointer - destination pointer) to try: each pair of accessed offsets on the same address, and
    the source's start a byte or two either side of the destination's (A19 was a partial overlap)."""
    d0, d1, _ = ranges_of(shape, dst)
    s0, s1, _ = ranges_of(shape, src)
    shifts = {od - os for od, _, _ in shape.accesses[dst] for os, _, _ in shape.accesses[src]}
    shifts |= {d0 - s0 + delta for delta in (-2, -1, 1, 2)}
    return sorted(s for s in shifts if s + s0 < d1 and d0 < s + s1)


def overlap_case(shape: Shape, t: Template, dst: int, src: int, shift: int) -> Template | None:
    """The template with the source moved to destination + shift, the union of both ranges filled with a pattern,
    except what must keep its value; the source's own fields follow it. None when it cannot be placed."""
    d_base, s_base = t.base(dst), t.base(src)
    if d_base is None:
        return None
    d0, d1, _ = ranges_of(shape, dst)
    s0, s1, _ = ranges_of(shape, src)
    new_src = d_base + shift
    low = min(d_base + d0, new_src + s0)
    high = max(d_base + d1, new_src + s1)
    if low < 0 or high > MAX_AREA:
        return None
    dst_keep = {d_base + o for o in protected_offsets(shape, dst)}
    src_keep = {new_src + o for o in protected_offsets(shape, src)}
    for arg, off in shape.chased:  # an address in the other object's range: nothing proves it stays valid
        if arg == dst and new_src + s0 < d_base + off + 4 and d_base + off < new_src + s1:
            return None
        if arg == src and d_base + d0 < new_src + off + 4 and new_src + off < d_base + d1:
            return None
    case = t.copy()
    case.regs[f"r{src}"] = Number(True, new_src)
    set_bytes = set(t.bytes_at())
    for at in range(low, high):
        if at not in set_bytes and at not in dst_keep and at not in src_keep:
            case.mem.append((at, 1, Number(False, pattern_byte(at))))
    if s_base is not None:  # the source's fields the template set move with it
        for off, size, number in t.mem:
            if s_base + s0 <= off and off + size <= s_base + s1:
                moved = off - s_base + new_src
                if moved < 0 or moved + size > MAX_AREA:
                    return None
                case.mem.append((moved, size, number))
    case.area = max(case.area, min(MAX_AREA, (high + 3) & ~3))
    return case


def grid_cases(shape: Shape, templates: list[Template]) -> tuple[list[tuple[str, Template]], Counter]:
    """([(label, starting state)], kinds generated) of one function: every value of every kind on every template,
    the states a template already is left out, nothing twice."""
    out: list[tuple[str, Template]] = []
    counts: Counter = Counter()
    seen = {t.key() for t in templates}
    usable = [t for t in templates if not t.has_calls] or ([bare_template(shape)] if not templates else [])
    if not usable:
        return [], counts
    ptrs = pointers(shape)

    def add(kind: str, detail: str, t: Template, case: Template | None) -> None:
        if case is None:
            return
        key = case.key()
        if key in seen:
            return
        seen.add(key)
        counts[kind] += 1
        out.append((f"grid.{kind}.{detail}.{t.label}", case))

    def with_reg(t: Template, reg: str, value: int) -> Template:
        case = t.copy()
        case.regs[reg] = Number(False, value & (FULL if reg[0] == "r" else (1 << 64) - 1))
        return case

    for t in usable:
        for n in sorted(shape.tested & ptrs):
            add("null", f"r{n}", t, with_reg(t, f"r{n}", 0))
        if not addresses_hold(shape, t):
            counts["template_unsafe"] += 1
            continue
        for n in sorted(ptrs):
            for c in sentinels(shape, n):
                add("sentinel", f"r{n}_{c:08X}", t, with_reg(t, f"r{n}", c))
        for n in sorted(shape.constants):
            if n in ptrs:
                continue
            for c, mask in scalar_bounds(shape, n):
                base = t.regs[f"r{n}"].value if f"r{n}" in t.regs and not t.regs[f"r{n}"].relative else 0
                for v in bound_values(c):
                    value = (base & ~mask) | (v & mask)
                    add("bound", f"r{n}_{v:08X}", t, with_reg(t, f"r{n}", value))
        for (n, off, size), constants in sorted(shape.field_constants.items()):
            base = t.base(n)
            if (n, off) in shape.chased or base is None:
                continue
            for c, mask in sorted(constants):
                for v in bound_values(c):
                    case = t.copy()
                    limit = (1 << (8 * size)) - 1
                    word = (t.word_at(base + off, size) & ~mask) | (v & mask)
                    if case.set_memory(base + off, size, word & limit):
                        add("field_bound", f"r{n}_{off:X}_{v & limit:X}", t, case)
        for s, n, off, size, mask in sorted(shape.relations):
            base = t.base(n)
            if s in ptrs or (n, off) in shape.chased or base is None or base + off < 0 or base + off + size > MAX_AREA:
                continue
            value = t.word_at(base + off, size) & mask
            for d in (-1, 0, 1):
                add("relation", f"r{s}_{d:+d}_r{n}_{off:X}", t, with_reg(t, f"r{s}", (value + d) & FULL))
        for n in sorted(shape.float_args):
            for name, bits in FLOAT_REGISTER + FLOAT_REGISTER_DOUBLE:
                add("float", f"f{n}_{name}", t, with_reg(t, f"f{n}", int(bits, 16)))
        for n in sorted(shape.paired_args):
            for name, bits in FLOAT_REGISTER + FLOAT_REGISTER_DOUBLE:
                add("float_ps", f"p{n}_{name}", t, with_reg(t, f"p{n}", int(bits, 16)))
        float_args = sorted(shape.float_args)
        for i, a in enumerate(float_args):
            for b in float_args[i + 1:]:
                for first, second, tag in ((a, b, "qs"), (b, a, "sq")):
                    case = with_reg(t, f"f{first}", int(NAN_FIRST, 16))
                    case.regs[f"f{second}"] = Number(False, int(NAN_SECOND, 16))
                    add("nan_pair", f"f{first}_f{second}_{tag}", t, case)
        for n, off, size in sorted(shape.float_fields):
            base = t.base(n)
            if base is None:
                continue
            for name, bits in FLOAT_MEMORY if size == 4 else FLOAT_REGISTER:
                case = t.copy()
                word = bits if size == 4 else int(bits, 16)
                ok = case.set_memory(base + off, size, word) if size == 4 else \
                    case.set_memory(base + off, 4, word >> 32) and case.set_memory(base + off + 4, 4, word & FULL)
                if ok:
                    add("float_field", f"r{n}_{off:X}_{name}", t, case)
        for dst, src in overlap_pairs(shape):
            if t.base(src) is None and f"r{src}" in t.regs:
                continue  # a template that nulls the source shows nothing about an overlap
            d0, _, _ = ranges_of(shape, dst)
            s0, _, _ = ranges_of(shape, src)
            for shift in overlap_shifts(shape, dst, src):
                start = shift + s0 - d0
                name = "overlap_same" if not shift else ("overlap_before" if start < 0 else
                                                         ("overlap_after" if start > 0 else "overlap_start"))
                add(name, f"r{dst}_r{src}_{'m' if shift < 0 else 'p'}{abs(shift):X}", t,
                    overlap_case(shape, t, dst, src, shift))
    return out, counts


def case_text(function: str, label: str, case: Template) -> list[str]:
    lines = [f"case {function} {label}"]
    if case.area != 0x100:
        lines.append(f"area {case.area:X}")
    for reg in sorted(case.regs, key=lambda r: (r[0], int(r[1:]))):
        number = case.regs[reg]
        text = number.text() if reg[0] == "r" or number.relative else f"{number.value:016X}"
        lines.append(f"{reg} = {text}")
    if case.reserve:
        lines.append(f"reserve {case.reserve}")
    for off, size, number in case.mem:
        lines.append(f"mem S+{off:X} {size} {number.text()}")
    lines.append("end")
    return lines


# --- what the runs covered --------------------------------------------------------------------------------------------

def float_class(bits: int) -> str | None:
    """Class of a double-precision register image, None for an ordinary number."""
    sign, exponent, fraction = bits >> 63, (bits >> 52) & 0x7FF, bits & ((1 << 52) - 1)
    if exponent == 0x7FF:
        if fraction == 0:
            return "ninf" if sign else "pinf"
        return "qnan" if fraction >> 51 else "snan"
    if exponent == 0 and fraction == 0:
        return "nzero" if sign else "pzero"
    if exponent == 0 or 874 <= exponent <= 896:
        return "denormal"
    return None


def single_class(bits: int) -> str | None:
    sign, exponent, fraction = bits >> 31, (bits >> 23) & 0xFF, bits & 0x7FFFFF
    if exponent == 0xFF:
        if fraction == 0:
            return "ninf" if sign else "pinf"
        return "qnan" if fraction >> 22 else "snan"
    if exponent == 0:
        if fraction == 0:
            return "nzero" if sign else "pzero"
        return "denormal"
    return None


def case_values(record: dict) -> tuple[list[int], list[int], list[int], dict[int, tuple[int, int]]]:
    """(gpr, fpr, ps1, {address: (size, value)}) of a stored case: entry registers, and the bytes the decompiled
    version read, which is what the oracle kept of the memory."""
    gpr = [int(x, 16) for x in record["entry"]["gpr"]]
    fpr = [int(x, 16) for x in record["entry"]["fpr"]]
    ps1 = [int(x, 16) for x in record["entry"].get("ps1", ())]
    reads = {}
    for address, size, value in record.get("reads", ()):
        reads[int(address, 16)] = (int(size), int(value, 16))
    return gpr, fpr, ps1, reads


def read_at(reads: dict[int, tuple[int, int]], address: int, size: int) -> int | None:
    """The `size` bytes at `address` from the recorded reads, None if they were not all read (reads are recorded by
    access, at least as wide as the field the decompiled code loaded)."""
    if address in reads and reads[address][0] == size:
        return reads[address][1] & ((1 << (8 * size)) - 1)
    for at, (width, value) in reads.items():
        if at <= address and address + size <= at + width:
            return (value >> (8 * (at + width - address - size))) & ((1 << (8 * size)) - 1)
    return None


def satisfied(shape: Shape, record: dict) -> set[Required]:
    """The requirements one stored case meets, from its values (a hand-written case or a real call counts as much as
    a generated one)."""
    gpr, fpr, ps1, reads = case_values(record)
    out: set[Required] = set()
    ptrs = pointers(shape)
    for n in sorted(shape.tested & ptrs):
        if gpr[n] == 0:
            out.add(Required("null", f"r{n}"))
    for n in sorted(ptrs):
        for c in sentinels(shape, n):
            if gpr[n] == c:
                out.add(Required("sentinel", f"r{n}", f"{c:08X}"))
    for n in sorted(shape.constants):
        if n in ptrs:
            continue
        for c, mask in scalar_bounds(shape, n):
            for v in bound_values(c):
                if gpr[n] & mask == v & mask:
                    out.add(Required("bound", f"r{n}&{mask:08X}", f"{v & mask:08X}"))
    for (n, off, size), constants in shape.field_constants.items():
        if (n, off) in shape.chased:
            continue
        value = read_at(reads, (gpr[n] + off) & FULL, size)
        if value is None:
            continue
        for c, mask in constants:
            for v in field_values(c, mask, size):
                if value & mask == v:
                    out.add(Required("field_bound", f"r{n}+{off:X}/{size}&{mask:08X}", f"{v:08X}"))
    for s, n, off, size, mask in shape.relations:
        if s in ptrs or (n, off) in shape.chased:
            continue
        value = read_at(reads, (gpr[n] + off) & FULL, size)
        if value is None:
            continue
        d = _signed((gpr[s] - (value & mask)) & FULL, 32)
        if d in (-1, 0, 1):
            out.add(Required("relation", f"r{s}~r{n}+{off:X}/{size}&{mask:08X}", f"{d:+d}"))
    for n in shape.float_args:
        c = float_class(fpr[n])
        if c:
            out.add(Required("float", f"f{n}", c))
    for n in shape.paired_args:
        c = float_class(ps1[n]) if ps1 else None
        if c:
            out.add(Required("float_ps", f"p{n}", c))
    for n, off, size in shape.float_fields:
        value = read_at(reads, (gpr[n] + off) & FULL, size)
        if value is not None:
            c = single_class(value) if size == 4 else float_class(value)
            if c:
                out.add(Required("float_field", f"r{n}+{off:X}/{size}", c))
    for dst, src in overlap_pairs(shape):
        if not gpr[dst] or not gpr[src]:
            continue
        d0, d1, _ = ranges_of(shape, dst)
        s0, s1, _ = ranges_of(shape, src)
        a0, a1, b0, b1 = gpr[dst] + d0, gpr[dst] + d1, gpr[src] + s0, gpr[src] + s1
        if b0 < a1 and a0 < b1 and b0 != a0:
            out.add(Required("overlap_before" if b0 < a0 else "overlap_after", f"r{dst}<-r{src}"))
    return out


# --- commands ---------------------------------------------------------------------------------------------------------

def shapes_of(game_cfg: dict, version: str, status: str | None) -> dict[str, tuple[int, Shape]]:
    """{function: (address, shape)} of the enabled rows of the table in `status` (None: every enabled row)."""
    import decomp_functions as df
    import toolchain as tc
    manifest = tc.GENERATED / game_cfg["_dir"].name / version / "manifest.json"
    if not manifest.exists():
        raise SystemExit(f"{manifest} missing: extract the disc first (tools/extract.py)")
    disc_root = Path(json.loads(manifest.read_text(encoding="utf-8"))["disc_root"])
    if not disc_root.exists():  # a worktree: the manifest names the main checkout's folder
        raise SystemExit(f"{disc_root} missing")
    words: dict[int, list[int]] = {}
    entries = df.resolve(game_cfg, version, disc_root, df._layout(game_cfg, disc_root), words=words)
    return {f.name: (a, shape_of(words[a], a)) for a, f in entries if status is None or f.status == status}


def templates_of(game_cfg: dict, name: str) -> list[Template]:
    folder = game_cfg["_dir"] / "decomp" / "oracle_cases"
    out: list[Template] = []
    for path in sorted(folder.glob("*.txt"), key=lambda p: p.name):
        text = path.read_text(encoding="utf-8")
        if f"case {name} " in text:
            out += parse_templates(text, name)
    return out


def cases_command(args, oracle) -> int:
    """`cases --grid`: writes <out>/<ID>/grid_<function>.txt for every version, deterministically."""
    import toolchain as tc
    if not args.grid:
        raise SystemExit("cases: --grid is the only mode (generated value grids)")
    game = oracle.game_name(args.game)
    game_cfg = tc.load_game(game)
    out = Path(args.out or DEFAULT_OUT)
    out = out if out.is_absolute() else tc.ROOT / out
    build_root = (tc.ROOT / "build").resolve()
    if build_root not in out.resolve().parents:
        raise SystemExit(f"--out {out}: must be a folder under build/ (generated cases are never tracked)")
    wanted = [x for x in (args.functions or "").split(",") if x]
    totals: dict[str, Counter] = {}
    per_version: dict[str, dict[str, str]] = {}
    for version in oracle.versions_of(game_cfg, args.versions):
        shapes = shapes_of(game_cfg, version, args.status)
        unknown = [n for n in wanted if n not in shapes]
        if unknown:
            raise SystemExit(f"--functions: not rows of status {args.status}: {', '.join(unknown)}")
        folder = out / version
        if not args.list:
            folder.mkdir(parents=True, exist_ok=True)
            for old in folder.glob("grid_*.txt"):
                old.unlink()
        totals[version] = Counter()
        per_version[version] = {}
        written: list[Path] = []
        applied = kindless = no_shape = 0
        for name in sorted(shapes):
            if wanted and name not in wanted:
                continue
            _, shape = shapes[name]
            required = required_kinds(shape)
            if shape.unknown or not shape.leaf:
                no_shape += 1
                print(f"{version} {name}: no shape ({shape.unknown or 'not a leaf'})")
                continue
            if not required:
                kindless += 1
                continue
            cases, counts = grid_cases(shape, templates_of(game_cfg, name))
            applied += 1
            totals[version].update(counts)
            text = [GENERATED_HEADER,
                    f"# Generated by tools/decomp_oracle.py cases --grid: invented values on the hand-written cases of "
                    f"{name}. Never tracked."]
            for label, case in cases:
                text += case_text(name, label, case)
            body = "\n".join(text) + "\n"
            per_version[version][name] = body
            if not args.list:
                (folder / f"grid_{name}.txt").write_text(body, encoding="utf-8", newline="\n")
                written.append(folder / f"grid_{name}.txt")
            line = ", ".join(f"{k} {v}" for k, v in sorted(counts.items()))
            if args.list or args.verbose:
                print(f"{version} {name}: {len(cases)} cases ({line}); required: {len(required)}")
        print(f"== {version}: {applied} functions with a required kind, {kindless} without, {no_shape} without a shape, "
              f"{sum(totals[version].values())} cases: "
              f"{', '.join(f'{k} {v}' for k, v in sorted(totals[version].items()))}")
        if not args.list:
            manifest = getattr(args, "manifest", None)  # a test gives one under build/
            added = oracle.record_generated_cases(written, Path(manifest).resolve() if manifest else None)  # the guard
            print(f"== {version}: grid hash {oracle.synthetic_hash(game_cfg, folder)} (the `synthetic` of a run on it); "
                  f"{added} new digests in the manifest of generated cases")
    versions = list(per_version)
    if len(versions) > 1:
        differ = sorted(n for n in set().union(*per_version.values())
                        if len({per_version[v].get(n) for v in versions}) > 1)
        print(f"== {len(differ)} functions with different grids between {', '.join(versions)}"
              + (f": {', '.join(differ)}" if differ else ""))
    return 0


def records(oracle, bench: Path, game: str, label: str, version: str, *kinds: str, skipped: list[str] | None = None):
    """The records of these kinds in the oracle files of (label, version). An unreadable line is skipped here: `report`
    counts it as a problem of its own, and this module only prints warnings. A grid label is not read by `report`, so
    report_grid passes `skipped` to learn of them: a damaged mismatch line must not read as no difference."""
    wanted = [f'"kind":"{k}"' for k in kinds]
    for path in sorted(oracle.oracle_dir(bench, game, label, version).glob("oracle-*.jsonl")):
        with path.open(encoding="utf-8", errors="replace") as f:
            for line in f:
                if any(w in line for w in wanted):
                    try:
                        yield json.loads(line)
                    except json.JSONDecodeError:
                        if skipped is not None:
                            skipped.append(path.name)


def seen_requirements(oracle, bench: Path, game: str, labels: list[str], version: str,
                      shapes: dict[str, tuple[int, Shape]]) -> dict[str, set[Required]]:
    """{function: requirements met} by the stored cases of `labels` in `version`."""
    out: dict[str, set[Required]] = defaultdict(set)
    for label in labels:
        for rec in records(oracle, bench, game, label, version, "case"):
            name = rec.get("function")
            if name in shapes:
                out[name] |= satisfied(shapes[name][1], rec)
    return out


def report_kinds(oracle, game_cfg: dict, bench: Path, game: str, labels: list[str], versions: list[str]) -> int:
    """Warnings of `report`: a required kind no stored case shows. Never a problem: nothing here refuses a promotion
    (refusing would change what `verified` means). Returns the number of functions with a missing kind."""
    print("Required case kinds (shape of the original; warning only, never refuses a promotion):")
    flagged: set[str] = set()
    for version in versions:
        try:
            shapes = shapes_of(game_cfg, version, None)
        except SystemExit as e:
            print(f"  {version}: not checked: {e}")
            continue
        seen = seen_requirements(oracle, bench, game, labels, version, shapes)
        checked = 0
        total = 0
        for name in sorted(shapes):
            shape = shapes[name][1]
            if shape.unknown or not shape.leaf:
                print(f"  {version} {name}: no shape ({shape.unknown or 'not a leaf'}): kinds not checked")
                continue
            required = set(required_kinds(shape))
            if not required:
                continue
            checked += 1
            total += len(required)
            missing = sorted(str(r) for r in required - seen.get(name, set()))
            if missing:
                flagged.add(name)
                shown = ", ".join(missing[:8]) + (f", ... ({len(missing)} in all)" if len(missing) > 8 else "")
                print(f"  KIND MISSING {version} {name}: {shown}")
        print(f"  {version}: {checked} functions with a required kind, {total} requirements")
    print(f"  {len(flagged)} functions with a missing kind in at least one version"
          + (" (tools/decomp_oracle.py cases --grid, run --grid, then report --grid-label)" if flagged else ""))
    return len(flagged)


def label_kind(label: str) -> str:
    if not label:
        return "real calls"
    return label.split(".")[1] if label.startswith("grid.") else "hand"


# One register in the differences of a mismatch record, as describe() of runtime/core/decomp/gc_oracle_compare.h writes
# it. Anything else (a byte, a call, cr2-cr4, no-return, reservation, unjournaled) does not fit, so it is never allowed.
REGISTER_DIFFERENCE = re.compile(r"(?P<name>[rf]\d+(?:\.ps1)?)(?: bits)?: original (?P<original>[0-9A-F]+), "
                                 r"decompiled (?P<decompiled>[0-9A-F]+)")
ALLOWED_REGISTER = re.compile(r"(?P<name>[rf]\d+(?:\.ps1)?)(?::(?P<mask>[0-9A-Fa-f]+))?(?P<nan>:nan)?")
ALL_BITS = 0xFFFFFFFFFFFFFFFF


@dataclass(frozen=True)
class TriageRow:
    """A line of grid_triage.tsv. It sorts a difference only if the label matches and everything the record shows is
    allowed: `registers` is {register: bits that may differ}, `nan` the registers that must hold a NaN in both versions
    (a difference in the low bits of a number is an error, and a NaN turned into an infinity is too), and nothing
    written is ever allowed."""
    pattern: re.Pattern
    verdict: str
    registers: dict[str, int]
    nan: frozenset[str]
    reason: str

    def refused(self, differences: list[str]) -> list[str]:
        """The items of a record's differences this row does not allow. A record that lists nothing is refused too:
        nothing would show what is being sorted."""
        out = []
        for text in differences:
            m = REGISTER_DIFFERENCE.fullmatch(text)
            if m is None or m["name"] not in self.registers:
                out.append(text)
                continue
            values = int(m["original"], 16), int(m["decompiled"], 16)
            if (values[0] ^ values[1]) & ~self.registers[m["name"]] & ALL_BITS or \
                    (m["name"] in self.nan and not all(float_class(v) in ("qnan", "snan") for v in values)):
                out.append(text)
        return out if differences else ["no difference listed in the record"]


def sort_difference(rows: list[TriageRow], rec: dict) -> tuple[TriageRow | None, list[str]]:
    """(the row that sorts this mismatch record, None if it stays open; what a row of its label refused). A real call
    has no label, so it is never sorted."""
    label = rec.get("synthetic") or ""
    refused: list[str] = []
    for row in rows if label.startswith("grid.") else ():
        if row.pattern.search(label):
            refused = row.refused(rec.get("differences") or [])
            if not refused:
                return row, []
    return None, refused


@dataclass
class GridVerdict:
    """What report_grid hands to `report`. `open_differences`: {(version, function): differences no triage line sorts}.
    `unread`: what stops the grid from saying there is none (a label with no results, a run stopped before its end)."""
    open_differences: Counter
    unread: list[str]


def run_grid_hash(oracle, bench: Path, game: str, label: str, version: str) -> str:
    """The hash of the cases a stored grid run says it ran (`synthetic` of run-<ID>.json, written by `run --grid`)."""
    path = oracle.oracle_dir(bench, game, label, version) / f"run-{version}.json"
    if not path.exists():
        return f"unknown (no {path.name})"
    return json.loads(path.read_text(encoding="utf-8")).get("synthetic") or "none (run without cases)"


def report_grid(oracle, bench: Path, game: str, labels: list[str], versions: list[str], triage: dict,
                sources: str | None = None) -> GridVerdict:
    """`report --grid-label`: what the grid runs show, apart from the promotion rule. A difference a triage line allows
    prints SORTED under its class; any other prints DIFFERENCE, with what its line did not allow. The caller refuses
    the functions of `open_differences`, and only those; a sorted difference refuses nothing.

    Two counters answer "what was not compared", and they count different things: `cases` are the cases a run loaded
    (summary synthetic_not_compared), `real calls` the calls the scenario made (summary not_compared). One case can
    cost all the calls of a function: a store of the original outside RAM makes it not comparable (gc_oracle.cpp
    compare_call), and each later call and case of that function then runs the original alone. NOT COMPARED gives both
    and the reason, function by function; NOT RUN gives the cases that never ran (a case runs at the first call of its
    function). `sources`: current oracle sources hash; a grid run built from others is reported, and what it shows
    counts all the same: an open difference is not excused by its age."""
    print(f"Grid runs {', '.join(labels)} (they never promote; an open difference refuses its function):")
    open_differences: Counter = Counter()
    unread: list[str] = []
    for version in versions:
        compared: Counter = Counter()
        different: dict[tuple[str, str], list[dict]] = defaultdict(list)
        stats = Counter()
        partial: list[dict] = []
        damaged: list[str] = []
        for label in labels:
            if not any(oracle.oracle_dir(bench, game, label, version).glob("oracle-*.jsonl")):
                print(f"  {version}: no oracle file for {label}")
                unread.append(f"{version} {label}: no oracle file")
                continue
            print(f"  {version} {label}: grid hash {run_grid_hash(oracle, bench, game, label, version)}")
            for rec in records(oracle, bench, game, label, version, "header", "end", "summary", "case", "mismatch",
                               skipped=damaged):
                tag = rec.get("synthetic") or ""
                if rec["kind"] == "header":
                    stats["runs"] += 1
                    if sources and rec.get("sources") != sources:
                        print(f"  WARNING {version} {label}: built from sources {rec.get('sources')}, not the current "
                              f"{sources}: what follows is about another build")
                elif rec["kind"] == "end":
                    stats["ended"] += 1
                elif rec["kind"] == "summary":
                    stats["divergent"] += int(rec.get("fmadds_dolphin_divergent", 0))
                    stats["cases_not_compared"] += int(rec.get("synthetic_not_compared", 0))
                    stats["calls"] += int(rec.get("calls", 0))
                    stats["calls_not_compared"] += int(rec.get("not_compared", 0))
                    stats["calls_different"] += int(rec.get("mismatches", 0))
                    ran = int(rec.get("synthetic_compared", 0)) + int(rec.get("synthetic_not_compared", 0))
                    rec["never_ran"] = max(int(rec.get("synthetic_cases", 0)) - ran, 0)
                    stats["cases_never_ran"] += rec["never_ran"]
                    if rec["never_ran"] or int(rec.get("not_compared", 0)) or int(rec.get("synthetic_not_compared", 0)):
                        partial.append(rec)
                else:
                    if tag.startswith("grid."):
                        compared[(rec["function"], label_kind(tag))] += 1
                    if rec["kind"] == "mismatch":
                        different[(rec["function"], label_kind(tag))].append(rec)
        counts: Counter = Counter()
        for (name, kind), found in sorted(different.items()):
            outcome = [sort_difference(triage.get(name, []), rec) for rec in found]
            sorted_rows = [row for row, _ in outcome if row]
            still_open = [(rec, why) for rec, (row, why) in zip(found, outcome) if not row]
            for row in sorted_rows:
                counts[row.verdict] += 1
            counts["open"] += len(still_open)
            open_differences[(version, name)] += len(still_open)
            of = f"{{}} of {compared[(name, kind)]} cases" if compared[(name, kind)] else "{}"
            if sorted_rows:
                row = sorted_rows[0]
                print(f"  SORTED {version} {name} {kind}: {of.format(len(sorted_rows))}, class {row.verdict}, only "
                      f"{', '.join(row.registers)} within its allowed bits{', on a NaN' if row.nan else ''}, nothing "
                      f"written")
            if still_open:
                example, why = still_open[0]
                shown = why or example.get("differences", [])
                print(f"  DIFFERENCE {version} {name} {kind}: {of.format(len(still_open))}, e.g. "
                      f"{example.get('synthetic') or 'a real call'}: {'; '.join(shown[:3])}"
                      + (" (the label is on a triage line, which does not allow this)" if why else ""))
        for rec in partial:
            if int(rec.get("not_compared", 0)) or int(rec.get("synthetic_not_compared", 0)):
                print(f"  NOT COMPARED {version} {rec['function']}: {rec.get('not_compared', 0)} of "
                      f"{rec.get('calls', 0)} real calls, {rec.get('synthetic_not_compared', 0)} of "
                      f"{rec.get('synthetic_cases', 0)} cases: {not_compared_reason(rec)}")
            if rec["never_ran"]:
                print(f"  NOT RUN {version} {rec['function']}: {rec['never_ran']} of {rec.get('synthetic_cases', 0)} "
                      f"cases (the scenarios of this run did not call the function)")
        cut_short = stats["runs"] - stats["ended"]
        if damaged:
            print(f"  WARNING {version}: {len(damaged)} damaged lines in {', '.join(sorted(set(damaged)))}: what they "
                  f"held appears nowhere below")
            unread.append(f"{version}: {len(damaged)} damaged lines")
        if cut_short:
            print(f"  WARNING {version}: {cut_short} of {stats['runs']} runs have no end line (stopped early): cases "
                  f"and calls after the stop appear nowhere below")
            unread.append(f"{version}: {cut_short} of {stats['runs']} runs stopped early")
        print(f"  {version}: {sum(compared.values())} generated cases compared, {sum(len(r) for r in different.values())} "
              f"differences ({', '.join(f'{k} {v}' for k, v in sorted(counts.items()) if v) or 'none'}), "
              f"{stats['cases_not_compared']} cases not compared, {stats['cases_never_ran']} cases never run; "
              f"real calls: {stats['calls']}, {stats['calls_not_compared']} not compared, {stats['calls_different']} "
              f"with a difference; {stats['divergent']} compared calls with an fmadds Dolphin would flush "
              f"(fmadds_dolphin_divergent, real and synthetic)")
    open_differences = +open_differences  # no line for a function with nothing open
    if open_differences:
        names = sorted({name for _, name in open_differences})
        print(f"  {len(names)} functions with an open difference, refused: {', '.join(names)}")
    return GridVerdict(open_differences, unread)


def not_compared_reason(rec: dict) -> str:
    """Why the calls of a summary were not compared. The executable counts the real calls parked in a callee of the
    original (parked_in_original) and those whose original took "FPU unavailable" (fpu_reclaimed_in_original) in
    not_compared without a reason (gc_oracle.cpp); tools/decomp_oracle.py report counts them apart. The rest, real or
    generated, has the function's reason, if any."""
    parked = int(rec.get("parked_in_original", 0))
    reclaimed = int(rec.get("fpu_reclaimed_in_original", 0))
    parts = []
    if parked:
        parts.append(f"{parked} real calls parked in a callee of the original (parked_in_original, counted apart)")
    if reclaimed:
        parts.append(f"{reclaimed} real calls whose original took FPU unavailable (fpu_reclaimed_in_original, "
                     f"counted apart)")
    rest = max(int(rec.get("not_compared", 0)) - parked - reclaimed, 0) + int(rec.get("synthetic_not_compared", 0))
    if rest or not parts:
        why = rec.get("reason") or "no reason recorded"
        parts.append(f"{rest} others: {why}" if parts else why)
    return "; ".join(parts)


def read_triage(path: Path) -> dict[str, list[TriageRow]]:
    """grid_triage.tsv. A line must say what may differ: one that does not (the older four columns, a register list
    the grammar does not read, writes other than none) stops the report instead of sorting more than it says."""
    out: dict[str, list[TriageRow]] = defaultdict(list)
    if not path.exists():
        return out
    for number, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not raw.strip() or raw.startswith("#"):
            continue
        fields = raw.split("\t", 5)
        if len(fields) != 6 or not all(f.strip() for f in fields):
            raise SystemExit(f"{path}:{number}: expected <function> <label regular expression> <class> <registers> "
                             f"<writes> <reason>, tab-separated")
        name, pattern, verdict, allowed, writes, reason = fields
        if writes != "none":
            raise SystemExit(f"{path}:{number}: writes {writes!r}: only none is read (a line never allows a byte "
                             f"written)")
        registers: dict[str, int] = {}
        nan: set[str] = set()
        for item in allowed.split(","):
            m = ALLOWED_REGISTER.fullmatch(item)
            if m is None or (m["nan"] and not m["name"].startswith("f")):
                raise SystemExit(f"{path}:{number}: {item!r} is not <register>[:<hexadecimal mask>][:nan], :nan on a "
                                 f"floating-point register")
            registers[m["name"]] = int(m["mask"], 16) if m["mask"] else ALL_BITS
            if m["nan"]:
                nan.add(m["name"])
        out[name].append(TriageRow(re.compile(pattern), verdict, registers, frozenset(nan), reason))
    return out


# --- gate cases: generated states toward the blocks no compared call ran ----------------------------------------------
#
# A gate is a conditional branch ending a block that some compared call ran, one of whose successors starts a block that
# no compared call ran (stored oracle results). For each gate a concolic search over the machine code of the original
# (never the decompiled source) looks for a starting state that takes it. A small model of the original runs from a
# state (argument registers, fields of objects laid out in the scratch area, results of the simulated calls: the
# `call` lines of a case). If the gate's block was not reached, the last branch on the way whose other side leads there
# and whose compared value is a function of ONE input (an argument, a field, a call result, through additions, masks,
# rotations, sign extensions, a count of leading zeros) gets that input changed so that it goes the other way, every
# earlier branch on the same input keeping its side; then the model runs again. No solver: a branch on two inputs, a
# global, a float or a stack slot is not steered (the model follows the side that can still reach the gate and counts
# it as assumed). The model reads nothing of the game but the code words: a global's value is unknown.
#
# Safety before a case is written: a decompiled access outside guest RAM stops the whole run (gc_abi.cpp
# memory_fault). Every path from the case's state is walked, both sides of each branch the model cannot decide
# (bounded): an access through an input that holds a number makes that input a pointer to a zeroed object of its own in
# the area when its tests allow it; otherwise, or when the walk is cut, the case is not written.
# shortcut: one input per branch and no jump table (a bctr inside the function ends the path, so its cases are
# dropped); a solver (not in the tool list) or a jump-table reader would reach more gates.

GATE_STEPS = 20_000          # instructions of one concrete run
GATE_ITERATIONS = 32         # runs of the search of one gate
SAFETY_PATHS = 512           # paths of the safety walk of one case
SAFETY_VISITS = 3            # passes through one undecided branch on one path of the safety walk
SAFETY_RESTARTS = 16
POINTER_SAMPLE = 0x80400000  # stands for a pointer into the area when a pointer input's tests are checked
GUEST_RAM = (0x80000000, 0x81800000)
VOLATILE = (0,) + tuple(range(5, 13))  # registers a call leaves unknown (r3, r4: its results)
DEFAULT_GATE_OUT = "build/oracle-gates"


@dataclass(frozen=True)
class Ptr:
    """A pointer: the object of input `region` (or "stack") + off."""
    region: object
    off: int


def _apply(op: tuple, x: int) -> int:
    kind = op[0]
    if kind == "add":
        return (x + op[1]) & FULL
    if kind == "and":
        return x & op[1]
    if kind == "or":
        return x | op[1]
    if kind == "xor":
        return x ^ op[1]
    if kind == "rotl":
        sh = op[1] & 31
        return ((x << sh) | (x >> (32 - sh))) & FULL if sh else x
    if kind == "neg":
        return (-x) & FULL
    if kind == "sext":
        return _signed(x & ((1 << op[1]) - 1), op[1]) & FULL
    if kind == "sra":
        return (_signed(x, 32) >> op[1]) & FULL
    if kind == "clz":
        return 32 - x.bit_length()
    if kind == "mul":
        return (x * op[1]) & FULL
    raise ValueError(op)


def _forward(ops: tuple, x: int) -> int:
    for op in ops:
        x = _apply(op, x)
    return x


def _invert(ops: tuple, target: int) -> int | None:
    """An input whose image by `ops` may be `target` (bits nothing constrains at 0); None when there is none. The
    caller checks the result forward: an inversion through a mask or a sign extension is only a candidate."""
    t = target & FULL
    for op in reversed(ops):
        kind = op[0]
        if kind == "add":
            t = (t - op[1]) & FULL
        elif kind == "and":
            if t & ~op[1] & FULL:
                return None
        elif kind == "xor":
            t ^= op[1]
        elif kind == "rotl":
            sh = op[1] & 31
            t = ((t >> sh) | (t << (32 - sh))) & FULL if sh else t
        elif kind == "neg":
            t = (-t) & FULL
        elif kind == "sext":
            t &= (1 << op[1]) - 1
        elif kind == "sra":
            t = (t << op[1]) & FULL
        elif kind == "clz":
            if t > 32:
                return None
            t = 0 if t == 32 else 1 << (31 - t)
        elif kind == "mul":
            if not op[1] or t % op[1]:
                return None
            t //= op[1]
    return t


def _compare(a: int, b: int, signed: bool) -> tuple[bool, bool, bool]:
    if signed:
        a, b = _signed(a, 32), _signed(b, 32)
    return (a < b, a > b, a == b)


@dataclass(frozen=True)
class Test:
    """A branch side on one input: f(input) (f: `ops`) compared with `const` (`swapped`: the input was the right
    operand), condition bit `bit` (0 lt, 1 gt, 2 eq) equal to `want`."""
    ops: tuple
    const: int
    signed: bool
    swapped: bool
    bit: int
    want: bool

    def holds(self, x: int) -> bool:
        v = _forward(self.ops, x)
        bits = _compare(self.const, v, self.signed) if self.swapped else _compare(v, self.const, self.signed)
        return bits[self.bit] == self.want


def solve_input(tests: list[Test], width: int, current: int) -> int | None:
    """A value of `width` bytes meeting every test: the values around each constant pulled back through its ops, then
    pairs of them combined; None when none does. Deterministic."""
    limit = (1 << (8 * width)) - 1 if width < 4 else FULL
    pool = [current & limit, 0, 1, limit, 0x80000000 & limit, 0x7FFFFFFF & limit]
    for t in tests:
        for target in (t.const, t.const - 1, t.const + 1, t.const + 2, t.const - 2, 0, FULL):
            x = _invert(t.ops, target & FULL)
            if x is not None:
                pool.append(x & limit)
    pool = list(dict.fromkeys(pool))
    for x in pool:
        if all(t.holds(x) for t in tests):
            return x
    for a in pool[:48]:
        for b in pool[:48]:
            for x in (a | b, a & ~b & limit, a ^ b):
                if all(t.holds(x) for t in tests):
                    return x
    return None


@dataclass
class Event:
    """A conditional branch the run met: taken or not, and how to steer it (None: not steerable)."""
    pc: int
    taken: bool
    steer: tuple | None    # (input, ops, const, signed, swapped, bit, value of the bit that takes the branch)
    target: int | None     # address when taken (None: unknown)
    fall: int


@dataclass
class Trace:
    reached: bool = False
    end: str = ""
    steps: int = 0
    calls: int = 0
    assumed: int = 0
    events: list = field(default_factory=list)
    inputs: set = field(default_factory=set)       # inputs read
    extents: dict = field(default_factory=dict)    # region -> [low, high) of the accesses
    unsafe: tuple | None = None                     # (pc, provenance of the address) of an access that would fault
    undecided: list = field(default_factory=list)  # fork indexes past the given list (safety walk)
    detail: str = ""

    def touch(self, region, off: int, size: int) -> None:
        if region == "stack":
            return
        lo, hi = self.extents.get(region, (off, off + size))
        self.extents[region] = (min(lo, off), max(hi, off + size))


NONE = (None, None)  # an unknown value


def _branch_target(w: int, pc: int) -> int:
    if w >> 26 == 18:
        return (pc + _signed(w & 0x3FFFFFC, 26)) & FULL if not w & 2 else w & 0x3FFFFFC
    return (pc + _signed(w & 0xFFFC, 16)) & FULL if not w & 2 else w & 0xFFFC


class GateModel:
    """Concrete run of one original from an assignment of its inputs. Inputs: ("arg", n); ("ret", k, n), register n
    after the k-th call (1-based, the order of the case's `call` lines); ("fld", region, off, size), a field of the
    object of input `region`. An assignment maps an input to a number or to "ptr" (a zeroed object of its own in the
    area); an input not assigned is 0. A register holds (value, provenance): value an int, a Ptr or None (unknown);
    provenance (input, ops) when the value is ops(input), else None."""

    def __init__(self, words: list[int], address: int, no_return: set[int], helpers: dict | None = None):
        self.words, self.address, self.no_return = words, address, no_return
        self.helpers = helpers or {}  # call target -> register_helper() of a save/restore helper
        self.end = address + 4 * len(words)
        self.preds: dict[int, list[int]] = defaultdict(list)
        for i, w in enumerate(words):
            pc = address + 4 * i
            for s in self.successors(pc, w):
                self.preds[s].append(pc)
        self.reach_cache: dict[int, set[int]] = {}

    def inside(self, pc) -> bool:
        return isinstance(pc, int) and self.address <= pc < self.end

    def successors(self, pc: int, w: int) -> list[int]:
        prim, xo = w >> 26, (w >> 1) & 1023
        out = []
        if prim in (16, 18) and not w & 1:
            out.append(_branch_target(w, pc))
            if prim == 18 or ((w >> 21) & 0x14) == 0x14:
                return [t for t in out if self.inside(t)]
        elif prim == 19 and xo in (16, 528) and not w & 1 and ((w >> 21) & 0x14) == 0x14:
            return []
        elif prim == 18 and w & 1 and _branch_target(w, pc) in self.no_return:
            return []
        out.append(pc + 4)
        return [t for t in out if self.inside(t)]

    def distance(self, pc, target: int) -> int | None:
        """Instructions from pc to target in the static graph (calls return, a jump table leads nowhere), None if
        target cannot be reached."""
        if not self.inside(pc):
            return None
        if target not in self.reach_cache:
            dist, todo = {target: 0}, [target]
            for at in todo:  # breadth first, backwards
                for p in self.preds.get(at, ()):
                    if p not in dist:
                        dist[p] = dist[at] + 1
                        todo.append(p)
            self.reach_cache[target] = dist
        return self.reach_cache[target].get(pc)

    def can_reach(self, pc, target: int) -> bool:
        return self.distance(pc, target) is not None

    @staticmethod
    def value_of(src, assign: dict) -> tuple:
        a = assign.get(src, 0)
        return (Ptr(src, 0), None) if a == "ptr" else (a, (src, ()))

    @staticmethod
    def compare(a: tuple, b: tuple, signed: bool):
        """A cr field ((lt, gt, eq), steer) with steer (input, ops, const, signed, swapped) or None; None if unknown."""
        va, vb = a[0], b[0]
        if isinstance(va, Ptr) or isinstance(vb, Ptr):
            if isinstance(va, Ptr) and isinstance(vb, Ptr):
                return (_compare(va.off & FULL, vb.off & FULL, signed), None) if va.region == vb.region else None
            ptr, other, first = (va, vb, True) if isinstance(va, Ptr) else (vb, va, False)
            if other != 0 or ptr.off:
                return None
            # a pointer into the area: nonzero, at or above 0x80000000 (negative as a signed number)
            bits = _compare(POINTER_SAMPLE, 0, signed) if first else _compare(0, POINTER_SAMPLE, signed)
            return (bits, (ptr.region, (), 0, signed, not first) if ptr.region != "stack" else None)
        if not isinstance(va, int) or not isinstance(vb, int):
            return None
        steer = None
        if a[1]:
            steer = (a[1][0], a[1][1], vb, signed, False)
        elif b[1]:
            steer = (b[1][0], b[1][1], va, signed, True)
        return (_compare(va, vb, signed), steer)

    def run(self, assign: dict, target: int | None, forks: list[bool] | None = None) -> Trace:
        """One run from the entry. `target`: the address the search wants (an undecided branch takes the side that
        can still reach it). `forks`: safety walk, the sides of the undecided branches in order (past the list: the
        taken side, its index noted in `undecided`)."""
        tr = Trace()
        regs: list = [NONE] * 32
        written: set[int] = set()
        for n in ARG_GPRS:
            regs[n] = self.value_of(("arg", n), assign)
        regs[1] = (Ptr("stack", 0), None)
        cr: list = [None] * 8
        mem: dict = {}
        spr = {8: NONE, 9: NONE}
        calls = 0
        visits: Counter = Counter()
        fork_i = 0
        pc = self.address

        def get(n: int) -> tuple:
            v = regs[n]
            if n in ARG_GPRS and n not in written:
                tr.inputs.add(("arg", n))
            if v[1] and v[1][0][0] == "ret":
                tr.inputs.add(v[1][0])
            return v

        def put(n: int, v: tuple) -> None:
            regs[n] = v
            written.add(n)

        def address(base: tuple, off) -> Ptr | None | bool:
            """The address base + off as a Ptr, None (unknown or a global: trusted), False (would fault)."""
            v = base[0]
            if isinstance(off, tuple):
                if isinstance(off[0], Ptr) and isinstance(v, int) and not base[1]:
                    v, off = off[0], v
                elif not isinstance(off[0], int):
                    return None
                else:
                    off = off[0]
            if isinstance(v, Ptr):
                return Ptr(v.region, v.off + _signed(off & FULL, 32))
            if v is None:
                return None
            in_ram = GUEST_RAM[0] <= (v + off) & FULL < GUEST_RAM[1]
            if in_ram and (not base[1] or any(op[0] == "add" and GUEST_RAM[0] <= op[1] < GUEST_RAM[1]
                                              for op in base[1][1])):
                return None  # a constant address, or a table of the game indexed by an input: a global
            tr.unsafe = (pc, base[1])
            return False

        def load(at, size: int, signed: bool) -> tuple:
            if not isinstance(at, Ptr):
                return NONE
            tr.touch(at.region, at.off, size)
            if (at.region, at.off, size) in mem:
                return mem[(at.region, at.off, size)]
            if at.region == "stack" or any(k[0] == at.region and k[1] < at.off + size and at.off < k[1] + k[2]
                                           for k in mem):
                return NONE
            src = ("fld", at.region, at.off, size)
            tr.inputs.add(src)
            v = self.value_of(src, assign)
            if signed and isinstance(v[0], int) and size < 4:
                return (_apply(("sext", 8 * size), v[0]), (src, (("sext", 8 * size),)))
            return v

        def store(at, size: int, value: tuple) -> None:
            if not isinstance(at, Ptr):
                return
            tr.touch(at.region, at.off, size)
            for k in [k for k in mem if k[0] == at.region and k[1] < at.off + size and at.off < k[1] + k[2]]:
                del mem[k]
            mem[(at.region, at.off, size)] = value if size == 4 or isinstance(value[0], int) else NONE
            if size < 4 and isinstance(value[0], int):
                mem[(at.region, at.off, size)] = (value[0] & ((1 << (8 * size)) - 1), None)

        while True:
            if tr.steps >= GATE_STEPS:
                tr.end = "steps"
                return tr
            if not self.inside(pc):
                tr.end = "outside"
                return tr
            tr.steps += 1
            if pc == target:
                tr.reached = True
            w = self.words[(pc - self.address) // 4]
            prim, xo = w >> 26, (w >> 1) & 1023
            nxt = pc + 4
            if prim in (16, 18) or (prim == 19 and xo in (16, 528)):
                link = bool(w & 1)
                if prim == 18:
                    taken, steer, t = True, None, _branch_target(w, pc)
                else:
                    bo, bi = (w >> 21) & 31, (w >> 16) & 31
                    ctr_ok, cond_ok, steer = True, True, None
                    if not bo & 4:
                        c = spr[9][0]
                        spr[9] = (((c - 1) & FULL), None) if isinstance(c, int) else NONE
                        ctr_ok = None if not isinstance(c, int) else (((c - 1) & FULL) != 0) != bool(bo & 2)
                    if not bo & 0x10:
                        f = cr[bi >> 2]
                        if f is None or (bi & 3) == 3:
                            cond_ok = None
                        else:
                            cond_ok = f[0][bi & 3] == bool(bo & 8)
                            if f[1] and bo & 4:
                                steer = f[1] + (bi & 3, bool(bo & 8))
                    taken = False if (ctr_ok is False or cond_ok is False) else \
                        (None if ctr_ok is None or cond_ok is None else True)
                    t = _branch_target(w, pc) if prim == 16 else \
                        (spr[8][0] if xo == 16 else spr[9][0])
                    t = t if isinstance(t, int) else None
                    if taken is None:
                        steer = None
                        tr.assumed += 1
                        visits[pc] += 1
                        if forks is not None:
                            if visits[pc] > SAFETY_VISITS:
                                tr.end = "visits"
                                return tr
                            if fork_i < len(forks):
                                taken = forks[fork_i]
                            else:
                                taken = True
                                tr.undecided.append(fork_i)
                            fork_i += 1
                        else:
                            up = target is not None and self.can_reach(t, target)
                            down = target is not None and self.can_reach(nxt, target)
                            taken = up if up != down else (visits[pc] <= 2 if t is not None and t <= pc else False)
                    if prim == 16 or (prim == 19 and not link):
                        tr.events.append(Event(pc, taken, steer, t, nxt))
                helper = self.helpers.get(t) if prim == 18 else None
                if helper:  # a register save/restore helper runs inline: no call for the oracle (gc_oracle_branch.h)
                    restored, returns = helper
                    for n in restored:
                        regs[n] = NONE
                    if returns or not link:
                        tr.end = "return"
                        return tr
                    pc = nxt
                    continue
                if link:
                    if taken:
                        if prim == 18 and t in self.no_return:
                            tr.end = "no_return"
                            return tr
                        calls += 1
                        tr.calls = max(tr.calls, calls)
                        for n in VOLATILE:
                            regs[n] = NONE
                        regs[3] = self.value_of(("ret", calls, 3), assign)
                        regs[4] = self.value_of(("ret", calls, 4), assign)
                        written.update(range(3, 13))
                        cr = [None] * 8
                        spr[9] = NONE
                    spr[8] = NONE  # a blr later returns from the function (its LR was saved and restored)
                    pc = nxt
                    continue
                if not taken:
                    pc = nxt
                    continue
                if prim == 19 and xo == 16 and not self.inside(t):
                    tr.end = "return"
                    return tr
                if not self.inside(t):
                    if prim == 19 and xo == 528 and t is None:
                        tr.end = "bctr"
                        return tr
                    calls += 1  # a tail call: simulated, then the function has returned
                    tr.calls = max(tr.calls, calls)
                    tr.end = "return"
                    return tr
                pc = t
                continue
            if not self.execute(w, cr, spr, get, put, address, load, store, tr):
                tr.end = "unsafe" if tr.unsafe else "unknown"
                tr.detail = tr.detail or f"{w:08X} at +{pc - self.address:X}"
                return tr
            pc = nxt

    def execute(self, w, cr, spr, get, put, address, load, store, tr) -> bool:
        """One instruction that is not a branch. False: it would fault (tr.unsafe) or the model does not know it."""
        prim, rd, ra, rb = w >> 26, (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31
        simm, uimm = _signed(w & 0xFFFF, 16), w & 0xFFFF
        xo, xo9, rc = (w >> 1) & 1023, (w >> 1) & 511, w & 1

        def unary(v: tuple, op: tuple) -> tuple:
            if not isinstance(v[0], int):
                return (v[0], v[1]) if op in (("or", 0), ("xor", 0), ("add", 0)) else NONE
            return (_apply(op, v[0]), (v[1][0], v[1][1] + (op,)) if v[1] else None)

        def add(a: tuple, b: tuple) -> tuple:
            if isinstance(a[0], Ptr) and isinstance(b[0], int):
                return (Ptr(a[0].region, a[0].off + _signed(b[0], 32)), None)
            if isinstance(b[0], Ptr) and isinstance(a[0], int):
                return (Ptr(b[0].region, b[0].off + _signed(a[0], 32)), None)
            if not isinstance(a[0], int) or not isinstance(b[0], int):
                return NONE
            if a[1] and not b[1]:
                return unary(a, ("add", b[0]))
            if b[1] and not a[1]:
                return unary(b, ("add", a[0]))
            for p, q in ((a, b), (b, a)):  # an input plus an index made of another: the input may be a pointer
                if p[1] and not p[1][1]:
                    return unary((p[0], p[1]), ("add", q[0]))
            return ((a[0] + b[0]) & FULL, None)

        def logic(a: tuple, b: tuple, kind: str) -> tuple:
            if kind == "or" and rd == rb:
                return a  # mr
            if not (isinstance(a[0], int) and isinstance(b[0], int)):
                return NONE
            value = {"and": a[0] & b[0], "or": a[0] | b[0], "xor": a[0] ^ b[0]}[kind]
            if a[1] and not b[1]:
                return (value, (a[1][0], a[1][1] + ((kind, b[0]),)))
            if b[1] and not a[1]:
                return (value, (b[1][0], b[1][1] + ((kind, a[0]),)))
            return (value, None)

        def record(n: int) -> None:
            if rc:
                cr[0] = self.compare(get(n), (0, None), True)

        def define(n: int, v: tuple) -> None:
            put(n, v)

        if prim == 7:
            v = get(ra)
            define(rd, unary(v, ("mul", simm & FULL)) if isinstance(v[0], int) else NONE)
        elif prim == 8:
            v = get(ra)
            define(rd, unary(unary(v, ("neg",)), ("add", simm & FULL)) if isinstance(v[0], int) else NONE)
        elif prim in (10, 11):
            cr[rd >> 2] = self.compare(get(ra), ((uimm if prim == 10 else simm & FULL), None), prim == 11)
        elif prim in (12, 13, 14, 15):
            imm = (simm << 16) & FULL if prim == 15 else simm & FULL
            if prim in (14, 15) and ra == 0:
                define(rd, (imm, None))
            else:
                define(rd, add(get(ra), (imm, None)))
            if prim == 13:
                cr[0] = self.compare(get(rd), (0, None), True)
        elif prim == 3:
            pass
        elif prim == 19:
            if xo == 0:
                cr[rd >> 2] = cr[ra >> 2]
            elif xo in (33, 129, 193, 225, 257, 289, 417, 449):
                cr[rd >> 2] = None
            elif xo != 150:
                return False
        elif prim == 20:
            s, a = get(rd), get(ra)
            sh, mb, me = rb, (w >> 6) & 31, (w >> 1) & 31
            m = rotate_mask(mb, me)
            if isinstance(s[0], int) and isinstance(a[0], int):
                define(ra, ((_apply(("rotl", sh), s[0]) & m) | (a[0] & ~m & FULL), None))
            else:
                define(ra, NONE)
            record(ra)
        elif prim in (21, 23):
            s = get(rd)
            sh = rb if prim == 21 else get(rb)[0]
            m = rotate_mask((w >> 6) & 31, (w >> 1) & 31)
            define(ra, unary(unary(s, ("rotl", sh & 31)), ("and", m)) if isinstance(sh, int) else NONE)
            record(ra)
        elif prim in (24, 25, 26, 27):
            imm = uimm << 16 if prim in (25, 27) else uimm
            define(ra, unary(get(rd), ("or" if prim < 26 else "xor", imm)))
        elif prim in (28, 29):
            imm = uimm << 16 if prim == 29 else uimm
            define(ra, unary(get(rd), ("and", imm)))
            cr[0] = self.compare(get(ra), (0, None), True)
        elif prim in LOADS or prim in STORES or prim in FLOAT_LOADS or prim in FLOAT_STORES:
            size = LOADS.get(prim) or STORES.get(prim) or FLOAT_LOADS.get(prim) or FLOAT_STORES[prim]
            base = get(ra) if ra else (0, None)
            at = address(base, simm)
            if at is False:
                return False
            if prim in STORES:
                store(at, size, get(rd))
            elif prim in FLOAT_STORES:
                store(at, size, NONE)
            elif prim in FLOAT_LOADS:
                tr.touch(at.region, at.off, size) if isinstance(at, Ptr) else None
            if prim in LOADS:
                define(rd, load(at, size, prim in (42, 43)))
            if prim & 1 and ra:
                define(ra, add(base, (simm & FULL, None)))
        elif prim in (46, 47):
            base = get(ra) if ra else (0, None)
            for i, n in enumerate(range(rd, 32)):
                at = address(base, simm + 4 * i)
                if at is False:
                    return False
                if prim == 47:
                    store(at, 4, get(n))
                else:
                    define(n, load(at, 4, False))
        elif prim in PSQ_LOADS or prim in PSQ_STORES:
            base = get(ra) if ra else (0, None)
            off = _signed(w & 0xFFF, 12)
            at = address(base, off)
            if at is False:
                return False
            size = 4 if w & 0x8000 else 8
            if prim in PSQ_STORES:
                store(at, size, NONE)
            elif isinstance(at, Ptr):
                tr.touch(at.region, at.off, size)
            if prim & 1 and ra:
                define(ra, add(base, (off & FULL, None)))
        elif prim in (59, 63):
            if prim == 63 and xo in (0, 32, 64):
                cr[rd >> 2] = None
            elif rc:
                cr[1] = None
        elif prim == 4:
            if xo in (0, 32, 64, 96):
                cr[rd >> 2] = None
            elif xo & 63 in (6, 7, 38, 39) or xo == 1014:
                at = address(get(ra) if ra else (0, None), get(rb))
                if at is False:
                    return False
                if xo & 63 in (7, 39) or xo == 1014:
                    store(at, 32 if xo == 1014 else 8, NONE)
            elif rc:
                cr[1] = None
        elif prim == 31:
            return self.execute_x(w, rd, ra, rb, xo, xo9, rc, cr, spr, get, put, address, load, store, tr, unary, add,
                                  logic, record)
        else:
            return False
        return True

    def execute_x(self, w, rd, ra, rb, xo, xo9, rc, cr, spr, get, put, address, load, store, tr, unary, add, logic,
                  record) -> bool:
        if xo in (0, 32):
            cr[rd >> 2] = self.compare(get(ra), get(rb), xo == 0)
            return True
        x_load = {**X_LOADS, 20: 4}
        x_store = {**X_STORES, 150: 4}
        if xo in x_load or xo in x_store or xo in X_FLOAT_LOADS or xo in X_FLOAT_STORES or xo in (983, 1014):
            base = get(ra) if ra else (0, None)
            at = address(base, get(rb))
            if at is False:
                return False
            size = x_load.get(xo) or x_store.get(xo) or X_FLOAT_LOADS.get(xo) or X_FLOAT_STORES.get(xo) or \
                (4 if xo == 983 else 32)
            if xo in x_store:
                store(at, size, get(rd) if xo not in (662, 918) else NONE)
                if xo == 150:
                    cr[0] = None
            elif xo in (983, 1014) or xo in X_FLOAT_STORES:
                store(at, size, (0, None) if xo == 1014 else NONE)
            elif xo in X_FLOAT_LOADS:
                if isinstance(at, Ptr):
                    tr.touch(at.region, at.off, size)
            else:
                v = load(at, size, xo in (343, 375))
                put(rd, v if xo not in (534, 790) else NONE)
            if xo in (55, 119, 311, 375, 183, 247, 439, 567, 631, 695, 759) and ra:
                put(ra, add(base, get(rb)))
            return True
        a, b, s = (lambda: get(ra)), (lambda: get(rb)), (lambda: get(rd))
        if xo9 in (266, 10):
            put(rd, add(a(), b()))
        elif xo9 in (40, 8):
            x, y = a(), b()
            if isinstance(x[0], Ptr) and isinstance(y[0], Ptr):
                put(rd, ((y[0].off - x[0].off) & FULL, None) if x[0].region == y[0].region else NONE)
            elif isinstance(x[0], int) and isinstance(y[0], int):
                put(rd, add(unary(x, ("neg",)) if x[1] or not y[1] else ((-x[0]) & FULL, None), y))
            else:
                put(rd, NONE)
        elif xo9 == 104:
            put(rd, unary(a(), ("neg",)))
        elif xo9 == 235:
            x, y = a(), b()
            if isinstance(x[0], int) and isinstance(y[0], int):
                put(rd, unary(x, ("mul", y[0])) if not y[1] else (unary(y, ("mul", x[0])) if not x[1] else
                                                                ((x[0] * y[0]) & FULL, None)))
            else:
                put(rd, NONE)
        elif xo9 in (11, 75, 459, 491):
            x, y = a()[0], b()[0]
            if isinstance(x, int) and isinstance(y, int):
                if xo9 == 11:
                    value = (x * y) >> 32
                elif xo9 == 75:
                    value = (_signed(x, 32) * _signed(y, 32)) >> 32
                elif not y:
                    value = None
                elif xo9 == 459:
                    value = x // y
                else:
                    q = abs(_signed(x, 32)) // abs(_signed(y, 32))
                    value = q if (_signed(x, 32) < 0) == (_signed(y, 32) < 0) else -q
                put(rd, (value & FULL, None) if value is not None else NONE)
            else:
                put(rd, NONE)
        elif xo9 in (136, 138, 200, 202, 232, 234):
            a(), put(rd, NONE)  # carry: XER[CA] is not followed
        elif xo in (28, 60, 124, 284, 316, 412, 444, 476):
            x, y = s(), b()
            if xo == 60 and isinstance(y[0], int) and not y[1]:
                put(ra, logic(x, (~y[0] & FULL, None), "and"))
            elif xo in (28, 444, 316):
                put(ra, logic(x, y, {28: "and", 444: "or", 316: "xor"}[xo]))
            else:
                put(ra, NONE)
        elif xo in (24, 536, 792):
            x, y = s(), b()
            if isinstance(x[0], int) and isinstance(y[0], int):
                n = y[0] & 63
                value = (x[0] << n) & FULL if xo == 24 else (x[0] >> n if xo == 536 else
                                                             (_signed(x[0], 32) >> min(n, 31)) & FULL)
                put(ra, (value if n < 32 or xo == 792 else 0, None))
            else:
                put(ra, NONE)
        elif xo == 824:
            put(ra, unary(s(), ("sra", rb)))
        elif xo == 26:
            put(ra, unary(s(), ("clz",)))
        elif xo in (922, 954):
            put(ra, unary(s(), ("sext", 16 if xo == 922 else 8)))
        elif xo == 339:
            n = ra | rb << 5
            put(rd, spr.get(n, NONE))
        elif xo == 467:
            n = ra | rb << 5
            if n in spr:
                spr[n] = s()
        elif xo in (19, 83, 371, 595, 659):
            put(rd, NONE)
        elif xo in (144, 512):
            for i in range(8):
                cr[i] = None
        elif xo in (4, 54, 86, 146, 210, 242, 246, 278, 470, 598, 854, 982):
            return True
        else:
            return False
        if rc:
            cr[0] = self.compare(get(rd if xo9 in RESULT_IN_RD else ra), (0, None), True)
        return True


RESULT_IN_RD = {266, 10, 138, 40, 8, 136, 235, 75, 11, 491, 459, 104, 200, 202, 232, 234}


def register_helper(word_at, target: int) -> tuple[tuple[int, ...], bool] | None:
    """(registers it restores, whether it also returns from its caller) when `target` enters a register save/restore
    helper of the ABI (_savegpr_N, _restgpr_N, _savefpr_N, _restfpr_N), else None. The rule of the oracle's
    register_helper_end (runtime/core/decomp/gc_oracle_branch.h), which runs such a branch inline, not as a call: up to
    18 stw/lwz/stfd/lfd of r14..r31 / f14..f31 relative to r11, then lwz r0,4(r11) / mtlr r0 / mr r1,r11 for the forms
    that return from their caller, and a blr."""
    restored: list[int] = []
    ladder, returns = 0, False
    for i in range(24):
        w = word_at(target + 4 * i)
        if w is None:
            return None
        op, rt, ra = w >> 26, (w >> 21) & 31, (w >> 16) & 31
        if op in (36, 32, 54, 50) and ra == 11 and rt >= 14:
            ladder += 1
            if op == 32:
                restored.append(rt)
            continue
        if ladder and w in (0x800B0004, 0x7C0803A6, 0x7D615B78):
            returns = True
            continue
        if ladder and w == 0x4E800020:
            return tuple(restored), returns
        return None
    return None


def helpers_of(words: list[int], start: int, word_at) -> dict:
    """{target: register_helper()} of the calls and branches out of a function that enter a save/restore helper."""
    out = {}
    for i, w in enumerate(words):
        if w >> 26 == 18:
            t = _branch_target(w, start + 4 * i)
            if not start <= t < start + 4 * len(words) and t not in out:
                found = register_helper(word_at, t)
                if found is not None:
                    out[t] = found
    return out


def _steer_test(steer: tuple, side_taken: bool) -> tuple[object, Test]:
    """(input, Test) that sends the branch of `steer` to its taken side (True) or its other side."""
    src, ops, const, signed, swapped, bit, value = steer
    return src, Test(ops, const, signed, swapped, bit, value if side_taken else not value)


def _width(src) -> int:
    return src[3] if src[0] == "fld" else 4


def _current(src, assign: dict) -> int:
    a = assign.get(src, 0)
    return POINTER_SAMPLE if a == "ptr" else a


def _offsets_only(ops: tuple) -> bool:
    """True when an address is its input plus constants: the input is the pointer (a field, an array element)."""
    return all(op[0] == "add" for op in ops)


def _promote(src, assign: dict, tests: dict) -> bool:
    """Makes `src` a pointer to an object of its own, when its value is ops-free (accessed directly) and every test
    it must meet holds for a pointer into the area."""
    if src is None or not isinstance(src, tuple) or src[0] == "stack":
        return False
    if src[0] == "fld" and src[3] != 4:
        return False
    if not all(t.holds(POINTER_SAMPLE) for t in tests.get(src, ())):
        return False
    assign[src] = "ptr"
    return True


def gate_search(model: GateModel, target: int) -> tuple[dict | None, dict, str, Trace | None]:
    """(assignment that reaches `target`, the tests each input was given, why not, last trace)."""
    assign: dict = {}
    tests: dict = defaultdict(list)
    tried: set = set()
    tr = None
    for _ in range(GATE_ITERATIONS):
        tr = model.run(assign, target)
        if tr.reached:
            return assign, tests, "", tr
        if tr.end == "unsafe":
            prov = tr.unsafe[1]
            if prov and _offsets_only(prov[1]) and _promote(prov[0], assign, tests):
                continue
            return None, tests, f"an access would fault ({tr.detail})", tr
        flipped = False
        # The steerable branches whose other side leads to the gate, nearest to it first (then the latest): in a loop
        # every branch can lead back to it, and the nearest one is the gate's own way in.
        order = []
        for i, e in enumerate(tr.events):
            other = e.fall if e.taken else e.target
            dist = model.distance(other, target) if e.steer is not None and other is not None else None
            if dist is not None:
                order.append((dist, -i))
        for _, i in sorted(order):
            i = -i
            e = tr.events[i]
            src, test = _steer_test(e.steer, not e.taken)
            keep = [_steer_test(p.steer, p.taken)[1] for p in tr.events[:i] if p.steer and p.steer[0] == src]
            need = keep + [test] + tests.get(src, [])
            value = solve_input(need, _width(src), _current(src, assign))
            if value is None or (src, value) in tried:
                continue
            tried.add((src, value))
            assign[src] = value
            tests[src] = list(dict.fromkeys(keep + [test]))
            flipped = True
            break
        if not flipped:
            why = {"bctr": "a jump table on the way", "unknown": f"an instruction the model does not know ({tr.detail})",
                   "steps": "the run did not end"}.get(tr.end)
            return None, tests, why or ("no branch on the way can be steered by one input" if tr.assumed or
                                        not tr.events else "the inputs cannot meet every branch on the way"), tr
    return None, tests, "too many runs", tr


@dataclass
class SafeCase:
    assign: dict
    calls: int
    inputs: set
    extents: dict
    paths: int


def safety_walk(model: GateModel, assign: dict, tests: dict) -> tuple[SafeCase | None, str]:
    """Every path from `assign` (both sides of each undecided branch, bounded): no access may fault. An unsafe access
    through an input makes it a pointer when its tests allow, and the walk starts again."""
    assign = dict(assign)
    for _ in range(SAFETY_RESTARTS):
        todo: list[list[bool]] = [[]]
        calls, inputs, extents, paths = 0, set(), {}, 0
        restart = False
        while todo:
            forks = todo.pop()
            paths += 1
            if paths > SAFETY_PATHS:
                return None, f"more than {SAFETY_PATHS} paths"
            tr = model.run(assign, None, forks)
            if tr.end == "unsafe":
                prov = tr.unsafe[1]
                if prov and _offsets_only(prov[1]) and _promote(prov[0], assign, tests):
                    restart = True
                    break
                return None, f"an access would fault ({tr.detail})"
            if tr.end in ("bctr", "unknown", "steps", "outside"):
                return None, {"bctr": "a jump table", "steps": "a run that does not end",
                              "outside": "a branch out of the function"}.get(tr.end, f"unknown instruction {tr.detail}")
            calls = max(calls, tr.calls)
            inputs |= tr.inputs
            for region, (lo, hi) in tr.extents.items():
                old = extents.get(region, (lo, hi))
                extents[region] = (min(old[0], lo), max(old[1], hi))
            for j in tr.undecided:
                todo.append(forks + [True] * (j - len(forks)) + [False])
        if not restart:
            return SafeCase(assign, calls, inputs, extents, paths), ""
    return None, "too many pointers made"


def _sort_key(src) -> str:
    return repr(src)


def gate_case(function: str, label: str, safe: SafeCase) -> list[str] | None:
    """The case text of a safe assignment; None when its objects do not fit in the area."""
    regions = sorted((s for s, a in safe.assign.items() if a == "ptr"), key=_sort_key)
    base: dict = {}
    cursor = 0x10
    for r in regions:
        lo, hi = safe.extents.get(r, (0, 4))
        # a field set for a path the last walk did not take is part of the object too: past the extent, it would land
        # in the next object or outside the area
        fields = [s for s in safe.assign if s[0] == "fld" and s[1] == r]
        lo, hi = min([lo, 0] + [s[2] for s in fields]), max([hi, 4] + [s[2] + s[3] for s in fields])
        base[r] = cursor - lo
        cursor = (cursor + hi - lo + 7) & ~7
    if cursor > MAX_AREA:
        return None

    def text(src) -> str:
        a = safe.assign.get(src, 0)
        if a == "ptr":
            return Number(True, base[src]).text()
        return f"{a & FULL:08X}"

    lines = [f"case {function} {label}"]
    area = max(0x100, (cursor + 3) & ~3)
    if area != 0x100:
        lines.append(f"area {area:X}")
    args = sorted(n for kind, *rest in (s for s in safe.inputs | set(safe.assign) if s[0] == "arg") for n in rest)
    for n in sorted(set(args)):
        lines.append(f"r{n} = {text(('arg', n))}")
    for src in sorted((s for s, a in safe.assign.items() if s[0] == "fld"), key=_sort_key):
        if src[1] not in base:
            continue  # a field of an object that is not laid out (its pointer was set to a number)
        a = safe.assign[src]
        if a == 0:
            continue
        at = base[src[1]] + src[2]
        if src[3] not in (1, 2, 4) or at < 0 or at + src[3] > MAX_AREA:
            return None
        value = text(src) if a == "ptr" else f"{a & ((1 << (8 * src[3])) - 1):X}"
        lines.append(f"mem S+{at:X} {src[3]} {value}")
    for k in range(1, safe.calls + 1):
        regs = [f"r3 = {text(('ret', k, 3))}"]
        if ("ret", k, 4) in safe.inputs or ("ret", k, 4) in safe.assign:
            regs.append(f"r4 = {text(('ret', k, 4))}")
        lines.append("call " + " ".join(regs))
    lines.append("end")
    return lines


def input_kind(src) -> str:
    """Class of an input, as in trial E-042 (cases toward the gates of blocks no compared call ran): what the condition
    of a gate reads, an argument, a call result, or a field reached from one of them."""
    if src is None:
        return "none"
    if src[0] == "arg":
        return "argument"
    if src[0] == "ret":
        return "call result"
    depth, root = 0, src
    while root[0] == "fld":
        depth, root = depth + 1, root[1]
    if depth > 1:
        return "deep field"
    return "field of an argument" if root[0] == "arg" else "field of a call result"


@dataclass
class Gate:
    """A branch at `branch` ending a block some compared call ran, toward `target`, a block none ran."""
    function: str
    start: int
    branch: int
    target: int
    status: str = ""       # case, or why there is none
    kind: str = ""         # class of the input the last steered branch depends on
    assumed: int = 0
    paths: int = 0

    def label(self) -> str:
        return f"grid.gate.{self.branch - self.start:X}-{self.target - self.start:X}"


def frontier(results: dict, words: list[int], start: int) -> list[tuple[int, int]]:
    """(branch, target) of each conditional branch ending a block some compared call ran, toward a block none ran."""
    import decomp_oracle as oracle
    blocks, missed, _ = oracle.coverage(results)
    hit = sorted(int(b, 16) for b in blocks if results["block_hits"].get(b))
    leaders = sorted(int(b, 16) for b in blocks + (results.get("dead_blocks") or []))
    miss = {int(b, 16) for b in missed}
    end = start + 4 * len(words)
    out = []
    for b in hit:
        i = leaders.index(b)
        last = (leaders[i + 1] if i + 1 < len(leaders) else end) - 4
        w = words[(last - start) // 4]
        prim, xo = w >> 26, (w >> 1) & 1023
        if w & 1 or ((w >> 21) & 0x14) == 0x14:
            continue
        if prim == 16:
            for t in (_branch_target(w, last), last + 4):
                if t in miss:
                    out.append((last, t))
        elif prim == 19 and xo == 16 and last + 4 in miss:
            out.append((last, last + 4))
    return out


# runtime/core/decomp/gc_oracle.cpp synthetic_dead_stack: what a synthetic case leaves out of the comparison under its r1.
SYNTHETIC_DEAD_STACK = 0x300


def frame_too_large(words: list[int]) -> bool:
    """Whether the function's own stack frame goes past the stack a synthetic case leaves out: its locals, placed
    otherwise by the decompiled version, would be reported as differences. A frame of a computed size counts as one."""
    for w in words:
        if w >> 16 == 0x9421 and 0x10000 - (w & 0xFFFF) > SYNTHETIC_DEAD_STACK:  # stwu r1, -size(r1)
            return True
        if w >> 26 == 31 and (w >> 1) & 0x3FF == 183 and (w >> 16) & 31 == 1:  # stwux rS, r1, rB
            return True
    return False


def gate_cases_of(name: str, words: list[int], start: int, results: dict, no_return: set[int], word_at) \
        -> tuple[list[Gate], list[str]]:
    model = GateModel(words, start, no_return, helpers_of(words, start, word_at))
    gates, text = [], []
    deep = frame_too_large(words)
    for branch, target in frontier(results, words, start):
        g = Gate(name, start, branch, target)
        gates.append(g)
        if deep:
            g.kind, g.assumed, g.status = "none", 0, "frame larger than the stack a synthetic case leaves out"
            continue
        assign, tests, why, tr = gate_search(model, target)
        last = next((e for e in reversed(tr.events) if e.steer), None) if tr else None
        g.kind = input_kind(last.steer[0]) if last else "none"
        g.assumed = tr.assumed if tr else 0
        if assign is None:
            g.status = why
            continue
        safe, why = safety_walk(model, assign, tests)
        if safe is None:
            g.status = f"unsafe: {why}"
            continue
        g.paths = safe.paths
        final = model.run(safe.assign, target)
        if not final.reached:
            g.status = "unsafe: the pointers the walk made change the path"
            continue
        if final.end not in ("return", "no_return"):
            # The walk gives up a path after SAFETY_VISITS passes: it does not prove that the loop ends (a count of
            # 2^31 - 1 turns kept the executable busy and its journal growing until the memory ran out).
            g.status = f"unsafe: the run of the case does not end ({final.end})"
            continue
        lines = gate_case(name, g.label(), safe)
        if lines is None:
            g.status = "objects larger than the area"
            continue
        g.status = "case"
        text += lines
    return gates, text


def gates_command(argv: list[str] | None = None) -> int:
    """`gates`: cases toward the gates of the functions with blocks no compared call ran, in the labels given."""
    import argparse
    import decomp_functions as df
    import decomp_oracle as oracle
    import toolchain as tc
    p = argparse.ArgumentParser(prog="decomp_grid.py gates", description=gates_command.__doc__)
    p.add_argument("--labels", required=True, help="stored oracle labels whose blocks count as run")
    p.add_argument("--versions", default=None)
    p.add_argument("--functions", default="", help="only these functions")
    p.add_argument("--out", default=DEFAULT_GATE_OUT, help="folder under build/ (generated cases are never tracked)")
    p.add_argument("--bench-root", default=None, help="checkout holding tests/<game>/oracle (default: this one)")
    p.add_argument("--game", default=None)
    p.add_argument("--manifest", default=None, help="tests only: a file under build/ that receives the digests of the written cases instead of the "
                   "shared manifest. Only the default (tools/decomp_oracle.py generated_manifest: build/oracle-generated-digests.tsv of the "
                   "main checkout) is read by the guard that refuses generated cases among the hand-written ones; "
                   "digests recorded elsewhere are invisible to it")
    args = p.parse_args(argv)
    game = oracle.game_name(args.game)
    game_cfg = tc.load_game(game)
    out = Path(args.out)
    out = out if out.is_absolute() else tc.ROOT / out
    if (tc.ROOT / "build").resolve() not in out.resolve().parents:
        raise SystemExit(f"--out {out}: must be a folder under build/ (generated cases are never tracked)")
    bench = Path(args.bench_root).resolve() if args.bench_root else tc.ROOT
    labels = [x for x in args.labels.split(",") if x]
    wanted = {x for x in args.functions.split(",") if x}
    fns = df.read_table(game_cfg)
    kinds = {f.name: f.kind for f in fns}
    status = {f.name: getattr(f, "status", "") for f in fns}
    per_version: dict[str, dict[str, str]] = {}
    for version in oracle.versions_of(game_cfg, args.versions):
        results, problems = oracle.read_results(bench, game, labels, version, None, oracle.new_seen(), None, kinds,
                                                {}, {}, allow_absent=True)
        manifest = tc.GENERATED / game / version / "manifest.json"
        disc = Path(json.loads(manifest.read_text(encoding="utf-8"))["disc_root"])
        words: dict[int, list[int]] = {}
        entries = df.resolve(game_cfg, version, disc, df._layout(game_cfg, disc), words=words)
        no_return = df.no_return_addresses(game_cfg, version)
        import gcimage
        layout = df._layout(game_cfg, disc)
        prog = gcimage.Program.load(disc / game_cfg["code"]["dol"], [m["path"] for m in layout],
                                    int(str(game_cfg.get("recomp", {}).get("rel_base", gcimage.DEFAULT_REL_BASE)), 0))
        folder = out / version
        folder.mkdir(parents=True, exist_ok=True)
        for old in folder.glob("grid_gate_*.txt"):
            old.unlink()
        rows = []
        written: list[Path] = []
        per_version[version] = {}
        for start, f in sorted(entries, key=lambda e: e[1].name):
            a = results.get(f.name)
            if (wanted and f.name not in wanted) or not a or not a.get("compared") or a.get("blocks") is None:
                continue
            gates, text = gate_cases_of(f.name, list(words[start]), start, a, no_return, prog.word)
            if not gates:
                continue
            for g in gates:
                rows.append(f"{g.function}\t{status[g.function]}\t{g.branch - start:X}\t{g.target - start:X}\t"
                            f"{g.kind}\t{g.assumed}\t{g.paths}\t{g.status}")
            if text:
                body = (f"{GENERATED_HEADER}\n# by tools/decomp_grid.py gates (labels {','.join(labels)}): states toward the "
                        f"blocks of {f.name} no compared call ran. Never tracked, never promotes.\n"
                        + "\n".join(text) + "\n")
                (folder / f"grid_gate_{f.name}.txt").write_text(body, encoding="utf-8", newline="\n")
                written.append(folder / f"grid_gate_{f.name}.txt")
                per_version[version][f.name] = body
        table = "function\tstatus\tbranch\ttarget\tinput\tassumed\tpaths\tresult\n" + "\n".join(rows) + "\n"
        (out / f"gates-{version}.tsv").write_text(table, encoding="utf-8", newline="\n")
        added = oracle.record_generated_cases(written, Path(args.manifest).resolve() if args.manifest else None)
        made = sum(1 for r in rows if r.endswith("\tcase"))
        print(f"== {version}: {len(rows)} gates in {len({r.split(chr(9))[0] for r in rows})} functions, {made} cases "
              f"(table {out / f'gates-{version}.tsv'}); problems in the labels read: {len(problems)}; {added} new digests in "
              f"the manifest of generated cases")
        if not args.functions:
            print(f"== {version}: grid hash {oracle.synthetic_hash(game_cfg, folder)} (the `synthetic` of a run)")
    versions = list(per_version)
    if len(versions) > 1:
        differ = sorted(n for n in set().union(*per_version.values())
                        if len({per_version[v].get(n, "").split("\n", 1)[-1] for v in versions}) > 1)
        print(f"== {len(differ)} functions with different gate cases between {', '.join(versions)}"
              + (f": {', '.join(differ)}" if differ else ""))
    return 0


def gate_report_command(argv: list[str] | None = None) -> int:
    """`gate-report`: per gate, whether its case ran, reached its block, and showed a difference, in a grid label."""
    import argparse
    import decomp_oracle as oracle
    import toolchain as tc
    p = argparse.ArgumentParser(prog="decomp_grid.py gate-report", description=gate_report_command.__doc__)
    p.add_argument("--label", required=True, help="the grid label of a run --grid on the gate cases")
    p.add_argument("--gates", default=DEFAULT_GATE_OUT, help="folder of the gates-<ID>.tsv tables")
    p.add_argument("--versions", default=None)
    p.add_argument("--bench-root", default=None)
    p.add_argument("--game", default=None)
    args = p.parse_args(argv)
    game = oracle.game_name(args.game)
    game_cfg = tc.load_game(game)
    bench = Path(args.bench_root).resolve() if args.bench_root else tc.ROOT
    gates_dir = Path(args.gates)
    gates_dir = gates_dir if gates_dir.is_absolute() else tc.ROOT / gates_dir
    worst = 0
    for version in oracle.versions_of(game_cfg, args.versions):
        table = (gates_dir / f"gates-{version}.tsv").read_text(encoding="utf-8").splitlines()[1:]
        ran: dict = {}
        different: Counter = Counter()
        starts: dict[str, int] = {}
        for rec in records(oracle, bench, game, args.label, version, "case", "mismatch", "summary"):
            label = rec.get("synthetic") or ""
            if rec["kind"] == "summary":
                continue
            if not label.startswith("grid.gate."):
                continue
            starts[rec["function"]] = int(rec["address"], 16) if "address" in rec else starts.get(rec["function"], 0)
            # a mismatch record carries the original's blocks too (a case with a difference has no case record)
            ran.setdefault((rec["function"], label), set()).update(int(b, 16) for b in rec.get("blocks", ()))
            if rec["kind"] == "mismatch":
                different[(rec["function"], label)] += 1
        counts: Counter = Counter()
        lines = []
        for row in table:
            name, status, branch, target, kind, assumed, paths, result = row.split("\t")
            if result != "case":
                counts["no case"] += 1
                continue
            label = f"grid.gate.{branch}-{target}"
            blocks = ran.get((name, label))
            if blocks is None:
                outcome = "not compared or not run"
            else:
                start = starts.get(name, 0)
                outcome = "reached" if start + int(target, 16) in blocks else "not reached"
            diff = different.get((name, label), 0)
            counts[outcome] += 1
            if diff:
                counts["difference"] += 1
                worst = max(worst, 3)
            lines.append(f"  {version} {name} {label} [{status}, {kind}]: {outcome}"
                         + (f", DIFFERENCE ({diff} records)" if diff else ""))
        print("\n".join(lines))
        print(f"== {version}: {len(table)} gates: " + ", ".join(f"{k} {v}" for k, v in sorted(counts.items())))
    return worst


if __name__ == "__main__":
    import sys
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    commands = {"gates": gates_command, "gate-report": gate_report_command}
    if len(sys.argv) < 2 or sys.argv[1] not in commands:
        raise SystemExit(f"usage: decomp_grid.py {{{','.join(commands)}}} --help (the grid itself: "
                         f"tools/decomp_oracle.py cases --grid)")
    raise SystemExit(commands[sys.argv[1]](sys.argv[2:]))
