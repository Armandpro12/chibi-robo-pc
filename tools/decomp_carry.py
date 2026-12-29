"""Carries oracle results over a change that leaves the oracle executable identical (generic; no game here).

The results of an oracle run are tied to a hash of the source TEXT (tools/decomp_functions.py oracle_sources_hash), so a
changed comment makes every result old. tools/decomp_oracle.py report --carry-from COMMIT accepts results produced from
the sources of COMMIT as if they came from the current ones, once this module has shown that nothing they measured has
changed. It never compares less than a full run would: the report then applies the whole promotion rule to the stored
results. Any doubt refuses, with every reason listed, and the answer is a full oracle run.

What is checked, for every label and every version of the report:
  sources   the files the hash covers that changed since COMMIT are C or C++ files (CARRIED_SUFFIXES), none added, removed
            or renamed. Put back in memory to their content at COMMIT, they give exactly the hash the results carry: so
            these files are the only difference, and a tool, a table, a patch or the recompiler did not change
  text      apart from comments and spacing, those files read the same. The program below does not show everything: a string
            the original compiler alone sees (GC_TEXT) can change and leave the executable as it was
  results   run-<ID>.json names the executable that ran: it is still there, with the SHA-1 written at the time, and it
            embeds the hash of the results
  program   a twin of that executable, made from the CURRENT sources by `twin` below, equals it byte for byte, except the
            time stamps and the checksum the linker writes (header, debug directory, identity of the PDB). The libraries
            beside it are equal, but for the same stamps
  build     `prepare` dated the changed files after their last change, and the twin's build ran after that: every object
            that reads them was made again. An object kept from before cannot pass for an identical one
  cases     the report checks them as always: the synthetic cases must be the current ones, by both hashes
Not checked, as for any oracle result: the tools that read the results (outside the hash) and the machine.

Why a twin. An oracle executable embeds the hash of its sources and the name of its commit. The linker sorts strings by
content, so another hash moves other strings, and the addresses in the code with them: two executables of the same code
differ in thousands of places (measured: 20,000 bytes for one comment). The twin is the build folder's executable linked
again with the two texts of the results in place of the current ones, both in files the build generates
(decomp/decomp_registry.cpp and gcrt_build_info.c); they are put back afterwards. Its own record, carry-twin.json, says
which sources it was made from: its embedded hash does not. So a twin is only a proof, never run: the oracle refuses an
executable with that record beside it, and one that is not the same program is deleted.
The compiler also names anonymous namespaces after the full path of the source: only a build in the folder of the
results, with the same --build-dir-key, can be identical.

Commands (from the checkout with the changed sources, committed):
  py -3 tools/decomp_carry.py prepare --from COMMIT       dates the changed files. Then, for each executable of the
                                                          labels: build it again (tools/build.py --oracle --tag T
                                                          --build-dir-key K, same table), and right after
  py -3 tools/decomp_carry.py twin --from COMMIT --build-dir build/...-K --like OLD.exe --out build/...-T/twin
  py -3 tools/decomp_oracle.py report --label L1,L2 --carry-from COMMIT --carry-exe "L1=build/...{version}...-T/twin/X.exe"
        --carry-exe "L2=..." [--promote]
The report writes what was compared to tests/<game>/oracle/carry-<hash>-<labels>.json (local), and a promotion names the origin in
the labels of its proof digests ("carried:<old hash>").
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import decomp_functions as df  # noqa: E402
import toolchain as tc  # noqa: E402

CARRIED_SUFFIXES = {".c", ".cpp", ".h"}
STAMP = Path("build") / "decomp-carry.json"
COMMIT_NAME = re.compile(rb"(?<![0-9a-f])[0-9a-f]{12}(?:-dirty)?(?=\0)")
RECORD = "carry-twin.json"
FOLDER_MARK = re.compile(rb"\?A0x[0-9A-F]{8}(?=@)")
SHOWN = 8  # differences printed


class Refused(Exception):
    def __init__(self, reasons: list[str]):
        super().__init__("; ".join(reasons))
        self.reasons = reasons


# Program: two executables, apart from what a linker and a build stamp in them


def without_stamps(data: bytes) -> bytearray:
    """`data` (a PE image) with zeroes for the time stamps, the checksum and the PDB identity. Raises ValueError on
    anything it does not recognise: nothing is hidden by guess."""
    out = bytearray(data)
    try:
        if data[:2] != b"MZ":
            raise ValueError("not an executable")
        pe = struct.unpack_from("<I", data, 0x3C)[0]
        if data[pe:pe + 4] != b"PE\0\0":
            raise ValueError("no PE header")
        coff, opt = pe + 4, pe + 24
        sections, opt_size = struct.unpack_from("<H", data, coff + 2)[0], struct.unpack_from("<H", data, coff + 16)[0]
        if struct.unpack_from("<H", data, opt)[0] != 0x20B:
            raise ValueError("not a 64-bit image")
        debug_rva, debug_size = struct.unpack_from("<II", data, opt + 112 + 6 * 8)
        out[coff + 4:coff + 8] = bytes(4)
        out[opt + 64:opt + 68] = bytes(4)
        if not debug_size:
            return out
        table = None
        for i in range(sections):
            size, va, raw_size, raw = struct.unpack_from("<IIII", data, opt + opt_size + 40 * i + 8)
            if va <= debug_rva and debug_rva + debug_size <= va + min(size, raw_size):
                table = raw + debug_rva - va
        if table is None or debug_size % 28:
            raise ValueError("debug directory outside the sections")
        for entry in range(table, table + debug_size, 28):
            out[entry + 4:entry + 8] = bytes(4)
            kind, size, _, at = struct.unpack_from("<IIII", data, entry + 12)
            if kind == 2 and data[at:at + 4] == b"RSDS" and size >= 24:
                out[at + 4:at + 24] = bytes(20)
    except struct.error as e:
        raise ValueError(f"truncated image ({e})")
    return out


def ranges_that_differ(a: bytes, b: bytes) -> list[tuple[int, int]]:
    """[start, end) of the runs of different bytes, two runs less than 16 bytes apart being one."""
    out: list[tuple[int, int]] = []
    step = 1 << 16
    for base in range(0, len(a), step):
        x, y = a[base:base + step], b[base:base + step]
        if x == y:
            continue
        for i, (p, q) in enumerate(zip(x, y)):
            if p != q:
                at = base + i
                if out and at - out[-1][1] < 16:
                    out[-1] = (out[-1][0], at + 1)
                else:
                    out.append((at, at + 1))
    return out


def is_commit(name: bytes) -> bool:
    done = subprocess.run([str(tc.find_git() or "git"), "-C", str(tc.ROOT), "cat-file", "-t", name.decode("ascii")],
                          capture_output=True, text=True)
    return done.returncode == 0 and done.stdout.strip() == "commit"


def embedded_commit(image: bytes) -> str:
    """The name of the commit `image` was built from (runtime/core/cmake/GcrtBuildInfo.cmake), "-dirty" included."""
    names = {m.group() for m in COMMIT_NAME.finditer(image)}
    names = {n for n in names if is_commit(n[:12])}
    if len(names) != 1:
        raise Refused([f"{len(names)} names of commits in the executable of the results, one expected"])
    return names.pop().decode("ascii")


def program_differences(old: bytes, twin: bytes, old_hash: str) -> list[str]:
    """Why `twin` is not the program `old`; empty when it is."""
    if len(old) != len(twin):
        return [f"sizes differ ({len(old)} and {len(twin)} bytes)"]
    try:
        a, b = bytes(without_stamps(old)), bytes(without_stamps(twin))
    except ValueError as e:
        return [str(e)]
    for image, what in ((a, "executable of the results"), (b, "twin")):
        if image.count(old_hash.encode("ascii")) != 1:
            return [f"the {what} does not embed the hash {old_hash} exactly once"]
    if a == b:
        return []
    out = [] if set(FOLDER_MARK.findall(a)) == set(FOLDER_MARK.findall(b)) else [
        "built in another folder or with another --build-dir-key (names of anonymous namespaces, which the compiler takes "
        "from the full path of the source): build in the folder of the results"]
    left = ranges_that_differ(a, b)
    return out + [f"{end - start} bytes differ at {start:X}" for start, end in left[:SHOWN]] + (
        [f"and {len(left) - SHOWN} more places"] if len(left) > SHOWN else [])


def same_library(old: bytes, new: bytes) -> bool:
    """Equal but for what the linker writes about itself: a library built with the program is linked again in each folder."""
    try:
        return old == new or without_stamps(old) == without_stamps(new)
    except ValueError:
        return False


def library_differences(old: Path, new: Path) -> list[str]:
    a, b = ({p.name.lower(): p for p in x.parent.glob("*.dll")} for x in (old, new))
    out = [f"{name} is beside one executable only" for name in sorted(a.keys() ^ b.keys())]
    return out + [f"{name} differs" for name in sorted(a.keys() & b.keys())
                  if not same_library(a[name].read_bytes(), b[name].read_bytes())]


# Sources: what changed since the commit of the results


LEXEME = re.compile(rb"""(?P<comment>//[^\n]*|/\*.*?\*/)|(?P<text>"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*')|(?P<space>\s+)""", re.S)
DIRECTIVE = re.compile(rb"^[ \t]*#[^\n]*", re.M)
SPLICE = re.compile(rb"\\\n")
# Forms that two compilers, or a compiler and this file, may read differently: a byte order mark, control characters and a
# carriage return alone, a backslash and spaces at the end of a line, trigraphs and digraphs, raw strings, a header
# name with a comment mark, the line number, which a comment on several lines changes, and assembly, where the end of a
# line ends an instruction.
UNSURE = re.compile(rb"""\A\xef\xbb\xbf|[\x00-\x08\x0b-\x1f\x7f]|\\[ \t]+\n|\?\?[=/'()!<>-]|%:|R"|include[^\n]*<[^>\n]*/[/*]"""
                    rb"""|__LINE__|\basm\b""")


def code_only(content: bytes) -> bytes:
    """`content` with each comment and each run of spacing as one space; literals are kept, and the preprocessor
    directives, which end with their line, are listed again after the code. Lines continued by a backslash are joined
    first, as a compiler does: that is what decides where a comment starts and ends. A file with a form this does not
    read for certain is returned as it is, marked, so that it equals only itself: UNSURE, a quote without its pair or
    right after a word (digit separator), a comment mark between quotes of a character, a backslash out of a literal."""
    content = content.replace(b"\r\n", b"\n")
    as_it_is = b"\0as it is\n" + content
    joined = SPLICE.sub(b"", content)
    if UNSURE.search(content) or UNSURE.search(joined) or SPLICE.search(joined):
        return as_it_is
    if re.search(rb"""['"\\]|/\*""", LEXEME.sub(b" ", joined)):
        return as_it_is
    for m in LEXEME.finditer(joined):
        if m.group()[:1] == b"'" and (re.search(rb"/[/*]", m.group()) or re.match(rb"\w", joined[m.start() - 1:m.start()])):
            return as_it_is
    bare = LEXEME.sub(lambda m: b" " if m.lastgroup == "comment" else m.group(), joined)
    directives = [b" ".join(x.split()) for x in DIRECTIVE.findall(bare)]
    out = LEXEME.sub(lambda m: m.group() if m.lastgroup == "text" else b" ", joined)
    # A comment beside spacing gives several spaces, but a literal may hold some: only those outside are joined.
    code = LEXEME.sub(lambda m: m.group() if m.lastgroup == "text" else b" ", out).strip()
    return b"\n".join([code, *directives])


def git_bytes(*args: str) -> bytes:
    done = subprocess.run([str(tc.find_git() or "git"), "-C", str(tc.ROOT), *args], capture_output=True)
    if done.returncode:
        raise Refused([f"git {args[0]}: {done.stderr.decode(errors='replace').strip()}"])
    return done.stdout


def changed_files(commit: str) -> list[tuple[str, str]]:
    """(state, path) of the files that differ between `commit` and the working tree, untracked files included."""
    cells = git_bytes("diff", "--no-renames", "--name-status", "-z", commit, "--").decode("utf-8").split("\0")[:-1]
    out = [(cells[i][:1], cells[i + 1]) for i in range(0, len(cells), 2)]
    extra = git_bytes("ls-files", "--others", "--exclude-standard", "-z").decode("utf-8").split("\0")[:-1]
    return out + [("A", path) for path in extra]


def sources_hash(game_cfg: dict, old: dict[Path, bytes]) -> str:
    """oracle_sources_hash with the content `old` in place of those files. Checked against the real one by carry()."""
    h = hashlib.sha1()
    for name, path in df.oracle_hash_inputs(game_cfg):
        content = old.get(path.resolve())
        h.update(name.encode() + b"\0" + (path.read_bytes() if content is None else content).replace(b"\r\n", b"\n") + b"\0")
    df.hash_shared_inputs(h, game_cfg, df.dolrecomp_state())
    _, columns = df.config(game_cfg)
    for f in df.read_table(game_cfg):
        h.update("\t".join([f.name, f.module, *(f"{f.addresses.get(v) or 0:08X}" for v in sorted(columns)),
                             f"{f.size:X}"]).encode() + b"\n")
    return h.hexdigest()


def check_sources(game_cfg: dict, commit: str, current: str) -> tuple[str, list[str]]:
    """(hash of the sources at `commit`, hashed files changed since). Raises Refused."""
    inputs = {path.resolve(): name for name, path in df.oracle_hash_inputs(game_cfg)}
    folders = {p.parent for p in inputs}
    old, names, reasons = {}, [], []
    for state, rel in changed_files(commit):
        path = (tc.ROOT / rel).resolve()
        if path not in inputs and path.parent not in folders:
            continue  # outside the hash; if it is compiled, the executables tell
        if state == "M" and path in inputs:
            if path == df.config(game_cfg)[0].resolve():
                continue  # the functions table: its rows are in the hash, its status columns are not
            if path.suffix.lower() not in CARRIED_SUFFIXES:
                reasons.append(f"{rel} changed: only C and C++ sources can be carried")
            old[path] = git_bytes("show", f"{commit}:{rel}")
            if code_only(old[path]) != code_only(path.read_bytes()):
                reasons.append(f"{rel}: more than comments and spacing changed")
            names.append(rel)
        elif path in inputs:
            reasons.append(f"{rel} was added or removed since {commit}")
        elif state == "D":
            reasons.append(f"{rel} was removed since {commit}")
    if reasons:
        raise Refused(reasons)
    if sources_hash(game_cfg, {}) != current:
        raise Refused(["sources_hash no longer follows tools/decomp_functions.py oracle_sources_hash: fix this module"])
    return sources_hash(game_cfg, old), names


# Build: no old object behind a new executable


def prepare(commit: str) -> dict:
    """Dates the changed files now and writes them to STAMP: whatever is built from them later is built again."""
    now = time.time_ns()
    files = {}
    for state, rel in changed_files(commit):
        path = tc.ROOT / rel
        if state != "D" and path.is_file():
            os.utime(path, ns=(now, now))
            files[rel] = [hashlib.sha1(path.read_bytes()).hexdigest(), path.stat().st_mtime_ns]
    stamp = {"from": git_bytes("rev-parse", commit).decode().strip(), "time": now, "files": files}
    (tc.ROOT / STAMP).parent.mkdir(parents=True, exist_ok=True)
    (tc.ROOT / STAMP).write_text(json.dumps(stamp, indent=1) + "\n", encoding="utf-8")
    return stamp


def check_stamp(commit: str, hashed: list[str]) -> int:
    """Time of the stamp, once every changed file is still as `prepare` dated it. Raises Refused."""
    try:
        stamp = json.loads((tc.ROOT / STAMP).read_text(encoding="utf-8"))
        files, when, origin = stamp["files"], int(stamp["time"]), stamp["from"]
    except (OSError, ValueError, KeyError, TypeError):
        raise Refused([f"no usable {STAMP.as_posix()}: run decomp_carry.py prepare --from {commit}, then build again"])
    if origin != git_bytes("rev-parse", commit).decode().strip():
        raise Refused([f"{STAMP.as_posix()} was made from another commit: prepare and build again"])
    reasons = []
    for rel in hashed:
        path = tc.ROOT / rel
        if files.get(rel) != [hashlib.sha1(path.read_bytes()).hexdigest(), path.stat().st_mtime_ns]:
            reasons.append(f"{rel} changed after decomp_carry.py prepare: prepare and build again")
    if reasons:
        raise Refused(reasons)
    return when


# Twin: the current sources, with the two texts of the results


def replaced_once(path: Path, old: str, new: str) -> bytes:
    """Replaces the only `old` of the file; returns the content it had."""
    before = path.read_bytes()
    if before.count(old.encode("ascii")) != 1:
        raise Refused([f"{path.name} does not hold {old} exactly once: build with tools/build.py --oracle first, from "
                       f"the current sources"])
    path.write_bytes(before.replace(old.encode("ascii"), new.encode("ascii")))
    return before


def twin(game_cfg: dict, commit: str, build_dir: Path, like: Path, out: Path) -> dict:
    """Links the executable of `build_dir` again with the hash and the commit name of `like`; if it is the same program,
    moves it to `out` with its record. An executable with the hash of other sources never stays anywhere else: a run of
    it would be read as results of those sources. The build folder gets its own texts back, dated now, and no
    executable: the next build links it again."""
    current = df.oracle_sources_hash(game_cfg)
    old_hash, hashed = check_sources(game_cfg, commit, current)
    check_stamp(commit, hashed)
    if out.exists() and not (out / RECORD).is_file():
        raise Refused([f"{out} exists and is not a twin"])
    if out.exists():
        shutil.rmtree(out)
    build_dir = build_dir.resolve()
    registry, info = build_dir / "decomp" / "decomp_registry.cpp", build_dir / "gcrt_build_info.c"
    exe = build_dir / "bin" / like.name
    missing = [p.name for p in (registry, info, exe, like) if not p.is_file()]
    if like.resolve() == exe:
        raise Refused([f"--like is the executable of {build_dir.name} itself: give the one that ran"])
    if missing:
        raise Refused([f"{', '.join(missing)} missing: build with tools/build.py --oracle --build-dir-key first"])
    name = embedded_commit(like.read_bytes())
    env, ninja = tc.msvc_env(), str(tc.find_ninja())

    def run(command, what: str) -> str:
        done = subprocess.run(command, cwd=build_dir, env=env, capture_output=True, text=True, encoding="utf-8",
                              errors="replace")
        if done.returncode:
            raise Refused([f"{what} failed: {(done.stdout + done.stderr).strip()[-600:]}"])
        return done.stdout

    record = {"from": commit, "old_sources": old_hash, "new_sources": current, "time": time.time_ns(),
              "commit_name": name, "build_dir": build_dir.name}
    texts: dict[Path, bytes] = {}
    try:
        texts[registry] = replaced_once(registry, current, old_hash)
        # Everything the changed files touch is made here, and the lists of objects of the link are kept.
        run([ninja, "-d", "keeprsp", like.stem], "ninja")
        texts[info] = info.read_bytes()
        content, n = re.subn(rb'(gcrt_build_commit\[\] = ")[^"]*(";)', rb"\g<1>" + name.encode("ascii") + rb"\g<2>",
                             texts[info])
        if n != 1:
            raise Refused([f"{info.name}: no name of a commit to replace"])
        info.write_bytes(content)
        # The rule that writes this file runs at every build and would put the current name back: only the commands after
        # it are run, as ninja lists them (compile it, the library that holds it, the link).
        commands = [c for c in run([ninja, "-t", "commands", like.stem], "ninja -t commands").splitlines()
                    if f"{info.name}.obj" in c or f"/out:bin\\{like.name}" in c]
        if len(commands) != 3:
            raise Refused([f"{len(commands)} commands hold {info.name} or link {like.name}, 3 expected"])
        for command in commands:
            run(command, "the command of the build")
        image = exe.read_bytes()
        found = program_differences(like.read_bytes(), image, old_hash) + library_differences(like, exe)
        if df.oracle_sources_hash(game_cfg) != current:
            found.append("the sources changed while the twin was made")
        if found:
            raise Refused(found)
        record["sha1"] = hashlib.sha1(image).hexdigest()
        out.mkdir(parents=True)
        (out / RECORD).write_text(json.dumps(record, indent=1) + "\n", encoding="utf-8")  # first: it marks the folder
        shutil.copytree(build_dir / "bin", out, ignore=shutil.ignore_patterns("*.pdb"), dirs_exist_ok=True)
    finally:
        for path, content in texts.items():
            path.write_bytes(content)
        if texts:
            exe.unlink(missing_ok=True)
    return record


def record_problems(path: Path, image: bytes, old_hash: str, current: str, when: int) -> list[str]:
    """Why the twin `path` (content `image`) does not stand for the current sources."""
    try:
        record = json.loads((path.parent / RECORD).read_text(encoding="utf-8"))
        made = (record["old_sources"], record["new_sources"], record["sha1"], int(record["time"]))
    except (OSError, ValueError, KeyError, TypeError):
        return [f"no usable {RECORD} beside the twin: make it with decomp_carry.py twin"]
    out = []
    if made[:2] != (old_hash, current):
        out.append("the twin was made for other sources")
    if made[2] != hashlib.sha1(image).hexdigest():
        out.append("the twin is not the file its record describes")
    if made[3] <= when:
        out.append("the twin is older than decomp_carry.py prepare")
    return out


# The whole check, called by tools/decomp_oracle.py report --carry-from


def parse_exes(items: list[str], labels: list[str]) -> dict[str, str]:
    out: dict[str, str] = {}
    for item in items:
        label, eq, pattern = item.partition("=")
        if not eq or not pattern or label in out:
            raise Refused([f"--carry-exe {item}: LABEL=PATH expected, once per label"])
        out[label] = pattern
    if set(out) != set(labels):
        raise Refused([f"--carry-exe: one executable per label is needed (missing: "
                       f"{', '.join(sorted(set(labels) - set(out))) or '-'}; unknown: "
                       f"{', '.join(sorted(set(out) - set(labels))) or '-'})"])
    return out


def carry(game_cfg: dict, commit: str, exes: list[str], labels: list[str], versions: list[str], folder_of,
          current: str) -> dict:
    """The evidence that the results of `labels`, produced from the sources of `commit`, hold for the current ones.
    `folder_of(label, version)`: folder of the results. Raises Refused with every reason found."""
    patterns = parse_exes(exes, labels)
    old_hash, hashed = check_sources(game_cfg, commit, current)
    if old_hash == current:
        raise Refused([f"the sources of {commit} have the current hash: nothing to carry, report without --carry-from"])
    when = check_stamp(commit, hashed)
    reasons, compared = [], []
    for version in versions:
        for label in labels:
            where = f"{label}/{version}"
            try:
                info = json.loads((folder_of(label, version) / f"run-{version}.json").read_text(encoding="utf-8"))
                old, digest = Path(info["exe"]), info["exe_sha1"]
            except (OSError, ValueError, KeyError, TypeError) as e:
                reasons.append(f"{where}: no usable run-{version}.json ({type(e).__name__})")
                continue
            if info.get("sources") != old_hash:
                reasons.append(f"{where}: results of sources {info.get('sources')}, those of {commit} are {old_hash}")
                continue
            new = Path(patterns[label].replace("{version}", version))
            new = new if new.is_absolute() else tc.ROOT / new
            missing = [p for p in (old, new) if not p.is_file()]
            if missing:
                reasons += [f"{where}: {p.parent.parent.name}/{p.name} is not there" for p in missing]
                continue
            before, after = old.read_bytes(), new.read_bytes()
            if hashlib.sha1(before).hexdigest() != digest:
                reasons.append(f"{where}: the old executable is no longer the one that ran")
                continue
            found = record_problems(new, after, old_hash, current, when) + program_differences(before, after, old_hash) \
                + library_differences(old, new)
            reasons += [f"{where}: {x}" for x in found]
            compared.append({"label": label, "version": version, "old_sha1": digest,
                             "twin_sha1": hashlib.sha1(after).hexdigest(), "bytes": len(after)})
    if reasons:
        raise Refused(reasons)
    return {"from": commit, "old_sources": old_hash, "new_sources": current, "changed": hashed, "compared": compared}


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="command", required=True)
    a = sub.add_parser("prepare", help="date the changed files, before building the executables again")
    a.add_argument("--from", dest="commit", required=True, help="commit the oracle results were produced from")
    w = sub.add_parser("twin", help="link the executable just built with the hash and the commit name of the results")
    w.add_argument("--from", dest="commit", required=True, help="commit the oracle results were produced from")
    w.add_argument("--build-dir", type=Path, required=True, help="folder tools/build.py just built in (--build-dir-key)")
    w.add_argument("--like", type=Path, required=True, help="executable of the results")
    w.add_argument("--out", type=Path, required=True, help="folder that receives the twin")
    w.add_argument("--game", default=None)
    args = p.parse_args()
    try:
        if args.command == "prepare":
            stamp = prepare(args.commit)
            print(f"{len(stamp['files'])} changed files dated, written to {STAMP.as_posix()}; now, for each oracle "
                  f"executable of the labels: build it again, then its twin")
            return 0
        import decomp_oracle
        game_cfg = tc.load_game(decomp_oracle.game_name(args.game))
        twin(game_cfg, args.commit, args.build_dir, args.like, args.out)
        found = []
    except Refused as e:
        found = e.reasons
    for line in found:
        print(f"different: {line}")
    print("identical program" if not found else "not the same program")
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
