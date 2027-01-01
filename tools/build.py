"""Builds the native executable of a recompiled GameCube game (generic, parameterized by games/<game>/game.toml).

Usage: py -3 tools/build.py <game> [--version ID] [--config Release|Debug] [--jobs N]
                            [--force-recomp] [--recomp-only] [--no-symbols] [--tag T] [--build-dir-key KEY]
                            [--pgo auto|off|use|train] [--pgo-dir FOLDER] [--pgo-scenarios a,b]

Steps:
  1. disc extraction if `generated/<game>/<ID>/manifest.json` is missing (tools/extract.py);
  2. recompilation by DolRecomp (C backend) of the DOL then of the REL folder, into
     `generated/<game>/<ID>/recomp/` (`dol/` and `rel/`). The C is only regenerated if the fingerprint changes
     (input files, DolRecomp executable and commit, options, symbol map), into `recomp.new/`, and only the files whose
     content changed replace the old ones (the others keep their date: Ninja does not recompile them);
  3. CMake configuration (Ninja, clang-cl) in `build/<game>-<ID>-<config>[-<tag>]/`, or with `--build-dir-key K` in
     `build/<game>-<ID>-<config>-<K>/`, shared between tags, whose `bin/` is then copied into the tag's folder;
  4. compilation.
Profile-guided optimization (`--pgo`, default auto: local profile build/pgo/<game>-<ID>/ if it is up to date, otherwise
a build without PGO with a message; production and checks: tools/pgo.py; profiles never go into Git).
Nothing produced here must be versioned (`generated/` and `build/` are ignored by Git).
"""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
import tomllib
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import toolchain as tc  # noqa: E402

# Increment when the way DolRecomp is called changes (forces the regeneration).
RECOMP_SCHEME = 2
MEM1_BASE = 0x80000000
MEM1_SIZE = 24 * 1024 * 1024


def sha1_file(path: Path) -> str:
    h = hashlib.sha1()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 22), b""):
            h.update(chunk)
    return h.hexdigest()


