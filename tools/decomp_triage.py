"""Triage of the decompilation oracle's differences: groups the stored "mismatch" records of one label and one version
into classes, so that an agent reads a few classes instead of thousands of difference lines. It presents; it never
concludes on a cause (the decision, class 1 or class 2 of notes/decisions.md, stays with the agent).

A class is: the function; the sort of difference; for memory, the location relative to its base (a global of the
globals table, the stack at entry, an argument pointer, or a pointer the decompiled version read), with the field name
when a structure of the decompiled source gives it (array indices folded to [*], the concrete ones listed); the shape
of the pattern (value differs, not written by one side). For each class: differences (lines), occurrences (record x
location), distinct cases (fingerprints), the original -> decompiled values, the first case (file:line, fingerprint,
and the offline replay command when it applies), and the original's blocks of its records. Classes are sorted by
number of records they appear in, then by a fixed order of sorts (calls, memory, registers: presentation only), then
by number of differences. Per function, the summary counts of the oracle (compared calls with differences, distinct cases):
the classes only cover the stored records (at most case_limit per function and run, header of the result file).

Sorts (the difference texts of runtime/core/decomp/gc_oracle_compare.h `describe`):
  result               r3 (r4 for a pair), f1 / f1.ps1: the function's result registers
  preserved_register   r1, r2, r13-r31, f14-f31 (and .ps1), cr2-cr4: registers the EABI preserves
  register             any other compared state named by the oracle (the lwarx/stwcx. reservation, for instance)
  memory               a byte written by either version (shape: value / not_written_by_decompiled /
                       written_only_by_decompiled)
  unjournaled_store    a byte stored by the decompiled version without the write journal
  call_target          callN target differs
  call_argument        callN.rM / callN.fM argument differs
  call_argument_pointee  callN.rM*: a byte of the frame buffer the argument points to differs
  extra_call           callN+: a call the original did not make
  missing_call         calls: the original made more calls than the decompiled version
  store_before_call    callmemN: a byte written before call N differs
  unparsed             a difference text this tool does not know (shown as is)

Usage (from any checkout; the results are read from tests/<game>/oracle/<label>/<ID>/ of the main checkout):
  py -3 tools/decomp_triage.py --label L [--versions GGTE01,GGTP01] [--functions a,b] [--top 20] [--json]
        [--out FILE] [--bench-root DIR] [--game G]
Exit code: 0 no class, 1 classes found, 2 refused (unknown label, version without results, bad argument).
Read-only: writes nothing unless --out is given.
"""
from __future__ import annotations

import argparse
import json
import re
import sys
import time
from collections import Counter, defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import decomp_functions as df  # noqa: E402
import decomp_globals as dg  # noqa: E402
import decomp_oracle as do  # noqa: E402
import toolchain as tc  # noqa: E402

PRESERVED = {f"r{i}" for i in (1, 2, *range(13, 32))} | {f"f{i}" for i in range(14, 32)} | \
            {f"f{i}.ps1" for i in range(14, 32)} | {"cr2-cr4"}
RESULT_KIND_PAIR = 2  # gc_oracle_compare.h result_kind: none, word, pair, f32, f64, memory
STACK_BELOW = 0x10000  # default dead_stack of the oracle: the deepest frame bytes compared lie within it below r1
STACK_ABOVE = 0x1000   # caller frames above r1 at entry
UNKNOWN_SPAN = 0x400   # reach of a base pointer whose pointee type is unknown
GUEST_RAM = (0x80000000, 0x81800000)
# Order of the sorts between classes found in as many records (a fixed presentation order, not a judgement of cause).
SORT_RANK = {s: i for i, s in enumerate(("missing_call", "extra_call", "call_target", "call_argument",
                                         "call_argument_pointee", "store_before_call", "memory", "unjournaled_store",
                                         "result", "preserved_register", "register", "unparsed"))}
MOTIF_CHARS = 40  # longer values (a run of many bytes) are cut, their byte count given
HEX = "[0-9A-F]"
PATTERNS = [
    ("missing_call", re.compile(rf"^calls: the original made (\d+), the decompiled version (\d+) "
                                rf"\(next target ({HEX}{{8}})\)$")),
    ("extra_call", re.compile(rf"^call(\d+)\+: call to ({HEX}{{8}}) the original did not make$")),
    ("store_before_call", re.compile(rf"^callmem(\d+): byte ({HEX}{{8}}) before the call: original (..), "
                                     rf"decompiled (..) \(-- = not written\)$")),
    ("call_argument", re.compile(rf"^call(\d+)\.([rf]\d+)(\*?) \(call to ({HEX}{{8}})\) argument: "
                                 rf"original ({HEX}+), decompiled ({HEX}+)$")),
    ("call_target", re.compile(rf"^call(\d+) target: original ({HEX}+), decompiled ({HEX}+)$")),
    ("memory", re.compile(rf"^byte ({HEX}{{8}}): original (..), decompiled (..) \(-- = not written\)$")),
    ("unjournaled_store", re.compile(rf"^byte ({HEX}{{8}}): stored by the decompiled version without the write "
                                     rf"journal$")),
    ("fregister", re.compile(rf"^(f\d+(?:\.ps1)?) bits: original ({HEX}{{16}}), decompiled ({HEX}{{16}})$")),
    # Any other compared state, as describe() names it (rN, cr2-cr4, reservation...).
    ("register", re.compile(rf"^([A-Za-z][\w.-]*): original ({HEX}+), decompiled ({HEX}+)$")),
]


# --- structures of the decompiled source (field names) ---------------------------------------------------------------
# shortcut: a small reader of the source's own struct style (BE()/PTR()/gc::be<>/gc::ptr<>, scalars, arrays, nested
# structs and unions, single base class); a struct it cannot lay out (bit fields, virtual functions, unknown types,
# non-numeric array sizes) gets no field names, only offsets. Upgrade to clang's record layouts if that matters.

SCALARS = {"u8": 1, "s8": 1, "char": 1, "bool": 1, "BOOL": 4, "u16": 2, "s16": 2, "short": 2, "u32": 4, "s32": 4,
           "int": 4, "unsigned": 4, "long": 4, "f32": 4, "float": 4, "u64": 8, "s64": 8, "f64": 8, "double": 8,
           "uint8_t": 1, "int8_t": 1, "uint16_t": 2, "int16_t": 2, "uint32_t": 4, "int32_t": 4,
           "uint64_t": 8, "int64_t": 8}
FLOATS = {"f32", "float", "f64", "double"}
WRAPPED = re.compile(r"^(?:BE|PTR)\s*\((.*)\)$|^(?:gc::)?(?:be|ptr)\s*<(.*)>$")


def strip_comments(text: str) -> str:
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    text = re.sub(r"//[^\n]*", " ", text)
    return re.sub(r"^\s*#[^\n]*", " ", text, flags=re.M)