def fnv1a64_file(path: Path) -> int:
    """64-bit FNV-1a: the runtime computes the same value to check that it loads the right DOL."""
    h = 0xCBF29CE484222325
    data = path.read_bytes()
    for b in data:
        h ^= b
        h = (h * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h


def parse_int(value) -> int:
    if isinstance(value, int):
        return value
    return int(str(value), 0)


def run_logged(cmd: list, log: Path, env: dict | None = None) -> float:
    """Runs a command, writes its output to `log`, fails with the end of the log if it fails."""
    print("+", " ".join(f'"{c}"' if " " in str(c) else str(c) for c in cmd), flush=True)
    start = time.perf_counter()
    with log.open("w", encoding="utf-8", errors="replace") as f:
        proc = subprocess.run([str(c) for c in cmd], stdout=f, stderr=subprocess.STDOUT, env=env)
    elapsed = time.perf_counter() - start
    if proc.returncode != 0:
        tail = log.read_text(encoding="utf-8", errors="replace").splitlines()[-30:]
        print("\n".join(tail))
        raise SystemExit(f"Failed (code {proc.returncode}), full log: {log}")
    return elapsed


def summarize_recomp_log(log: Path) -> dict:
    text = log.read_text(encoding="utf-8", errors="replace")
    decoded = known = embedded = unknown = 0
    for m in re.finditer(r"(\d+) decoded, (\d+) known, (?:(\d+) embedded data, )?(\d+) unknown", text):
        decoded += int(m.group(1))
        known += int(m.group(2))
        embedded += int(m.group(3) or 0)
        unknown += int(m.group(4))
    smc = "may patch executable memory" in text
    return {"decoded": decoded, "known": known, "embedded_data": embedded, "unknown": unknown, "smc_warning": smc}


def rel_layout_end(log: Path) -> int:
    """End address of the REL area from the DolRecomp log (sections and BSS of each module)."""
    end = 0
    text = log.read_text(encoding="utf-8", errors="replace")
    for m in re.finditer(r"addr:0x([0-9A-Fa-f]{8})\s+size:0x([0-9A-Fa-f]+)", text):
        end = max(end, int(m.group(1), 16) + int(m.group(2), 16))
    return end


PATCHES = tc.ROOT / "tools" / "patches" / "dolrecomp"
AURORA_PATCHES = tc.ROOT / "tools" / "patches" / "aurora"
HLE_CATALOG = tc.ROOT / "runtime" / "core" / "hle" / "sdk_signatures.tsv"
HLE_NATIVE_HOOKS = tc.ROOT / "runtime" / "core" / "hle" / "native_hooks.txt"
REL_AUTO_ALIGN = 0x10000  # DolRecomp, src/app/pipeline.h
TAIL_ALIGN = 32


def applied_patch_count(git: Path, repo: Path, patches: list[Path], files: list[str]) -> int | None:
    """Number of leading patches of the series already in the working tree of repo: the files they touch equal HEAD
    plus patches[:k]. Each state is built in a temporary index (`git apply --cached`, one patch after the other), so a
    later patch may change lines that an earlier one added: a reverse check of the earlier patch alone would then
    fail on a fully patched tree. None if the tree matches no state (other commit or local changes)."""
    with tempfile.TemporaryDirectory() as tmp:
        # New objects (the blobs that `git apply --cached` writes) go to a temporary object directory; the repository's
        # own objects stay readable through the alternates, so the real repository is not written to.
        found = subprocess.run([str(git), "-C", str(repo), "rev-parse", "--git-path", "objects"], capture_output=True,
                               text=True)
        if found.returncode != 0 or not found.stdout.strip():
            return None
        real_objects = (repo / found.stdout.strip()).resolve()
        (Path(tmp) / "objects").mkdir()
        env = {**os.environ, "GIT_INDEX_FILE": str(Path(tmp) / "index"),
               "GIT_OBJECT_DIRECTORY": str(Path(tmp) / "objects"),
               "GIT_ALTERNATE_OBJECT_DIRECTORIES": str(real_objects)}

        def git_ok(*args: str) -> bool:
            return subprocess.run([str(git), "-C", str(repo), *args], env=env, capture_output=True).returncode == 0

        if not git_ok("read-tree", "HEAD"):
            return None
        # `git diff --quiet` compares the working tree with the temporary index (contents, after the checkout's
        # line-end conversion); untracked files that a patch adds are in that index once the patch is applied.
        matched = 0 if git_ok("diff", "--quiet", "--", *files) else None
        for k, patch in enumerate(patches, 1):
            if not git_ok("apply", "--cached", str(patch)):
                break
            if git_ok("diff", "--quiet", "--", *files):
                matched = k
        return matched


def apply_patches(repo: Path, patch_dir: Path, name: str) -> set[Path] | None:
    """Applies the patches patch_dir/*.patch, in name order, to the checkout repo when they are missing: the leading
    patches already in the tree are found by applied_patch_count, the next ones are applied. Returns the files they
    touch, or None without patches or without Git."""
    git = tc.find_git()
    patches = sorted(patch_dir.glob("*.patch"))
    if not patches or not git:
        return None
    if not (repo / ".git").exists():
        # Inside another repository (e.g. a copy under build/), `git apply` would only look at paths below the
        # current folder and report every patch as already applied.
        raise SystemExit(f"{repo} is not a Git checkout: clone it with Git so that the {name} patches can be applied.")
    touched: set[Path] = set()
    files: list[str] = []
    for patch in patches:
        for line in patch.read_text(encoding="utf-8").splitlines():
            if line.startswith("+++ b/"):
                touched.add(repo / line[6:])
                files.append(line[6:])
    done = applied_patch_count(git, repo, patches, sorted(set(files)))
    if done is None:
        raise SystemExit(f"The {name} patches do not match {repo}: neither the files they touch at HEAD nor after "
                         f"any number of them (different commit or local changes?).")
    for patch in patches[done:]:
        if subprocess.run([str(git), "-C", str(repo), "apply", "--check", str(patch)], capture_output=True).returncode:
            raise SystemExit(f"Patch {patch.name} does not apply to {repo} "
                             f"(different commit or local changes?).")
        print(f"== {name} patch: {patch.name}")
        tc.run([git, "-C", repo, "apply", patch])
    return touched


def aurora_dir() -> Path:
    """Aurora sources used by the build: external/aurora, or the folder named by the GCRT_AURORA_DIR environment
    variable (a private copy, e.g. to try a change of Aurora without touching the shared checkout)."""
    custom = os.environ.get("GCRT_AURORA_DIR")
    return Path(custom).resolve() if custom else tc.EXTERNAL / "aurora"


def ensure_aurora_patches() -> None:
    """Applies the Aurora patches (tools/patches/aurora/*.patch) to the Aurora sources of the build. Aurora is built
    by our CMake project (runtime/core/platform/sources.cmake): Ninja recompiles the patched files."""
    repo = aurora_dir()
    if (repo / "CMakeLists.txt").exists():
        apply_patches(repo, AURORA_PATCHES, "Aurora")


def ensure_dolrecomp_patches() -> None:
    """Applies the patches of the local DolRecomp fork (tools/patches/dolrecomp/*.patch) if they are missing,
    then rebuilds DolRecomp if a modified source is newer than the executable."""
    repo = tc.EXTERNAL / "DolRecomp"
    touched = apply_patches(repo, PATCHES, "DolRecomp")
    if touched is None:
        return
    exe = tc.find_dolrecomp()
    if exe and all(p.stat().st_mtime <= exe.stat().st_mtime for p in touched if p.exists()):
        return
    print("== Rebuilding DolRecomp (local patches)")
    env = tc.msvc_env()
    tc.run([tc.find_cmake(), "--build", repo / "build", "--config", "Release", "--parallel"], env=env,
           stdout=subprocess.DEVNULL)


def rel_layout(rels: list[Path], rel_base: int) -> list[dict]:
    """Virtual addresses that DolRecomp gives the RELs in folder mode (same rules as src/frontend/container/
    rel.c and src/app/pipeline.c: modules laid out in path order, aligned on 64 KiB; BSS at
    align(base + fixSize)). Adds the location where the runtime moves the end of the file (imports and relocations)
    when the BSS overlaps it (see notes/hle.md § 4, REL and OSLink)."""
    out = []
    cursor = rel_base
    for path in rels:
        data = path.read_bytes()
        be = lambda o: int.from_bytes(data[o:o + 4], "big")  # noqa: E731
        size = len(data)
        version = be(0x1C)
        fix_size = be(0x48) if version >= 3 and size >= 0x4C else size
        bss_align = (be(0x44) if size >= 0x48 else 4) or 4
        align_up = lambda v, a: (v + a - 1) // a * a  # noqa: E731
        base = cursor
        sections = []
        bss_cursor = align_up(base + fix_size, bss_align)
        bss_addr, bss_size = 0, 0
        for i in range(be(0x0C)):
            raw, sec_size = be(be(0x10) + 8 * i), be(be(0x10) + 8 * i + 4)
            offset, executable = raw & ~1, bool(raw & 1)
            if not sec_size:
                continue
            if offset == 0 and not executable:
                if not bss_addr:
                    bss_addr = bss_cursor
                bss_size = bss_cursor + sec_size - bss_addr
                sections.append((i, bss_cursor, sec_size, False, data[0:0]))
                bss_cursor = align_up(bss_cursor + sec_size, bss_align)
            else:
                sections.append((i, base + offset, sec_size, executable, data[offset:offset + sec_size]))
        slot_end = align_up(base + size + be(0x20), REL_AUTO_ALIGN)
        tail_size = size - fix_size
        tail_addr = base + fix_size
        bss_end = bss_addr + bss_size
        if bss_size and tail_size and bss_addr < base + size and bss_end > base + fix_size:
            tail_addr = align_up(bss_end, TAIL_ALIGN)
            if tail_addr + tail_size > slot_end:
                raise SystemExit(f"{path.name}: no room for the relocation table after the BSS "
                                 f"({tail_addr:08X}+{tail_size:X} > {slot_end:08X}).")
        out.append({"name": path.stem, "path": path, "id": be(0), "base": base, "file_size": size, "fix_size": fix_size,
                    "bss_addr": bss_addr, "bss_size": bss_size, "tail_addr": tail_addr, "slot_end": slot_end,
                    "crc32": zlib.crc32(data), "sections": sections})
        cursor = slot_end
    return out


def check_rel_layout(layout: list[dict], log: Path) -> None:
    """Compares the computed addresses with those DolRecomp actually used (rel.log)."""
    text = log.read_text(encoding="utf-8", errors="replace")
    bases = [int(m, 16) for m in re.findall(r"-> base 0x([0-9A-Fa-f]{8})", text)]
    if bases != [m["base"] for m in layout]:
        raise SystemExit(f"REL layout differs from DolRecomp's: {bases} (see {log}).")
    used = {(int(a, 16), int(s, 16)) for a, s in re.findall(r"addr:0x([0-9A-Fa-f]{8})\s+size:0x([0-9A-Fa-f]+)", text)}
    mine = {(addr, size) for m in layout for (_, addr, size, _, _) in m["sections"]}
    if used != mine:
        raise SystemExit(f"REL sections differ from DolRecomp's (see {log}).")


def read_catalog() -> list[tuple]:
    """Runtime catalog: (name, size, crc32, [(key, mask)], flags)."""
    out = []
    for line in HLE_CATALOG.read_text(encoding="utf-8").splitlines():
        if not line.strip() or line.startswith("#"):
            continue
        f = line.split("\t")
        out.append((f[0], int(f[1], 16), int(f[2], 16), [(int(f[3], 16), int(f[4], 16))], f[5] if len(f) > 5 else "-"))
    return out


def library_prefix(name: str) -> str:
    """Library prefix of an SDK name, as the `library` argument of the runtime's replacements: leading underscores
    dropped, then the leading capitals without the one that starts the next word (ARGetSize -> AR, GXGetCPUFifo -> GX,
    __AXGetNumVoices -> AX, DSPCheckInit -> DSP, CARDRead -> CARD)."""
    base = name.lstrip("_")
    n = 0
    while n < len(base) and base[n].isupper():
        n += 1
    if 1 < n < len(base) and base[n].islower():
        n -= 1
    return base[:n]


def runtime_libraries(hle_dir: Path | None = None) -> dict[str, str]:
    """The `library` argument the runtime itself passes for each name: gcrt_native_replace(g, "NAME", "LIB", ...) in
    runtime/core/hle/*.c. A call whose name is not a literal (a table walked in a loop) gives its literal library to
    the names of the file's tables of {"NAME", function...} entries, when the file has only one such library; a name
    reached otherwise (e.g. through a wrapper) falls back to library_prefix. Names the runtime replaces
    without a library argument (gcrt_hle_replace, every copy) are absent."""
    hle_dir = hle_dir or HLE_CATALOG.parent
    call = re.compile(r'gcrt_native_replace\(\s*\w+\s*,\s*("([^"]+)"|[^,]+?)\s*,\s*"([^"]*)"')
    out: dict[str, str] = {}
    table_libs: dict[Path, set[str]] = {}
    for src in sorted(hle_dir.glob("*.c")):
        text = src.read_text(encoding="utf-8")
        for m in call.finditer(text):
            if m.group(2):
                out[m.group(2)] = m.group(3)
            else:
                table_libs.setdefault(src, set()).add(m.group(3))
    for src, libs in table_libs.items():
        if len(libs) == 1:
            lib = next(iter(libs))
            for name in re.findall(r'\{\s*"([A-Za-z_][A-Za-z0-9_@]*)"\s*,\s*[A-Za-z_]\w*\s*[,}]',
                                   src.read_text(encoding="utf-8")):
                out.setdefault(name, lib)
    return out


def in_library(name: str, prefix: str) -> bool:
    """Same test as the runtime (runtime/core/hle/hle.c in_library): the name, leading underscores dropped, starts
    with the prefix (so "AR" also holds ARQ...)."""
    return name.lstrip("_").startswith(prefix)


def replaceable_copies(found: dict[str, list[int]], sizes: dict[str, int], hooked: set[str],
                       every_copy: set[str], max_chain: int = 8,
                       libraries: dict[str, str] | None = None) -> dict[str, set[int]]:
    """For each hooked catalog name, the copies the runtime MAY replace natively; the other copies of a shared signature
    are hook points without replacement, where a decompiled function can go.

    The runtime's choice (runtime/core/hle: gcrt_hle_replace replaces every copy, used for the names flagged "hook" of
    the catalog; gcrt_native_replace keeps a unique copy, otherwise the copy anchored right after a chain of catalog
    functions that starts at a uniquely recognized one (`following`) or right before a unique one (`preceding`),
    otherwise the only copy inside the range of the unique functions of its library) is made at run time with
    arguments written in C. This is a superset of it, computed from the image alone: every copy for a "hook" name or a
    unique copy; otherwise every copy that ends a chain of at most `max_chain` contiguous catalog functions starting
    at a unique one, that starts such a chain ending at a unique one, or that lies within the range of the unique
    functions of its library. The library is the runtime's own argument (`libraries`, runtime_libraries), and the
    range is computed as gcrt_hle_library_range does (in_library); library_prefix is only the fallback for a name the
    runtime does not pass explicitly (anomaly A12: the guess differed from the argument for 11 names, e.g.
    InsertAlarm "OS", __AISHandler "AI", TCIntrruptHandler "EXI"). gcrt_hle_register refuses a second registration at
    an address in any case (startup error), so a wrong guess here cannot go unnoticed."""
    unique = {n for n, a in found.items() if len(a) == 1}
    by_end: dict[int, list[tuple[int, str]]] = {}
    by_start: dict[int, list[str]] = {}
    for n, addrs in found.items():
        for a in addrs:
            by_end.setdefault(a + sizes.get(n, 0), []).append((a, n))
            by_start.setdefault(a, []).append(n)
    libraries = libraries or {}

    def library_range(prefix: str) -> tuple[int, int]:
        ends = [(found[n][0], found[n][0] + sizes.get(n, 0)) for n in unique if in_library(n, prefix)]
        return (min(a for a, _ in ends), max(e for _, e in ends)) if ends else (0, 0)

    def after_unique(start: int) -> bool:
        frontier = {start}
        for _ in range(max_chain):
            nxt = set()
            for f in frontier:
                for a, n in by_end.get(f, ()):
                    if n in unique:
                        return True
                    nxt.add(a)
            if not nxt:
                return False
            frontier = nxt
        return False

    def before_unique(start: int, size: int) -> bool:
        frontier = {start + size}
        for _ in range(max_chain):
            nxt = set()
            for f in frontier:
                for n in by_start.get(f, ()):
                    if n in unique:
                        return True
                    nxt.add(f + sizes.get(n, 0))
            if not nxt:
                return False
            frontier = nxt
        return False

    out: dict[str, set[int]] = {}
    for n in hooked:
        addrs = found.get(n, [])
        if n in every_copy or len(addrs) <= 1:
            out[n] = set(addrs)
            continue
        lo, hi = library_range(libraries.get(n) or library_prefix(n))
        out[n] = {a for a in addrs if after_unique(a) or before_unique(a, sizes.get(n, 0)) or lo <= a < hi}
    return out


def signature_scan(dol: Path, layout: list[dict]) -> dict:
    """Signature scan of the DOL and the RELs (same algorithm as the runtime scan), shared by hle_hooks and the
    check of the superset against a --hle-trace (tests/decomp/check_replaceable_superset.py, anomaly A12): "hooks"
    {address: name} of the hooked catalog functions, "found" {name: addresses} for the whole catalog, "hooked" and
    "every_copy" (names), "replaceable" (replaceable_copies)."""
    import sdksig  # noqa: E402  (generic tool of the repository)
    import symbols as sy  # noqa: E402
    # Native replacements of milestone 10: names listed in runtime/core/hle/native_hooks.txt (hook needed
    # even if the catalog does not mark the function "hook").
    native = set()
    if HLE_NATIVE_HOOKS.exists():
        for line in HLE_NATIVE_HOOKS.read_text(encoding="utf-8").splitlines():
            line = line.split("#", 1)[0].strip()
            if line:
                native.add(line)
    full_catalog = read_catalog()
    catalog = [c for c in full_catalog if "hook" in c[4].split(",") or c[0] in native]
    every_copy = {c[0] for c in catalog if "hook" in c[4].split(",")}
    hooks: dict[int, str] = {}
    images = [sy.Image.from_dol(dol)]
    for m in layout:
        code = [(addr, blob) for (_, addr, _, ex, blob) in m["sections"] if ex]
        if code:
            images.append(sy.Image(code))
    sigs = [c[:4] for c in catalog]
    for img in images:
        for name, addrs in sdksig.find_in_image(img, sigs).items():
            for a in addrs:
                hooks.setdefault(a, name)
    # The whole catalog is scanned too (as the runtime does): the anchors of a shared signature are other catalog
    # functions (replaceable_copies).
    found: dict[str, list[int]] = {}
    for img in images:
        for name, addrs in sdksig.find_in_image(img, [c[:4] for c in full_catalog]).items():
            found.setdefault(name, []).extend(addrs)
    hooked = {c[0] for c in catalog}
    replaceable = replaceable_copies(found, {c[0]: c[1] for c in full_catalog}, hooked, every_copy,
                                     libraries=runtime_libraries())
    return {"hooks": hooks, "found": found, "hooked": hooked, "every_copy": every_copy, "replaceable": replaceable}


def closure_reach(dol: Path, layout: list[dict], hooks: dict[int, str], addresses: list[int],
                  observed: dict[int, set[int]] | None = None,
                  declared: dict[int, tuple[int, ...]] | None = None) -> dict[int, dict]:
    """tools/decomp_functions.py switching_reach over the code of the DOL and of the RELs, with their proven jump
    tables. `observed`: targets seen at run time at indirect sites (tools/decomp_oracle.py report --closure).
    `declared`: the proven targets of the declared indirect calls (decomp_functions.indirect_call_targets)."""
    import decomp_functions  # noqa: E402
    import symbols as sy  # noqa: E402
    ranges = list(sy.Image.from_dol(dol).ranges)
    sections = [(addr, len(blob), lambda: decomp_functions.dol_memory(dol)) for addr, blob in ranges]
    rel_bases = set()
    for m in layout:
        for (_, addr, _, ex, blob) in m["sections"]:
            if ex and blob:
                ranges.append((addr, blob))
                rel_bases.add(addr)
                sections.append((addr, len(blob), lambda m=m: decomp_functions.rel_memory(m["path"], m)))
    return decomp_functions.switching_reach(ranges, addresses, hooks, decomp_functions.thread_switching_natives(),
                                            rel_bases, decomp_functions.ProvenTables(sections), observed, declared)


def guest_fibers_available() -> bool:
    """Has the runtime built here guest fibers (runtime/core/platform/sources.cmake: fiber_win32.c on Windows,
    fiber_none.c elsewhere)? Builds are made for the machine they run on."""
    return sys.platform == "win32"


def check_thread_switching(version: str, dol: Path, layout: list[dict], hooks: dict[int, str],
                           entries: list[tuple[int, str]], declared: dict[int, tuple[int, ...]] | None = None,
                           forced: set[str] | frozenset[str] = frozenset(),
                           observed: dict[int, set[int]] | None = None, stale: set[int] | frozenset[int] = frozenset()) -> None:
    """Issue #65 (option A): refuses a decompiled function whose static closure of calls reaches a native replacement
    that can switch threads (runtime/core/hle/thread_switching_natives.txt). Decompiled code calls recompiled code in a
    nested run of the chassis with its own frame on the host stack (hle/native_irq.c gcrt_guest_call_interruptible): a
    thread switch cannot happen there. Proven jump tables are followed, and so are the indirect calls of the table
    [decomp] indirect_calls once their targets are proven (`declared`: a virtual call goes to the slot of the vtables
    of its class and of the derived classes; decomp_functions.indirect_call_targets). Any other indirect call or
    unproven bctr in the closure leaves it `partial`: nothing is known past that site, so the function is REFUSED
    (an unknown target may wait, as a virtual call of CFile::ReadEx did), unless `observed` covers it (below). A call whose
    target is an unapplied REL relocation is refused too. Every version is built with this check, so the refusal
    holds in each of them. One exception, oracle builds only: a row enabled by --decomp-enable (`forced`: the oracle's
    own test functions, or a disabled row under test) with a partial closure is listed as a warning, as before P2 M2;
    the runtime still stops explicitly if a thread switch falls due during its guest calls (GCRT_STOP_DEFERRED_SWITCH).
    A path to a thread-switching native refuses it like any other.
    `observed` ([decomp] observed_calls, decomp_functions.observed_call_targets; the user's decision of 2026-12-15):
    with guest fibers, a callee that waits is parked and resumed, so an indirect call without a proof is accepted when
    the oracle saw at least one of its targets called without a wait. Every unknown site of the closure needs one; the
    targets seen are followed, their own calls included, and refuse the function if one can reach a native of the
    list. The runtime's explicit stop stays. No fibers in this build: nothing is accepted (an empty `observed`).
    `stale`: sites whose observation is out of date, named in the refusal."""
    if not entries:
        return
    reach = closure_reach(dol, layout, hooks, [a for a, _ in entries], observed, declared)
    refused = []
    warned = []
    accepted = []
    covered = set(observed or ()) - set(stale)
    tables = 0  # bctr followed by the complete functions, the ones the last line speaks of (a table counts per function)
    for a, name in entries:
        r = reach[a]
        unseen = [x for x in r["sites"] if x not in covered]
        shown = f"{', '.join(f'{x:08X}' for x in unseen[:4])}{' ...' if len(unseen) > 4 else ''}"
        if r["path"]:
            how = f" (target seen by the oracle at {', '.join(f'{x:08X}' for x in r['observed_path'])})" \
                if r["observed_path"] else ""
            refused.append(f"{name} at {a:08X} reaches {r['path'][-1]}: {' -> '.join(r['path'])}{how}")
        elif r["unresolved"]:
            refused.append(f"{name} at {a:08X}: call(s) at {', '.join(f'{x:08X}' for x in r['unresolved'][:4])} "
                           "with an unapplied REL relocation, closure unknown")
        elif unseen and name in forced:
            warned.append(f"{name} at {a:08X}: {r['closure']}, unknown at {shown}")
        elif unseen:
            old = [x for x in unseen if x in stale]
            refused.append(f"{name} at {a:08X}: {r['closure']}, indirect call(s) with unknown targets at {shown} "
                           "(declare them in [decomp] indirect_calls if their targets can be proven"
                           + (f"; {len(old)} seen by the oracle with an older thread scheduling: run it and record them "
                              "again" if old else "") + ")")
        elif r["closure"] != "complete":
            accepted.append((name, r["sites"]))
        else:
            tables += r["tables"]
    if refused:
        raise SystemExit(f"Decompiled functions refused for {version}: a callee can switch threads or wait for "
                         "another thread, which a call from decompiled code into guest code cannot do (issue #65, "
                         "runtime/core/hle/thread_switching_natives.txt); keep these rows disabled:\n  "
                         + "\n  ".join(refused))
    followed = f", {tables} jump table(s) followed, counted per function" if tables else ""
    met = len({s for a, _ in entries for s in reach[a]["declared"]})
    followed += f", {met} declared indirect call(s) followed" if met else ""
    if warned:
        print(f"   WARNING: {version}: {len(warned)} rows enabled by --decomp-enable (oracle build) have a partial "
              f"closure: whether a callee waits is unknown past these sites (not refused in an oracle build):\n     "
              + "\n     ".join(warned))
    if accepted:
        sites = {s for _, found in accepted for s in found}
        print(f"   {version}: {len(accepted)} decompiled functions accepted on what the oracle saw: {len(sites)} indirect "
              "call(s) without a proof, each with a target called without a wait; guest fibers park any other")
    print(f"   {version}: {len(entries) - len(warned) - len(accepted)} decompiled functions: complete closure, no "
          f"thread-switching callee{followed}")


def closure_report(game: str, game_cfg: dict, version: str, observed: dict[int, set[int]]) -> list[str]:
    """Lines of tools/decomp_oracle.py report --closure for `version`: closure of each enabled function, with the
    targets the oracle saw at its indirect sites. The hooks are those of a production build (signature_scan, plus
    "decomp" on the enabled functions); the hooks of game.toml are walked through either way."""
    import decomp_functions  # noqa: E402
    manifest = tc.GENERATED / game / version / "manifest.json"
    if not manifest.exists():
        return [f"   {version}: closure not computed (not extracted: {manifest})"]
    disc_root = Path(json.loads(manifest.read_text(encoding="utf-8"))["disc_root"])
    dol = disc_root / game_cfg["code"]["dol"]
    layout = decomp_functions._layout(game_cfg, disc_root)
    hooks = dict(signature_scan(dol, layout)["hooks"])
    entries = [(a, f.name) for a, f in decomp_functions.resolve(game_cfg, version, disc_root, layout)]
    hooks.update({a: "decomp" for a, _ in entries})
    reach = closure_reach(dol, layout, hooks, [a for a, _ in entries], observed,
                          decomp_functions.indirect_call_targets(game_cfg, version, dol, layout))
    partial = [(a, n) for a, n in entries if reach[a]["closure"] != "complete"]
    sites = {s for a, _ in entries for s in reach[a]["sites"]}
    seen = {s for a, _ in entries for s in reach[a]["observed"]}
    lines = [f"   {version}: {len(entries) - len(partial)} complete, {len(partial)} partial of {len(entries)} enabled; "
             f"{len(sites)} unknown sites, {len(seen)} with an observed target (seen, not proven: the site stays "
             f"unknown)"]
    for a, name in partial:
        r = reach[a]
        lines.append(f"     {name} at {a:08X}: {r['closure']}, a callee may wait; unknown at "
                     f"{', '.join(f'{x:08X}' for x in r['sites'][:8])}{' ...' if len(r['sites']) > 8 else ''}")
        for s, targets in r["observed"].items():
            lines.append(f"       observed at {s:08X}: {', '.join(f'{t:08X}' for t in targets)}")
    for a, name in entries:
        r = reach[a]
        if r["path"]:
            how = f"through the observed target(s) at {', '.join(f'{s:08X}' for s in r['observed_path'])}" \
                if r["observed_path"] else "by proven calls"
            lines.append(f"     {name} at {a:08X} reaches {r['path'][-1]} {how}: {' -> '.join(r['path'])}")
    return lines


def hle_hooks(game_cfg: dict, version: str, dol: Path, layout: list[dict]) -> list[tuple[int, str]]:
    """Entry points to compile with an HLE hook: catalog functions marked "hook", found by signature in the
    DOL and the RELs (same algorithm as the runtime scan, signature_scan), plus the game-specific addresses declared
    in game.toml ([hle.hooks] <ID> = [...])."""
    scan = signature_scan(dol, layout)
    hooks: dict[int, str] = scan["hooks"]
    found, hooked, replaceable = scan["found"], scan["hooked"], scan["replaceable"]
    for a in game_cfg.get("hle", {}).get("hooks", {}).get(version, []):
        hooks.setdefault(parse_int(a), "game")
    # Decompiled functions enabled in the game's table (tools/decomp_functions.py, which refuses an address that is not
    # the start of a function of the listed size in this version's code). One name for all of them, so that renaming a
    # decompiled function does not change the fingerprint (no regeneration of the C).
    # A decompiled function at the address of an HLE catalog function (native replacement of the SDK) or of a
    # game.toml hook is refused: the runtime would register both at the same address (gcrt_hle_register refuses the
    # second one at startup). Exception: a copy of a shared signature that the runtime cannot replace (see
    # replaceable_copies): it is only a hook point, the decompiled function takes it.
    if game_cfg.get("decomp"):
        import decomp_functions  # noqa: E402
        clash = []
        shared_ok = []
        # Basic blocks and call instructions are only scanned for an oracle build (its hooks, below): a production
        # build neither computes nor uses them.
        oracle_build = bool(game_cfg.get("_oracle_build"))
        blocks: dict[int, tuple[list[int], list[int]]] = {}
        calls: dict[int, list[int]] = {}
        decomp_entries: list[tuple[int, str]] = []
        for a, f in decomp_functions.resolve(game_cfg, version, dol.parent.parent, layout,
                                             blocks if oracle_build else None, calls=calls if oracle_build else None):
            if a in hooks:
                names = [n for n in hooked if a in found.get(n, ())]
                if names and not any(a in replaceable.get(n, ()) for n in names):
                    shared_ok.append(f"{f.name} at {a:08X} (copy of {', '.join(sorted(names))}: "
                                     f"{len(found[names[0]])} copies, not replaceable by the runtime)")
                else:
                    clash.append(f"{f.name} at {a:08X}: already hooked as {hooks[a]}")
            hooks[a] = "decomp"
            decomp_entries.append((a, f.name))
        if shared_ok:
            print(f"   {version}: decompiled functions at a hook point of a shared SDK signature (accepted):\n     "
                  + "\n     ".join(shared_ok))
        # Oracle builds only (--oracle): a hook at the start of every other basic block of each decompiled function
        # (reachable or not), so that the oracle sees which blocks of the recompiled original ran (block coverage,
        # runtime/core/decomp/gc_oracle.cpp). Inside a function, branches are compiled as goto: without these hooks
        # the chassis only sees the entry. The hook declines (the original goes on); production builds have none.
        if oracle_build:
            for entry, (reach, dead) in blocks.items():
                for b in reach + dead:
                    if b == entry:
                        continue
                    if b in hooks:
                        clash.append(f"block {b:08X} of the function at {entry:08X}: already hooked as {hooks[b]}")
                    hooks[b] = "oracle-block"
            # And a hook at every instruction that calls another function or leaves for one (call_sites): the oracle
            # records the call, runs the callee once and replays it to the decompiled version (non-leaf functions).
            # A call instruction may also start a block: one hook serves both.
            for entry, sites in calls.items():
                for c in sites:
                    if hooks.get(c, "oracle-block") not in ("oracle-block", "oracle-call"):
                        clash.append(f"call at {c:08X} of the function at {entry:08X}: already hooked as {hooks[c]}")
                    elif c not in hooks:
                        hooks[c] = "oracle-call"
        if clash:
            raise SystemExit(f"Decompiled functions refused for {version} (address of a native HLE replacement or of "
                             f"a game.toml hook; disable the row or remove the other hook):\n  " + "\n  ".join(clash))
        observed, stale = decomp_functions.observed_call_targets(game_cfg, version, dol, allow_stale=oracle_build) \
            if guest_fibers_available() else ({}, set())
        check_thread_switching(version, dol, layout, hooks, decomp_entries,
                               decomp_functions.indirect_call_targets(game_cfg, version, dol, layout),
                               set(game_cfg.get("_decomp_enable", ())) if oracle_build else set(), observed, stale)
    # Measurements only (tools/build.py --extra-hooks): more entry points compiled with a hook, without replacement.
    for a in game_cfg.get("_extra_hooks", []):
        hooks.setdefault(a, "extra")
    return sorted(hooks.items())


def read_hook_list(path: Path) -> list[int]:
    """Hexadecimal addresses, one per line (`#` comments): measurement of hooks on many entry points."""
    out = []
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.split("#", 1)[0].strip()
        if line:
            out.append(int(line.split()[0], 16))
    return out


def ensure_extracted(game: str, version: str, out: Path) -> dict:
    manifest_path = out / "manifest.json"
    if not manifest_path.exists():
        print(f"== Extraction ({version})")
        tc.run([tc.python_exe(), tc.ROOT / "tools" / "extract.py", game, "--version", version])
    return json.loads(manifest_path.read_text(encoding="utf-8"))


def recompile(game_cfg: dict, version: str, disc_root: Path, recomp_dir: Path, args) -> dict:
    """Runs DolRecomp if the fingerprint changed; returns the description of the output (recomp/state.json)."""
    ensure_dolrecomp_patches()
    dolrecomp = tc.find_dolrecomp()
    if not dolrecomp:
        raise SystemExit("DolRecomp not found (see tools/bootstrap.py).")
    code = game_cfg.get("code", {})
    rc = game_cfg.get("recomp", {})
    dol = disc_root / code["dol"]
    rel_dir = disc_root / code["rel_dir"] if code.get("rel_dir") else None
    rels = sorted(rel_dir.rglob("*.rel")) if rel_dir and rel_dir.exists() else []
    rel_base = parse_int(rc["rel_base"]) if "rel_base" in rc else None
    symbol_map = None
    if not args.no_symbols and rc.get("symbol_map"):
        candidate = game_cfg["_dir"] / rc["symbol_map"].format(id=version)
        if candidate.exists():
            symbol_map = candidate
    jobs = args.jobs or os.cpu_count() or 4
    layout = rel_layout(rels, rel_base if rel_base is not None else 0x80500000) if rels else []
    hooks = hle_hooks(game_cfg, version, dol, layout)

    fingerprint = {
        "scheme": RECOMP_SCHEME,
        "dolrecomp_exe": sha1_file(dolrecomp),
        "dolrecomp_commit": tc.git_head(tc.EXTERNAL / "DolRecomp"),
        "dol": sha1_file(dol),
        "rels": {str(p.relative_to(rel_dir)).replace("\\", "/"): sha1_file(p) for p in rels},
        "rel_base": rel_base,
        "symbol_map": sha1_file(symbol_map) if symbol_map else None,
        "hle_hooks": [f"{a:08X} {n}" for a, n in hooks],
    }
    state_path = recomp_dir / "state.json"
    if state_path.exists() and not args.force_recomp:
        state = json.loads(state_path.read_text(encoding="utf-8"))
        if state.get("fingerprint") == fingerprint:
            print(f"== Recompilation: up to date ({recomp_dir})")
            return state

    print(f"== DolRecomp recompilation ({version})")
    # Generated into a scratch folder, then only the files whose content changed replace those of recomp_dir
    # (sync_tree): an unchanged file keeps its date, so Ninja only recompiles the chunks that really changed.
    final_dir, recomp_dir = recomp_dir, recomp_dir.with_name(recomp_dir.name + ".new")
    if recomp_dir.exists():
        shutil.rmtree(recomp_dir)
    recomp_dir.mkdir(parents=True)
    timings = {}
    # Entry points compiled with an HLE hook (local DolRecomp patch: --hle-hooks).
    hooks_file = recomp_dir / "hle_hooks.txt"
    hooks_file.write_text("# address name (generated by tools/build.py, catalog runtime/core/hle/sdk_signatures.tsv)\n"
                          + "".join(f"{a:08X} {n}\n" for a, n in hooks), encoding="utf-8", newline="\n")
    base_cmd = [dolrecomp, "--gamecube", f"-j{jobs}", "--hle-hooks", hooks_file]
    print(f"   HLE hooks: {len(hooks)} ({', '.join(sorted({n for _, n in hooks}))})")

    # DOL. If it fails with the symbol map (produced in parallel by the analysis), retry without it.
    cmd = list(base_cmd)
    if symbol_map:
        cmd += ["--map", symbol_map]
    cmd += [dol, recomp_dir / "dol"]
    try:
        timings["dol"] = run_logged(cmd, recomp_dir / "dol.log")
    except SystemExit:
        if not symbol_map:
            raise
        print(f"WARNING: DolRecomp failed with the map {symbol_map}; retrying without a map.")
        shutil.rmtree(recomp_dir / "dol", ignore_errors=True)
        symbol_map = None
        fingerprint["symbol_map"] = "rejected"
        timings["dol"] = run_logged(base_cmd + [dol, recomp_dir / "dol"], recomp_dir / "dol.log")
    stats = {"dol": summarize_recomp_log(recomp_dir / "dol.log")}

    rel_end = None
    if rels:
        cmd = list(base_cmd)
        if rel_base is not None:
            cmd += ["--rel-base", f"0x{rel_base:08X}"]
        cmd += [rel_dir, recomp_dir / "rel"]
        timings["rel"] = run_logged(cmd, recomp_dir / "rel.log")
        stats["rel"] = summarize_recomp_log(recomp_dir / "rel.log")
        check_rel_layout(layout, recomp_dir / "rel.log")
        rel_end = max(max(m["tail_addr"] + m["file_size"] - m["fix_size"], m["bss_addr"] + m["bss_size"],
                          m["base"] + m["file_size"]) for m in layout)
    # REL layout for the runtime (OSLink replacement): one line per module.
    (recomp_dir / "rel_layout.txt").write_text(
        "# id base file_size fixSize bss bss_size moved_file_end slot_end crc32 name\n"
        + "".join(f"{m['id']} {m['base']:08X} {m['file_size']:X} {m['fix_size']:X} {m['bss_addr']:08X} "
                  f"{m['bss_size']:X} {m['tail_addr']:08X} {m['slot_end']:08X} {m['crc32']:08X} {m['name']}\n"
                  for m in layout), encoding="utf-8", newline="\n")

    # No state while recomp_dir is a mix of old and new files: an interrupted sync is regenerated by the next build.
    (final_dir / "state.json").unlink(missing_ok=True)
    synced = sync_tree(recomp_dir, final_dir)
    shutil.rmtree(recomp_dir)
    recomp_dir = final_dir
    print(f"   generated files: {synced['replaced']} replaced, {synced['added']} added, {synced['removed']} removed, "
          f"{synced['kept']} unchanged (date kept)")
    chunks = sorted(recomp_dir.rglob("chunks/*.c"))
    state = {
        "fingerprint": fingerprint,
        "dol_path": str(dol),
        "dol_fnv64": f"0x{fnv1a64_file(dol):016X}",
        "rel_base": rel_base,
        "rel_end": rel_end,
        "symbol_map": str(symbol_map) if symbol_map else None,
        "chunk_files": len(chunks),
        "c_bytes": sum(p.stat().st_size for p in chunks),
        "stats": stats,
        "timings_s": {k: round(v, 1) for k, v in timings.items()},
    }
    state_path.write_text(json.dumps(state, indent=2), encoding="utf-8")
    for name, s in stats.items():
        print(f"   {name}: {s['decoded']} instructions, {s['unknown']} unknown, "
              f"{s['embedded_data']} embedded data{', SMC reported' if s['smc_warning'] else ''}")
    print(f"   {len(chunks)} C files, {state['c_bytes'] / 1e6:.0f} MB, "
          f"{sum(timings.values()):.1f} s")
    return state


def sync_tree(src: Path, dst: Path) -> dict[str, int]:
    """Makes `dst` hold exactly the files of `src`: a file whose bytes differ, or that is new, is moved over (date of
    its generation); an identical file of `dst` is left untouched (its date too); a file of `dst` absent from `src` is
    deleted, then the folders left empty. Returns the counts. `src` is consumed (its changed files are moved)."""
    import filecmp
    counts = {"replaced": 0, "added": 0, "removed": 0, "kept": 0}
    dst.mkdir(parents=True, exist_ok=True)
    wanted = set()
    for f in sorted(p for p in src.rglob("*") if p.is_file()):
        rel = f.relative_to(src)
        wanted.add(rel)
        target = dst / rel
        if target.is_file() and filecmp.cmp(f, target, shallow=False):
            counts["kept"] += 1
            continue
        counts["replaced" if target.exists() else "added"] += 1
        target.parent.mkdir(parents=True, exist_ok=True)
        os.replace(f, target)
    for f in sorted((p for p in dst.rglob("*") if p.is_file()), reverse=True):
        if f.relative_to(dst) not in wanted:
            f.unlink()
            counts["removed"] += 1
    for d in sorted((p for p in dst.rglob("*") if p.is_dir()), key=lambda p: len(p.parts), reverse=True):
        if not any(d.iterdir()):
            d.rmdir()
    return counts


def publish_bin(build_dir: Path, tag_dir: Path) -> Path:
    """--build-dir-key: copies the bin/ folder of the shared build folder into the tag's folder (tag_dir/bin, made to
    hold exactly those files), with build-summary.json and a note naming the build folder, so that the tag's
    executable stays usable after the shared folder is rebuilt for another tag. Returns the executable's copy."""
    summary = json.loads((build_dir / "build-summary.json").read_text(encoding="utf-8"))
    exe = Path(summary["exe"])
    if exe.parent != build_dir / "bin":
        raise SystemExit(f"--build-dir-key: executable {exe} is not in {build_dir / 'bin'}")
    staging = tag_dir / "bin.new"
    if staging.exists():
        shutil.rmtree(staging)
    shutil.copytree(build_dir / "bin", staging)
    sync_tree(staging, tag_dir / "bin")
    shutil.rmtree(staging)
    copy = tag_dir / "bin" / exe.name
    summary["exe"] = str(copy)
    summary["build_dir"] = str(build_dir)
    (tag_dir / "build-summary.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")
    print(f"== Executable copied for the tag: {copy} (built in {build_dir})")
    return copy


def host_ram_size(state: dict) -> int:
    """Size of the host RAM: 24 MiB, enlarged (to the next MiB) to cover the virtual REL area."""
    size = MEM1_SIZE
    end = state.get("rel_end")
    if end and end > MEM1_BASE:
        size = max(size, ((end - MEM1_BASE) + 0xFFFFF) & ~0xFFFFF)
    return size


NEGATIVE_EXPORT = re.compile(r"GC_DECOMP_EXPORT\(\s*(\w+?)__wrong\s*,")


def oracle_options(game_cfg: dict, oracle: dict | None) -> dict:
    """game.toml settings seen by the decompiled-functions table for an oracle build (tools/build.py --oracle):
    rows enabled by --decomp-enable, and the PAL activation lock relaxed (tools/decomp_functions.py)."""
    if not oracle:
        return game_cfg
    return dict(game_cfg, _oracle_build=True, _decomp_enable=list(oracle.get("enable", [])))


def negative_records(folder: Path | None) -> dict[str, str]:
    """Deliberately wrong variants of the oracle's negative test: {function name: export record name} for every
    GC_DECOMP_EXPORT(<name>__wrong, ...) in the .cpp files of `folder`."""
    out: dict[str, str] = {}
    if folder:
        for f in sorted(folder.rglob("*.cpp")):
            for m in NEGATIVE_EXPORT.finditer(f.read_text(encoding="utf-8")):
                out[m.group(1)] = f"{m.group(1)}__wrong"
    return out


def guest_costs_for_build(version: str, names: list[str], all_costs: dict[str, dict[str, int]], oracle: bool,
                          allow_no_guest_cost: bool) -> dict[str, int]:
    """{name: guest cost in 1/256 cycle} of the registered functions `names` in `version`, from the guest cost table
    (decomp_functions.read_guest_costs). A production function without a cost would run in no guest time: on the
    bench's cycle clock, timed events would come earlier than with the recompiled game (a frame shift that is not a
    change of behaviour). Refused (SystemExit), unless `allow_no_guest_cost` (--allow-no-guest-cost, explicit). Oracle
    builds run the originals, which are charged their real cycles: no check. Table rows of functions not registered in
    a production build: warning (stale table)."""
    costs = {name: row[version] for name, row in all_costs.items() if version in row}
    if oracle:
        return costs
    no_cost = [n for n in names if n not in costs]
    if no_cost:
        message = (f"no guest cost for {version} ({', '.join(no_cost)}): these functions would cost no guest time, so "
                   f"the deterministic cycle clock would run differently from the recompiled game (measure it: "
                   f"tools/decomp_oracle.py run, then cost)")
        if not allow_no_guest_cost:
            raise SystemExit(f"== ERROR: {message}; --allow-no-guest-cost builds anyway")
        print(f"== WARNING (--allow-no-guest-cost): {message}")
    unused = sorted(n for n in costs if n not in set(names))
    if unused:
        print(f"== WARNING: guest cost table rows without an enabled function in {version}: {', '.join(unused)} "
              f"(ignored; regenerate the table with tools/decomp_oracle.py cost)")
    return costs


# The entry may be a template (gcsrc::method_entry<&Class::Method>::call): only the first argument is read as such.
PATH_MARKED_EXPORT = re.compile(r"GC_DECOMP_EXPORT\(\s*(\w+)\s*,([^;]*)\);")


def path_marked_functions(game_cfg: dict, oracle: dict | None) -> set[str]:
    """Names of the decompiled functions exported with gc::abi::flag_path_marked (their code marks the outcome of
    each of its original's conditional branches, gc_path.h), in the sources a build of this kind compiles."""
    folders = [game_cfg["_dir"] / "decomp" / "src"]
    if oracle:
        folders.append(game_cfg["_dir"] / "decomp" / "oracle_tests")
    out = set()
    for folder in folders:
        if folder.is_dir():
            for f in sorted(folder.rglob("*.cpp")):
                for m in PATH_MARKED_EXPORT.finditer(f.read_text(encoding="utf-8")):
                    if "flag_path_marked" in m.group(2):
                        out.add(m.group(1))
    return out


def path_costs_for_build(version: str, entries: list, words: dict[int, list[int]], recomp_dir: Path | None,
                         costs: dict[str, int], oracle: bool,
                         marked: set[str] | None = None) -> tuple[list[str], dict[int, str]]:
    """Cost by path (runtime/core/decomp/gc_path.h): the graph of each registered original whose cost depends on its
    path (tools/decomp_path_cost.py, from its instructions and the cost groups of the code DolRecomp generated in
    `recomp_dir`), as C++ lines of the registration table and {address: graph name}. A function whose original's cost
    is the same on every path keeps its table cost, which must then be that constant in a production build (a stale or
    wrong cell is refused: it would charge other cycles than the original's).
    Calls before the end (issue #68): an original with call sites has its graph registered too, for the call table
    that gives the cycles the gateway charges before a guest call (gc_abi.h "Calls into guest code"), when the walk
    can follow it: no conditional branch, or the decompiled code marks them (`marked`: names exported with
    flag_path_marked). A production build refuses a function whose original has call sites without such a graph (a
    mean cost has no prefix: its cycles before a call would be charged after the callee, issue #68); an oracle build
    only warns (its comparisons run the original)."""
    import decomp_path_cost  # noqa: E402
    if recomp_dir is None or not entries:
        return [], {}
    marked = marked or set()
    errors: dict[int, str] = {}
    graphs = decomp_path_cost.graphs_for(recomp_dir, words, errors)
    for a, f in entries:
        if a in errors:
            # No graph (e.g. a loop DolRecomp outlined): the function keeps its table cost; a path-marked one is then
            # charged its mean, which the gateway's install message counts.
            print(f"== WARNING: no path graph for {f.name} ({version}): {errors[a]}")
    dependent = [a for a, _ in entries if a in graphs and graphs[a].constant() is None]
    # Originals with call sites (decomp_functions.call_sites; the graph's calls are those of its reachable code).
    import decomp_functions  # noqa: E402
    with_calls = []
    no_prefix = []
    for a, f in entries:
        w = words.get(a)
        has_calls = bool(w) and bool(decomp_functions.call_sites([(a, b"".join(x.to_bytes(4, "big") for x in w))],
                                                                  a, 4 * len(w)))
        if not has_calls:
            continue
        g = graphs.get(a)
        if g is not None and (not g.nodes or f.name in marked):
            with_calls.append(a)
            for e in g.call_errors:
                print(f"== WARNING: {f.name} ({version}): call site without a known prefix, {e}")
        else:
            why = errors.get(a) if g is None else "its original has conditional branches its code does not mark " \
                                                  "(flag_path_marked, gc::path::taken / falls_through)"
            no_prefix.append(f"{f.name} at {a:08X}: {why}")
    if no_prefix:
        message = (f"decompiled functions of {version} whose original has call sites, without the graph that gives the "
                   f"cycles charged before each guest call (issue #68, gc_abi.h \"Calls into guest code\"):\n  "
                   + "\n  ".join(no_prefix))
        if not oracle:
            raise SystemExit(f"== ERROR: {message}")
        print(f"== WARNING (oracle build: the comparisons run the original): {message}")
    dependent += [a for a in with_calls if a not in dependent]
    if not oracle:
        wrong = []
        for a, f in entries:
            c = graphs[a].constant() if a in graphs else None
            if c is not None and f.name in costs and costs[f.name] != c * 256:
                wrong.append(f"{f.name} (table {costs[f.name] / 256:.4f}, original {c})")
        if wrong:
            raise SystemExit(f"== ERROR: guest cost table cells of {version} differ from the constant cost of the "
                             f"original's code (tools/decomp_path_cost.py): {', '.join(wrong)}")
    lines, names = decomp_path_cost.registry_lines(graphs, dependent)
    print(f"== Cost by path: {len(dependent)} of {len(entries)} functions of {version} have a registered graph "
          f"(path-dependent original, or call sites: {len(with_calls)}) "
          f"({', '.join(f.name for a, f in entries if a in names) or 'none'})")
    return lines, names


def oracle_file_starts(version: str, words: dict[int, list[int]], recomp_dir: Path | None) -> list[int]:
    """Oracle builds: the addresses where a function of the table goes on in another file of the generated code
    (tools/decomp_path_cost.py file_starts_for). The recompiled code opens a cost group there, which the instructions
    do not show; the oracle's call hook charges it like any other group head (runtime/core/decomp/gc_oracle_branch.h
    call_site_group_charge, issue #79). A function the tool cannot read is reported and gets none."""
    if recomp_dir is None or not words:
        return []
    import decomp_path_cost  # noqa: E402
    errors: dict[int, str] = {}
    starts = decomp_path_cost.file_starts_for(recomp_dir, words, errors)
    for a, e in sorted(errors.items()):
        print(f"== WARNING: {version}: {a:08X}: generated file starts not read ({e})")
    return starts


def decomp_registry(game: str, version: str, disc_root: Path, build_dir: Path, oracle: dict | None = None,
                    allow_no_guest_cost: bool = False, recomp_dir: Path | None = None) -> str:
    """Registration table of the decompiled functions for `version` (tools/decomp_functions.py), written into the
    build folder only if it changed (no recompilation otherwise); "" if the game has no [decomp] table. `oracle`:
    options of an oracle build (main: --oracle, --oracle-negative, --decomp-enable). A production build refuses an
    enabled function without a guest cost in decomp/guest_cost.tsv, unless `allow_no_guest_cost`
    (--allow-no-guest-cost)."""
    import decomp_functions  # noqa: E402
    game_cfg = oracle_options(tc.load_game(game), oracle)
    if not game_cfg.get("decomp"):
        return ""
    blocks: dict[int, tuple[list[int], list[int]]] = {}
    # Floating-point instructions of each original (scan of its code): flag of the registration, the gateway declines
    # while MSR[FP] = 0 so that the original takes the "FPU unavailable" exception itself (gc_abi.h).
    fpu: dict[int, list[int]] = {}
    # Oracle builds: call instructions and assertion blocks of each function (the oracle's non-leaf comparison).
    calls: dict[int, list[int]] = {}
    asserts: dict[int, list[int]] = {}
    # Basic blocks too are for the oracle only (its table); a production table holds addresses and flags only.
    words: dict[int, list[int]] = {}
    entries = decomp_functions.resolve(game_cfg, version, disc_root, decomp_functions._layout(game_cfg, disc_root),
                                       blocks if oracle else None, fpu, calls if oracle else None,
                                       asserts if oracle else None, words)
    path = build_dir / "decomp" / "decomp_registry.cpp"
    records = negative_records(oracle.get("negative")) if oracle else {}
    if oracle and oracle.get("negative"):
        missing = [f.name for _, f in entries if f.name not in records]
        if missing:
            raise SystemExit(f"--oracle-negative: no wrong variant (GC_DECOMP_EXPORT(<name>__wrong, ...)) for "
                             f"{', '.join(missing)} in {oracle['negative']}")
    sources_hash = decomp_functions.oracle_sources_hash(game_cfg, oracle.get("negative")) if oracle else ""
    globals_lines = decomp_globals_table(game, game_cfg, version, disc_root, path.parent, entries, oracle)
    # Guest cost of each function in this version (decomp/guest_cost.tsv, tools/decomp_oracle.py cost): the cycles the
    # gateway charges to the cycle clock per call, as the original would have been (gc_abi.h registration::guest_cost).
    costs = guest_costs_for_build(version, [f.name for _, f in entries], decomp_functions.read_guest_costs(game_cfg),
                                  bool(oracle), allow_no_guest_cost)
    paths, path_names = path_costs_for_build(version, entries, words, recomp_dir, costs, bool(oracle),
                                             path_marked_functions(game_cfg, oracle))
    paired = decomp_functions.paired_saves_of(words, {a: f.name for a, f in entries})
    file_starts = oracle_file_starts(version, words, recomp_dir) if oracle else None
    decomp_functions.write_if_changed(path, decomp_functions.registry_source(version, entries, oracle=bool(oracle),
                                                                             records=records, blocks=blocks,
                                                                             sources_hash=sources_hash, fpu=fpu,
                                                                             calls=calls, asserts=asserts,
                                                                             globals=globals_lines, costs=costs,
                                                                             paths=paths, path_names=path_names,
                                                                             no_return=sorted(
                                                                                 decomp_functions.no_return_addresses(
                                                                                     game_cfg, version))
                                                                             if oracle else None,
                                                                             file_starts=file_starts,
                                                                             paired=paired,
                                                                             stack_words={
                                                                                 a: decomp_functions.stack_words_read(w)
                                                                                 for a, w in words.items()},
                                                                             stack_reads=decomp_functions
                                                                             .stack_reads_of_program(game_cfg, version,
                                                                                                     disc_root)
                                                                             if oracle else None))
    print(f"== Decompiled functions: {len(entries)} registered for {version} ({path.name}), "
          f"{sum(1 for a, _ in entries if fpu.get(a))} with floating-point instructions")
    for line in unregistered_abi_calls(game, game_cfg, {f.name for _, f in entries}, oracle):
        print(f"== WARNING: {line}")
    return path.as_posix()


DECOMP_EXPORT_FN = re.compile(r"GC_DECOMP_EXPORT\(\s*(\w+)\s*,\s*([\w:]+)\s*,")
ABI_CALL = re.compile(r"\babi::call<\s*&\s*([\w:]+)\s*>")


def unregistered_abi_calls(game: str, game_cfg: dict, enabled: set[str], oracle: dict | None) -> list[str]:
    """gc::abi::call<&Fn> in the sources this build compiles where Fn is a decompiled function whose row is not enabled
    in this build: the call is a plain C++ call that charges no guest cost (Fn's cost is set only when it is registered)
    and, in an oracle build, a comparison would see a call to address 0. The executable warns at the first such call
    too (gc_abi.h, detail::note_unregistered_call). Functions are matched by their last name component."""
    excluded = set(decomp_excluded_sources(game, oracle))
    folders = [game_cfg["_dir"] / "decomp" / "src"]
    if oracle:
        folders += [game_cfg["_dir"] / "decomp" / "oracle_tests"]
        if oracle.get("negative"):
            folders.append(Path(oracle["negative"]))
    texts = {}
    for folder in folders:
        if folder.is_dir():
            for p in sorted(folder.rglob("*")):
                if p.suffix in (".cpp", ".h"):
                    texts[p] = p.read_text(encoding="utf-8")
    exports: dict[str, str] = {}
    for text in texts.values():
        for m in DECOMP_EXPORT_FN.finditer(text):
            exports.setdefault(m.group(2).split("::")[-1], m.group(1))
    out = []
    for p, text in texts.items():
        if p.resolve() in excluded:
            continue
        for m in ABI_CALL.finditer(text):
            name = exports.get(m.group(1).split("::")[-1])
            if name and name not in enabled and not name.endswith("__wrong"):
                out.append(f"{p.name}: gc::abi::call<&{m.group(1)}> calls {name}, not enabled in this build (no guest "
                           f"cost charged for these calls; enable its row)")
    return sorted(set(out))


def decomp_globals_table(game: str, game_cfg: dict, version: str, disc_root: Path, out_dir: Path, entries: list,
                         oracle: dict | None) -> list[str] | None:
    """Globals table of the game ([decomp] globals, tools/decomp_globals.py): checks it for `version` (the build is
    refused otherwise), writes the identifier header decomp_globals.h into `out_dir` (next to the registration
    table, an include folder of the decompiled sources: runtime/core/cmake/GcrtDecomp.cmake) and returns the lines of
    the version's address array for the registration table. Without a table: an empty header, None."""
    import decomp_globals  # noqa: E402
    rows = decomp_globals.read_table(game_cfg)
    header = out_dir / "decomp_globals.h"
    import decomp_functions  # noqa: E402
    if decomp_globals.table_path(game_cfg) is None:
        decomp_functions.write_if_changed(header, decomp_globals.header_source([]))
        return None
    # The sources this build compiles (decomp_excluded_sources), headers included: an identifier they name must
    # have an address in this version.
    sources = decomp_built_sources(game, game_cfg, oracle)
    if oracle:
        for folder in (game_cfg["_dir"] / "decomp" / "oracle_tests", oracle.get("negative")):
            if folder and Path(folder).is_dir():
                sources += [p for p in sorted(Path(folder).rglob("*")) if p.suffix in (".cpp", ".h")]
    res = decomp_globals.check_build(game_cfg, version, disc_root, [f for _, f in entries], sources)
    decomp_functions.write_if_changed(header, decomp_globals.header_source(rows))
    print(f"== Game globals: {len(res.addresses)} placed for {version}, {len(res.absent)} absent "
          f"({decomp_globals.table_path(game_cfg).name}, checked in the original code)")
    return decomp_globals.table_source(version, rows, res)


DECOMP_EXPORT = re.compile(r"GC_DECOMP_EXPORT\(\s*(\w+)\s*,")


def decomp_version_number(game: str, version: str) -> str:
    """version_number of `version` in games/<game>/matching.toml ("" if the game has none, or not for that version)."""
    path = tc.load_game(game)["_dir"] / "matching.toml"
    if not path.is_file():
        return ""
    versions = tomllib.loads(path.read_text(encoding="utf-8")).get("versions", {})
    return str(versions.get(version, {}).get("version_number", ""))


def decomp_built_sources(game: str, game_cfg: dict, oracle: dict | None = None) -> list[Path]:
    """Decompiled sources that this build compiles, headers included."""
    excluded = set(decomp_excluded_sources(game, oracle))
    return [p for p in sorted((game_cfg["_dir"] / "decomp" / "src").rglob("*"))
            if p.suffix in (".cpp", ".h") and p.resolve() not in excluded]


def decomp_excluded_sources(game: str, oracle: dict | None = None) -> list[Path]:
    """Decompiled sources that this build leaves out: every .cpp of games/<game>/decomp/src whose exported functions
    (GC_DECOMP_EXPORT) are all rows of the functions table that are not enabled in this build (status disabled, and
    not --decomp-enable of an oracle build). "disabled = listed, not built": such a file is neither compiled nor
    linked. A file without an export (helpers) or exporting at least one enabled row is built."""
    import decomp_functions  # noqa: E402
    game_cfg = oracle_options(tc.load_game(game), oracle)
    if not game_cfg.get("decomp"):
        return []
    rows = {f.name: f for f in decomp_functions.read_table(game_cfg)}
    out = []
    import decomp_common  # noqa: E402
    for src in decomp_common.compiled_sources(game_cfg["_dir"] / "decomp" / "src"):
        names = DECOMP_EXPORT.findall(src.read_text(encoding="utf-8"))
        if names and all(n in rows and not rows[n].enabled for n in names):
            out.append(src.resolve())
    return out


def configure_and_build(game: str, version: str, config: str, disc_root: Path, recomp_dir: Path,
                        state: dict, jobs: int | None, tag: str | None = None,
                        pgo: tuple[str, Path | None] = ("OFF", None), compiler: Path | None = None,
                        oracle: dict | None = None, allow_no_guest_cost: bool = False) -> Path:
    """compiler: explicit clang-cl (production of a PGO profile with another toolchain, tools/pgo.py --clang);
    default: the development one. lld-link, llvm-lib and llvm-rc are taken next to it."""
    cmake = tc.find_cmake()
    ninja = tc.find_ninja()
    clang_cl = compiler or tc.find_clang_cl()
    missing = [n for n, p in (("cmake", cmake), ("ninja", ninja), ("clang-cl", clang_cl)) if not p]
    if missing:
        raise SystemExit(f"Missing tools: {', '.join(missing)} (see tools/doctor.py).")
    build_dir = tc.build_dir(game, version, config, tag)
    build_dir.mkdir(parents=True, exist_ok=True)
    env = tc.msvc_env()
    llvm_bin = clang_cl.parent
    defs = {
        "CMAKE_BUILD_TYPE": config,
        "CMAKE_MAKE_PROGRAM": ninja.as_posix(),
        "CMAKE_C_COMPILER": clang_cl.as_posix(),
        "CMAKE_CXX_COMPILER": clang_cl.as_posix(),
        "GCRT_GAME": game,
        "GCRT_GAME_VERSION": version,
        "GCRT_RECOMP_DIR": recomp_dir.as_posix(),
        "GCRT_DISC_ROOT": disc_root.as_posix(),
        "GCRT_DOL_FNV64": state["dol_fnv64"],
        "GCRT_RAM_SIZE": f"0x{host_ram_size(state):08X}",
        "DOLRECOMP_DIR": (tc.EXTERNAL / "DolRecomp").as_posix(),
        "GCRT_AURORA_DIR": aurora_dir().as_posix(),
        # Always set: otherwise a build folder already configured with a profile goes back to its old setting.
        "GCRT_PGO": pgo[0],
        "GCRT_PGO_PROFILE": pgo[1].as_posix() if pgo[0] == "USE" and pgo[1] else "",
        "GCRT_PGO_RUNTIME": pgo[1].as_posix() if pgo[0] == "GENERATE" and pgo[1] else "",
        # Assembler seen as clang-cl (MSVC-like) on every configuration, not only the first one. When a project enables
        # ASM (Aurora's zstd: project(libzstd C ASM)), CMake 3.31 detects clang-cl's MSVC-like command line on the first
        # configuration only (CMakeDetermineASMCompiler.cmake), and does not store it in CMakeFiles/<version>/
        # CMakeASMCompiler.cmake. On the next configuration (a second tools/build.py, or Ninja re-running CMake), the
        # Ninja generator then takes the assembler for a GNU-like compiler on Windows and writes every path with "/"
        # instead of "\": all the command lines change and everything is recompiled once (issue 8). Cache entries
        # fill the gap; on the first configuration CMake sets the same values itself.
        "CMAKE_ASM_COMPILER_FRONTEND_VARIANT": "MSVC",
        "CMAKE_ASM_SIMULATE_ID": "MSVC",
    }
    for tool, var in (("lld-link", "CMAKE_LINKER"), ("llvm-lib", "CMAKE_AR"), ("llvm-rc", "CMAKE_RC_COMPILER")):
        exe = llvm_bin / f"{tool}{tc.EXE}"
        if exe.exists():
            defs[var] = exe.as_posix()
    defs["GCRT_DECOMP_REGISTRY"] = decomp_registry(game, version, disc_root, build_dir, oracle,
                                                   allow_no_guest_cost, recomp_dir)
    # Decompilation oracle (--oracle): always set, so that a build folder goes back to a normal build without it.
    defs["GCRT_DECOMP_ORACLE"] = "ON" if oracle else "OFF"
    defs["GCRT_DECOMP_NEGATIVE_DIR"] = oracle["negative"].as_posix() if oracle and oracle.get("negative") else ""
    # Oracle test functions (games/<game>/decomp/oracle_tests: rows of the table left disabled, enabled by
    # --decomp-enable): compiled into oracle builds only, never into a production build.
    tests = tc.load_game(game)["_dir"] / "decomp" / "oracle_tests"
    defs["GCRT_DECOMP_TEST_DIR"] = tests.as_posix() if oracle and tests.is_dir() else ""
    # The VERSION macro of the decompiled sources: the number the original compiler gets (tools/mwcc_match.py). Always
    # set, empty when the game has no matching.toml.
    defs["GCRT_DECOMP_VERSION_NUMBER"] = decomp_version_number(game, version)
    # Always set (empty list included): sources of rows not enabled in this build are not compiled.
    excluded = decomp_excluded_sources(game, oracle)
    defs["GCRT_DECOMP_EXCLUDE"] = ";".join(x.as_posix() for x in excluded)
    if excluded:
        print(f"== Decompiled sources left out (rows not enabled): {', '.join(x.name for x in excluded)}")
    cmd = [cmake, "-S", tc.ROOT, "-B", build_dir, "-G", "Ninja"] + [f"-D{k}={v}" for k, v in defs.items()]
    ensure_aurora_patches()
    print("== CMake configuration")
    t0 = time.perf_counter()
    run_logged(cmd, build_dir / "configure.log", env=env)
    t1 = time.perf_counter()
    print(f"== Compilation ({config})")
    build_cmd = [cmake, "--build", build_dir]
    if jobs:
        build_cmd += ["--parallel", str(jobs)]
    log = build_dir / "build.log"
    print("+", " ".join(str(c) for c in build_cmd), flush=True)
    with log.open("w", encoding="utf-8", errors="replace") as f:
        proc = subprocess.Popen([str(c) for c in build_cmd], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                env=env, text=True, encoding="utf-8", errors="replace")
        for line in proc.stdout:
            f.write(line)
            # Ninja prints "[n/N] ...": only show the progress every 20 targets, and the errors.
            m = re.match(r"\[(\d+)/(\d+)\]", line)
            if (m and (int(m.group(1)) % 20 == 0 or m.group(1) == m.group(2))) or "error" in line.lower():
                print(line.rstrip()[:200], flush=True)
        proc.wait()
    t2 = time.perf_counter()
    errors = sum(1 for line in log.read_text(encoding="utf-8", errors="replace").splitlines()
                 if re.search(r"\berror\b", line, re.IGNORECASE) and "warning" not in line.lower())
    if proc.returncode != 0:
        raise SystemExit(f"Compilation failed ({errors} error lines), log: {log}")
    exes = sorted(build_dir.rglob(f"{game}{tc.EXE}"))
    if not exes:
        raise SystemExit(f"Compilation finished but executable {game}{tc.EXE} not found in {build_dir}.")
    exe = exes[0]
    summary = {"exe": str(exe), "exe_bytes": exe.stat().st_size,
               "configure_s": round(t1 - t0, 1), "build_s": round(t2 - t1, 1)}
    (build_dir / "build-summary.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")
    print(f"== Executable: {exe} ({exe.stat().st_size / 1e6:.1f} MB), "
          f"configuration {t1 - t0:.1f} s, compilation {t2 - t1:.1f} s")
    return exe


# --- Profile-guided optimization (PGO) -------------------------------------------------------------------------------
# Profiles produced and checked by tools/pgo.py (profile-info.json, staleness), stored locally in build/pgo/<game>-<ID>/
# (never in Git: they only serve our builds). Here:
#   --pgo auto (default): local profile build/pgo/<game>-<ID>/ if it exists, in Release configuration, and if it
#                         exactly matches the current code and compiler (profile-info.json); otherwise a build without
#                         PGO, with the reason;
#   --pgo off           : never;
#   --pgo use           : profile from --pgo-dir (default: the local profile), even if stale (warning): measurements
#                         during development;
#   --pgo train         : tools/pgo.py train (local profile), then a build with this profile.
# After a build with a profile, the functions whose profile clang considers stale are counted (build-summary.json).


# One build at a time per generated/<game>/<ID>/ (lesson L-008): every tag of a version shares its recompiled C, so a
# second build (another tag, an oracle and a production build) regenerates or reads it while the first compiles from
# it (lot 4: a chunk deleted under the other build, a PAL executable built from the other tag's hooks). The lock is the
# system's lock on GENERATED_LOCK, held until the process ends and released by the system when it dies, so a crashed
# build leaves no lock behind and a reused process id cannot keep one (no stale-lock rule of our own). A second build
# is refused, not queued: waiting would hide that two builds were started, and a hung holder would block it forever.
GENERATED_LOCK = "build.lock"
LOCK_OFFSET = 1 << 20  # the locked byte, past the holder's note so that a refused build can still read the note
_held_locks: dict[str, object] = {}  # folders this process holds: tools/pgo.py train runs inside tools/build.py


def lock_generated(folder: Path) -> None:
    """Takes generated/<game>/<ID>/ (`folder`) for this process until it ends, or stops with a message naming the build
    that holds it. Nothing an oracle run measures depends on it: the lock file is no input of the recompilation."""
    folder.mkdir(parents=True, exist_ok=True)
    key = os.path.normcase(str(folder.resolve()))
    if key in _held_locks:
        return
    handle = (folder / GENERATED_LOCK).open("a+b")  # never truncates the holder's note before the lock is ours
    try:
        handle.seek(LOCK_OFFSET)
        if os.name == "nt":
            import msvcrt
            msvcrt.locking(handle.fileno(), msvcrt.LK_NBLCK, 1)
        else:
            import fcntl
            fcntl.flock(handle.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        handle.seek(0)
        note = handle.read(4096).decode("utf-8", errors="replace").strip() or "(no note yet)"
        handle.close()
        raise SystemExit(f"tools/build.py refused: another build holds {folder} ({note}). Two builds on one "
                         f"generated folder overwrite each other's recompiled code (any tag of this version shares "
                         f"it): wait for that build to end, then build again. The system frees the lock when its "
                         f"process ends, crashed or killed included.")
    handle.seek(0)
    handle.truncate()
    handle.write(json.dumps({"pid": os.getpid(), "started": time.strftime("%Y-%m-%d %H:%M:%S"),
                             "command": " ".join(sys.argv)}).encode("utf-8"))
    handle.flush()
    _held_locks[key] = handle


def prepare(game: str, game_cfg: dict, version: str, force_recomp: bool = False, no_symbols: bool = False,
            jobs: int | None = None) -> tuple[Path, Path, dict]:
    """Extraction (if needed) and up-to-date generated code: (disc root, generated code folder, state)."""
    out = tc.GENERATED / game / version
    manifest = ensure_extracted(game, version, out)
    disc_root = Path(manifest["disc_root"])
    recomp_dir = out / "recomp"
    args = argparse.Namespace(force_recomp=force_recomp, no_symbols=no_symbols, jobs=jobs)
    extra = os.environ.get("GCRT_EXTRA_HOOKS")
    if extra:
        game_cfg = dict(game_cfg, _extra_hooks=read_hook_list(Path(extra)))
    return disc_root, recomp_dir, recompile(game_cfg, version, disc_root, recomp_dir, args)


def pgo_profile_for_build(game: str, version: str, config: str, state: dict, mode: str, directory: str | None,
                          build_dir: Path) -> Path | None:
    """Profile to pass to CMake (copy named after its fingerprint in the build folder, so that Ninja recompiles when
    the profile changes), or None (build without PGO)."""
    import pgo as pgo_tools  # tools/pgo.py
    if mode == "off":
        return None
    if mode == "auto":
        profile, note = pgo_tools.select(game, version, config, state, None, require_fresh=True)
    else:
        d = Path(directory).resolve() if directory else pgo_tools.local_dir(game, version)
        profile, note = pgo_tools.select(game, version, config, state, d, require_fresh=False)
        if profile is None:
            raise SystemExit(f"--pgo {mode}: {note}")
    print(f"== PGO: {note}")
    if profile is None:
        return None
    build_dir.mkdir(parents=True, exist_ok=True)
    copy = build_dir / f"pgo-{sha1_file(profile)[:12]}.profdata"
    if not copy.exists():
        for old in build_dir.glob("pgo-*.profdata"):
            old.unlink()
        shutil.copyfile(profile, copy)
    return copy


def main() -> int:
    parser = argparse.ArgumentParser(description="Builds the native executable of a recompiled game.")
    parser.add_argument("game", help="folder in games/ (e.g. chibi-robo)")
    parser.add_argument("--version", help="disc ID (default: default_version from game.toml)")
    parser.add_argument("--config", default="Release", choices=["Release", "Debug", "RelWithDebInfo"])
    parser.add_argument("--jobs", type=int, help="parallel jobs (DolRecomp and compilation)")
    parser.add_argument("--force-recomp", action="store_true", help="regenerates the C even if the fingerprint is identical")
    parser.add_argument("--recomp-only", action="store_true", help="stops after generating the C")
    parser.add_argument("--no-symbols", action="store_true", help="ignores the symbol map even if it exists")
    parser.add_argument("--tag", help="suffix of the build folder (build/<game>-<ID>-<config>-<tag>) for parallel copies")
    parser.add_argument("--pgo", choices=["auto", "off", "use", "train"], default="auto",
                        help="profile-guided optimization: auto (default: local profile build/pgo/<game>-<ID>/ "
                             "if it is up to date, otherwise without PGO), off, use (profile from --pgo-dir or local "
                             "profile, even if stale), train (tools/pgo.py train then a build with this profile)")
    parser.add_argument("--pgo-dir", help="profile folder for --pgo use (profile.profdata + profile-info.json; default: "
                                          "build/pgo/<game>-<ID>/)")
    parser.add_argument("--pgo-scenarios", help="training scenarios for --pgo train (default: [pgo] from game.toml)")
    parser.add_argument("--extra-hooks", metavar="FILE",
                        help="measurements only: also compile these entry points (hexadecimal addresses, one per line) "
                             "with an HLE hook, without any replacement (cost of hooks on many functions)")
    parser.add_argument("--build-dir-key", metavar="KEY",
                        help="compile in the shared folder build/<game>-<ID>-<config>-<KEY>, reused between tags (Ninja "
                             "only rebuilds what changed: inputs or command lines), then copy its bin/ into the tag's "
                             "folder; needs --tag (e.g. oracle builds of successive tags: --build-dir-key oracle)")
    parser.add_argument("--oracle", action="store_true",
                        help="decompilation oracle executable (runtime/core/decomp/gc_oracle.cpp): every call of a "
                             "decompiled function also runs its recompiled original and compares them; the game keeps "
                             "the original's results. Never a production build: requires --tag")
    parser.add_argument("--oracle-negative", metavar="DIR",
                        help="negative test of the oracle (implies --oracle): every enabled function is replaced by its "
                             "deliberately wrong variant GC_DECOMP_EXPORT(<name>__wrong, ...) from the .cpp files of DIR")
    parser.add_argument("--allow-no-guest-cost", action="store_true",
                        help="build a production executable even if an enabled decompiled function has no guest cost "
                             "in decomp/guest_cost.tsv (it then costs no guest time on the bench's cycle clock; "
                             "refused otherwise)")
    parser.add_argument("--decomp-enable", metavar="NAME,...",
                        help="oracle builds only: also build these disabled rows of the decompiled-functions table "
                             "(test functions; the hook list changes, so DolRecomp runs again)")
    args = parser.parse_args()
    if args.build_dir_key:
        if not args.tag or args.build_dir_key == args.tag:
            raise SystemExit("--build-dir-key needs a --tag different from the key (the tag's folder receives bin/)")
        if args.pgo == "train":
            raise SystemExit("--build-dir-key: not with --pgo train (tools/pgo.py builds in the tag's folder)")
    oracle = None
    if args.oracle_negative:
        args.oracle = True
    if args.decomp_enable and not args.oracle:
        raise SystemExit("--decomp-enable is for oracle builds only (--oracle)")
    if args.oracle:
        if not args.tag:
            raise SystemExit("--oracle needs --tag (an oracle executable is never built into the normal build folder)")
        if args.pgo not in ("auto", "off"):
            raise SystemExit("--oracle: no PGO")
        args.pgo = "off"
        oracle = {"enable": [n for n in (args.decomp_enable or "").split(",") if n],
                  "negative": Path(args.oracle_negative).resolve() if args.oracle_negative else None}
        if oracle["negative"] and not oracle["negative"].is_dir():
            raise SystemExit(f"--oracle-negative: {oracle['negative']} is not a folder")
    if args.extra_hooks:
        os.environ["GCRT_EXTRA_HOOKS"] = str(Path(args.extra_hooks).resolve())

    game_cfg = oracle_options(tc.load_game(args.game), oracle)
    version = args.version or game_cfg["game"]["default_version"]
    if version not in {v["game_id"] for v in game_cfg.get("versions", [])}:
        raise SystemExit(f"Unknown version {version} in games/{args.game}/game.toml.")
    lock_generated(tc.GENERATED / args.game / version)  # until this build ends (lesson L-008)
    disc_root, recomp_dir, state = prepare(args.game, game_cfg, version, args.force_recomp, args.no_symbols, args.jobs)
    if args.recomp_only:
        return 0
    mode = args.pgo
    if mode == "train":
        import pgo as pgo_tools  # tools/pgo.py
        if args.config != pgo_tools.CONFIG:
            raise SystemExit(f"--pgo train: {pgo_tools.CONFIG} configuration only")
        pgo_tools.train(args.game, version, args.tag,
                        [n for n in (args.pgo_scenarios or "").split(",") if n], jobs=args.jobs)
        mode = "use"
    # --build-dir-key: compiled in the shared folder of that key, then bin/ copied into the tag's folder.
    build_tag = args.build_dir_key or args.tag
    build_dir = tc.build_dir(args.game, version, args.config, build_tag)
    profile = pgo_profile_for_build(args.game, version, args.config, state, mode, args.pgo_dir, build_dir)
    exe = configure_and_build(args.game, version, args.config, disc_root, recomp_dir, state, args.jobs, build_tag,
                              pgo=("USE", profile) if profile else ("OFF", None), oracle=oracle,
                              allow_no_guest_cost=args.allow_no_guest_cost)
    if profile:
        import pgo as pgo_tools
        stale = pgo_tools.count_out_of_date(build_dir / "build.log")
        summary_path = build_dir / "build-summary.json"
        summary = json.loads(summary_path.read_text(encoding="utf-8"))
        summary["pgo"] = {"profile": str(profile), **stale}
        summary_path.write_text(json.dumps(summary, indent=2, ensure_ascii=False), encoding="utf-8")
        if stale["stale_functions"]:
            print(f"WARNING: stale PGO profile for {stale['stale_functions']} function(s) in {stale['files']} "
                  f"file(s) (clang compiles them without a profile); regenerate: py -3 tools/pgo.py {args.game} train "
                  f"--version {version}")
        else:
            print("== PGO: no function with a stale profile")
    if args.build_dir_key:
        publish_bin(build_dir, tc.build_dir(args.game, version, args.config, args.tag))
    del exe
    return 0


if __name__ == "__main__":
    sys.exit(main())