def closing(text: str, start: int) -> int:
    """Index of the brace closing the one at `start`."""
    depth = 0
    for i in range(start, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return i
    return len(text) - 1


def split_top(text: str, sep: str) -> list[str]:
    out, depth, cur = [], 0, []
    for ch in text:
        if ch in "({<[":
            depth += 1
        elif ch in ")}>]":
            depth -= 1
        if ch == sep and depth == 0:
            out.append("".join(cur))
            cur = []
        else:
            cur.append(ch)
    out.append("".join(cur))
    return out


class Structs:
    """Layouts of the structs, unions and classes defined in the decompiled sources (guest layout: pointers 4 bytes).
    A struct is identified by (name, file): units define their own minimal views of shared structs (one per header),
    so a name is resolved from the file that uses it: that file, then the files it includes, then a unique body."""

    def __init__(self, files: list[Path]):
        self.defs: dict[str, list[tuple[Path, str, str, str | None]]] = defaultdict(list)
        self.enums: set[str] = set()
        self.direct: dict[Path, set[Path]] = {}
        for path in files:
            raw = path.read_text("utf-8", errors="replace")
            self.direct[path] = {(path.parent / m.group(1)).resolve()
                                 for m in re.finditer(r'^\s*#\s*include\s+"([^"]+)"', raw, flags=re.M)}
            self._scan(strip_comments(raw), path.resolve())
        self.direct = {p.resolve(): s for p, s in self.direct.items()}
        self.layouts: dict[tuple[str, Path], tuple[int, int, list] | None] = {}
        self.closures: dict[Path, list[Path]] = {}

    def _scan(self, text: str, path: Path) -> None:
        for m in re.finditer(r"\benum\s+(?:class\s+)?(\w+)", text):
            self.enums.add(m.group(1))
        for m in re.finditer(r"\b(typedef\s+)?(struct|union|class)\s+(\w+)?\s*(?::\s*(?:public\s+)?([\w:]+)\s*)?\{",
                             text):
            end = closing(text, m.end() - 1)
            body = text[m.end():end]
            names = [m.group(3)] if m.group(3) else []
            if m.group(1):
                after = re.match(r"\s*(\w+)\s*;", text[end + 1:])
                if after and after.group(1) not in names:
                    names.append(after.group(1))
            for name in names:
                self.defs[name].append((path, m.group(2), body, m.group(4).split("::")[-1] if m.group(4) else None))

    def includes(self, path: Path) -> list[Path]:
        """`path`, then the files it includes, breadth first."""
        if path not in self.closures:
            order, todo = [path], [path]
            while todo:
                for nxt in sorted(self.direct.get(todo.pop(0), ())):
                    if nxt not in order:
                        order.append(nxt)
                        todo.append(nxt)
            self.closures[path] = order
        return self.closures[path]

    def resolve(self, name: str, ctx: Path | None) -> tuple[str, Path] | None:
        """(name, file) of the definition of `name` seen from `ctx`, or None (unknown or ambiguous)."""
        defs = self.defs.get(name, [])
        if not defs:
            return None
        if ctx is not None:
            for p in self.includes(ctx):
                hits = [d for d in defs if d[0] == p]
                if hits:
                    return (name, p)
        if len({" ".join(d[2].split()) for d in defs}) == 1:
            return (name, defs[0][0])
        return None

    def _def(self, key: tuple[str, Path]):
        return next((d for d in self.defs.get(key[0], []) if d[0] == key[1]), None)

    def type_info(self, spec: str, ctx: Path | None):
        """(size, alignment, struct key or None, pointee key or None) of a member type seen from `ctx`, or None."""
        spec = re.sub(r"\b(const|volatile|struct|union|class|enum|typename)\b", " ", spec).strip()
        spec = spec.replace("gc::", "")
        if spec.endswith("*"):
            return 4, 4, None, self.resolve(spec.rstrip("* ").split("::")[-1], ctx)
        m = WRAPPED.match(spec)
        if m:
            inner = (m.group(1) or m.group(2)).strip()
            if spec.startswith(("PTR", "ptr")):
                return 4, 4, None, self.resolve(inner.rstrip("* ").replace("gc::", "").split("::")[-1], ctx)
            return self.type_info(inner, ctx)
        name = " ".join(spec.split()).split("::")[-1]
        if name in SCALARS or name.replace("unsigned ", "") in SCALARS:
            n = SCALARS.get(name) or SCALARS[name.replace("unsigned ", "")]
            return n, n, None, None
        if name in self.enums:
            return 4, 4, None, None
        key = self.resolve(name, ctx)
        lay = self.layout(key) if key else None
        if lay is None:
            return None
        return lay[0], lay[1], key, None

    def layout(self, key: tuple[str, Path] | None) -> tuple[int, int, list] | None:
        """(size, alignment, [(offset, member, size, count, element size, struct key, pointee key)]) or None."""
        if key is None:
            return None
        if key in self.layouts:
            return self.layouts[key]
        self.layouts[key] = None  # recursion guard
        d = self._def(key)
        if d is None:
            return None
        path, kind, body, base = d
        members: list = []
        offset = align = size = 0
        if base:
            bkey = self.resolve(base, path)
            b = self.layout(bkey)
            if b is None:
                return None
            members.append((0, base, b[0], 1, b[0], bkey, None))
            offset, align = b[0], b[1]
        # Nested definitions become members of their own type: "union { ... } name;" or anonymous.
        body = re.sub(r"\b(public|private|protected)\s*:", " ", body)
        pieces: list[str] = []
        i = 0
        while i < len(body):
            m = re.compile(r"\b(struct|union)\s*(\w+)?\s*\{").search(body, i)
            if not m:
                pieces.append(body[i:])
                break
            end = closing(body, m.end() - 1)
            pieces.append(body[i:m.start()])
            anon = f"@{key[0]}.{len(self.defs)}"
            self.defs[anon].append((path, m.group(1), body[m.end():end], None))
            pieces.append(f" {anon} ")
            i = end + 1
        # macros of runtime/core/decomp/gcsrc.h: the vtable pointer is a member; the virtual declarations add none
        flat = re.sub(r"\bGC_VIRTUAL(?:_DESTRUCTOR)?\s*\([^()]*\)", "", "".join(pieces))
        flat = re.sub(r"\bGC_VTABLE_POINTER\b", "PTR(u32) gc_vtable;", flat)
        if re.search(r"\bvirtual\b", flat):
            return None
        flat = re.sub(r"\{[^{}]*\}", ";", flat)  # inline method bodies
        for stmt in flat.split(";"):
            stmt = " ".join(stmt.split())
            if not stmt or re.match(r"^(static|typedef|using|friend|enum|template|constexpr)\b", stmt):
                continue
            fp = re.match(r"^GC_FUNCTION_POINTER\s*\([^,]*,\s*(\w+)\s*,", stmt) or \
                re.match(r"^[\w:<>\s*]+\(\s*\*\s*(\w+)\s*\)\s*\(", stmt)
            if fp:  # a guest function pointer: one word
                offset = offset if kind == "union" else (offset + 3) // 4 * 4
                members.append((0 if kind == "union" else offset, fp.group(1), 4, 1, 4, None, None))
                align, size = max(align, 4), max(size, 4)
                offset += 0 if kind == "union" else 4
                continue
            if "(" in re.sub(r"(?:BE|PTR)\s*\([^()]*\)|\[[^\]]*\]", "", stmt) or "operator" in stmt:
                if re.match(r"^[A-Z][A-Z0-9_]+\s*\(", stmt):
                    return None  # a macro member this reader does not know: no layout rather than a wrong one
                continue  # a method declaration
            if ":" in stmt.replace("::", ""):
                return None  # bit field
            m = re.match(r"^(.*?)(\w+\s*(?:\[[^\]]*\]\s*)*)((?:,\s*\**\w+\s*(?:\[[^\]]*\]\s*)*)*)$", stmt)
            if not m or not m.group(1).strip():
                return None
            tname, decls = m.group(1).strip(), m.group(2) + m.group(3)
            outer = 1
            am = re.match(r"^(?:gc::|std::)?array\s*<(.*),\s*([^,<>]+)>$", tname)
            if am:  # gc::array<T, N>: N elements of T
                try:
                    tname, outer = am.group(1).strip(), int(am.group(2).strip(), 0)
                except ValueError:
                    return None
            star = tname.endswith("*")
            for decl in split_top(decls, ","):
                decl = decl.strip()
                ptr = star or decl.startswith("*")
                decl = decl.lstrip("* ")
                dm = re.match(r"^(\w*)\s*((?:\[[^\]]*\]\s*)*)$", decl)
                if not dm:
                    return None
                if tname.startswith("@"):
                    akey = (tname, path)
                    lay = self.layout(akey)
                    info = (lay[0], lay[1], akey, None) if lay else None
                else:
                    info = self.type_info(tname + ("*" if ptr and not star else ""), path)
                if info is None:
                    return None
                esize, ealign, struct, pointee = info
                count = outer
                for dim in re.findall(r"\[([^\]]*)\]", dm.group(2)):
                    if not re.fullmatch(r"(?:0[xX][0-9A-Fa-f]+|\d+|[\s()+*/-])+", dim):
                        return None
                    try:  # constant arithmetic only, e.g. (0x450 - 4) / 4
                        count *= int(eval(dim.strip().replace("/", "//"), {"__builtins__": {}}))
                    except (SyntaxError, TypeError):
                        return None
                align = max(align, ealign)
                if kind == "union":
                    members.append((0, dm.group(1), esize * count, count, esize, struct, pointee))
                    size = max(size, esize * count)
                else:
                    offset = (offset + ealign - 1) // ealign * ealign
                    members.append((offset, dm.group(1), esize * count, count, esize, struct, pointee))
                    offset += esize * count
        align = max(align, 1)
        total = size if kind == "union" else offset
        total = (total + align - 1) // align * align
        self.layouts[key] = (total, align, members)
        return self.layouts[key]

    def field(self, key: tuple[str, Path], off: int) -> tuple[str, tuple[str, Path] | None] | None:
        """(field path, pointee key of the leaf or None) of byte `off` of struct `key`, or None."""
        lay = self.layout(key)
        if lay is None or not 0 <= off < lay[0]:
            return None
        covering = [m for m in lay[2] if m[0] <= off < m[0] + m[2]]
        if not covering:
            return ("<padding>", None)
        o, member, size, count, esize, struct, pointee = max(covering, key=lambda m: m[2])  # union: the largest member
        index, inner = divmod(off - o, esize)
        part = member if not member.startswith("@") else ""
        part += f"[{index}]" if count > 1 else ""
        if struct:
            sub = self.field(struct, inner)
            if sub is None:
                return (part + f"+0x{inner:X}" if inner else part, None)
            path = sub[0] if not part else (part + "." + sub[0] if not sub[0].startswith("[") else part + sub[0])
            return (path, sub[1])
        return (part + (f"+{inner}" if inner else ""), pointee)


def source_files(game_cfg: dict) -> list[Path]:
    base = game_cfg["_dir"] / "decomp"
    out: list[Path] = []
    for sub in ("src", "oracle_tests", "oracle_negative"):
        for ext in ("*.h", "*.c", "*.cpp", "*.inc", "*.hpp"):
            out += sorted((base / sub).rglob(ext))
    return out


def signatures(files: list[Path], structs: Structs) -> dict[str, list[tuple[int, str, tuple | None]]]:
    """{table row: [(argument GPR, parameter name, pointee struct key or None)]} from GC_DECOMP_EXPORT(row, function)
    and the function's definition in the sources (a method gets `this` in r3)."""
    texts = {p.resolve(): strip_comments(p.read_text("utf-8", errors="replace")) for p in files}
    exports = {}
    for text in texts.values():
        for m in re.finditer(r"GC_DECOMP_EXPORT\(\s*(\w+)\s*,\s*([\w:]+)", text):
            exports[m.group(1)] = m.group(2)
    out: dict[str, list] = {}
    for row, qualified in exports.items():
        func = qualified.split("::")[-1]
        for path, text in texts.items():
            m = re.search(rf"(?:\b(\w+)::)?\b{re.escape(func)}\s*\(([^;{{}}]*?)\)\s*(?:const\s*)?\{{", text)
            if not m:
                continue
            params: list[tuple[int, str, tuple | None]] = []
            gpr = 3
            owner = structs.resolve(m.group(1), path) if m.group(1) else None
            if owner and structs.layout(owner) is not None:
                params.append((3, "this", owner))
                gpr = 4
            for p in split_top(m.group(2), ","):
                p = " ".join(p.split())
                if not p or p == "void" or p == "...":
                    continue
                pm = re.match(r"^(.*?)(\w+)$", p)
                tname, pname = (pm.group(1).strip(), pm.group(2)) if pm and pm.group(1).strip() else (p, "?")
                info = structs.type_info(tname, path)
                bare = re.sub(r"\b(const|BE)\b|[()]", " ", tname).split()
                if bare and bare[-1] in FLOATS and not tname.rstrip().endswith("*"):
                    continue  # a float argument goes to an FPR
                pointee = info[3] if info else None
                params.append((gpr, pname, pointee if pointee and structs.layout(pointee) else None))
                gpr += 1
            out[row] = params
            break
    return out


# --- locations --------------------------------------------------------------------------------------------------------

class Locator:
    def __init__(self, globals_rows: list, version: str, structs: Structs, sigs: dict):
        self.globals = sorted(((r.addresses.get(version), r.size, r.id or r.name) for r in globals_rows
                               if r.addresses.get(version) is not None), key=lambda g: g[0])
        self.structs = structs
        self.sigs = sigs

    def _global(self, a: int) -> tuple[str, int] | None:
        for start, size, name in self.globals:
            if start <= a < start + size:
                return name, a - start
        return None

    def bases(self, rec: dict) -> list[tuple[str, int, int, str | None]]:
        """[(description, start, span, struct)] candidate bases of a record: arguments, then pointers it read."""
        gpr = [int(x, 16) for x in rec["entry"]["gpr"]]
        out = []
        sig = self.sigs.get(rec["function"])
        named = {reg: (pname, struct) for reg, pname, struct in sig or []}
        # With a known signature, only its argument registers are bases (the others hold leftovers at entry).
        for reg in (sorted(named) if sig is not None else range(3, 11)):
            v = gpr[reg]
            if not GUEST_RAM[0] <= v < GUEST_RAM[1]:
                continue
            pname, struct = named.get(reg, (None, None))
            span = self.structs.layout(struct)[0] if struct else UNKNOWN_SPAN
            out.append((f"r{reg}" + (f" {pname}" if pname else "") + (f" ({struct[0]})" if struct else ""), v, span,
                        struct))
        for addr, size, value in rec.get("reads", []):
            if int(size) != 4:
                continue
            v = int(value, 16)
            if not GUEST_RAM[0] <= v < GUEST_RAM[1]:
                continue
            where, pointee = self.describe_plain(int(addr, 16), rec, out)
            struct = pointee if pointee and self.structs.layout(pointee) else None
            span = self.structs.layout(struct)[0] if struct else UNKNOWN_SPAN
            out.append((f"*({where})" + (f" ({struct[0]})" if struct else ""), v, span, struct))
        return out

    def describe_plain(self, a: int, rec: dict, args: list) -> tuple[str, str | None]:
        """Location of a read address, one level: global, stack, argument (and the pointee of its field)."""
        g = self._global(a)
        if g:
            return f"{g[0]}+0x{g[1]:X}", None
        r1 = int(rec["entry"]["gpr"][1], 16)
        if r1 - STACK_BELOW <= a < r1 + STACK_ABOVE:
            return f"r1{a - r1:+#x}", None
        best = None
        for desc, start, span, struct in args:
            if start <= a < start + span and (best is None or a - start < best[1]):
                best = (desc, a - start, struct)
        if best is None:
            return f"0x{a:08X}", None
        desc, off, struct = best
        if struct:
            f = self.structs.field(struct, off)
            if f:
                return f"{desc.split()[0]}->{f[0]}", f[1]
        return f"{desc.split()[0]}+0x{off:X}", None

    def locate(self, a: int, rec: dict, bases: list) -> tuple[str, str, str | None]:
        """(location key, concrete location, unit for grouping bytes) of a written byte."""
        g = self._global(a)
        if g:
            return f"global {g[0]}+0x{g[1]:X}", f"global {g[0]}+0x{g[1]:X}", None
        r1 = int(rec["entry"]["gpr"][1], 16)
        if r1 - STACK_BELOW <= a < r1 + STACK_ABOVE:
            return f"stack r1{a - r1:+#x}", f"stack r1{a - r1:+#x}", None
        best = None
        for rank, (desc, start, span, struct) in enumerate(bases):
            if start <= a < start + span:
                key = (a - start, rank)
                if best is None or key < best[0]:
                    best = (key, desc, struct)
        if best is None:
            return "unresolved", f"0x{a:08X}", None
        (off, _), desc, struct = best
        if struct:
            f = self.structs.field(struct, off)
            if f:
                generic = re.sub(r"\[\d+\]", "[*]", f[0])
                return f"{desc} .{generic}", f"{desc} .{f[0]}", f"{desc} .{f[0]}"
        return f"{desc} +0x{off:X}", f"{desc} +0x{off:X}", None


# --- classes ----------------------------------------------------------------------------------------------------------

def parse(text: str) -> tuple[str, tuple]:
    for sort, rx in PATTERNS:
        m = rx.match(text)
        if m:
            return sort, m.groups()
    return "unparsed", (text,)


def new_class() -> dict:
    return {"differences": 0, "occurrences": 0, "fingerprints": set(), "records": set(), "synthetic": 0,
            "motifs": Counter(), "concrete": Counter(), "first": None, "blocks_all": None, "blocks_any": set(),
            "deltas": set()}


def triage(files: list[Path], locator: Locator, functions: set[str] | None, users: set[str],
           result_kinds: dict) -> tuple[dict, dict]:
    classes: dict[tuple, dict] = {}
    stored: Counter = Counter()

    def add(key, rec, where, motif, concrete, ndiff, delta=None):
        c = classes.setdefault(key, new_class())
        c["differences"] += ndiff
        c["occurrences"] += 1
        c["fingerprints"].add(rec.get("fingerprint"))
        c["records"].add(where)
        c["motifs"][motif] += 1
        c["concrete"][concrete] += 1
        if delta is not None:
            c["deltas"].add(delta)
        if rec.get("synthetic"):
            c["synthetic"] += 1
        blocks = set(rec.get("blocks", []))
        c["blocks_all"] = blocks if c["blocks_all"] is None else c["blocks_all"] & blocks
        c["blocks_any"] |= blocks
        if c["first"] is None:
            replay = None
            if rec.get("calls"):
                replay = "not replayable offline (case with calls)"
            elif rec["function"] in users:
                replay = "not replayable offline (function uses a game global)"
            c["first"] = {"where": where, "fingerprint": rec.get("fingerprint"), "synthetic": rec.get("synthetic"),
                          "file": str(where.rsplit(":", 1)[0]), "replay": replay}

    for path in files:
        with path.open(encoding="utf-8", errors="replace") as fh:
            for n, line in enumerate(fh, 1):
                if '"kind":"mismatch"' not in line[:24]:
                    continue
                try:
                    rec = json.loads(line)
                except json.JSONDecodeError:
                    continue
                name = rec.get("function")
                if functions and name not in functions:
                    continue
                stored[name] += 1
                where = f"{path}:{n}"
                bases = None
                spans: dict[tuple, list] = defaultdict(list)  # memory bytes of this record, grouped by location
                for text in rec.get("differences", []):
                    sort, g = parse(text)
                    if sort in ("memory", "store_before_call", "unjournaled_store"):
                        if bases is None:
                            bases = locator.bases(rec)
                        if sort == "store_before_call":
                            call, addr, o, d = g
                            prefix = f"before call*: "  # call index folded, the concrete one kept below
                            o_call = f"before call{call}: "
                        elif sort == "memory":
                            addr, o, d = g
                            prefix = o_call = ""
                        else:
                            addr, o, d = g[0], "??", "??"
                            prefix = o_call = ""
                        a = int(addr, 16)
                        shape = ("not_written_by_decompiled" if d == "--" else
                                 "written_only_by_decompiled" if o == "--" else "value")
                        key, concrete, unit = locator.locate(a, rec, bases)
                        spans[(sort, prefix, o_call, shape, key if unit else None, unit)].append(
                            (a, o, d, key, concrete))
                        continue
                    if sort in ("register", "fregister"):
                        reg, o, d = g
                        result_regs = {"r3", "f1", "f1.ps1"} | ({"r4"} if rec.get("result_kind") == RESULT_KIND_PAIR
                                                                else set())
                        kind = "result" if reg in result_regs else "preserved_register" if reg in PRESERVED \
                            else "register"
                        delta = (int(d, 16) - int(o, 16)) & ((1 << (4 * len(o))) - 1)
                        add((name, kind, reg, "value"), rec, where, f"{o}->{d}", reg, 1, f"{delta:X}")
                    elif sort == "call_argument":
                        call, reg, star, target, o, d = g
                        if star:
                            add((name, "call_argument_pointee", f"call*.{reg}* to {target}", "value"), rec, where,
                                f"{o}->{d}", f"call{call}.{reg}*", 1)
                        else:
                            delta = (int(d, 16) - int(o, 16)) & ((1 << (4 * max(len(o), len(d)))) - 1)
                            add((name, "call_argument", f"call*.{reg} to {target}", "value"), rec, where,
                                f"{o}->{d}", f"call{call}.{reg}", 1, f"{delta:X}")
                    elif sort == "call_target":
                        call, o, d = g
                        add((name, "call_target", f"original target {o}", "value"), rec, where, f"{o}->{d}",
                            f"call{call}", 1)
                    elif sort == "extra_call":
                        call, target = g
                        add((name, "extra_call", f"to {target}", "call the original did not make"), rec, where,
                            f"call{call}+", f"call{call}+", 1)
                    elif sort == "missing_call":
                        made, dec, target = g
                        add((name, "missing_call", f"next target {target}", "fewer calls"), rec, where,
                            f"{made}->{dec} calls", f"next {target}", 1)
                    else:
                        add((name, "unparsed", g[0][:80], "-"), rec, where, "-", "-", 1)
                # Memory: the bytes of one field (named) or one contiguous run (unnamed) make one occurrence.
                for (sort, prefix, o_call, shape, key, unit), items in spans.items():
                    items.sort()
                    runs: list[list] = []
                    for it in items:
                        if unit is None and runs and it[0] == runs[-1][-1][0] + 1 and it[3].split("+0x")[0] == \
                                runs[-1][-1][3].split("+0x")[0]:
                            runs[-1].append(it)
                        elif unit is not None and runs:
                            runs[-1].append(it)
                        else:
                            runs.append([it])
                    for run in runs:
                        first, last = run[0], run[-1]
                        loc = first[3] if unit else (first[3] if len(run) == 1 else
                                                     f"{first[3]}..+0x{int(last[3].rsplit('+0x', 1)[1], 16):X}"
                                                     if "+0x" in last[3] else f"{first[3]}..{last[4]}")
                        concrete = first[4] if unit or len(run) == 1 else loc
                        o_text, d_text = "".join(it[1] for it in run), "".join(it[2] for it in run)
                        if len(o_text) > MOTIF_CHARS:
                            o_text, d_text = o_text[:MOTIF_CHARS] + "...", d_text[:MOTIF_CHARS] + "..."
                        motif = f"{o_text}->{d_text}" + (f" ({len(run)} bytes)" if len(run) > 4 else "")
                        add((name, sort, prefix + loc, shape), rec, where, motif, o_call + concrete, len(run))
    return classes, stored


def render(label: str, version: str, classes: dict, stored: Counter, agg: dict, functions: set[str] | None,
           problems: list[str], top: int, bench: Path, seconds: float) -> tuple[list[str], dict]:
    ordered = sorted(classes.items(), key=lambda kv: (-len(kv[1]["records"]), SORT_RANK.get(kv[0][1], 99),
                                                      -kv[1]["differences"], kv[0]))
    per_function = {}
    for name, a in sorted(agg.items()):
        if functions and name not in functions:
            continue
        mism = int(a.get("mismatches", 0)) + int(a.get("synthetic_mismatches", 0))
        if mism or stored.get(name):
            per_function[name] = {"mismatched_calls": int(a.get("mismatches", 0)),
                                  "synthetic_mismatches": int(a.get("synthetic_mismatches", 0)),
                                  "distinct_cases": len(a.get("bad", ())), "compared": int(a.get("compared", 0)),
                                  "stored_records": stored.get(name, 0)}
    for name in stored:
        per_function.setdefault(name, {"mismatched_calls": None, "synthetic_mismatches": None, "distinct_cases": None,
                                       "compared": None, "stored_records": stored[name]})
    out = [f"Triage of oracle differences: label {label}, {version}: {len(ordered)} classes in "
           f"{sum(stored.values())} stored mismatch records of {len(per_function)} functions ({seconds:.1f} s)"]
    if problems:
        out.append(f"  note: {len(problems)} problems of the results (tools/decomp_oracle.py report lists them); "
                   f"the triage reads the records anyway")
    for name, f in per_function.items():
        out.append(f"  {name}: {f['mismatched_calls']} compared calls with differences ({f['distinct_cases']} distinct "
                   f"cases) of {f['compared']}, {f['synthetic_mismatches']} synthetic cases with differences; "
                   f"{f['stored_records']} records stored")
    js = {"label": label, "version": version, "functions": per_function, "classes": [], "problems": len(problems)}
    for i, ((name, sort, loc, shape), c) in enumerate(ordered, 1):
        motifs = c["motifs"].most_common()
        entry = {"rank": i, "function": name, "sort": sort, "location": loc, "shape": shape,
                 "differences": c["differences"], "occurrences": c["occurrences"],
                 "cases": len(c["fingerprints"]), "records": len(c["records"]), "synthetic_records": c["synthetic"],
                 "motifs": [[m, n] for m, n in motifs], "concrete": [[m, n] for m, n in c["concrete"].most_common()],
                 "constant_delta": next(iter(c["deltas"])) if len(c["deltas"]) == 1 else None,
                 "first": c["first"], "blocks_every_record": sorted(c["blocks_all"] or ()),
                 "blocks_some_records": sorted(c["blocks_any"] - (c["blocks_all"] or set()))}
        js["classes"].append(entry)
        if i > top:
            continue
        rel = Path(c["first"]["file"])
        try:
            rel = rel.relative_to(bench)
        except ValueError:
            pass
        out.append(f"#{i} {name} | {sort} | {loc} | {shape}: {c['differences']} differences, {c['occurrences']} "
                   f"occurrences in {len(c['records'])} records ({len(c['fingerprints'])} cases"
                   + (f", {c['synthetic']} synthetic" if c["synthetic"] else "") + ")")
        shown = ", ".join(f"{m} x{n}" for m, n in motifs[:4]) + (f", ... {len(motifs) - 4} more" if len(motifs) > 4
                                                                    else "")
        out.append(f"    original->decompiled: {shown}")
        arrows = all("->" in m for m, _ in motifs)
        sides = [set(m.split("->")[k] for m, _ in motifs) if arrows else set() for k in (0, 1)]
        for k, side in enumerate(("original", "decompiled")):
            if len(motifs) > 1 and len(sides[k]) == 1:
                out.append(f"    {side} always {next(iter(sides[k]))}")
        if entry["constant_delta"] is not None:
            out.append(f"    decompiled - original = 0x{entry['constant_delta']} in every occurrence")
        if len(c["concrete"]) > 1 or c["concrete"].most_common(1)[0][0] != loc:
            conc = ", ".join(f"{m} x{n}" for m, n in c["concrete"].most_common(4))
            out.append(f"    concrete: {conc}" + (f", ... {len(c['concrete']) - 4} more" if len(c["concrete"]) > 4
                                                    else ""))
        line_no = c["first"]["where"].rsplit(":", 1)[1]
        out.append(f"    first case: {rel}:{line_no} fingerprint {c['first']['fingerprint']}"
                   + (f" synthetic {c['first']['synthetic']}" if c["first"]["synthetic"] else ""))
        replay = c["first"]["replay"] or (f'py -3 tools/decomp_oracle.py replay --cases "{c["first"]["file"]}" '
                                          f'--mismatches  (replays every case of the file; builds a replay executable)')
        out.append(f"    replay: {replay}")
        every = entry["blocks_every_record"]
        some = entry["blocks_some_records"]
        out.append(f"    blocks of the original in every record ({len(every)}): {' '.join(every[:12])}"
                   + (" ..." if len(every) > 12 else "")
                   + (f"; in some only ({len(some)}): {' '.join(some[:8])}" + (" ..." if len(some) > 8 else "")
                      if some else ""))
    if len(ordered) > top:
        out.append(f"... {len(ordered) - top} more classes (--top, --json)")
    return out, js


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    ap.add_argument("--label", required=True, help="oracle label (folder of tests/<game>/oracle/)")
    ap.add_argument("--versions", help="versions, comma-separated (default: every version the label has)")
    ap.add_argument("--functions", help="only these functions (comma-separated table names)")
    ap.add_argument("--top", type=int, default=20, help="classes shown in the text output (default 20)")
    ap.add_argument("--json", action="store_true", help="JSON output instead of text")
    ap.add_argument("--out", help="write the full output (every class) to this file; the screen gets the summary")
    ap.add_argument("--bench-root", help="checkout holding tests/<game>/oracle (default: the main checkout)")
    ap.add_argument("--game")
    args = ap.parse_args()
    game = do.game_name(args.game)
    game_cfg = tc.load_game(game)
    bench = Path(args.bench_root).resolve() if args.bench_root else do.main_checkout()
    if not (bench / "tests" / game / "oracle" / args.label).is_dir():
        print(f"refused: unknown label {args.label} (no folder tests/{game}/oracle/{args.label} in {bench})",
              file=sys.stderr)
        return 2
    try:
        versions = do.versions_of(game_cfg, args.versions)
    except SystemExit as e:
        print(f"refused: {e}", file=sys.stderr)
        return 2
    present = [v for v in versions if any(do.oracle_dir(bench, game, args.label, v).glob("oracle-*.jsonl"))]
    if args.versions and present != versions:
        print(f"refused: label {args.label} has no results for {', '.join(v for v in versions if v not in present)}",
              file=sys.stderr)
        return 2
    if not present:
        print(f"refused: label {args.label} has no result file", file=sys.stderr)
        return 2
    functions = set(args.functions.split(",")) if args.functions else None
    files_src = source_files(game_cfg)
    structs = Structs(files_src)
    sigs = signatures(files_src, structs)
    globals_rows = dg.read_table(game_cfg)
    users = do.globals_users(game_cfg)
    texts, docs, total = [], [], 0
    for version in present:
        t0 = time.perf_counter()
        agg, problems = do.read_results(bench, game, [args.label], version)
        files = sorted(do.oracle_dir(bench, game, args.label, version).glob("oracle-*.jsonl"))
        locator = Locator(dg.guest_rows(game_cfg, version, globals_rows), version, structs, sigs)
        classes, stored = triage(files, locator, functions, users, {})
        lines, js = render(args.label, version, classes, stored, agg, functions, problems,
                           args.top if not args.out else 10 ** 9, bench, time.perf_counter() - t0)
        total += len(classes)
        texts.append("\n".join(lines))
        docs.append(js)
    full = json.dumps(docs, indent=1) if args.json else "\n\n".join(texts)
    if args.out:
        Path(args.out).write_text(full + "\n", encoding="utf-8")
        for d in docs:
            print(f"{d['label']} {d['version']}: {len(d['classes'])} classes"
                  + "".join(f"; #{c['rank']} {c['function']} | {c['sort']} | {c['location']} ({c['differences']})"
                            for c in d["classes"][:3]))
        print(f"full output: {args.out}")
    else:
        print(full)
    return 1 if total else 0


if __name__ == "__main__":
    sys.exit(main())
