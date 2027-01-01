"""Decompilation oracle (stage 2, D1.3): runs scenarios on an oracle executable, collects the per-function report of
every version, proposes a status, promotes on request, and replays the captured cases offline.

The oracle executable (tools/build.py --oracle --tag T) runs, on every call of a decompiled function, the recompiled
original and then the decompiled version from the same state, compares them (runtime/core/decomp/gc_oracle.cpp:
result registers, registers the EABI preserves, bytes written; FPSCR not compared) and keeps the original's results,
so the game behaves as the recompiled one. It also records which basic blocks of the original ran (a hook at every
block start, oracle builds only) and runs the hand-written synthetic cases of games/<game>/decomp/oracle_cases/ (no game
data) from a scratch area; a generated case there (tools/decomp_grid.py output: a '# generated' line, or a case whose
digest is in the manifest build/oracle-generated-digests.tsv of the main checkout, record_generated_cases) stops run,
cases, hash, labels and report. With GCRT_DECOMP_ORACLE_OUT it writes oracle-<ID>-<pid>-<time>.jsonl: a header (with the
hash of the sources the executable was built from), distinct starting states ("case": entry registers, the bytes the
decompiled version read, the original's registers, writes and blocks), differences ("mismatch"), one "summary"
per function, and an "end" line at a normal exit. These files hold game memory: they stay local
(tests/<game>/oracle/<label>/<ID>/ of the main checkout), never in Git.

Commands (run from any checkout; scenarios through tools/ab.py of the main checkout, which holds the references):
  py -3 tools/decomp_oracle.py run --exe "build/.../chibi-robo-{version}-Release-oracle/bin/chibi-robo.exe"
        --label L [--versions GGTE01,GGTP01] [--scenarios title-boot,new-game,...] [--no-synthetic]
  py -3 tools/decomp_oracle.py report --label L[,L2...] [--min-cases 10] [--saturation 1000] [--max-not-compared 0]
        [--promote [--dry-run]] [--set-aside LABEL=REASON ...]
  py -3 tools/decomp_oracle.py report --label L --carry-from COMMIT --carry-exe L=EXE [...]
        (comments changed, executables identical: tools/decomp_carry.py)
  py -3 tools/decomp_oracle.py replay --label L [--versions ...] [--negative DIR] [--extra-source FILE]
  py -3 tools/decomp_oracle.py replay --cases FILE.jsonl [...]      (replay of any case file)
  py -3 tools/decomp_oracle.py mutate --label L [--versions ...] [--functions a,b] [--operators ...]
        [--prediction NOTE] [--drop-synthetic LABEL,...] [--list]   (mutants, tools/decomp_mutants.py)
  py -3 tools/decomp_oracle.py cases --grid [--versions ...] [--functions a,b] [--out build/oracle-grid] [--list]
        [--manifest FILE]                                           (value grids, tools/decomp_grid.py)
  py -3 tools/decomp_oracle.py run --exe ... --label G --grid build/oracle-grid --scenarios new-game
  py -3 tools/decomp_oracle.py report --label L[,L2...] --grid-label G[,G2...] [--record-covered]
  py -3 tools/decomp_oracle.py cost --label L[,L2...] [--versions ...] [--dry-run]   (whole guest cost table)
  py -3 tools/decomp_oracle.py cost --label L[,Lp] --merge NAME,... [--after ROW] [--dry-run]
        (only these rows and their path-dependent lines, everything else kept byte for byte)
  py -3 tools/decomp_oracle.py hash                                 (hashes the results are tied to)
  py -3 tools/decomp_oracle.py labels [--grid DIR]                  (labels that fit the current hashes, newest first)

`run --grid DIR` gives the executable the generated cases of DIR/<ID> instead of the hand-written ones: such a label has
its own hash of the cases, so it never promotes; `report --grid-label G` reads it apart (differences by function and
kind), and its cases count for the required kinds. An open difference refuses that function and only that one, and the
exit code is 3; a sorted difference refuses nothing; a grid is not required. The report warns about a required kind no
stored case shows (tools/decomp_grid.py); a warning, never a refused promotion.

`run` refuses a label folder that already holds results (one label = one run of one build), and writes run-<ID>.json
next to the results: executable and its SHA-1, hash of the sources and of the synthetic cases, scenarios, bench
verdict, and the GCRT_* environment variables it passed (inherited ones and --env). Without --scenarios it replays
the list `oracle_scenarios` of the [decomp] section of games/<game>/game.toml; `--scenarios none --play NAME` runs the
progression scenarios alone. It refuses, before any launch, an inherited or --env variable that can change what the oracle compares or the starting states (RESTRICTED_ENV_*: names
starting with GCRT_DECOMP_ or GCRT_HLE_, GCRT_FORCE_ARG, GCRT_HOST_CALL_FILTER, GCRT_GUEST_HISTORY; the tool sets
GCRT_DECOMP_ORACLE_OUT and GCRT_DECOMP_ORACLE_SYNTHETIC itself) unless --allow-env is given; such results never
promote.

Promotion rule (report). A row of the game's functions table is proposed `verified` only if, in EVERY version:
  * the results are whole and current: every oracle file has a header, an end line and a summary per function, no
    unreadable line, the header's source hash is the current one (tools/decomp_functions.py oracle_sources_hash: the
    decompiled sources, runtime/core/decomp, the tools and runtime files of the block analysis and the hooks, the
    DolRecomp checkout, the address columns of the table), run-<ID>.json exists, its bench verdict is 0 and its
    synthetic-case hash is the current one, and the synthetic cases the executable loaded (header synthetic_content)
    are the current ones; every setting in the header is the default (DEFAULT_SETTINGS: dead stack, stored cases,
    cross-check); none comes from a negative-test executable or a test mode of the oracle, no self-check of the undo
    and redo failed, and run-<ID>.json lists no restricted environment variable (`run --allow-env`). Accidental
    copies of a run are refused: two labels naming one folder (by resolved, case-folded path or file identity: "L,l",
    "L,L/", a junction) are refused, and, across every label and version read, a result file is a problem when its
    content, or its records apart from the header line, are another file's, or when its run is another file's
    (executable SHA-1 + header run identifier, or + process and start time of its name oracle-<ID>-<pid>-<time>.jsonl);
    so are a header without a run identifier, a file name that disagrees with it, a header or records of another
    version than the folder's, and a summary address other than the table's (DOL rows). Forged evidence (a run
    identifier, executable hash or record written by hand) is out of scope: results are not signed. Any problem
    refuses every promotion;
  * the oracle compared the function at least once, never saw a difference (real calls and synthetic cases), found
    it to be a leaf in every run that called it, could compare every synthetic case, and left at most
    --max-not-compared real calls uncompared (default 0: a call whose original did not return, for instance, is not
    compared, and is not evidence). Four kinds of calls and cases are counted apart, not as uncompared: entries the
    gateway declined because MSR[FP] = 0 for a function whose original uses the FPU ("fpu_declined": the original
    ran, "FPU unavailable" exception included, runtime/core/decomp/gc_abi.h registration_uses_fpu); real calls whose
    original took "FPU unavailable" in its own code after a callee left MSR[FP] = 0 ("fpu_reclaimed_in_original",
    anomaly A24: the executable also counts them in not_compared, the report takes them out; a summary with more of
    them than not_compared is a problem); real calls during which the thread was parked on its guest fiber in a
    callee of the original, other threads running and storing before it returned ("parked_in_original", guest
    fibers, mission F-D1: same handling as fpu_reclaimed_in_original); neither kind ever counts as a compared call or
    case; and synthetic
    cases of a row the executable does not build (header synthetic_skipped_functions: a disabled row, or one its own
    table disabled, see below; skipping the cases of a function the file has a summary for, or of a name that is not
    in the table, is a problem). Also reported, never part of the verdict: the
    compared calls whose decompiled fmadds under NI = 1 Dolphin would flush to zero and DolRecomp does not
    (gc_float.h, "fmadds_dolphin_divergent");
  * block coverage: every basic block of the original reachable from its entry (tools/decomp_functions.py
    code_blocks) ran during at least one compared call or synthetic case; a block the analysis calls unreachable must
    never run (it would prove the analysis wrong). A block reached only by the fall-through after an always-taken call
    to a function of [decomp.no_return] (the same list that ends a case at that call, convention A4) is unreachable:
    not required, and refused if it runs; the report counts these blocks per function (read from the disc of the
    manifest; a block that also has a branch or a table entry leading to it stays required);
  * at least --min-cases distinct real starting states (default 10; a distinct state = argument registers + bytes the
    decompiled version read), or fewer when they are saturated: at least --saturation comparisons (default 1000) in
    ONE label, all on those few states (the same scenarios under several labels add comparisons, never states)
    [hypothesis: heuristic thresholds, notes/decomp.md D1.3].
Labels of executables built from different tables (lesson L-006: a second oracle executable with some callers
disabled, so that their callees get cases) go in one report: each label is read against the functions ITS executable
registers (one summary each, gc_oracle.cpp), not against the table checked out, and a function's verdict adds up only
the labels whose executable has it (listed on its row); the sources hash, which covers every row's name and addresses
but not its status, must still be the current one. A label without a folder for a version is left out of that version
(a label per version); a version that no label covers is a problem. --promote is refused while the working table
disables a row that the committed one (git HEAD) enables: the table of a build in progress, whose restoration would
lose the promotion; promote with the committed table, whatever table each executable was built from.
"verified" therefore means: no difference on every compared call and synthetic case, with every reachable block of
the original exercised. This is basic-block coverage (not edge or path coverage), and it does not prove equivalence
on states that were never compared.
Fully compared, not verified (report, counted apart and never added to `verified`): an enabled row that is not
`verified` nor proposed, and meets in EVERY version the rule above except its number of states, the blocks being
allowed to come from the generated cases of --grid-label. It is called by the game, but in too few states, or some of
its blocks only ran on generated states. One difference anywhere, one block missing, one version short, or a problem
with the results (those of the grid included) and it is not counted. --record-covered writes the list with the digests
of the code it is about to a local file (tools/decomp_proof.py), replacing the previous list. When it refuses to write
one, it withdraws the previous list (renamed, no longer counted), so that a list never outlives a later report that
could not confirm it; --dry-run leaves the list alone, and so does a command that stops before reading the results.
tools/decomp_progress.py counts only the lines whose digests are still current.
Other labels (--promote, --record-covered). The labels given are a choice, so a difference could sit in one that was
left out. Before a function is promoted or counted, every other label of the bench whose results were built from the
same sources is searched (header line first: results of other sources are not read further). What would refuse the
function if that label were given (other_label_refusals) refuses it here, in that function only, and the exit code is
3. A label that cannot be read in full is named, and what it still shows counts. --set-aside LABEL=REASON leaves a label
out on purpose (a control executable built wrong, for instance): the reason is required, printed with what the label
would have refused, and stored in the labels cell of the digests written.
--promote refuses thresholds weaker than the defaults (--min-cases below 10, --saturation between 1 and 999,
--max-not-compared above 0): the table is only ever promoted under the stated rule; the thresholds used are printed
on the first line of the report and on the --promote line.
A function never reached stays `unverified`, whatever its other versions show. --promote writes `verified` (and
"yes" in the oracle column of each version that has one, [decomp.oracle_columns] of game.toml: the PAL activation
lock of the levels position and sized) only for rows that pass in all versions; it never touches a disabled row.
--dry-run shows what --promote would write without writing it. A real --promote also adds the digest of each promoted
function's source unit to the local file [decomp] proof_digests of --bench-root (tools/decomp_proof.py), which
tools/decomp_progress.py --proof reads to tell a proof that no longer applies.
"""
from __future__ import annotations

import argparse
import contextlib
import json
import os
import re
import subprocess
import sys
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import decomp_common as dc  # noqa: E402
import decomp_functions as df  # noqa: E402
import toolchain as tc  # noqa: E402

DEFAULT_MIN_CASES = 10
DEFAULT_SATURATION = 1000
DEFAULT_MAX_NOT_COMPARED = 0
# Settings of the oracle executable (environment variables read by runtime/core/decomp, written in the header of each
# result file): only results produced with these defaults promote. dead_stack: GCRT_DECOMP_ORACLE_DEAD_STACK (bytes
# under r1 not compared; 0xFFFFFFFF would hide every write below r1); case_limit: GCRT_DECOMP_ORACLE_CASES (cases
# stored per function, the ones replay rechecks); crosscheck: GCRT_DECOMP_CROSSCHECK (the gateway also reruns the
# original). GCRT_DECOMP_ORACLE_TEST_DETACHING_JOURNAL (test mode) is refused on its own, and the synthetic cases
# (GCRT_DECOMP_ORACLE_SYNTHETIC) are checked by content (header field synthetic_content).
DEFAULT_SETTINGS = {"dead_stack": "00010000", "case_limit": 64, "crosscheck": False}
# Environment variables `run` refuses (inherited or --env) without --allow-env: they change what the oracle compares
# or stores (GCRT_DECOMP_*), how the native SDK replacements and the stack behave (GCRT_HLE_*, e.g.
# GCRT_HLE_STACK_FILL), or the calls and arguments of the run (GCRT_FORCE_ARG, GCRT_HOST_CALL_FILTER,
# GCRT_GUEST_HISTORY), so the starting states would not be the ones of a normal run.
RESTRICTED_ENV_PREFIXES = ("GCRT_DECOMP_", "GCRT_HLE_")
RESTRICTED_ENV_NAMES = frozenset({"GCRT_FORCE_ARG", "GCRT_HOST_CALL_FILTER", "GCRT_GUEST_HISTORY"})
# Name of a result file, as runtime/core/decomp/gc_oracle.cpp writes it; its header run is "<pid>-<time>-<clock>".
ORACLE_FILE = re.compile(r"oracle-(?P<version>[^-]+)-(?P<pid>-?\d+)-(?P<time>-?\d+)\.jsonl")


def restricted_env(name: str) -> bool:
    upper = name.upper()  # Windows names are case-insensitive
    return upper.startswith(RESTRICTED_ENV_PREFIXES) or upper in RESTRICTED_ENV_NAMES


def main_checkout() -> Path:
    """Main checkout of the repository (holds tests/ and the bench references), also from a worktree."""
    out = subprocess.run(["git", "-C", str(tc.ROOT), "rev-parse", "--path-format=absolute", "--git-common-dir"],
                         capture_output=True, text=True)
    if out.returncode == 0 and out.stdout.strip():
        return Path(out.stdout.strip()).parent
    return tc.ROOT


def game_name(arg: str | None) -> str:
    if arg:
        return arg
    games = sorted(p.name for p in (tc.ROOT / "games").iterdir() if (p / "game.toml").exists())
    if len(games) != 1:
        raise SystemExit(f"--game required (games: {', '.join(games)})")
    return games[0]


def versions_of(game_cfg: dict, arg: str | None) -> list[str]:
    all_versions = [v["game_id"] for v in game_cfg.get("versions", [])]
    if not arg or arg == "all":
        return all_versions
    out = [v for v in arg.split(",") if v]
    bad = [v for v in out if v not in all_versions]
    if bad:
        raise SystemExit(f"unknown versions {bad} (game.toml: {all_versions})")
    return out


def oracle_dir(bench: Path, game: str, label: str, version: str) -> Path:
    return bench / "tests" / game / "oracle" / label / version


# --- run -------------------------------------------------------------------------------------------------------------

def synthetic_dir(game_cfg: dict) -> Path:
    return game_cfg["_dir"] / "decomp" / "oracle_cases"


def synthetic_hash(game_cfg: dict, folder: Path | None = None) -> str:
    """SHA-1 of the synthetic cases (every .txt of games/<game>/decomp/oracle_cases, or of `folder`, line ends
    normalized)."""
    import hashlib
    h = hashlib.sha1()
    for path in synthetic_files(game_cfg, folder):
        h.update(path.name.encode() + b"\0" + path.read_bytes().replace(b"\r\n", b"\n") + b"\0")
    return h.hexdigest()


def synthetic_files(game_cfg: dict, folder: Path | None = None) -> list[Path]:
    """The .txt files of the synthetic cases, sorted by name as a case-sensitive string (the order of the oracle
    executable's std::sort, the same on Windows and POSIX). In the hand-written folder (decomp/oracle_cases), a
    generated case stops the tool: a file with the generated mark (generated_case_line), or a case whose digest
    (case_digests) is in the manifest of generated cases (generated_manifest; absent manifest: only the mark is
    checked)."""
    hand_written = synthetic_dir(game_cfg)
    folder = folder or hand_written
    files = sorted(folder.glob("*.txt"), key=lambda p: p.name) if folder.is_dir() else []
    if folder.resolve() == hand_written.resolve():
        refused = [f"{p.name} line {n} ('{GENERATED_MARK}' line)" for p in files if (n := generated_case_line(p))]
        manifest = generated_manifest()
        recorded = read_generated_digests(manifest)
        for p in files:
            for digest, function, label, line in case_digests(p.read_text(encoding="utf-8", errors="replace")):
                if digest in recorded:
                    refused.append(f"{p.name} line {line} (case {function} {label}: same content as the generated "
                                   f"case {recorded[digest]} of {manifest}, even without its '{GENERATED_MARK}' line)")
        if refused:
            raise SystemExit(f"{hand_written}: generated cases among the hand-written synthetic cases: "
                             f"{'; '.join(refused)}. A generated case must never count as a hand-written one (block "
                             f"coverage); move it out (generated cases run with --grid)")
    return files


# First line of every case file tools/decomp_grid.py writes. The oracle executable reads any '#' line as a comment, so
# this tool is the one that refuses such a file among the hand-written cases: every launch (`run`), grid (`cases`,
# whose templates they are), hash (`hash`, `labels`) and verdict (`report`, through the current synthetic hashes)
# lists them through synthetic_files.
GENERATED_MARK = "# generated"


def generated_case_line(path: Path) -> int:
    """1-based number of the first line of `path` that is the generated mark (alone or followed by a space or ':',
    any case, anywhere in the file, so that a generated block pasted into a hand-written file is caught too); 0 if
    none."""
    for n, line in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
        text = line.strip().lower()
        if text == GENERATED_MARK or text.startswith((GENERATED_MARK + " ", GENERATED_MARK + ":")):
            return n
    return 0


# Second lock: a generated case copied without its mark. Its digest ignores what the oracle executable ignores
# (runtime/core/decomp/gc_oracle.cpp load_synthetic_file: text from '#' to the end of the line, blank lines, the
# amount and kind of whitespace between tokens, CR of CRLF) and what does not change the starting state: the case
# label, letter case, and the spelling of a hexadecimal number (0x prefix, leading zeros; the executable reads values
# with strtoull base 16). Line order is kept: the `call` lines are a sequence. Shortcut: a case rewritten with its
# lines reordered has another digest; the mark and this digest guard against a copy, not against a disguise.
GENERATED_DIGESTS = "oracle-generated-digests.tsv"
_HEX_TOKEN = re.compile(r"(s[+-]|)(?:0x)?([0-9a-f]+)")


def _canonical_token(token: str) -> str:
    m = _HEX_TOKEN.fullmatch(token)
    return f"{m.group(1)}{int(m.group(2), 16):x}" if m else token


def case_digests(text: str) -> list[tuple[str, str, str, int]]:
    """[(digest, function, label, line of its `case`)] of every `case ... end` block of a case file's text: SHA-1 of
    its lines normalized as above (comments, blank lines and the label dropped, tokens lower-case and joined by one
    space, hexadecimal numbers canonical), lines joined by LF. The files themselves are never rewritten."""
    import hashlib
    out: list[tuple[str, str, str, int]] = []
    lines: list[str] | None = None
    function = label = ""
    first = 0
    for n, raw in enumerate(text.splitlines(), 1):
        tokens = raw.split("#", 1)[0].lower().split()
        if not tokens:
            continue
        if tokens[0] == "case":
            function = raw.split("#", 1)[0].split()[1] if len(tokens) > 1 else ""
            label = raw.split("#", 1)[0].split()[2] if len(tokens) > 2 else ""
            lines, first = ["case " + " ".join(tokens[1:2])], n
            continue
        if lines is None:
            continue
        lines.append(" ".join(_canonical_token(t) for t in tokens))
        if tokens[0] == "end":
            out.append((hashlib.sha1("\n".join(lines).encode()).hexdigest(), function, label, first))
            lines = None
    return out


def generated_manifest() -> Path:
    """The one manifest of generated cases, shared by every worktree: build/ of the main checkout (ignored by Git)."""
    return main_checkout() / "build" / GENERATED_DIGESTS


def read_generated_digests(manifest: Path) -> dict[str, str]:
    """{digest: "<function> <label> (<file>)"} of the manifest; {} when it does not exist."""
    out: dict[str, str] = {}
    if manifest.is_file():
        for line in manifest.read_text(encoding="utf-8").splitlines():
            cells = line.split("\t")
            if line and not line.startswith("#") and len(cells) >= 4:
                out.setdefault(cells[0], f"{cells[1]} {cells[2]} ({cells[3]})")
    return out


@contextlib.contextmanager
def _manifest_lock(manifest: Path):
    """Exclusive lock on <manifest>.lock (a side file: readers never wait) for the read-then-append of a writer."""
    manifest.parent.mkdir(parents=True, exist_ok=True)
    with open(manifest.with_name(manifest.name + ".lock"), "a+b") as f:
        if os.name == "nt":
            import msvcrt
            f.seek(0)
            while True:
                try:
                    msvcrt.locking(f.fileno(), msvcrt.LK_LOCK, 1)  # retries for about 10 s, then OSError
                    break
                except OSError:  # another writer holds it (the system releases it when that process ends)
                    continue
            try:
                yield
            finally:
                f.seek(0)
                msvcrt.locking(f.fileno(), msvcrt.LK_UNLCK, 1)
        else:
            import fcntl
            fcntl.flock(f, fcntl.LOCK_EX)
            try:
                yield
            finally:
                fcntl.flock(f, fcntl.LOCK_UN)


def record_generated_cases(paths: list[Path], manifest: Path | None = None) -> int:
    """Adds the digest of every case of `paths` (generated case files) to the manifest (default generated_manifest()),
    append only, each digest once, under a lock so that concurrent writers neither lose nor repeat a line. Returns the
    number of digests added."""
    manifest = manifest or generated_manifest()
    with _manifest_lock(manifest):
        known = read_generated_digests(manifest)
        rows = []
        for path in paths:
            for digest, function, label, _ in case_digests(Path(path).read_text(encoding="utf-8", errors="replace")):
                if digest not in known:
                    known[digest] = ""
                    rows.append(f"{digest}\t{function}\t{label}\t{Path(path).name}\n")
        if rows:
            new = not manifest.exists() or manifest.stat().st_size == 0
            with manifest.open("a", encoding="utf-8", newline="\n") as f:
                f.write(("# digest\tfunction\tlabel\tfile (tools/decomp_oracle.py record_generated_cases)\n"
                         if new else "") + "".join(rows))
    return len(rows)


def synthetic_content_hash(game_cfg: dict) -> str:
    """FNV-1a 64 of the synthetic files the way the oracle executable hashes the ones it loaded (header field
    synthetic_content, runtime/core/decomp/gc_oracle.cpp load_synthetic): name, 0, content with CRLF read as LF, 0."""
    h = 0xCBF29CE484222325
    for path in synthetic_files(game_cfg):
        for b in path.name.encode() + b"\0" + path.read_bytes().replace(b"\r\n", b"\n") + b"\0":
            h = ((h ^ b) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return f"{h:016X}"


def sha1_file(path: Path) -> str:
    import hashlib
    h = hashlib.sha1()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 22), b""):
            h.update(chunk)
    return h.hexdigest()


NO_SCENARIO = "none"  # run --scenarios none --play ...: the progression scenarios alone


def default_scenarios(game_cfg: dict) -> str:
    """Comma-separated scenarios of `oracle_scenarios` in the [decomp] section of game.toml."""
    names = game_cfg.get("decomp", {}).get("oracle_scenarios")
    if not names or not isinstance(names, list) or not all(isinstance(n, str) and n for n in names):
        raise SystemExit(f"{game_cfg['_dir'] / 'game.toml'}: [decomp] oracle_scenarios missing or not a list of "
                         f"scenario names; add it (the reference scenarios the oracle replays) or give --scenarios")
    return ",".join(names)


def run_environment(args) -> tuple[dict[str, str], dict[str, str], list[str]]:
    """({name: value} of the inherited GCRT_* variables, {name: value} of the --env items, [restricted names among
    them]). Refuses a malformed --env item."""
    import os
    inherited = {k: v for k, v in os.environ.items() if k.upper().startswith("GCRT_")}
    cli: dict[str, str] = {}
    for item in args.env:
        if "=" not in item or not item.split("=", 1)[0]:
            raise SystemExit(f"--env {item!r}: expected KEY=VALUE")
        key, value = item.split("=", 1)
        cli[key] = value
    return inherited, cli, sorted({k for k in [*inherited, *cli] if restricted_env(k)})


def cmd_run(args) -> int:
    env_inherited, env_cli, env_restricted = run_environment(args)
    if env_restricted and not args.allow_env:
        raise SystemExit(f"run refused: environment variables {', '.join(env_restricted)} (inherited or --env) can "
                         f"change what the oracle compares or the starting states; unset them, or pass --allow-env "
                         f"for an experiment (its results never promote)")
    import decomp_carry
    game = game_name(args.game)
    game_cfg = tc.load_game(game)
    bench = Path(args.bench_root).resolve() if args.bench_root else main_checkout()
    versions = versions_of(game_cfg, args.versions)
    scenarios = args.scenarios or default_scenarios(game_cfg)
    if scenarios == NO_SCENARIO and not args.play:
        raise SystemExit(f"--scenarios {NO_SCENARIO} runs nothing of the bench: it goes with --play")
    synthetic_files(game_cfg)  # refuses a generated case among the hand-written ones before any launch
    exes = {}
    for version in versions:
        exe = Path(args.exe.replace("{version}", version)).resolve()
        if not exe.exists():
            raise SystemExit(f"{exe}: not found (tools/build.py --oracle --tag ...)")
        if (exe.parent / decomp_carry.RECORD).exists():
            raise SystemExit(f"run refused: {exe.parent} holds a twin (tools/decomp_carry.py): the hash it embeds is not "
                             f"that of the sources it was built from")
        out = oracle_dir(bench, game, args.label, version)
        if out.exists() and any(out.iterdir()):
            raise SystemExit(f"{out} already holds results: one label per run (results of several builds or runs "
                             f"would be added up); choose another --label")
        exes[version] = exe
    if args.jobs <= 1:
        code = 0
        for version in versions:
            rc = run_version(args, game, game_cfg, bench, version, exes[version], scenarios, env_inherited, env_cli,
                             env_restricted)
            code = code or rc
    else:
        code = run_parallel(args, game, game_cfg, bench, versions, exes, scenarios, env_inherited, env_cli,
                            env_restricted)
    print(f"== Oracle files: {oracle_dir(bench, game, args.label, '<ID>')}; next: "
          f"py -3 tools/decomp_oracle.py report --label {args.label}")
    return code


def run_version(args, game: str, game_cfg: dict, bench: Path, version: str, exe: Path, scenarios: str,
                env_inherited: dict[str, str], env_cli: dict[str, str], env_restricted: list[str], jobs: int = 1,
                log=None) -> int:
    """`run` on one version: tools/ab.py check of the oracle executable (with --jobs `jobs` if > 1), --play, then
    run-<ID>.json; returns the bench verdict. `log`: open text file for the output of tools/ab.py and tools/run.py
    (run --jobs > 1, versions at the same time); None: the console."""
    out = oracle_dir(bench, game, args.label, version)
    synth = synthetic_dir(game_cfg)
    if args.grid:
        synth = Path(args.grid).resolve() / version
        if not any(synth.glob("grid_*.txt")):
            raise SystemExit(f"--grid: no generated case in {synth} (tools/decomp_oracle.py cases --grid)")
    out.mkdir(parents=True, exist_ok=True)
    own = {"GCRT_DECOMP_ORACLE_OUT": str(out)}
    if not args.no_synthetic and synth.is_dir():
        own["GCRT_DECOMP_ORACLE_SYNTHETIC"] = str(synth)
    cmd = [sys.executable, str(bench / "tools" / "ab.py"), "--game", game, "--versions", version, "check",
           "--exe", str(exe), "--scenarios", scenarios, "--label", args.label]
    for key, value in own.items():
        cmd += ["--env", f"{key}={value}"]
    if "GCRT_DECOMP_ORACLE_SYNTHETIC" in own:
        # The references ran no synthetic case: compared on purpose (images, audio, saves), the gap is reported.
        cmd += ["--compare-arg=--allow-case-set-mismatch"]
    for item in args.env:
        cmd += ["--env", item]
    if jobs > 1:
        cmd += ["--jobs", str(jobs)]
    if scenarios == NO_SCENARIO:
        rc = 0
        console(f"== {version}: no bench scenario (--scenarios {NO_SCENARIO}): the verdict is that of --play")
    elif log is None:
        print("+", " ".join(cmd), flush=True)
        rc = subprocess.run(cmd, cwd=bench).returncode
        print(f"== {version}: tools/ab.py check returned {rc} (bench verdict of the oracle executable)")
    else:
        print("+", " ".join(cmd), file=log, flush=True)
        console(f"== {version}: tools/ab.py check started, output in {log.name}")
        rc = call_logged(cmd, log, cwd=bench)
        console(f"== {version}: tools/ab.py check returned {rc} (bench verdict of the oracle executable)")
    play, play_cut = run_play(args, game, game_cfg, bench, version, exe, out, own, log) if args.play else ({}, {})
    if any(play.values()):
        rc = rc or max(play.values())
    info = {"version": version, "exe": str(exe), "exe_sha1": sha1_file(exe), "scenarios": scenarios,
            "bench_returncode": rc, "sources": df.oracle_sources_hash(game_cfg),
            "dolrecomp": df.dolrecomp_state(),
            "synthetic": None if args.no_synthetic or not synth.is_dir() else synthetic_hash(game_cfg, synth),
            "grid": bool(args.grid),
            # GCRT_* variables passed to tools/ab.py (inherited, then this tool's, then --env: ab.py merges them
            # in this order over its own environment); tools/run.py adds its own (GCRT_USER_DIR, ...) below.
            "gcrt_env": {k: v for k, v in {**env_inherited, **own, **env_cli}.items()
                         if k.upper().startswith("GCRT_")},
            "env_restricted": env_restricted, "allow_env": bool(args.allow_env),
            # --play: progression scenarios run after the bench, {name: exit code of tools/run.py, or PLAY_CUT} (in
            # rc), and {name: why} of those that stopped before their end.
            "play": play, "play_cut": play_cut}
    (out / f"run-{version}.json").write_text(json.dumps(info, indent=2), encoding="utf-8")
    return rc


def split_jobs(total: int, versions: list[str]) -> list[int]:
    """run --jobs N over the versions: one slot per version running at the same time (at most N), the N launches
    shared between them (the first ones get the remainder), so that at most N launches run together.
    shortcut: a static split, no slot moves from a version that finished to one still running; enough for 2
    versions x 3 independent scenarios, to revisit if a version gets many more scenarios than the other."""
    slots = max(1, min(len(versions), total))
    return [total // slots + (1 if i < total % slots else 0) for i in range(slots)]


def run_parallel(args, game: str, game_cfg: dict, bench: Path, versions: list[str], exes: dict[str, Path],
                 scenarios: str, env_inherited: dict[str, str], env_cli: dict[str, str],
                 env_restricted: list[str]) -> int:
    """run --jobs N > 1: the versions at the same time, each through tools/ab.py check --jobs k (split_jobs); the
    output of each version goes to <oracle folder of the version>/ab-check-<ID>.log. Exit code: the first non-zero
    verdict in the order of the versions, as in the sequential run. An interruption stops the benches by PID."""
    import queue
    import threading
    shares = split_jobs(args.jobs, versions)
    todo: queue.Queue = queue.Queue()
    for version in versions:
        todo.put(version)
    codes: dict[str, int] = {}
    errors: list[BaseException] = []
    errors_lock = threading.Lock()

    def slot(jobs: int) -> None:
        while True:
            try:
                version = todo.get_nowait()
            except queue.Empty:
                return
            log_path = oracle_dir(bench, game, args.label, version) / f"ab-check-{version}.log"
            try:
                log_path.parent.mkdir(parents=True, exist_ok=True)
                with log_path.open("w", encoding="utf-8", errors="replace") as log:
                    rc = run_version(args, game, game_cfg, bench, version, exes[version], scenarios, env_inherited,
                                     env_cli, env_restricted, jobs, log)
            except BaseException as exc:  # noqa: BLE001 - re-raised once the other versions have finished
                with errors_lock:
                    errors.append(exc)
                rc = 1
            codes[version] = rc

    threads = [threading.Thread(target=slot, args=(jobs,), daemon=True) for jobs in shares]
    for th in threads:
        th.start()
    try:
        for th in threads:
            while th.is_alive():
                th.join(0.5)
    except KeyboardInterrupt:
        stop_children()
        raise
    if errors:
        raise errors[0]
    code = 0
    for version in versions:
        code = code or codes[version]
    return code


# Child processes started with a log (run --jobs > 1) and still running: stopped by PID, with their tree (tools/run.py
# and the game), if the run is interrupted.
_LIVE: set = set()


def console(text: str) -> None:
    """One line on the console in a single write, so that the lines of simultaneous versions never mix."""
    sys.stdout.write(text + "\n")
    sys.stdout.flush()


def call_logged(cmd: list[str], log, **kw) -> int:
    proc = subprocess.Popen(cmd, stdout=log, stderr=subprocess.STDOUT, **kw)
    _LIVE.add(proc)
    try:
        return proc.wait()
    finally:
        _LIVE.discard(proc)


def stop_children() -> None:
    """Stops the child processes still running (call_logged), by PID with their tree (taskkill /T on Windows)."""
    import os
    for proc in list(_LIVE):
        if proc.poll() is None:
            console(f"== stopping PID {proc.pid}")
            if os.name == "nt":
                subprocess.run(["taskkill", "/PID", str(proc.pid), "/T", "/F"], capture_output=True)
            else:
                proc.kill()


PLAY_CUT = 3  # code of a --play scenario that stopped before its end, although tools/run.py returned 0


def play_max_seconds(end: int) -> float:
    """Real-time limit of a --play scenario of `end` frames on an oracle executable. Measured (2026-12-29, 465 functions
    compared, 6 games at the same time): party reached frame 10744 of 16140 in 1914 s, 0.18 s per frame. 0.3 s per
    frame leaves room for more functions and for the later frames, plus a margin."""
    return max(900.0, 0.3 * end + 300.0)


def play_cut_reason(run_out: Path) -> str:
    """Why the --play run of folder `run_out` did not play its scenario to the end ("": it did). tools/run.py returns
    0 for a run stopped by the real-time limit: the calls it compared are real, but the end of the scenario is
    missing. Read from run.json: the stop must be the scenario's own, with every checkpoint captured."""
    try:
        run = json.loads((run_out / "run.json").read_text(encoding="utf-8"))
    except (OSError, ValueError) as e:
        return f"no readable run.json ({type(e).__name__})"
    reasons = []
    if run.get("stop") != "Stop: stop requested":
        reasons.append(run.get("stop") or "no stop line")
    missing = [c["name"] for c in run.get("checkpoints", []) if c.get("center") is None]
    if missing:
        reasons.append(f"{len(missing)} checkpoints not reached, the first one {missing[0]}")
    return "; ".join(reasons)


def run_play(args, game: str, game_cfg: dict, bench: Path, version: str, exe: Path, out: Path,
             own: dict[str, str], log=None) -> tuple[dict[str, int], dict[str, str]]:
    """--play: progression scenarios games/<game>/scenarios/play/<ID>/<name>.scn, in the order given, through
    tools/run.py of the bench checkout (isolated user folder, no sound), writing their oracle files into the same
    folder as the bench's. A scenario with an `after <name>` line starts from the user folder of that scenario's run,
    which must come earlier in the list. Returns the verdict of each, the exit code of tools/run.py (0 = ok) or
    PLAY_CUT if it stopped before its end, and {name: why} of the latter. A scenario whose
    header asks for other options (--stage, a save of its own) is not run here: give only self-contained ones."""
    import os
    import scenario as scn_format
    folder = game_cfg["_dir"] / "scenarios" / "play" / version
    done: dict[str, Path] = {}
    codes: dict[str, int] = {}
    cut: dict[str, str] = {}
    env = dict(os.environ)
    for key, value in own.items():
        env[key] = value
    for item in args.env:
        key, value = item.split("=", 1)
        env[key] = value
    for name in [n for n in args.play.split(",") if n]:
        scn = folder / f"{name}.scn"
        if not scn.exists():
            raise SystemExit(f"--play {name}: {scn} not found (scenarios/play/{version}/)")
        after = None
        for line in scn.read_text(encoding="utf-8").splitlines():
            words = line.split("#", 1)[0].split()
            if len(words) >= 2 and words[0] == "after":
                after = words[1]
        run_out = out / f"play-{name}"
        limit = args.play_max_seconds or play_max_seconds(scn_format.load(scn).end)
        cmd = [sys.executable, str(bench / "tools" / "run.py"), game, "--version", version, "--exe", str(exe),
               "--audio", "off", "--scenario", str(scn), "--out", str(run_out)]
        if after:
            if after not in done:
                raise SystemExit(f"--play {name}: needs the user folder of {after!r} ('after' line): list {after} "
                                 f"before it")
            cmd += ["--user-seed", str(done[after] / "user")]
        # To the executable itself (the last value wins over the one of tools/run.py), so that any bench checkout will do.
        cmd += ["--", "--max-seconds", f"{limit:g}"]
        print("+", " ".join(cmd), file=log, flush=True)
        if log is None:
            codes[name] = subprocess.run(cmd, cwd=bench, env=env).returncode
        else:
            codes[name] = call_logged(cmd, log, cwd=bench, env=env)
        if log is None:
            print(f"== {version}: play {name}: tools/run.py returned {codes[name]}")
        else:
            console(f"== {version}: play {name}: tools/run.py returned {codes[name]}")
        reason = play_cut_reason(run_out)
        if reason:
            cut[name] = reason
            codes[name] = codes[name] or PLAY_CUT
            console(f"== {version}: play {name}: STOPPED BEFORE ITS END ({reason}): this label promotes nothing")
        done[name] = run_out
    return codes, cut


def cmd_hash(args) -> int:
    game_cfg = tc.load_game(game_name(args.game))
    print(f"sources {df.oracle_sources_hash(game_cfg)}")
    print(f"synthetic {synthetic_hash(game_cfg)}")
    print(f"synthetic_content {synthetic_content_hash(game_cfg)}")
    print(f"dolrecomp {df.dolrecomp_state()}")
    return 0


# --- report and promotion --------------------------------------------------------------------------------------------

FRAME_COUNTERS = ("frame_pointer_words", "frame_objects_by_pointer", "frame_arguments_inside")


def new_aggregate(rec: dict) -> dict:
    return {"calls": 0, "compared": 0, "mismatches": 0, "not_compared": 0, "fingerprints": set(), "bad": set(),
            "leaf": set(), "reasons": set(), "runs": 0, "address": rec.get("address"), "examples": [],
            "paths": set(), "synthetic_cases": 0, "synthetic_compared": 0, "synthetic_mismatches": 0,
            "synthetic_not_compared": 0, "synthetic_no_return": 0, "blocks": None, "block_hits": {}, "dead_blocks": None,
            "dead_block_hits": {}, "results": set(), "results_count": 0, "path_count": 0, "synthetic_labels": set(),
            "journal_reattached": 0, "restore_errors": 0, "fpu_declined": 0, "fmadds_dolphin_divergent": 0,
            "fpu_reclaimed_in_original": 0, "parked_in_original": 0, "stack_words_unchecked": 0, "label_compared": {},
            **dict.fromkeys(FRAME_COUNTERS, 0), "frame_counters_unknown": 0}


def new_seen() -> dict[str, dict]:
    """Identities of the result files already read, shared by every label and version of one report (accidental
    copies of a run are refused, also across versions): "content" (SHA-1 of the file), "body" (SHA-1 of its records
    apart from the header line: a copy whose header was edited), "run" ((executable SHA-1, header run identifier)),
    "name" ((executable SHA-1, pid, start time) of the file name) -> label/version/file that has it."""
    return {"content": {}, "body": {}, "run": {}, "name": {}}


def read_results(bench: Path, game: str, labels: list[str], version: str,
                 current: dict | None = None, seen: dict | None = None,
                 addresses: dict[str, int] | None = None, kinds: dict[str, str] | None = None,
                 skipped: dict[str, int] | None = None, registered: dict[str, set[str] | None] | None = None,
                 allow_absent: bool = False) -> tuple[dict, list[str]]:
    """{function: aggregate} over every oracle file of `labels` for `version`, and the problems found. A problem is
    blocking: --promote refuses, and every verdict of the version fails. `current`: {"sources": hash, "synthetic":
    hash} the results must have been produced with (None: not checked; no "synthetic" for grid labels). `seen`:
    new_seen(), shared by the calls of one report (None: this call only). `addresses`: {function: address in `version`} of the table's DOL rows, which every
    summary must carry (None: not checked).
    Each label is read against the functions ITS executable registers: one summary per registered function (gc_oracle.cpp
    writes one for each, header `functions` their count), so a label of an executable built from another table (rows
    disabled to give their callees cases, lesson L-006) needs no table of its own: a function's aggregate only adds up
    the labels that have it. `registered`, if given, is filled with {label: names of its summaries} (None: the label has
    no folder for `version`); every file of a label must register the same functions (one label = one executable).
    `kinds`: {row name: kind} of the functions table (tools/decomp_functions.py: done, replaced, listed): the synthetic
    cases an executable skipped because their function was not built (header synthetic_skipped_functions) are
    accepted, and counted into `skipped` ({function: cases, summed over the files}), for a disabled row ("listed") or a
    row this executable does not register (no summary in the file: built from a table that disabled it); skipping the
    cases of a function the file has a summary for, or of a name that is not a row, is a problem (`kinds` None: every
    skipped case is one). `allow_absent`: a label without a folder for `version` is skipped (report over labels of
    one version each); otherwise it is a problem."""
    import hashlib
    agg: dict[str, dict] = {}
    problems: list[str] = []
    skipped = skipped if skipped is not None else {}
    seen = seen if seen is not None else new_seen()
    registered = registered if registered is not None else {}
    for label in labels:
        folder = oracle_dir(bench, game, label, version)
        if allow_absent and not folder.exists():
            registered[label] = None
            continue
        files = sorted(folder.glob("oracle-*.jsonl"))
        if not files:
            problems.append(f"{label}/{version}: no oracle file in {folder}")
        info_path = folder / f"run-{version}.json"
        info: dict = {}
        if not info_path.exists():
            problems.append(f"{label}/{version}: no run-{version}.json (results not produced by "
                            f"tools/decomp_oracle.py run)")
        else:
            info = json.loads(info_path.read_text(encoding="utf-8"))
            if info.get("play") and "play_cut" not in info:
                problems.append(f"{label}/{version}: --play {', '.join(info['play'])} run by an older tool that did not "
                                f"check that the scenarios reached their end (rerun)")
            for name, reason in (info.get("play_cut") or {}).items():
                problems.append(f"{label}/{version}: --play {name} stopped before its end ({reason}): raise "
                                f"--play-max-seconds or run fewer games at a time, then rerun")
            if info.get("bench_returncode") != 0:
                problems.append(f"{label}/{version}: bench verdict of the oracle run {info.get('bench_returncode')} "
                                f"(scenario not ok: crash or regression)")
            if current is not None and "synthetic" in current and info.get("synthetic") != current["synthetic"]:
                problems.append(f"{label}/{version}: synthetic cases {info.get('synthetic')} differ from the current "
                                f"ones {current['synthetic']} (or were not run)")
            if info.get("env_restricted"):
                problems.append(f"{label}/{version}: run with restricted environment variables "
                                f"{', '.join(info['env_restricted'])} (run --allow-env: an experiment, results never "
                                f"promote)")
        exe_sha1 = str(info.get("exe_sha1") or "?")
        for path in files:
            # Accidental copies of a run are refused: under two labels, under another name, in another version's
            # folder, with an edited header (forged evidence is out of scope: nothing is signed).
            where = f"{label}/{version}/{path.name}"
            data = path.read_bytes()
            content = hashlib.sha1(data).hexdigest()
            copied = content in seen["content"]
            if copied:
                problems.append(f"{where}: same content as {seen['content'][content]} (accidental copy of a run: it "
                                f"would be counted twice; nothing promotes)")
            seen["content"].setdefault(content, where)
            named = ORACLE_FILE.fullmatch(path.name)
            if not named:
                problems.append(f"{where}: file name not oracle-<version>-<pid>-<time>.jsonl (renamed file)")
            elif named["version"] != version:
                problems.append(f"{where}: file name of version {named['version']} in the {version} folder")
            if named:
                name_key = (exe_sha1, named["pid"], named["time"])
                if name_key in seen["name"]:
                    problems.append(f"{where}: same executable, process and start time as {seen['name'][name_key]} "
                                    f"(accidental copy of a run; nothing promotes)")
                seen["name"].setdefault(name_key, where)
            body = hashlib.sha1()
            header = None
            summaries = 0
            file_functions: set[str] = set()  # the functions this executable registers (one summary each)
            ended = False
            other_version = None
            for line in data.decode("utf-8", errors="replace").splitlines():
                try:
                    rec = json.loads(line)
                except json.JSONDecodeError:
                    problems.append(f"{path.name}: unreadable line (run cut short?)")
                    body.update(line.encode() + b"\n")
                    continue
                kind = rec.get("kind")
                if kind == "header" and header is None:
                    header = rec
                    continue
                body.update(line.encode() + b"\n")
                if kind == "header":
                    problems.append(f"{where}: second header line (two result files joined?)")
                    continue
                if kind == "end":
                    ended = True
                    continue
                if rec.get("version") not in (None, version) and other_version is None:
                    other_version = rec["version"]
                    problems.append(f"{where}: records of version {other_version} in the {version} folder")
                name = rec.get("function")
                a = agg.setdefault(name, new_aggregate(rec))
                if kind in ("case", "mismatch") and not rec.get("synthetic"):  # a synthetic case's targets are invented
                    calls = rec.get("calls", [])
                    for call in calls if isinstance(calls, list) else [calls]:
                        try:
                            if not isinstance(call, list):  # a string would index into two hex digits
                                raise TypeError
                            site, target = int(call[0], 16), int(call[1], 16)
                        except (TypeError, IndexError, ValueError):
                            problems.append(f"{where}: {name}: malformed call record {call!r:.60}")
                            continue
                        a.setdefault("call_targets", {}).setdefault(site, set()).add(target)
                if kind == "summary":
                    summaries += 1
                    file_functions.add(name)
                    # Comparisons per label: saturation must be reached in one run of the scenarios (verdict).
                    a["label_compared"][label] = a["label_compared"].get(label, 0) + int(rec.get("compared", 0))
                    expected = (addresses or {}).get(name)
                    if expected is not None and str(rec.get("address", "")).upper() != f"{expected:08X}":
                        problems.append(f"{where}: {name} at {rec.get('address')}, the functions table gives "
                                        f"{expected:08X} in {version} (results of another version or table)")
                    a["runs"] += 1
                    for k in ("calls", "compared", "mismatches", "not_compared", "synthetic_compared",
                              "synthetic_mismatches", "synthetic_not_compared", "synthetic_no_return",
                              "journal_reattached", "fpu_declined",
                              "fmadds_dolphin_divergent", "fpu_reclaimed_in_original", "parked_in_original",
                              "stack_words_unchecked"):
                        a[k] += int(rec.get(k, 0))
                    # Information only, never part of a verdict (gc_oracle_compare.h frame_pairs). A record of an
                    # older executable says nothing about them: unknown, not 0.
                    a["frame_counters_unknown"] += any(k not in rec for k in FRAME_COUNTERS)
                    for k in FRAME_COUNTERS:
                        a[k] += int(rec.get(k, 0))
                    # Real calls whose original took "FPU unavailable" in its own code (gc_oracle.cpp
                    # fpu_reclaimed_in_original, anomaly A24): the executable counts them in not_compared too. They are
                    # counted apart, like fpu_declined (decision of 2026-12-14): taken out of not_compared, never
                    # added to compared (no case, no block hit: compare_call returns before both).
                    # Real calls parked in a callee of the original (gc_oracle.cpp parked_in_original, guest fibers,
                    # mission F-D1): same handling (other threads stored during the call: "same effects" undefined).
                    reclaimed = int(rec.get("fpu_reclaimed_in_original", 0))
                    parked = int(rec.get("parked_in_original", 0))
                    uncompared = int(rec.get("not_compared", 0))
                    if reclaimed + parked > uncompared:
                        problems.append(f"{where}: {name}: fpu_reclaimed_in_original {reclaimed}"
                                        + (f" + parked_in_original {parked}" if parked else "")
                                        + f" > not_compared {uncompared} (the executable counts each of them in "
                                          f"not_compared)")
                    a["not_compared"] -= min(reclaimed + parked, uncompared)
                    if "fpu_declined" not in rec:
                        problems.append(f"{path.name}: {name}: summary without fpu_declined (oracle executable older "
                                        f"than the FPU decline of the gateway: rebuild and rerun)")
                    # Cost by path (runtime/core/decomp/gc_path.h): a call whose path cost differs from the original's
                    # exclusive cycles means marks that do not follow the original's branches.
                    a["path_checked"] = a.get("path_checked", 0) + int(rec.get("path_checked", 0))
                    if int(rec.get("path_mismatches", 0)):
                        a["path_mismatches"] = a.get("path_mismatches", 0) + int(rec["path_mismatches"])
                        problems.append(f"{path.name}: {name}: {rec['path_mismatches']} calls whose cost by path "
                                        f"differs from the original's cycles (gc_oracle: PATH COST MISMATCH in stderr)")
                    a["synthetic_path_checked"] = (a.get("synthetic_path_checked", 0)
                                                   + int(rec.get("synthetic_path_checked", 0)))
                    if int(rec.get("synthetic_path_mismatches", 0)):
                        a["synthetic_path_mismatches"] = (a.get("synthetic_path_mismatches", 0)
                                                          + int(rec["synthetic_path_mismatches"]))
                        problems.append(f"{path.name}: {name}: {rec['synthetic_path_mismatches']} {CASE_COST_DIFFERS}")
                    if "restore_errors" not in rec:
                        problems.append(f"{path.name}: {name}: summary without restore_errors (old oracle executable)")
                    elif int(rec["restore_errors"]):
                        a["restore_errors"] += int(rec["restore_errors"])
                        problems.append(f"{path.name}: {name}: {rec['restore_errors']} failed self-checks of the undo "
                                        f"or redo of the original's writes (oracle fault: nothing promotes)")
                    a["synthetic_cases"] = max(a["synthetic_cases"], int(rec.get("synthetic_cases", 0)))
                    # Non-leaf comparison (D2-1): calls recorded, thread switches refused in the nested run,
                    # assertion blocks and the synthetic cases that ran each block.
                    a["recorded_calls"] = a.get("recorded_calls", 0) + int(rec.get("recorded_calls", 0))
                    a["max_calls"] = max(a.get("max_calls", 0), int(rec.get("max_calls", 0)))
                    a["refused_switches"] = a.get("refused_switches", 0) + int(rec.get("refused_switches", 0))
                    if rec.get("assert_blocks") is not None:
                        a["assert_blocks"] = list(rec["assert_blocks"])
                    for b, n in zip(rec.get("blocks") or [], rec.get("synthetic_block_hits") or []):
                        sh = a.setdefault("synthetic_block_hits", {})
                        sh[b] = sh.get(b, 0) + int(n)
                    a["fingerprints"].update(rec.get("fingerprints", []))
                    if int(rec["calls"]):  # a run that never called it says nothing about it
                        a["leaf"].add(rec["leaf"])
                    if rec.get("reason"):
                        a["reasons"].add(rec["reason"])
                    if rec.get("fingerprints_truncated"):
                        a["truncated"] = True
                    for key in ("blocks", "dead_blocks"):
                        listed = rec.get(key)
                        if listed is None:
                            problems.append(f"{path.name}: {name}: summary without {key} (old oracle executable)")
                            continue
                        if a[key] is None:
                            a[key] = list(listed)
                        elif a[key] != listed:
                            problems.append(f"{path.name}: {name}: {key} differ between runs")
                        for b, n in zip(listed, rec.get(key[:-1] + "_hits", [])):
                            a[key[:-1] + "_hits"][b] = a[key[:-1] + "_hits"].get(b, 0) + int(n)
                    a["results"].update(rec.get("results", []))
                    a["results_count"] = max(a["results_count"], int(rec.get("results_count", 0)), len(a["results"]))
                    a["path_count"] = max(a["path_count"], int(rec.get("paths", 0)))
                elif kind == "case":
                    a["paths"].add(path_of(rec))
                    if rec.get("synthetic"):
                        a["synthetic_labels"].add(rec["synthetic"])
                elif kind == "mismatch":
                    if not rec.get("synthetic"):
                        a["bad"].add(rec["fingerprint"])
                    if len(a["examples"]) < 3:
                        a["examples"].append(f"{path.name}{' synthetic ' + rec['synthetic'] if rec.get('synthetic') else ''}"
                                             f": " + "; ".join(rec.get("differences", [])[:4]))
            digest = body.hexdigest()
            if digest in seen["body"] and not copied:  # a whole-file copy is already reported
                problems.append(f"{where}: same records as {seen['body'][digest]} apart from the header line (a copy "
                                f"with an edited header, or a rerun of one executable on one scenario, which adds no "
                                f"evidence; nothing promotes)")
            seen["body"].setdefault(digest, where)
            if header is None:
                problems.append(f"{path.name}: no header line")
            else:
                if header.get("version") != version:
                    problems.append(f"{where}: header version {header.get('version')!r}, not {version} (a result "
                                    f"file of another version in this folder)")
                run = header.get("run")
                if not isinstance(run, str) or not run:
                    problems.append(f"{where}: header without run identifier (old oracle executable: rebuild and "
                                    f"rerun)")
                else:
                    if named and not run.startswith(f"{named['pid']}-{named['time']}-"):
                        problems.append(f"{where}: header run {run} does not match the file name (renamed file or "
                                        f"edited header)")
                    run_key = (exe_sha1, run)
                    if run_key in seen["run"]:
                        problems.append(f"{where}: same run as {seen['run'][run_key]} (executable {exe_sha1[:12]}, "
                                        f"run {run}): accidental copy of a run; nothing promotes")
                    seen["run"].setdefault(run_key, where)
                for key, default in DEFAULT_SETTINGS.items():
                    if key not in header:
                        problems.append(f"{path.name}: header without {key} (old oracle executable: rebuild and rerun)")
                    elif header[key] != default:
                        problems.append(f"{path.name}: setting {key} = {header[key]!r}, not the default {default!r} "
                                        f"(an environment variable of the run changed what the oracle compares or "
                                        f"stores: results never promote)")
                if current is not None and "synthetic_content" in current and \
                        header.get("synthetic_content") != current["synthetic_content"]:
                    problems.append(f"{path.name}: synthetic cases loaded by the executable "
                                    f"{header.get('synthetic_content') or '(no hash: old oracle executable)'} are not "
                                    f"the current ones {current['synthetic_content']} (GCRT_DECOMP_ORACLE_SYNTHETIC "
                                    f"pointed elsewhere, or the cases changed)")
                if header.get("negative"):
                    problems.append(f"{path.name}: negative-test executable (results never promote)")
                if int(header.get("test_detaching_journal", 0)):
                    problems.append(f"{path.name}: test mode GCRT_DECOMP_ORACLE_TEST_DETACHING_JOURNAL="
                                    f"{header['test_detaching_journal']} (results never promote)")
                if "test_no_store_hook" not in header:
                    problems.append(f"{path.name}: header without test_no_store_hook (oracle executable older than the "
                                    f"routing of decompiled stores: rebuild and rerun)")
                elif int(header["test_no_store_hook"]):
                    problems.append(f"{path.name}: test mode GCRT_DECOMP_ORACLE_TEST_NO_STORE_HOOK="
                                    f"{header['test_no_store_hook']} (results never promote)")
                if current is not None and header.get("sources") != current["sources"]:
                    problems.append(f"{path.name}: built from sources {header.get('sources') or '(no hash)'}, not the "
                                    f"current ones {current['sources']} (rebuild the oracle executable and rerun)")
                if int(header.get("synthetic_errors", 0)):
                    problems.append(f"{path.name}: {header['synthetic_errors']} errors in the synthetic cases "
                                    f"(stderr of the run)")
                # Synthetic cases of functions this executable does not register: accepted (and counted apart) only
                # for a disabled row of the table, which is not built; an enabled row or an unknown name is a problem.
                listed_skips = header.get("synthetic_skipped_functions")
                if listed_skips is None or "synthetic_skipped" not in header:
                    problems.append(f"{path.name}: header without synthetic_skipped (oracle executable older than the "
                                    f"skipping of unbuilt rows: rebuild and rerun)")
                else:
                    if sum(int(n) for n in listed_skips.values()) != int(header["synthetic_skipped"]):
                        problems.append(f"{path.name}: synthetic_skipped {header['synthetic_skipped']} is not the sum "
                                        f"of synthetic_skipped_functions")
                    for skipped_name, n in listed_skips.items():
                        kind = (kinds or {}).get(skipped_name)
                        if kind is None:
                            problems.append(f"{path.name}: {n} synthetic cases of {skipped_name}, which is not a row "
                                            f"of the functions table (misspelled name in decomp/oracle_cases?)")
                        elif kind != "listed" and skipped_name in file_functions:
                            problems.append(f"{path.name}: {n} synthetic cases of {skipped_name} skipped, yet the "
                                            f"executable registers it (its summary is in this file)")
                        else:
                            # A disabled row, or a row the executable's own table disabled (the sources hash, checked
                            # above, covers every row's name and addresses but not its status): not built, no summary,
                            # so this label says nothing about it.
                            skipped[skipped_name] = skipped.get(skipped_name, 0) + int(n)
                if summaries != int(header.get("functions", -1)):
                    problems.append(f"{path.name}: {summaries} summaries for {header.get('functions')} functions")
            if summaries:
                known = registered.setdefault(label, set(file_functions))
                if known != file_functions:
                    problems.append(f"{where}: the result files of {label}/{version} register different functions "
                                    f"(only in this file: {', '.join(sorted(file_functions - known)) or '-'}; missing "
                                    f"here: {', '.join(sorted(known - file_functions)) or '-'}): one label is one "
                                    f"executable")
            if not ended:
                problems.append(f"{path.name}: no end line (the run did not exit normally: crash or cut short)")
            if summaries == 0:
                problems.append(f"{path.name}: no summary (the run did not exit normally)")
    return agg, problems


def path_of(rec: dict) -> str:
    """Rough path of a stored case, to show what the cases cover (never part of the verdict): result zero or not,
    number of reads of the decompiled version, number of bytes the original wrote."""
    result = "-" if rec.get("result_kind", 0) == 0 else ("0" if int(rec["original"]["gpr"][3], 16) == 0 else "nz")
    return f"r3={result}/reads={len(rec['reads'])}/written={sum(len(w[1]) // 2 for w in rec['original_writes'])}"


def coverage(a: dict) -> tuple[list[str], list[str], list[str]]:
    """(reachable blocks, those never run in a compared call, unreachable blocks that ran)."""
    blocks = a.get("blocks") or []
    missed = [b for b in blocks if not a["block_hits"].get(b)]
    dead_run = [b for b in (a.get("dead_blocks") or []) if a["dead_block_hits"].get(b)]
    return blocks, missed, dead_run


def after_no_return(game: str, game_cfg: dict, version: str) -> dict[str, list[str]] | str:
    """{function name: blocks reached only after a call that does not return (tools/decomp_functions.py
    after_no_return_blocks)} of the enabled rows in `version`, read from the disc of the manifest, or why not."""
    manifest = tc.GENERATED / game / version / "manifest.json"
    if not manifest.exists():
        return f"not extracted ({manifest})"
    disc_root = Path(json.loads(manifest.read_text(encoding="utf-8"))["disc_root"])
    found: dict[int, list[int]] = {}
    try:
        entries = df.resolve(game_cfg, version, disc_root, df._layout(game_cfg, disc_root), after_no_return=found)
    except SystemExit as exc:  # a table the build would refuse too
        return f"functions table refused: {str(exc).splitlines()[0]}"
    return {f.name: [f"{b:08X}" for b in found[a]] for a, f in entries}


def check_after_no_return(results: dict[str, dict], after: dict[str, list[str]], version: str) -> list[str]:
    """Problems: a block the analysis calls reached only after a call that does not return that the executable
    requires (listed in its reachable blocks) or does not list as unreachable: results of another block rule."""
    out = []
    for name, listed in after.items():
        a = results.get(name)
        if not a or a.get("blocks") is None or not listed:
            continue
        wrong = [b for b in listed if b in a["blocks"] or b not in (a.get("dead_blocks") or [])]
        if wrong:
            out.append(f"{version} {name}: blocks reached only after a call that does not return, not unreachable in "
                       f"the results: {', '.join(wrong)} (executable built with another block rule: rebuild and rerun)")
    return out


def verdict(a: dict | None, min_cases: int, saturation: int = 0, problems: list[str] | None = None,
            max_not_compared: int = DEFAULT_MAX_NOT_COMPARED) -> tuple[bool, str]:
    if problems:
        return False, f"{len(problems)} problems with the results (WARNING lines): nothing promotes"
    if not a or a["calls"] == 0:
        return False, "never called by these scenarios"
    # "yes": a leaf; "calls": compared with its calls recorded and replayed (gc_oracle.cpp, "Calls").
    if a["leaf"] - {"yes", "calls"}:
        return False, f"not comparable ({', '.join(sorted(a['reasons'])) or ', '.join(sorted(a['leaf']))})"
    if a.get("refused_switches"):
        return False, f"{a['refused_switches']} thread switches refused during the original's nested run"
    if a["compared"] == 0:
        return False, "called but never compared"
    if a["not_compared"] > max_not_compared:
        return False, (f"{a['not_compared']} calls not compared (original did not return, or not comparable) > "
                       f"{max_not_compared} allowed (--max-not-compared)")
    if a["mismatches"]:
        return False, f"{a['mismatches']} compared calls with differences ({len(a['bad'])} distinct cases)"
    if a["synthetic_mismatches"]:
        return False, f"{a['synthetic_mismatches']} synthetic cases with differences"
    if a["synthetic_not_compared"]:
        return False, f"{a['synthetic_not_compared']} synthetic cases not compared"
    blocks, missed, dead_run = coverage(a)
    if a.get("blocks") is None:
        return False, "no block coverage in the results"
    if dead_run:
        return False, f"blocks the analysis calls unreachable ran: {', '.join(dead_run)}"
    if missed:
        asserts = [b for b in missed if b in set(a.get("assert_blocks") or [])]
        hint = (f"; assertion blocks among them ({', '.join(asserts)}): only a synthetic case reaches them, with its "
                f"calls simulated (`call` lines)") if asserts else ""
        return False, (f"blocks of the original never compared: {', '.join(missed)} ({len(blocks) - len(missed)}/"
                       f"{len(blocks)} covered): add a synthetic case (games/<game>/decomp/oracle_cases) or a scenario "
                       f"that reaches them{hint}")
    n = len(a["fingerprints"])
    cov = f"{len(blocks)}/{len(blocks)} blocks"
    if a.get("assert_blocks"):
        cov += f" ({len(a['assert_blocks'])} assertion blocks, by synthetic cases: listed for review)"
    if n < min_cases:
        # Fewer distinct states than asked: accepted only if the scenarios have saturated them (at least
        # `saturation` comparisons, all of them on these few states), within ONE label: the same scenarios replayed
        # under several labels (several executables) add comparisons, never states.
        best = max(a["label_compared"].values(), default=a["compared"]) if a.get("label_compared") else a["compared"]
        if saturation and best >= saturation:
            return True, (f"{a['compared']} comparisons, all on {n} distinct cases (< {min_cases}: every state "
                          f"these scenarios reach, saturated at >= {saturation} comparisons), {cov}, 0 differences")
        in_one = f", at most {best} in one label" if best != a["compared"] else ""
        return False, (f"{n} distinct cases < {min_cases} in {a['compared']} comparisons{in_one} (< {saturation} in "
                       f"one label to call them saturated): add a scenario that reaches other states")
    return True, f"{a['compared']} comparisons, {n} distinct cases, {cov}, 0 differences"


STACK_REVIEWS = "stack_calls_reviewed.tsv"  # next to the functions table


def unchecked_stack_calls(game_cfg: dict, versions: list[str], results: dict[str, dict]) -> tuple[list[str], dict]:
    """(lines for the report, {name: reasons not to promote it}) of the functions that made a call whose stack arguments
    the oracle could not check (stack_words_unchecked: a word left out was not seen). In each version, such a function is
    promoted only if it is byte-matched (decomp/matching.tsv, every row at its address), or if the call was read against
    the assembly: a row `name version digest note` of STACK_REVIEWS, whose digest is that of the function's source unit
    (decomp_proof.unit_digest), so that a changed source asks for a new reading."""
    import decomp_proof
    folder = df.config(game_cfg)[0].parent
    rows = {n: [ln.split("\t") for ln in (folder / n).read_text(encoding="utf-8").splitlines() if ln and ln[0] != "#"]
            if (folder / n).exists() else [] for n in ("matching.tsv", STACK_REVIEWS)}
    status: dict[tuple[str, str], set[str]] = {}
    for p in rows["matching.tsv"]:
        if len(p) > 3:
            status.setdefault((p[1], p[2]), set()).add(p[3])
    reviewed = {tuple(p[:3]) for p in rows[STACK_REVIEWS] if len(p) > 3 and p[3].strip()}
    roots, units = decomp_proof.source_roots(game_cfg), decomp_proof.source_units(game_cfg)
    lines, refused = [], {}
    for f in df.read_table(game_cfg):
        for v in versions:
            count = (results[v].get(f.name) or {}).get("stack_words_unchecked", 0)
            if not count:
                continue
            address = f"{f.addresses.get(v) or 0:08X}"
            unit = units.get(f.name, [])
            digest = (decomp_proof.unit_digest(f, v, decomp_proof.unit_files(unit[0], roots), roots)
                      if len(unit) == 1 else "no-single-source-unit")
            if status.get((v, address if f.module == "dol" else f"{f.module}:{address}")) == {"matched"}:
                state = "matched"
            elif len(unit) == 1 and (f.name, v, digest) in reviewed:
                state = f"read against the assembly ({STACK_REVIEWS})"
            else:
                state = f"NOT PROMOTED: neither matched nor read against the assembly ({STACK_REVIEWS}: {f.name} {v} {digest})"
                refused.setdefault(f.name, []).append(f"{v}: {count} calls whose stack arguments are not checked, neither "
                                                      f"matched nor read against the assembly")
            lines.append(f"  {f.name} {v}: {count} calls, {state}")
    return lines, refused


def unproven_calls(game_cfg: dict, versions: list[str], results: dict[str, dict]) -> tuple[list[str], dict]:
    """(lines for the report, {name: reasons not to promote it}) of the enabled functions that call a function whose address
    in a version is only proven by its callers (tools/decomp_callees.py, route `callers`). Such a call is evidence only if
    the oracle of that version saw it: each of these instructions must be in a stored, compared case of the game (call_targets
    of read_results: no synthetic case, whose calls are simulated), with that address as its only target. One instruction
    never seen refuses the function, even if another one reaches the same target."""
    import decomp_callees
    enabled = [f for f in df.read_table(game_cfg) if f.kind != "listed"]
    lines, refused = [], {}
    for v in versions:
        for name, by_target in decomp_callees.opened_sites(game_cfg, v, enabled).items():
            seen = (results[v].get(name) or {}).get("call_targets", {})
            for target, sites in by_target.items():
                missing = [f"{s:08X}" for s in sites if seen.get(s) != {target}]
                lines.append(f"  {name} {v}: {len(sites) - len(missing)} of {len(sites)} calls to {target:08X} run and compared"
                             + (f", NOT PROMOTED: {', '.join(missing)}" if missing else ""))
                if missing:
                    refused.setdefault(name, []).append(f"{v}: calls to {target:08X}, an address proven by its callers only, "
                                                        f"never run and compared at {', '.join(missing)}")
    return lines, refused


# Problem of read_results (its count and the function's name before it).
CASE_COST_DIFFERS = ("synthetic cases whose cost by path differs from the original's cycles (ORACLE-PATH-CASE ... MISMATCH "
                     "in stdout)")


def fully_compared(a: dict | None, grid: dict | None, max_not_compared: int = DEFAULT_MAX_NOT_COMPARED) -> bool:
    """The promotion rule without its number of states, `grid` (the same function in the grid labels) added: its blocks
    count as run, and what would refuse a promotion there (a difference, even one the triage table sorts, a case not
    compared, or a cost by path that differs) refuses here. The function must be called and compared by the game in the labels of `a`."""
    if grid and grid.get("synthetic_path_mismatches"):
        return False
    if a and grid:
        a = {**a, **{k: a.get(k, 0) + grid.get(k, 0) for k in ("mismatches", "not_compared", "refused_switches",
                                                               "synthetic_mismatches", "synthetic_not_compared")},
             **{k: {b: a[k].get(b, 0) + grid[k].get(b, 0) for b in {*a[k], *grid[k]}}
                for k in ("block_hits", "dead_block_hits")},
             "leaf": a["leaf"] | grid["leaf"], "reasons": a["reasons"] | grid["reasons"]}
    return verdict(a, 0, 0, None, max_not_compared)[0]


def read_grid_results(bench: Path, game: str, labels: list[str], version: str, sources: str, seen: dict,
                      addresses: dict[str, int], kinds: dict[str, str]) -> tuple[dict, list[str]]:
    """read_results of grid labels, with its checks. No hash of cases is expected: each grid has its own. A generated
    case whose cost by path differs is no problem with the results: it refuses its function (fully_compared)."""
    problems = []
    for label in labels:
        info = oracle_dir(bench, game, label, version) / f"run-{version}.json"
        if info.exists() and not json.loads(info.read_text(encoding="utf-8")).get("grid"):
            problems.append(f"{label}/{version}: not a grid run (run --grid)")
    agg, found = read_results(bench, game, labels, version, {"sources": sources}, seen, addresses, kinds)
    return agg, problems + [p for p in found if not p.endswith(CASE_COST_DIFFERS)]


def folder_key(path: Path) -> str:
    """Identity of a folder by its path: resolved (links and junctions followed) and case-folded the way the system
    compares names (os.path.normcase: case-insensitive on Windows only)."""
    import os
    return os.path.normcase(str(path.resolve()))


def same_folders(bench: Path, game: str, labels: list[str], versions: list[str]) -> list[str]:
    """Pairs of labels that name one folder ("L" and "l" on Windows, "L/", "./L", "L.", a junction or a symbolic link
    to it, for the label or for one of its version folders), by resolved path or by file identity
    (os.path.samefile)."""
    import os
    out = []
    for i, a in enumerate(labels):
        for b in labels[i + 1:]:
            for sub in [None, *versions]:
                pa = oracle_dir(bench, game, a, sub) if sub else oracle_dir(bench, game, a, "x").parent
                pb = oracle_dir(bench, game, b, sub) if sub else oracle_dir(bench, game, b, "x").parent
                same = folder_key(pa) == folder_key(pb)
                if not same and pa.exists() and pb.exists():
                    try:
                        same = os.path.samefile(pa, pb)
                    except OSError:
                        pass
                if same:
                    out.append(f"labels {a!r} and {b!r} are the same folder {pa.resolve()}")
                    break
    return out


def fitting_labels(bench: Path, game: str, game_cfg: dict, versions: list[str], synthetic: str) -> list[str]:
    """Labels whose results fit the current code and these cases, newest first. Chosen on what went IN, never on what
    came out: results of another hash stay out, but a fitting run with a difference stays in, so that a regression is
    not skipped for an older label. Fit means no problem for read_results, the rule of `report`."""
    root = oracle_dir(bench, game, "x", "x").parent.parent
    sources = df.oracle_sources_hash(game_cfg)
    current = {"sources": sources, "synthetic": synthetic}
    found: list[tuple[float, str]] = []
    for folder in root.iterdir() if root.is_dir() else ():
        infos = [folder / v / f"run-{v}.json" for v in versions]
        if not all(p.exists() for p in infos):
            continue
        read = [json.loads(p.read_text(encoding="utf-8")) for p in infos]
        if all(i.get("sources") == sources and i.get("synthetic") == synthetic for i in read):
            found.append((max(p.stat().st_mtime for p in infos), folder.name))
    functions = df.read_table(game_cfg)
    kinds = {f.name: f.kind for f in functions}
    out = []
    for _, label in sorted(found, reverse=True):
        seen = new_seen()
        clean = True
        for v in versions:
            addresses = {f.name: f.addresses[v] for f in functions if f.module == "dol" and
                         f.addresses.get(v) is not None}
            clean &= not read_results(bench, game, [label], v, current, seen, addresses, kinds)[1]
        if clean:
            out.append(label)
    return out


def cmd_labels(args) -> int:
    game = game_name(args.game)
    game_cfg = tc.load_game(game)
    bench = Path(args.bench_root).resolve() if args.bench_root else main_checkout()
    versions = versions_of(game_cfg, args.versions)
    if args.grid:
        hashes = {synthetic_hash(game_cfg, Path(args.grid).resolve() / v) for v in versions}
        if len(hashes) != 1:
            raise SystemExit(f"{args.grid}: the versions have different grids: no label can fit them all")
        synthetic = hashes.pop()
    else:
        synthetic = synthetic_hash(game_cfg)
    labels = fitting_labels(bench, game, game_cfg, versions, synthetic)
    for label in labels:
        print(label)
    if not labels:
        print(f"no oracle result fits sources {df.oracle_sources_hash(game_cfg)} and synthetic {synthetic} in every "
              f"version of {', '.join(versions)}: build with tools/build.py --oracle --tag <T>, then run "
              f"tools/decomp_oracle.py run", file=sys.stderr)
    return 0


RECORD_KIND = re.compile(rb'"kind":\s*"(\w+)"')
RECORD_FUNCTION = re.compile(rb'"function":\s*"([^"]+)"')


def other_label_refusals(rec: dict, max_not_compared: int) -> list[str]:
    """What a summary holds that would refuse its function if its label were given to `report` (verdict, and the
    problems read_results names for one function). Blocks it did not run and few states are no evidence against it."""
    n = {k: int(rec.get(k, 0)) for k in ("mismatches", "synthetic_mismatches", "synthetic_not_compared", "refused_switches",
                                         "path_mismatches", "synthetic_path_mismatches", "restore_errors")}
    uncompared = int(rec.get("not_compared", 0))
    uncompared -= min(int(rec.get("fpu_reclaimed_in_original", 0)) + int(rec.get("parked_in_original", 0)), uncompared)
    out = [f"{count} {what}" for count, what in (
        (n["mismatches"], "compared calls with differences"),
        (n["synthetic_mismatches"], "synthetic cases with differences"),
        (uncompared if uncompared > max_not_compared else 0, "calls not compared"),
        (n["synthetic_not_compared"], "synthetic cases not compared"),
        (n["refused_switches"], "thread switches refused"),
        (n["path_mismatches"] + n["synthetic_path_mismatches"], "calls or cases whose cost by path differs"),
        (n["restore_errors"], "failed self-checks of the undo or redo"),
        (sum(map(int, rec.get("dead_block_hits") or [])), "runs of blocks the analysis calls unreachable")) if count]
    if int(rec["calls"]) and rec.get("leaf") not in ("yes", "calls"):
        out.append(f"not comparable ({rec.get('reason') or rec.get('leaf')})")
    return out


def other_labels(bench: Path, game: str, given: list[str], versions: list[str], sources: set[str], names: set[str],
                 max_not_compared: int) -> tuple[dict[str, dict], dict[str, list[str]], list[str]]:
    """The labels of the bench not in `given` whose results were built from `sources`: {label: {(version, function of
    `names`): {"why": [reason], "mismatches": [raw line], "grid": bool}}}, {label: [what could not be read]}, and what
    was not searched for another reason than its sources. The header line of a file is read first, the rest only if its
    sources fit."""
    root = oracle_dir(bench, game, "x", "x").parent.parent
    skip = {folder_key(root / label / v) for label in given for v in versions}
    found: dict[str, dict] = {}
    unread: dict[str, list[str]] = defaultdict(list)
    empty: list[str] = []
    unsigned: list[str] = []
    for folder in sorted(root.iterdir()) if root.is_dir() else ():
        if not folder.is_dir():
            continue
        for v in versions:
            if not (folder / v).is_dir() or folder_key(folder / v) in skip:
                continue
            files = {}
            for path in sorted((folder / v).glob("oracle-*.jsonl")):
                with path.open("rb") as f:
                    try:
                        header = json.loads(f.readline())
                        files[path] = header if header.get("kind") == "header" else None
                    except (ValueError, AttributeError):  # not JSON, not text, not a record
                        files[path] = None
            if files and all(h and h.get("sources") not in sources for h in files.values()):
                if not all(h.get("sources") for h in files.values()):  # an executable older than this field
                    unsigned.append(f"{folder.name}/{v}")
                continue
            try:
                info = json.loads((folder / v / f"run-{v}.json").read_text(encoding="utf-8"))
            except (OSError, ValueError):
                info = {}
            if not files and not info:
                empty.append(f"{folder.name}/{v}")
                continue
            # A file without a readable header has the sources its run file names; without either, they are unknown.
            of = {path: h.get("sources", "") if h else info.get("sources") for path, h in files.items()}
            if not any(x is None or x in sources for x in (of.values() if of else [info.get("sources")])):
                continue
            hits = found.setdefault(folder.name, {})
            if not files:
                unread[folder.name].append(f"{v}: no oracle file")
            if not info:
                unread[folder.name].append(f"{v}: no readable run-{v}.json")
            elif info.get("bench_returncode") != 0:
                unread[folder.name].append(f"{v}: bench verdict {info.get('bench_returncode')}")
            for path, header in files.items():
                if of[path] is not None and of[path] not in sources:
                    continue
                summaries, ended, damaged = 0, False, 0
                with path.open("rb") as f:
                    for line in f:
                        kind = RECORD_KIND.search(line)
                        kind = kind[1] if kind else b""
                        if kind in (b"case", b"header"):
                            continue
                        if kind == b"end":
                            ended = True
                        elif kind == b"mismatch":  # not parsed here: a line cut short still names its function
                            name = RECORD_FUNCTION.search(line)
                            name = name[1].decode(errors="replace") if name else ""
                            damaged += not name
                            if name in names:
                                hit = hits.setdefault((v, name), {"why": [], "mismatches": []})
                                hit["mismatches"].append(line)
                                hit["grid"] = bool(info.get("grid"))
                        elif kind == b"summary":
                            # The starting states, last and most of the line, are not needed.
                            cut = line.find(b',"fingerprints":[')
                            try:
                                rec = json.loads(line if cut < 0 else line[:cut] + b"}")
                                name, why = rec["function"], other_label_refusals(rec, max_not_compared)
                            except (ValueError, KeyError, TypeError):
                                damaged += 1
                                continue
                            summaries += 1
                            if why and name in names:
                                hit = hits.setdefault((v, name), {"why": [], "mismatches": []})
                                hit["why"] += why
                                hit["grid"] = bool(info.get("grid"))
                        else:
                            damaged += 1
                bad = [] if header else ["no readable header" + ("" if of[path] else ", sources unknown")]
                bad += ([f"{damaged} unreadable lines"] if damaged else []) + ([] if ended else ["no end line"])
                if header and summaries != header.get("functions"):
                    bad.append(f"{summaries} summaries for {header.get('functions')} functions")
                if bad:
                    unread[folder.name].append(f"{v}/{path.name}: {', '.join(bad)}")
    return found, unread, [f"{what}: {', '.join(where)}" for what, where in (
        ("no result at all", empty), ("no hash of the sources, executables older than it", unsigned)) if where]


def parse_set_aside(args, bench: Path, game: str, given: list[str]) -> dict[str, str]:
    """{folder key of a label: its reason} of --set-aside; a label not there, given to the report, named twice or
    without a reason stops the report."""
    out: dict[str, str] = {}
    root = oracle_dir(bench, game, "x", "x").parent.parent
    if args.set_aside and not (args.promote or args.record_covered):
        raise SystemExit("--set-aside goes with --promote or --record-covered: other labels are only searched then")
    for item in args.set_aside:
        label, _, reason = item.partition("=")
        label, reason = label.strip(), " ".join(reason.split())
        if not label or not reason:
            raise SystemExit(f"--set-aside {item}: expected LABEL=REASON, the reason is required")
        key = folder_key(root / label)
        if not (root / label).is_dir() or key not in {folder_key(p) for p in root.iterdir()}:
            raise SystemExit(f"--set-aside {label}: no such label")
        if key in {folder_key(root / x) for x in given}:
            raise SystemExit(f"--set-aside {label}: the report is given this label")
        if key in out:
            raise SystemExit(f"--set-aside {label}: named twice")
        out[key] = reason
    return out


def search_other_labels(bench: Path, game: str, given: list[str], versions: list[str], sources: set[str],
                        promoted: set[str], covered: set[str], aside: dict[str, str], triage: dict,
                        max_not_compared: int) -> tuple[dict[str, list[str]], list[str]]:
    """Prints what the labels left out of this report hold against the functions about to be promoted or counted;
    ({function: reasons} to refuse, the labels set aside as the digests name them). As with --grid-label, a grid only
    refuses a promotion by a difference no triage line sorts; anything refuses a function from the count."""
    import decomp_grid
    found, unread, unsearched = other_labels(bench, game, given, versions, sources, promoted | covered, max_not_compared)
    root = oracle_dir(bench, game, "x", "x").parent.parent
    refused: dict[str, list[str]] = defaultdict(list)
    print(f"Other labels built from the same sources, not given to this report ({' and '.join(versions)}): "
          f"{len(found)} searched: {', '.join(found) or '-'}")
    cells = []
    for label in sorted(found):
        reason = aside.get(folder_key(root / label))
        against: dict[str, list[str]] = defaultdict(list)
        for (v, name), hit in sorted(found[label].items()):
            why = "; ".join(dict.fromkeys(hit["why"])) or f"{len(hit['mismatches'])} differences recorded (no summary)"
            if hit["grid"] and name in promoted:
                records = []
                for line in hit["mismatches"]:
                    with contextlib.suppress(ValueError):
                        records.append(json.loads(line))
                still_open = [r for r in records if not decomp_grid.sort_difference(triage.get(name, []), r)[0]]
                # Stopped by a damaged record, and by a counted difference that left none: nothing shows it is sorted.
                if not still_open and len(records) == len(hit["mismatches"]) and \
                        (records or "with differences" not in why):
                    continue
            against[name].append(f"{v}: label {label}, not given: {why}")
        if reason:
            print(f"  SET ASIDE {label} (reason: {reason}): "
                  + (f"it would refuse {len(against)} functions: {', '.join(sorted(against))}" if against
                     else "it holds nothing against these functions"))
            cells.append(f"aside:{label}={reason.replace(',', ';')}")
        else:
            for name, reasons in sorted(against.items()):
                refused[name] += reasons
                print("\n".join(f"  REFUSED {name}: {r}" for r in reasons))
        for what in unread.get(label, []):
            print(f"  WARNING {label}/{what}: not read in full" + (" (set aside)" if reason else ""))
    for key in aside.keys() - {folder_key(root / x) for x in found}:
        print(f"  SET ASIDE {Path(key).name} (reason: {aside[key]}): no effect, it holds no result of these sources")
    for what in unsearched:
        print(f"  not searched, {what}")
    return refused, cells


EXIT_GRID_OPEN = 3  # `report`: a grid difference is open, the grid was not read in full, or a label left out refuses
NO_SCENARIO_NOTE = ("run with --scenarios none: progression scenarios only, no comparison of images, sound or saves (its "
                    "bench verdict says only that they ended well)")


def carry_results(args, game: str, game_cfg: dict, bench: Path, labels: list[str], versions: list[str],
                  current: str) -> dict | None:
    """--carry-from: the evidence of tools/decomp_carry.py carry, printed and written beside the results; None without
    the option. Any doubt ends the report with every reason."""
    if not args.carry_from:
        if args.carry_exe:
            raise SystemExit("--carry-exe needs --carry-from")
        return None
    if args.grid_label:
        raise SystemExit("--carry-from: not with --grid-label (a grid run is read against the current sources)")
    if set(versions) != set(versions_of(game_cfg, None)):
        raise SystemExit("--carry-from: every version is carried, or none (--versions)")
    import hashlib
    import decomp_carry
    try:
        found = decomp_carry.carry(game_cfg, args.carry_from, args.carry_exe, labels, versions,
                                   lambda label, version: oracle_dir(bench, game, label, version), current)
    except decomp_carry.Refused as e:
        raise SystemExit("--carry-from refused, a full oracle run is needed:\n" + "\n".join(f"  {r}" for r in e.reasons))
    # One file per set of labels: a report on some of them does not replace the evidence of the others.
    of_labels = hashlib.sha1(",".join(sorted(labels)).encode("utf-8")).hexdigest()[:8]
    out = oracle_dir(bench, game, f"carry-{current[:12]}-{of_labels}.json", "x").parent
    out.write_text(json.dumps(found, indent=1) + "\n", encoding="utf-8")
    print(f"Results of sources {found['old_sources']} carried to {current}: {len(found['compared'])} executables "
          f"identical ({', '.join(versions)}), changed files: {', '.join(found['changed'])}; written to {out.name}")
    return found


def cmd_report(args) -> int:
    game = game_name(args.game)
    game_cfg = tc.load_game(game)
    bench = Path(args.bench_root).resolve() if args.bench_root else main_checkout()
    labels = [x for x in args.label.split(",") if x]
    duplicates = sorted({x for x in labels if labels.count(x) > 1})
    if duplicates:
        raise SystemExit(f"--label {args.label}: {', '.join(duplicates)} given more than once (its results would be "
                         f"counted twice)")
    same = same_folders(bench, game, labels, versions_of(game_cfg, args.versions))
    if same:
        raise SystemExit(f"--label {args.label}: {'; '.join(same)} (one run would be counted twice)")
    grid_labels = [x for x in args.grid_label.split(",") if x]
    aside = parse_set_aside(args, bench, game, labels + grid_labels)
    weaker = weaker_thresholds(args)
    if args.promote and weaker:
        raise SystemExit(f"--promote refused: thresholds weaker than the promotion rule ({'; '.join(weaker)}); the "
                         f"table is only promoted under the defaults (or stricter ones)")
    versions = versions_of(game_cfg, args.versions)
    functions = df.read_table(game_cfg)
    current = {"sources": df.oracle_sources_hash(game_cfg), "synthetic": synthetic_hash(game_cfg),
               "synthetic_content": synthetic_content_hash(game_cfg)}
    # Results of sources whose executables are the ones the current sources give (tools/decomp_carry.py): read against
    # the hash they carry, everything else as always. Refused otherwise, before anything is read.
    carried = carry_results(args, game, game_cfg, bench, labels, versions, current["sources"])
    expected = {**current, "sources": carried["old_sources"]} if carried else current
    results = {}
    problems: list[str] = []
    seen = new_seen()  # shared by every version: a copy into another version's folder is refused too
    kinds = {f.name: f.kind for f in functions}
    skipped: dict[str, dict[str, int]] = {}
    registered: dict[str, dict[str, set[str] | None]] = {}
    for v in versions:
        addresses = {f.name: f.addresses[v] for f in functions if f.module == "dol" and f.addresses.get(v) is not None}
        skipped[v] = {}
        registered[v] = {}
        results[v], p = read_results(bench, game, labels, v, expected, seen, addresses, kinds, skipped[v],
                                     registered[v], allow_absent=True)
        problems += p
        if all(registered[v].get(label) is None for label in labels) and not p:
            problems.append(f"{v}: none of the labels {', '.join(labels)} holds results for this version (run "
                            f"--versions, or add a label of {v})")
    if not args.record_observed:
        kept = sorted({(r["version"], r["function"]) for r in df.read_observed_calls(game_cfg)})
        problems += [f"{v}: {name} has lines in observed_calls and a callee of it waited here: report --record-observed "
                     "removes them" for v, name in kept if waited_calls(results.get(v, {}).get(name, {}))]
    after = {v: after_no_return(game, game_cfg, v) for v in versions}
    for v in versions:
        if isinstance(after[v], dict):
            problems += check_after_no_return(results[v], after[v], v)
    print(f"Oracle report, labels {', '.join(labels)}; thresholds: --min-cases {args.min_cases} distinct cases per "
          f"version (or fewer, saturated, after --saturation {args.saturation} comparisons), --max-not-compared "
          f"{args.max_not_compared}; every reachable block of the original compared (basic-block coverage, not edge "
          f"or path coverage)")
    for v in versions:
        if isinstance(after[v], str):
            print(f"Blocks after a call that does not return, {v}: not computed: {after[v]}")
        else:
            counted = {n: len(b) for n, b in after[v].items() if b}
            print(f"Blocks after a call that does not return ([decomp.no_return], reached only by the fall-through: "
                  f"unreachable, not required), {v}: {sum(counted.values())} in {len(counted)} of {len(after[v])} "
                  f"enabled functions" + (f" ({', '.join(f'{n} {k}' for n, k in sorted(counted.items()))})"
                                          if counted else ""))
    # Labels of executables built from other tables (rows disabled for the build): each is read against its own
    # executable's functions, so a verdict only adds up the labels that have the function.
    enabled = {f.name for f in functions if f.kind != "listed"}
    for v in versions:
        for label in labels:
            have = registered[v].get(label)
            if have is None:
                if label not in registered[v]:
                    continue  # no result file: a problem, reported below
                print(f"Label {label}, {v}: no folder for this version (its verdicts come from the other labels)")
                continue
            info_path = oracle_dir(bench, game, label, v) / f"run-{v}.json"
            if info_path.exists() and json.loads(info_path.read_text(encoding="utf-8")).get("scenarios") == NO_SCENARIO:
                print(f"Label {label}, {v}: {NO_SCENARIO_NOTE}")
            missing, extra = sorted(enabled - have), sorted(have - enabled)
            if missing or extra:
                print(f"Label {label}, {v}: executable registers {len(have)} functions"
                      + (f"; built without {len(missing)} rows the current table enables (their verdicts come from "
                         f"the labels that have them): {', '.join(missing)}" if missing else "")
                      + (f"; registers {len(extra)} rows the current table disables: {', '.join(extra)}"
                         if extra else ""))
    print(f"{'function':34} {'version':8} {'calls':>9} {'compared':>9} {'notcmp':>6} {'diff':>6} {'cases':>6} "
          f"{'blocks':>7} {'synth':>6} {'results':>7}  verdict")
    proposed: dict[str, tuple[bool, list[str]]] = {}
    for f in functions:
        reasons = []
        ok_all = True
        for v in versions:
            a = results[v].get(f.name)
            ok, why = verdict(a, args.min_cases, args.saturation, problems, args.max_not_compared)
            ok_all &= ok
            if not ok:
                reasons.append(f"{v}: {why}")
            if a:
                blocks, missed, _ = coverage(a)
                print(f"{f.name:34} {v:8} {a['calls']:>9} {a['compared']:>9} {a['not_compared']:>6} "
                      f"{a['mismatches']:>6} {len(a['fingerprints']):>6} {len(blocks) - len(missed):>3}/{len(blocks):<3} "
                      f"{a['synthetic_compared']:>6} {a['results_count']:>7}  {'pass' if ok else 'refused'}: {why}")
                hits = ", ".join(f"{b}:{a['block_hits'].get(b, 0)}" for b in blocks)
                print(f"{'':44}blocks (compared calls + synthetic cases that ran each): {hits or '-'}")
                if len(labels) > 1:
                    print(f"{'':44}labels whose executable has it (compared calls): "
                          f"{', '.join(f'{k} {n}' for k, n in a['label_compared'].items()) or '-'}")
                listed = after[v].get(f.name, []) if isinstance(after[v], dict) else []
                dead = [b for b in a.get("dead_blocks") or [] if b not in listed]
                if dead:
                    print(f"{'':44}unreachable blocks: {', '.join(dead)}")
                if listed:
                    print(f"{'':44}unreachable after a call that does not return (not required; refused if one ran): "
                          f"{len(listed)}: {', '.join(listed)}")
                if a.get("assert_blocks"):
                    sh = a.get("synthetic_block_hits", {})
                    listed = ", ".join(f"{b}:{sh.get(b, 0)} synthetic" for b in a["assert_blocks"])
                    print(f"{'':44}assertion blocks (only lead to [decomp.no_return]; covered by synthetic cases, "
                          f"to review): {listed}")
                if a.get("recorded_calls"):
                    print(f"{'':44}calls recorded and replayed: {a['recorded_calls']} (up to {a['max_calls']} per "
                          f"comparison)")
                print(f"{'':44}distinct results of the original (r3, r3:r4 or f1 bits): "
                      f"{', '.join(sorted(a['results'])[:12]) or '-'}{' ...' if len(a['results']) > 12 else ''}; "
                      f"distinct block sets per run: up to {a['path_count']}")
                print(f"{'':44}synthetic cases: {a['synthetic_compared']} compared of {a['synthetic_cases']} per run, "
                      f"{a['synthetic_mismatches']} with differences, {a['synthetic_no_return']} ended by both versions "
                      f"at a call that does not return ([decomp] no_return: memory and calls compared, registers "
                      f"not); runs of the original where another write "
                      f"journal detached itself (oracle journal kept): {a['journal_reattached']}")
                print(f"{'':44}declined, FPU off (MSR[FP] = 0: the original ran, not counted as calls nor as not "
                      f"compared): {a['fpu_declined']}; compared calls with an fmadds that Dolphin would flush "
                      f"under NI = 1 and DolRecomp does not: {a['fmadds_dolphin_divergent']}")
                if a["fpu_reclaimed_in_original"]:
                    print(f"{'':44}FPU reclaimed in the original's own code (a callee left MSR[FP] = 0; counted "
                          f"apart like the declined ones, neither compared nor not compared): "
                          f"{a['fpu_reclaimed_in_original']}")
                if a["parked_in_original"]:
                    print(f"{'':44}parked in a callee of the original (guest fibers: other threads ran during the "
                          f"call; counted apart, neither compared nor not compared): {a['parked_in_original']}")
                if a["stack_words_unchecked"]:
                    print(f"{'':44}calls to a function whose stack arguments are not known (variable arguments, or code "
                          f"outside the DOL): a word left out there is not seen, to be read in the source: "
                          f"{a['stack_words_unchecked']}")
                if a["frame_counters_unknown"] or any(a[k] for k in FRAME_COUNTERS):
                    words, objects, inside = (a[k] for k in FRAME_COUNTERS)
                    known = (f"{words} words compared as pointers (translated), {objects} objects known only by a "
                             f"pointer to them (contents and first offset not checked), {inside} arguments that "
                             f"point inside an object given by its first byte (same place required)")
                    old = a["frame_counters_unknown"]
                    print(f"{'':44}original's stack frame, information only: "
                          + (f"unknown in {old} of {a['runs']} runs (oracle executable older than these counters)"
                             if old else "") + ("; " if 0 < old < a["runs"] else "") + (known if old < a["runs"] else ""))
                print(f"{'':44}paths of the stored cases: {', '.join(sorted(a['paths'])) or '-'}")
                if a.get("path_checked") or a.get("path_mismatches") or a.get("synthetic_path_checked"):
                    print(f"{'':44}cost by path: {a.get('path_checked', 0)} calls checked against the original's "
                          f"cycles, {a.get('path_mismatches', 0)} different; synthetic cases "
                          f"{a.get('synthetic_path_checked', 0)} checked, {a.get('synthetic_path_mismatches', 0)} "
                          f"different")
                for e in a["examples"]:
                    print(f"{'':44}e.g. {e}")
            else:
                print(f"{f.name:34} {v:8} {'-':>9} {'-':>9} {'-':>6} {'-':>6} {'-':>6} {'-':>7} {'-':>6} {'-':>7}  "
                      f"refused: {why}")
        if set(versions) != {v["game_id"] for v in game_cfg.get("versions", [])}:
            ok_all = False
            reasons.append("not every version was read (--versions)")
        proposed[f.name] = (ok_all, reasons)
    stack_lines, stack_refused = unchecked_stack_calls(game_cfg, versions, results)
    opened_lines, opened_refused = unproven_calls(game_cfg, versions, results)
    for name, reasons in [*stack_refused.items(), *opened_refused.items()]:
        if name in proposed:
            proposed[name] = (False, [*proposed[name][1], *reasons])
    import decomp_grid
    triage = Path(args.grid_triage) if args.grid_triage else game_cfg["_dir"] / "decomp" / "grid_triage.tsv"
    grid = None
    if grid_labels:
        # A grid given here can only refuse: an open difference refuses its function, and only that one (a difference
        # the triage table sorts refuses nothing). Read before the status lines, so that they tell the truth.
        grid = decomp_grid.report_grid(sys.modules[__name__], bench, game, grid_labels, versions,
                                       decomp_grid.read_triage(triage), current["sources"])
        for (version, name), count in sorted(grid.open_differences.items()):
            if name in proposed:
                proposed[name] = (False, [*proposed[name][1], f"{version}: {count} open grid differences"])
    # Fully compared, not verified: counted apart, whatever the promotion says.
    covered: dict[str, bool] = {}  # {name: some of its blocks only ran on generated cases}
    unread = list(problems)
    if set(versions) != {v["game_id"] for v in game_cfg.get("versions", [])}:
        unread.append("not every version was read (--versions)")
    grid_results: dict[str, dict] = {v: {} for v in versions}
    for v in versions if grid_labels else ():
        addresses = {f.name: f.addresses[v] for f in functions if f.module == "dol" and f.addresses.get(v) is not None}
        grid_results[v], p = read_grid_results(bench, game, grid_labels, v, current["sources"], seen, addresses, kinds)
        unread += [f"grid: {x}" for x in p]
    grid_stack_refused = unchecked_stack_calls(game_cfg, versions, grid_results)[1]
    for f in functions if not unread else ():
        if f.kind != "replaced" or proposed[f.name][0] or f.name in {**stack_refused, **grid_stack_refused, **opened_refused}:
            continue
        pairs = [(results[v].get(f.name), grid_results[v].get(f.name)) for v in versions]
        if all(fully_compared(a, g, args.max_not_compared) for a, g in pairs):
            covered[f.name] = not all(fully_compared(a, None, args.max_not_compared) for a, _ in pairs)
    exit_code = EXIT_GRID_OPEN if grid and (grid.open_differences or grid.unread) else 0
    aside_cells: list[str] = []
    promoting = {f.name for f in functions if f.kind != "listed" and proposed[f.name][0]}
    if (args.promote or args.record_covered) and (promoting or covered):
        refused, aside_cells = search_other_labels(
            bench, game, labels + grid_labels, versions, {current["sources"], expected["sources"]}, promoting,
            set(covered), aside, decomp_grid.read_triage(triage), args.max_not_compared)
        for name, reasons in refused.items():
            covered.pop(name, None)
            if name in promoting:
                proposed[name] = (False, [*proposed[name][1], *reasons])
            exit_code = EXIT_GRID_OPEN
    print()
    for f in functions:
        ok, reasons = proposed[f.name]
        if f.kind == "listed":
            state = "row disabled: never promoted" + (" (would pass)" if ok else "")
            ignored = {v: skipped[v][f.name] for v in versions if skipped[v].get(f.name)}
            if ignored:
                state += ("; synthetic cases ignored (row not built in the executable): " +
                          ", ".join(f"{v} {n}" for v, n in ignored.items()))
        elif ok:
            state = "proposed status: verified"
        else:
            state = f"stays {f.status}: " + " | ".join(reasons)
        print(f"{f.name}: {state}")
    if stack_lines:
        print("\nCalls whose stack arguments the oracle cannot check (callee with variable arguments, or outside the DOL): "
              "a word left out was not seen")
        print("\n".join(stack_lines))
    if opened_lines:
        print("\nCalls to an address proven by its callers only (tools/decomp_callees.py, route callers): the oracle must have "
              "run and compared each of them in the game")
        print("\n".join(opened_lines))
    if args.closure:
        import build  # noqa: E402  (tools/build.py)
        print("\nCall closure (tools/decomp_functions.py switching_reach, proven jump tables followed):")
        for v in versions:
            observed: dict[int, set[int]] = {}
            for a in results[v].values():
                for site, targets in a.get("call_targets", {}).items():
                    observed.setdefault(site, set()).update(targets)
            print("\n".join(build.closure_report(game, game_cfg, v, observed)))
    print()
    if unread:
        print(f"Fully compared, not verified: not counted, {len(unread)} problems with the results, e.g. {unread[0]}")
    else:
        apart = {generated: [n for n, g in covered.items() if g == generated] for generated in (False, True)}
        print(f"Fully compared, not verified (every reachable block compared, no difference, in {' and '.join(versions)}; "
              f"counted apart, never verified): {len(covered)}")
        print(f"  too few real states: {len(apart[False])}: {', '.join(apart[False]) or '-'}")
        print(f"  some blocks only on generated cases: {len(apart[True])}: {', '.join(apart[True]) or '-'}")
        cost = sorted({n for v in versions for n, g in grid_results[v].items() if g.get("synthetic_path_mismatches")})
        if cost:
            print(f"  never counted, the cost by path of a generated case differs: {len(cost)}: {', '.join(cost)}")
        if not (args.promote or args.record_covered):
            print("  the labels not given to this report were not searched (--promote and --record-covered do)")
    for p in problems:
        print(f"WARNING: {p}")
    # Required kinds: information only, printed whatever the promotion says.
    if not args.no_kinds:
        decomp_grid.report_kinds(sys.modules[__name__], game_cfg, bench, game, labels + grid_labels, versions)
    if args.record_observed:
        waited, unread_waits = waits(bench, game, labels, versions, results, expected["sources"])
        refused = problems + unread_waits
        if refused:
            print(f"--record-observed refused: {refused[0]}{' ...' if len(refused) > 1 else ''}")
            return 2
        for line in record_observed(game_cfg, versions, results, waited, labels, expected["sources"], args.dry_run):
            print(line)
    if args.record_covered:
        refused = unread or weaker or temporary_disables(game_cfg)
        if refused:
            print(f"--record-covered refused: {refused[0]}{' ...' if len(refused) > 1 else ''}")
            if not args.dry_run:
                import decomp_proof
                print(decomp_proof.withdraw_covered(game_cfg, bench))
            return 2
        if args.dry_run:
            print("--record-covered --dry-run: nothing written")
        else:
            import decomp_proof
            print(decomp_proof.record_covered(game_cfg, bench, covered, versions, current["sources"],
                                              [*([f"carried:{carried['old_sources']}"] if carried else []), *labels,
                                               *aside_cells], grid_labels))
    if not args.promote:
        return exit_code
    if problems:
        print(f"--promote refused: {len(problems)} problems with the results (WARNING lines above)")
        return 2
    temporary = temporary_disables(game_cfg)
    if temporary:
        print(f"--promote refused: {', '.join(temporary)} disabled in the working table but enabled in the committed "
              f"one ({df.config(game_cfg)[0].name}, git HEAD): a temporary table for building another oracle "
              f"executable, whose restoration would lose the promotion. Restore the committed table first: report "
              f"reads each label against the functions its own executable registers")
        return 2
    if grid and grid.unread:
        print(f"--promote refused: the grid was not read in full: {'; '.join(grid.unread)}")
        return 2
    promote = [f.name for f in functions if f.kind != "listed" and proposed[f.name][0]]
    if not promote:
        print("--promote: nothing to promote")
        return 1
    rule = (f"--min-cases {args.min_cases}, --saturation {args.saturation}, --max-not-compared "
            f"{args.max_not_compared}, labels {', '.join(labels)}")
    if args.dry_run:
        print(f"--promote --dry-run: would set {', '.join(promote)} to verified (nothing written; {rule})")
        return exit_code
    import decomp_proof
    digests = decomp_proof.proof_path(game_cfg, bench)
    # Computed before the table is written: a failure here leaves it as it was.
    lines, missing = (decomp_proof.pending_proofs(game_cfg, digests, promote, versions, current["sources"],
                                                  [*([f"carried:{carried['old_sources']}"] if carried else []), *labels,
                                                   *aside_cells])
                      if digests else ([], []))
    write_status(game_cfg, promote, versions)
    print(f"--promote: {', '.join(promote)} -> verified in {df.config(game_cfg)[0].name} ({rule})")
    if digests:
        added = decomp_proof.append_proofs(digests, lines)
        shown = decomp_proof.shown_path(digests, bench)
        print(f"--promote: {added} proof digests added to {shown} (local file, not in Git)")
        for name in missing:
            print(f"WARNING: {name}: no single source unit holds its export: no proof digest, it reads as unknown")
    return exit_code


def waited_calls(rec: dict) -> int:
    """Calls of a summary or an aggregate in which a callee of the original waited: its thread was parked, or the switch
    could not happen there and was refused."""
    return int(rec.get("parked_in_original", 0)) + int(rec.get("refused_switches", 0))


def waits(bench: Path, game: str, given: list[str], versions: list[str], results: dict,
          sources: str) -> tuple[dict[tuple[str, str], str], list[str]]:
    """({(version, function): label} of the functions a callee of which waited, what could not be read): in the results
    of the report, and in every other label of the bench made from `sources`, so that leaving a label out hides
    nothing."""
    out = {(v, name): "this report" for v in versions for name, a in results[v].items() if waited_calls(a)}
    unread = []
    root = oracle_dir(bench, game, "x", "x").parent.parent
    skip = {folder_key(root / label / v) for label in given for v in versions}
    for v in versions:
        for path in sorted(root.glob(f"*/{v}/oracle-*.jsonl")):
            if folder_key(path.parent) in skip:
                continue
            with path.open("rb") as f:
                try:
                    if json.loads(f.readline()).get("sources") != sources:
                        continue
                    for line in f:
                        kind = RECORD_KIND.search(line)
                        if kind and kind[1] == b"summary":
                            cut = line.find(b',"fingerprints":[')  # the starting states, most of the line
                            rec = json.loads(line if cut < 0 else line[:cut] + b"}")
                            if waited_calls(rec):
                                out.setdefault((v, rec["function"]), f"label {path.parent.parent.name}")
                except (ValueError, KeyError, TypeError, AttributeError) as e:
                    unread.append(f"label {path.parent.parent.name}/{v}, {path.name}: unreadable ({e})")
    return out, unread


def record_observed(game_cfg: dict, versions: list[str], results: dict, waited: dict[tuple[str, str], str],
                    labels: list[str], sources: str, dry_run: bool) -> list[str]:
    """Adds to [decomp] observed_calls the targets the oracle saw at indirect calls without a proof, and returns what to
    print. Kept: a target of the DOL, called by the original of a function compared with no difference in that version.
    A function of `waited` (waits) is left out and loses the rows it had: one of its callees waits, and nothing says
    which. Any other row stays (an old target can still refuse), replaced when it is seen again."""
    import symbols as sy  # noqa: E402
    path = df.observed_calls_path(game_cfg)
    if path is None:
        raise SystemExit("--record-observed: no [decomp] observed_calls in game.toml")
    rows = {(r["version"], r["site"], r["target"]): r for r in df.read_observed_calls(game_cfg)}
    table = {f.name: f for f in df.read_table(game_cfg)}
    before = dict(rows)
    out = []
    for v in versions:
        manifest = tc.ROOT / "generated" / game_cfg["_dir"].name / v / "manifest.json"
        disc = Path(json.loads(manifest.read_text(encoding="utf-8"))["disc_root"])
        dol = disc / game_cfg["code"]["dol"]
        proven = df.indirect_call_targets(game_cfg, v, dol, df._layout(game_cfg, disc))
        ranges = sy.Image.from_dol(dol).ranges
        known = df.known_entries(game_cfg, v).sizes
        seen, elsewhere = 0, 0
        dropped = [key for key, r in rows.items() if r["version"] == v and (v, r["function"]) in waited]
        for key in dropped:
            del rows[key]
        left_out = sorted(name for version, name in waited if version == v and results[v].get(name, {}).get("call_targets"))
        for name, a in sorted(results[v].items()):
            f = table.get(name)
            if f is None or f.module != "dol" or f.addresses.get(v) is None or a["mismatches"] or not a["compared"] \
                    or (v, name) in waited:
                continue
            sites = {}
            for site, targets in a.get("call_targets", {}).items():
                base, blob = df._code_of(ranges, site)
                if site not in proven and f.addresses[v] <= site < f.addresses[v] + f.size_in(v) \
                        and blob is not None and df.is_indirect_call(df._word(blob, site - base)):
                    sites[site] = targets
            for site, targets in sites.items():
                for t in targets:
                    if ("dol", t) not in known:
                        elsewhere += 1
                        continue
                    seen += 1
                    rows[v, site, t] = {"version": v, "site": site, "target": t, "function": name,
                                        "label": ",".join(labels), "sources": sources[:12],
                                        "switching": df.thread_switching_digest()}
        out.append(f"--record-observed, {v}: {seen} targets seen without a wait at indirect calls without a proof"
                   + (f"; {elsewhere} not a known function of the DOL, not recorded" if elsewhere else "")
                   + (f"; {len(dropped)} rows removed, a callee waits" if dropped else "")
                   + (f"; left out, a callee waits: {', '.join(f'{n} ({waited[v, n]})' for n in left_out)}"
                      if left_out else ""))
    # Counted against the file as it was, so that a reviewer can check them against its diff.
    counts = (f"{len(rows.keys() - before.keys())} added, "
              f"{sum(r != rows[key] for key, r in before.items() if key in rows)} changed, "
              f"{len(before.keys() - rows.keys())} removed")
    if dry_run:
        return out + [f"--record-observed --dry-run: nothing written ({counts})"]
    text = path.read_text(encoding="utf-8") if path.exists() else ""
    head = [line for line in text.splitlines() if line.startswith("#")]
    body = ["\t".join(f"{r[c]:08X}" if c in ("site", "target") else r[c] for c in df.OBSERVED_COLUMNS)
            for _, r in sorted(rows.items())]
    path.write_text("\n".join([*head, "\t".join(df.OBSERVED_COLUMNS), *body]) + "\n", encoding="utf-8", newline="\n")
    return out + [f"--record-observed: {path.name} holds {len(rows)} rows ({counts})"]


def temporary_disables(game_cfg: dict) -> list[str]:
    """Rows the working functions table disables while the committed one (git HEAD) enables them: a table changed
    for building another oracle executable (lesson L-006). Empty when git or a committed table is not there."""
    path, _ = df.config(game_cfg)
    try:
        r = subprocess.run(["git", "show", f"HEAD:./{path.name}"], cwd=path.parent, capture_output=True)
    except OSError:
        return []
    if r.returncode:
        return []

    def disabled(text: str) -> dict[str, bool]:
        rows = [line.split("\t") for line in text.replace("\r\n", "\n").split("\n")
                if line.strip() and not line.startswith("#")]
        if not rows or "name" not in rows[0] or "status" not in rows[0]:
            return {}
        name, status = rows[0].index("name"), rows[0].index("status")
        return {c[name]: c[status].strip().lower() == "disabled" for c in rows[1:] if len(c) > max(name, status)}

    committed = disabled(r.stdout.decode("utf-8", errors="replace"))
    working = disabled(path.read_text(encoding="utf-8"))
    return sorted(n for n, off in working.items() if off and committed.get(n) is False)


def weaker_thresholds(args) -> list[str]:
    """Thresholds of `args` weaker than the promotion rule's defaults (empty: the defaults or stricter ones)."""
    out = []
    if args.min_cases < DEFAULT_MIN_CASES:
        out.append(f"--min-cases {args.min_cases} < {DEFAULT_MIN_CASES}")
    if 0 < args.saturation < DEFAULT_SATURATION:  # 0 = never saturated: stricter
        out.append(f"--saturation {args.saturation} < {DEFAULT_SATURATION}")
    if args.saturation < 0:
        out.append(f"--saturation {args.saturation} < 0")
    if args.max_not_compared > DEFAULT_MAX_NOT_COMPARED:
        out.append(f"--max-not-compared {args.max_not_compared} > {DEFAULT_MAX_NOT_COMPARED}")
    return out


def write_status(game_cfg: dict, names: list[str], versions: list[str]) -> None:
    """Sets `verified` (and the oracle column of each version) on the rows `names` of the functions table, keeping
    every other byte of the file."""
    path, _ = df.config(game_cfg)
    oracle_cols = {v: c for v, c in dc.oracle_columns(game_cfg.get("decomp", {})).items() if v in versions}
    lines = path.read_text(encoding="utf-8").split("\n")
    header_index = next(i for i, raw in enumerate(lines) if raw.strip() and not raw.startswith("#"))
    header = lines[header_index].split("\t")
    for col in oracle_cols.values():
        if col not in header:
            header.append(col)
    lines[header_index] = "\t".join(header)
    for i in range(header_index + 1, len(lines)):
        raw = lines[i]
        if not raw.strip() or raw.startswith("#"):
            continue
        cells = raw.split("\t")
        # Padded up to the oracle columns only: a row may leave out the size columns after them.
        cells += ["-"] * (max((header.index(c) + 1 for c in oracle_cols.values()), default=0) - len(cells))
        if cells[header.index("name")] in names:
            cells[header.index("status")] = "verified"
            for col in oracle_cols.values():
                cells[header.index(col)] = "yes"
        lines[i] = "\t".join(cells)
    path.write_text("\n".join(lines), encoding="utf-8", newline="\n")
    df.read_table(game_cfg)  # the table must still read


# --- offline replay --------------------------------------------------------------------------------------------------

def case_lines(rec: dict) -> list[str]:
    """Case record (oracle jsonl) -> text form read by runtime/core/decomp/oracle_replay.cpp."""
    # call_sites and original_entry_lr (the LR the original was entered with): the LR save word rule of
    # gc_oracle_compare.h (0 for a case written before these fields existed: the word is then compared, the strict
    # side).
    out = [f"case {rec['function']} {rec['address']} {rec['result_kind']} {rec.get('fingerprint', '-')} "
           f"{rec.get('dead_stack', '00010000')} {int(rec.get('call_sites', 0))} "
           f"{rec.get('original_entry_lr', '00000000')}"]
    for key, tag in (("entry", "I"), ("original", "O")):
        r = rec[key]
        out.append(f"{tag}G " + " ".join(r["gpr"]))
        out.append(f"{tag}F " + " ".join(r["fpr"]))
        out.append(f"{tag}P " + " ".join(r["ps1"]))
        out.append(f"{tag}C {r['cr']} {r['xer']} {r['lr']} {r['ctr']} {r['fpscr']}")
    for addr, size, value in rec["reads"]:
        out.append(f"R {addr} {size} {value}")
    for addr, before, after in rec["original_writes"]:
        out.append(f"W {addr} {before} {after}")
    out.append("end")
    return out


def replay_sources(game: str, game_cfg: dict, out: Path, negative: Path | None,
                   extra: list[Path]) -> tuple[list[Path], Path]:
    """The decompiled sources of the replay executable, and its generated table (written to `out`, with
    decomp_globals.h)."""
    src = dc.compiled_sources(tc.ROOT / "games" / game / "decomp" / "src")
    # Oracle test functions (disabled rows of the table, oracle builds only): their records are in the table too.
    src += sorted((tc.ROOT / "games" / game / "decomp" / "oracle_tests").rglob("*.cpp"))
    if negative:
        src += sorted(negative.rglob("*.cpp"))
    src += extra
    # Only the rows whose record the compiled sources define: a disabled row may have no GC_DECOMP_EXPORT at all (a
    # function kept recompiled on purpose, such as a variadic one), and naming it would leave the link unresolved.
    exported = {m.group(1) for p in src
                for m in re.finditer(r"GC_DECOMP_EXPORT\(\s*(\w+)\s*,", p.read_text("utf-8", errors="replace"))}
    rows = df.read_table(game_cfg)
    names = [f.name for f in rows if f.name in exported]
    unexported = [f.name for f in rows if f.name not in exported]
    if unexported:
        print(f"replay: {len(unexported)} table row(s) without an export, left out: {', '.join(unexported)}",
              file=sys.stderr)
    records = build_negative_records(negative)
    names += [r for r in records.values()]
    names += [m.group(1) for p in extra for m in re.finditer(r"GC_DECOMP_EXPORT\(\s*(\w+)\s*,", p.read_text("utf-8"))]
    table = out / "replay_table.cpp"
    lines = ['#include "decomp/gc_abi.h"', ""]
    lines += [f"extern const ::gc::abi::export_record gc_decomp_export_{n};" for n in names]
    lines += ["", "extern const ::gc::abi::export_record* const gc_replay_records[] = {"]
    lines += [f"    &gc_decomp_export_{n}," for n in names] + ["};",
              f"extern const unsigned gc_replay_record_count = {len(names)};", ""]
    out.mkdir(parents=True, exist_ok=True)
    table.write_text("\n".join(lines), encoding="utf-8")
    # Identifiers of the game globals (decomp_globals.h, as tools/build.py writes it next to its registration table):
    # the decompiled sources include it. No address table is installed here: the cases of functions that use a
    # global are skipped by cmd_replay (globals_users).
    import decomp_globals  # noqa: E402
    (out / "decomp_globals.h").write_text(decomp_globals.header_source(decomp_globals.read_table(game_cfg)),
                                          encoding="utf-8")
    return src, table


# Gateway pieces the replay needs besides oracle_replay.cpp (guest frame, claim_fpu_if_off: anomaly A27), kept out of
# runtime/core/decomp so that the oracle's proofs stay fresh (see the file).
REPLAY_GATEWAY = tc.ROOT / "tools" / "oracle_replay_gateway.cpp"


def version_dependent(source: Path) -> bool:
    """Whether a decompiled source, or a header it includes from its own folder, reads the VERSION macro."""
    seen: set[Path] = set()
    todo = [source]
    while todo:
        path = todo.pop()
        if path in seen or not path.is_file():
            continue
        seen.add(path)
        text = path.read_text("utf-8", errors="replace")
        if re.search(r"^\s*#\s*(?:if|ifdef|ifndef|elif)\b.*\bVERSION\b", text, re.MULTILINE):
            return True
        todo += [path.parent / m.group(1) for m in re.finditer(r'^\s*#\s*include\s+"([^"]+)"', text, re.MULTILINE)]
    return False


def version_dependent_functions(sources: list[Path]) -> set[str]:
    """Exported functions of the sources that read VERSION: the replay is one executable for the cases of every
    version, compiled as the reference version, so it cannot judge them. The in-game oracle, built per version, does."""
    return {m.group(1) for p in sources if version_dependent(p)
            for m in re.finditer(r"GC_DECOMP_EXPORT\(\s*(\w+)\s*,", p.read_text("utf-8", errors="replace"))}


def replay_flags(game: str, game_cfg: dict, out: Path, negative: Path | None) -> list[str]:
    """Compiler flags of the replay (the same for the plain replay and for every mutant). VERSION: the number of the
    reference version (see version_dependent_functions); not defined when the game gives none, as in the game's build."""
    import build as b  # tools/build.py
    core = tc.ROOT / "runtime" / "core"
    reference = game_cfg.get("decomp", {}).get("reference") or game_cfg.get("symbols", {}).get("reference")
    number = b.decomp_version_number(game, reference) if reference else ""
    return ["/std:c++20", "/EHsc", "/O2", "/W4", "/clang:-ffp-contract=off", "/DGC_MEM_OBSERVER",
            *([f"/DVERSION={number}"] if number else []),
            *(["/DGC_DECOMP_ORACLE_NEGATIVE"] if negative else []), f"/I{core}", f"/I{out}"]


def find_clang() -> str:
    clang = tc.find_clang_cl()
    if not clang:
        raise SystemExit("clang-cl not found (tools/doctor.py)")
    return str(clang)


def object_names(sources: list[Path]) -> dict[Path, str]:
    """{source: name of its object}: the file name, with its folder in front when two sources share it (a library and
    the game's own code can both have a cobj_exports.cpp; their objects go to one folder)."""
    from collections import Counter
    count = Counter(s.stem.lower() for s in sources)
    names = {s: s.stem if count[s.stem.lower()] == 1 else f"{s.parent.name}-{s.stem}" for s in sources}
    if len({n.lower() for n in names.values()}) != len(sources):
        raise SystemExit("replay: two sources share the name of their file and of their folder")
    return names


def build_replay(game: str, game_cfg: dict, out: Path, negative: Path | None, extra: list[Path]) -> Path:
    clang = find_clang()
    src, table = replay_sources(game, game_cfg, out, negative, extra)
    exe = out / f"oracle_replay{tc.EXE}"
    # One command compiles every source, so an object cannot be named there: a source whose object needs another name
    # than its own is compiled through a file of that name which includes it.
    for i, (source, name) in enumerate(object_names(src).items()):
        if name != source.stem:
            wrapper = out / f"{name}.cpp"
            wrapper.write_text(f'#include "{source.resolve().as_posix()}"\n', encoding="utf-8", newline="\n")
            src[i] = wrapper
    cmd = [clang, "/nologo", *replay_flags(game, game_cfg, out, negative),
           str(tc.ROOT / "runtime" / "core" / "decomp" / "oracle_replay.cpp"), str(REPLAY_GATEWAY), str(table),
           *[str(s) for s in src], f"/Fo{out}\\", f"/Fe{exe}"]
    r = subprocess.run(cmd, capture_output=True, text=True, env=tc.msvc_env())
    if r.returncode != 0:
        raise SystemExit(f"replay build failed:\n{r.stdout}\n{r.stderr}")
    return exe


def build_replay_objects(game: str, game_cfg: dict, out: Path, extra: list[Path], jobs: int = 8) -> tuple:
    """The objects of the replay, one compilation per source (tools/decomp_mutants.py relinks them with one object
    replaced): ({decompiled source: object}, [the other objects], flags, clang, environment)."""
    from concurrent.futures import ThreadPoolExecutor
    clang = find_clang()
    src, table = replay_sources(game, game_cfg, out, None, extra)
    flags, env = replay_flags(game, game_cfg, out, None), tc.msvc_env()
    others = [tc.ROOT / "runtime" / "core" / "decomp" / "oracle_replay.cpp", REPLAY_GATEWAY, table]

    names = object_names([*src, *others])

    def compile_one(source: Path) -> Path:
        obj = out / f"{names[source]}.obj"
        r = subprocess.run([clang, "/nologo", "/c", *flags, str(source), f"/Fo{obj}"], capture_output=True, text=True,
                           env=env)
        if r.returncode != 0:
            raise SystemExit(f"replay build failed on {source}:\n{r.stdout}\n{r.stderr}")
        return obj

    with ThreadPoolExecutor(max_workers=jobs) as pool:
        objects = list(pool.map(compile_one, [*src, *others]))
    mapping = dict(zip(src, objects))
    return mapping, objects[len(src):], flags, clang, env


def globals_users(game_cfg: dict) -> set[str]:
    """Functions of the functions table whose original uses a game global (used_by of the globals table): the offline
    replay installs no version address table (gc::set_global_table), so their cases are skipped, counted."""
    import decomp_globals  # noqa: E402
    if decomp_globals.table_path(game_cfg) is None:
        return set()
    return {u for row in decomp_globals.read_table(game_cfg) for u in row.used_by}


def build_negative_records(negative: Path | None) -> dict[str, str]:
    import build as b  # tools/build.py
    return b.negative_records(negative)


def cmd_replay(args) -> int:
    game = game_name(args.game)
    game_cfg = tc.load_game(game)
    bench = Path(args.bench_root).resolve() if args.bench_root else main_checkout()
    negative = Path(args.negative).resolve() if args.negative else None
    files: list[Path] = [Path(c).resolve() for c in args.cases]
    if args.label:
        for v in versions_of(game_cfg, args.versions):
            files += sorted(oracle_dir(bench, game, args.label, v).glob("oracle-*.jsonl"))
    if not files:
        raise SystemExit("no case file (--label or --cases)")
    out = Path(args.out).resolve() if args.out else tc.ROOT / "build" / "oracle-replay"
    exe = build_replay(game, game_cfg, out, negative, [Path(p).resolve() for p in args.extra_source])
    records = build_negative_records(negative)
    users = globals_users(game_cfg)
    per_version = version_dependent_functions(dc.compiled_sources(tc.ROOT / "games" / game / "decomp" / "src"))
    text: list[str] = []
    count = skipped_calls = skipped_globals = skipped_versions = 0
    for path in files:
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
            try:
                rec = json.loads(line)
            except json.JSONDecodeError:
                continue
            if rec.get("kind") not in ("case", "mismatch") or (rec.get("kind") == "mismatch" and not args.mismatches):
                continue
            if rec.get("calls"):
                # A case of a non-leaf function holds the calls the original made: the offline replay does not replay
                # calls yet (the in-game oracle does). Skipped, counted.
                skipped_calls += 1
                continue
            if rec.get("function") in users:
                # Its global has no address offline (no version address table installed): skipped, counted.
                skipped_globals += 1
                continue
            if rec.get("function") in per_version:
                # Its source depends on the game version, the replay executable does not: skipped, counted.
                skipped_versions += 1
                continue
            if negative and rec["function"] in records:
                rec = dict(rec, function=records[rec["function"]])
            text += case_lines(rec)
            count += 1
    cases = out / "cases.txt"
    cases.write_text("\n".join(text) + "\n", encoding="utf-8")
    print(f"== Replay of {count} cases from {len(files)} files ({exe.name}); {skipped_calls} cases with calls "
          f"skipped (not replayable offline yet), {skipped_globals} cases of functions that use a game global "
          f"skipped (no version address table offline), {skipped_versions} cases of functions whose source depends on "
          f"the game version skipped (one executable for every version)")
    r = subprocess.run([str(exe), str(cases)], capture_output=True, text=True)
    lines = r.stdout.splitlines()
    for line in lines:
        if not line.startswith("PASS ") or args.verbose:
            print(line)
    return r.returncode


def cmd_mutate(args) -> int:
    import decomp_mutants
    return decomp_mutants.run(args, sys.modules[__name__])


def cmd_cases(args) -> int:
    import decomp_grid
    synthetic_files(tc.load_game(game_name(args.game)))  # the grids are built on the hand-written cases (templates)
    return decomp_grid.cases_command(args, sys.modules[__name__])


# --- cost ------------------------------------------------------------------------------------------------------------

GUEST_COST_HEADER = """\
# Guest cost of the decompiled functions of {game} (stage 2): for each function and version, the guest cycles the
# gateway charges to the cycle clock per call (runtime/core/decomp/gc_abi.h, "Guest time"), so that the cycle clock
# (default pacing of normal play, and the A/B bench) runs as with the recompiled original. Without it a decompiled
# function costs no guest time: timed events (end of a load, audio) come earlier, and the A/B bench sees a frame shift
# that is not a change of behaviour. Written by tools/decomp_oracle.py cost from the oracle's measurement of the
# originals: the mean EXCLUSIVE cycles of each original over its game calls (its own cycles, without those of the calls
# it makes, charged where they run); a whole number when every call costs the same, otherwise the mean to 4 decimals
# (the gateway charges it in 1/256 cycle and carries the remainder: a mean is off by at most 1/512 cycle per call).
# Numbers about the game's code only, like the size column of functions.tsv. Path-dependent originals (least and most
# of one call differ) are listed below the table: their charge is a mean, exact only on average. Measured on: {labels}.
"""

# Alert threshold of the drift, in cycles per run. 50 000: about 3.6 times the largest drift measured on the oracle
# runs of D2 (13 996 cycles, run d23-o1, 40 functions; 5 548 in the earlier runs f2-o1 and f3-o1), and still about 160
# times less than one frame of guest time (486 MHz / 60 Hz = 8.1 M cycles; 9.7 M at 50 Hz), so an alert comes long
# before a scenario can shift by a frame. The former 1 M was about 70 times the largest drift seen: it would only have
# caught a mean already off by an eighth of a frame.
DRIFT_ALERT = 50_000


def read_cost_summaries(files: list[Path], problems: list[str]) -> dict[str, list[dict]]:
    """{function: [summary, ...]} of the cost fields of the oracle files (one summary per function and run). A summary
    without the exclusive cost fields (oracle executable older than the exclusive measurement) is a problem."""
    out: dict[str, list[dict]] = defaultdict(list)
    for file in files:
        for line in file.read_text(encoding="utf-8").splitlines():
            if '"kind":"summary"' not in line:
                continue
            rec = json.loads(line)
            if "cost_calls" not in rec:
                problems.append(f"{file.name}: {rec.get('function')}: summary without cost (old oracle executable)")
                continue
            if not rec.get("cost_exclusive"):
                problems.append(f"{file.name}: {rec.get('function')}: summary with an inclusive cost (oracle executable "
                                f"older than the exclusive measurement): run the oracle again")
                continue
            rec["_run"] = file.stem
            out[rec["function"]].append(rec)
    return out


def cost_of(summaries: list[dict]) -> dict:
    """Totals of one function in one version: calls, exclusive cycles, least and most of one call, unmeasured calls,
    nested runs, and the per-run (calls, cycles) for the drift."""
    m = {"calls": 0, "cycles": 0, "min": None, "max": 0, "unmeasured": 0, "nested_calls": 0, "nested_cycles": 0,
         "callee_cycles": 0, "runs": []}
    for rec in summaries:
        m["unmeasured"] += rec.get("cost_unmeasured", 0)
        m["nested_calls"] += rec.get("cost_nested_calls", 0)
        m["nested_cycles"] += rec.get("cost_nested_cycles", 0)
        m["callee_cycles"] += rec.get("cost_callee_cycles", 0)
        if not rec["cost_calls"]:
            continue
        m["calls"] += rec["cost_calls"]
        m["cycles"] += rec["cost_cycles"]
        m["min"] = rec["cost_min"] if m["min"] is None else min(m["min"], rec["cost_min"])
        m["max"] = max(m["max"], rec["cost_max"])
        m["runs"].append((rec["_run"], rec["cost_calls"], rec["cost_cycles"]))
    return m


def cmd_cost(args) -> int:
    """Guest cost table (decomp/guest_cost.tsv, [decomp] guest_cost of game.toml) from the cost fields of the oracle's
    summaries: the mean exclusive guest cycles of each original over its game calls, per version. Refused (code 1)
    when an enabled function has no measured call in a version (unless --allow-missing), or when a summary has no
    exclusive cost. Warns about table rows of disabled functions, unmeasured calls, and the drift of path-dependent
    functions: for each run (one oracle file, i.e. one scenario), its cycles minus its calls x the charged mean; beyond
    --drift-alert cycles (default DRIFT_ALERT, 50 k) in one run, the table may not fit that scenario."""
    if args.merge:
        return cmd_cost_merge(args)
    if args.after or args.table:
        raise SystemExit("--after and --table are for --merge only")
    game = game_name(args.game)
    game_cfg = tc.load_game(game)
    bench = Path(args.bench_root) if args.bench_root else main_checkout()
    versions = versions_of(game_cfg, args.versions)
    labels = [x for x in args.label.split(",") if x]
    path = df.guest_cost_path(game_cfg)
    if not path:
        raise SystemExit("game.toml: [decomp] guest_cost is required")
    include = [x for x in (args.include or "").split(",") if x]
    if include and not args.dry_run:
        raise SystemExit("--include (disabled rows, e.g. oracle test functions) is for --dry-run only: the tracked "
                         "table lists the enabled functions")
    table = df.read_table(game_cfg)
    known = {f.name for f in table}
    unknown = [n for n in include if n not in known]
    if unknown:
        raise SystemExit(f"--include: not in the functions table: {', '.join(unknown)}")
    rows = [f for f in table if f.enabled or f.name in include]
    problems: list[str] = []
    measured: dict[tuple[str, str], dict] = {}
    for version in versions:
        files: list[Path] = []
        for label in labels:
            found = sorted(oracle_dir(bench, game, label, version).rglob("oracle-*.jsonl"))
            if not found:
                problems.append(f"{label}/{version}: no oracle file")
            files += found
        for name, summaries in read_cost_summaries(files, problems).items():
            measured[(name, version)] = cost_of(summaries)
    for p in problems:
        print(f"PROBLEM {p}")
    if problems:
        return 1
    out = [GUEST_COST_HEADER.format(game=game_cfg.get("name", game), labels=", ".join(labels)).rstrip("\n"),
           "\t".join(["name"] + versions)]
    notes: list[str] = []
    missing: list[str] = []
    warnings: list[str] = []
    drift: list[str] = []
    path_dependent: set[str] = set()
    for f in rows:
        cells = [f.name]
        for version in versions:
            m = measured.get((f.name, version))
            calls, cycles, lo, hi = (m["calls"], m["cycles"], m["min"], m["max"]) if m else (0, 0, None, 0)
            if m and not calls and m["nested_calls"]:
                # Only reached inside recorded callees of other comparisons (exclusive there: no call sites).
                calls, cycles = m["nested_calls"], m["nested_cycles"]
                warnings.append(f"{f.name} ({version}): measured only inside recorded callees ({calls} calls)")
            if not calls:
                cells.append("-")
                missing.append(f"{f.name} ({version})")
                continue
            if m["unmeasured"]:
                warnings.append(f"{f.name} ({version}): {m['unmeasured']} game calls not measured (run as the original "
                                f"alone by a function with call sites: no exclusive cost)")
            cell = df.format_guest_cost(cycles, calls)
            cells.append(cell)
            if lo is not None and lo != hi:
                path_dependent.add(f.name)
                notes.append(f"#   {f.name} {version}: {lo}..{hi} cycles per call, mean {cycles / calls:.4f} over "
                             f"{calls} calls")
                charged = df.guest_cost_256ths(cell)  # 1/256 cycle
                for run, n, c in m["runs"]:
                    d = (c * df.GUEST_COST_FRACTION - n * charged) / df.GUEST_COST_FRACTION
                    flag = "ALERT" if abs(d) > args.drift_alert else "drift"
                    drift.append(f"{flag} {f.name} {version} {run}: {n} calls, mean {c / n:.4f}, {d:+.0f} cycles "
                                 f"against the charged {cell}")
        out.append("\t".join(cells))
    if notes:
        out += ["# Path-dependent originals (charge exact only on average):"] + notes
    text = "\n".join(out) + "\n"
    exact = len(rows) - len(path_dependent)
    pairs = sum(1 for n in notes)
    refused = bool(missing) and not args.allow_missing
    if args.dry_run:
        print(text, end="")
    elif not refused:
        path.write_bytes(text.encode("utf-8"))
    print(f"{'would write' if args.dry_run or refused else 'written'} {path}: {len(rows)} functions, {exact} with an exact cost "
          f"and {len(path_dependent)} with a mean ({pairs} function x version pairs path-dependent)")
    tracked = {name for name in df.read_guest_costs(game_cfg)}
    for name in sorted(tracked - {f.name for f in rows}):
        print(f"WARNING table row without an enabled function: {name} (dropped from the table)")
    for w in warnings:
        print(f"WARNING {w}")
    for line in drift:
        print(line)
    if any(line.startswith("ALERT") for line in drift):
        print(f"WARNING drift beyond {args.drift_alert} cycles in a run: the charged mean may not fit that scenario")
    for name in missing:
        print(f"{'WARNING' if args.allow_missing else 'ERROR'} no measured call: {name} (nothing would be charged; "
              f"add a scenario that reaches it)")
    if refused:
        print("refused: nothing written (--allow-missing writes the table with '-' for these)")
        return 1
    return 0


def cost_note(name: str, version: str, m: dict) -> str:
    """Line of the path-dependent list of the guest cost table (the same text cmd_cost writes)."""
    return (f"#   {name} {version}: {m['min']}..{m['max']} cycles per call, mean {m['cycles'] / m['calls']:.4f} over "
            f"{m['calls']} calls")


NOTES_TITLE = "# Path-dependent originals (charge exact only on average):"
NOTE_LINE = re.compile(r"^#   (\w+) (\w+): ")


def merge_cost_rows(text: str, cells: dict[str, dict[str, str]], notes: dict[str, dict[str, str | None]],
                    after: str | None) -> tuple[str, list[str]]:
    """The guest cost table `text` with the rows of `cells` ({name: {version: cell}}) merged line by line: an existing
    row keeps its place and gets the new cells of the versions given (its other cells kept); a new row goes after the
    row `after` (in the order of `cells`), or at the end of the table, with '-' in the versions not given. The
    path-dependent list follows: the line of a (name, version) given is replaced in place, removed when the cost became
    exact (`notes` value None), or added: next to the function's other line if it has one, otherwise in one block in
    the order of `cells`, after the lines of the anchor row (`after`, or the row before an existing row) when that row
    has some, else at the end of the list. Header, other rows and other lines untouched. Returns (text, problems)."""
    lines = text.split("\n")
    end_nl = text.endswith("\n")
    if end_nl:
        lines = lines[:-1]
    header_at = next((i for i, l in enumerate(lines) if l.startswith("name\t")), None)
    if header_at is None:
        return text, ["no 'name<TAB><version>...' header line"]
    columns = lines[header_at].split("\t")[1:]
    problems = [f"version {v} is not a column of the table ({', '.join(columns)})"
                for row in cells.values() for v in row if v not in columns]
    if problems:
        return text, sorted(set(problems))
    table_end = header_at + 1
    while table_end < len(lines) and lines[table_end] and not lines[table_end].startswith("#"):
        table_end += 1
    rows = lines[header_at + 1:table_end]
    tail = lines[table_end:]
    names = [r.split("\t")[0] for r in rows]
    if after is not None and after not in names:
        return text, [f"--after {after}: no such row in the table"]
    new_names = [n for n in cells if n not in names]
    for name, row_cells in cells.items():
        if name in names:
            i = names.index(name)
            old = rows[i].split("\t")
            rows[i] = "\t".join([name] + [row_cells.get(v, old[1 + k]) for k, v in enumerate(columns)])
    insert_at = names.index(after) + 1 if after is not None else len(rows)
    for k, name in enumerate(new_names):
        rows.insert(insert_at + k, "\t".join([name] + [cells[name].get(v, "-") for v in columns]))
    names = [r.split("\t")[0] for r in rows]
    # Path-dependent list.
    if any(n for row in notes.values() for n in row.values()) and NOTES_TITLE not in tail:
        tail.append(NOTES_TITLE)
    def note_of(line: str) -> tuple[str, str] | None:
        m = NOTE_LINE.match(line)
        return (m.group(1), m.group(2)) if m else None
    order = {v: k for k, v in enumerate(columns)}
    block: list[str] = []
    for name in cells:
        given = notes.get(name, {})
        have = [i for i, l in enumerate(tail) if (note_of(l) or ("", ""))[0] == name]
        kept = {note_of(tail[i])[1]: tail[i] for i in have}
        for v, line in given.items():
            if line is None:
                kept.pop(v, None)
            else:
                kept[v] = line
        merged = [kept[v] for v in sorted(kept, key=lambda v: order.get(v, len(order)))]
        if have:
            at = have[0]
            for i in reversed(have):
                del tail[i]
            tail[at:at] = merged
        else:
            block += merged
    if block:
        anchor = after if (after is not None and new_names and new_names[0] in cells) else None
        first = next(iter(cells))
        if anchor is None and first in names and names.index(first) > 0:
            anchor = names[names.index(first) - 1]
        at_anchor = [i for i, l in enumerate(tail) if (note_of(l) or ("", ""))[0] == anchor]
        at = at_anchor[-1] + 1 if at_anchor else len(tail)
        tail[at:at] = block
    if tail == [NOTES_TITLE]:
        tail = []
    out = lines[:header_at + 1] + rows + tail
    return "\n".join(out) + ("\n" if end_nl else ""), []


def cmd_cost_merge(args) -> int:
    """cost --merge: the cells of the functions named, measured on the labels given, merged line by line into the
    tracked table (merge_cost_rows); every other line is kept byte for byte. A label may hold only some versions (one
    label per version, e.g. L for GGTE01 and Lp for GGTP01): each version needs at least one oracle file. Refused (code
    1, nothing written) when a function is not in the functions table, has no measured call in a version, or a summary
    has no exclusive cost."""
    import difflib
    game = game_name(args.game)
    game_cfg = tc.load_game(game)
    bench = Path(args.bench_root) if args.bench_root else main_checkout()
    versions = versions_of(game_cfg, args.versions)
    labels = [x for x in args.label.split(",") if x]
    wanted = [x for x in args.merge.split(",") if x]
    path = Path(args.table).resolve() if args.table else df.guest_cost_path(game_cfg)
    if not path:
        raise SystemExit("game.toml: [decomp] guest_cost is required")
    if args.include or args.allow_missing:
        raise SystemExit("--merge takes neither --include nor --allow-missing: it writes only measured cells")
    known = {f.name for f in df.read_table(game_cfg)}
    unknown = [n for n in wanted if n not in known]
    if unknown:
        raise SystemExit(f"--merge: not in the functions table: {', '.join(unknown)}")
    problems: list[str] = []
    measured: dict[tuple[str, str], dict] = {}
    for version in versions:
        files: list[Path] = []
        used = []
        for label in labels:
            found = sorted(oracle_dir(bench, game, label, version).rglob("oracle-*.jsonl"))
            if found:
                used.append(label)
            files += found
        if not files:
            problems.append(f"{version}: no oracle file in {', '.join(labels)}")
            continue
        print(f"{version}: measured on {', '.join(used)} ({len(files)} oracle files)")
        summaries = read_cost_summaries(files, problems)
        for name in wanted:
            measured[(name, version)] = cost_of(summaries.get(name, []))
    cells: dict[str, dict[str, str]] = {n: {} for n in wanted}
    notes: dict[str, dict[str, str | None]] = {n: {} for n in wanted}
    for name in wanted:
        for version in versions:
            m = measured.get((name, version))
            if m is None:
                continue
            if not m["calls"] and m["nested_calls"]:
                m = dict(m, calls=m["nested_calls"], cycles=m["nested_cycles"])
                print(f"WARNING {name} ({version}): measured only inside recorded callees ({m['calls']} calls)")
            if not m["calls"]:
                problems.append(f"{name} ({version}): no measured call on {', '.join(labels)}")
                continue
            if m["unmeasured"]:
                print(f"WARNING {name} ({version}): {m['unmeasured']} game calls not measured")
            cell = df.format_guest_cost(m["cycles"], m["calls"])
            cells[name][version] = cell
            path_dependent = m["min"] is not None and m["min"] != m["max"]
            notes[name][version] = cost_note(name, version, m) if path_dependent else None
            if path_dependent:
                charged = df.guest_cost_256ths(cell)
                for run, n, c in m["runs"]:
                    d = (c * df.GUEST_COST_FRACTION - n * charged) / df.GUEST_COST_FRACTION
                    flag = "ALERT" if abs(d) > args.drift_alert else "drift"
                    print(f"{flag} {name} {version} {run}: {n} calls, mean {c / n:.4f}, {d:+.0f} cycles against the "
                          f"charged {cell}")
    for p in problems:
        print(f"PROBLEM {p}")
    if problems:
        print("refused: nothing written")
        return 1
    old = path.read_bytes().decode("utf-8")
    new, errors = merge_cost_rows(old, cells, notes, args.after)
    for e in errors:
        print(f"PROBLEM {e}")
    if errors:
        print("refused: nothing written")
        return 1
    for name in wanted:
        print(f"{name}\t" + "\t".join(f"{v}={cells[name][v]}" for v in versions))
    diff = list(difflib.unified_diff(old.splitlines(), new.splitlines(), str(path), str(path), lineterm="", n=0))
    if args.dry_run:
        print("\n".join(diff) if diff else "(no change)")
    elif new != old:
        path.write_bytes(new.encode("utf-8"))
    print(f"{'would change' if args.dry_run else 'changed'} {path}: {sum(1 for d in diff if d[:1] in '+-' and d[:3] not in ('+++', '---'))} "
          f"line(s) ({len(wanted)} function(s) merged)" if new != old else f"unchanged {path} ({len(wanted)} function(s) "
          f"merged: every cell and line already as measured)")
    return 0


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--game")
    p.add_argument("--bench-root", help="checkout holding tests/ and tools/ab.py (default: the main checkout)")
    sub = p.add_subparsers(dest="cmd", required=True)
    r = sub.add_parser("run", help="scenarios on the oracle executable, every version")
    r.add_argument("--exe", required=True, help='oracle executable; "{version}" replaced by the ID')
    r.add_argument("--label", required=True)
    r.add_argument("--versions")
    r.add_argument("--scenarios", help="comma-separated (default: [decomp] oracle_scenarios of game.toml); "
                   f"{NO_SCENARIO} with --play: no bench scenario (one another label ran already is refused as a copy)")
    r.add_argument("--env", action="append", default=[], metavar="KEY=VALUE")
    r.add_argument("--allow-env", action="store_true",
                   help="accept restricted GCRT_* variables (inherited or --env; see RESTRICTED_ENV_*): an experiment, "
                        "its results never promote")
    r.add_argument("--play", metavar="NAME,...",
                   help="also run these progression scenarios (scenarios/play/<ID>/<name>.scn, tools/run.py) on the "
                        "oracle executable, in order, after the bench: more real starting states")
    r.add_argument("--play-max-seconds", type=float, metavar="S",
                   help="real-time limit of each --play scenario (default: 0.3 s per frame plus 300 s, at least 900 s); "
                        "a scenario it stops fails the run, and the report refuses its label")
    r.add_argument("--no-synthetic", action="store_true",
                   help="do not run the synthetic cases (the report then refuses the promotion)")
    r.add_argument("--grid", metavar="DIR", help="run the generated cases of DIR/<ID> (cases --grid) instead of the "
                                                 "hand-written ones: results for report --grid-label, never promoted")
    r.add_argument("--jobs", type=int, default=1,
                   help="at most N game launches at a time (default 1: versions and scenarios one after the other); "
                        "> 1: the versions at the same time, a chained scenario after its preparation, the output of "
                        "each version in <oracle folder>/ab-check-<ID>.log, each launch's in its <scenario>.log")
    k = sub.add_parser("report", help="per-function report and proposed status (--promote writes it)")
    k.add_argument("--label", required=True, help="one or more labels, comma-separated (results are added up)")
    k.add_argument("--closure", action="store_true",
                   help="also the call closure of each enabled function: is a callee that waits ruled out (complete) "
                        "or unknown (partial), with the targets seen at its indirect sites; not decomp_progress.py "
                        "--closure, which is what decompiled code still depends on (needs the extracted disc; about "
                        "20 s per version)")
    k.add_argument("--versions")
    k.add_argument("--min-cases", type=int, default=DEFAULT_MIN_CASES)
    k.add_argument("--saturation", type=int, default=DEFAULT_SATURATION,
                   help="comparisons from which fewer than --min-cases distinct cases count as all the reachable ones "
                        "(default %(default)s; 0: never)")
    k.add_argument("--max-not-compared", type=int, default=DEFAULT_MAX_NOT_COMPARED,
                   help="real calls a function may leave uncompared (default %(default)s)")
    k.add_argument("--promote", action="store_true",
                   help="write the proposed statuses (refused with thresholds weaker than the defaults)")
    k.add_argument("--record-covered", action="store_true", help="write the list of the functions fully compared but "
                   "not verified, with their digests, to the local file tools/decomp_progress.py counts them from")
    k.add_argument("--record-observed", action="store_true", help="write the targets seen at the indirect calls without a "
                   "proof to [decomp] observed_calls: what lets tools/build.py accept a partial closure")
    k.add_argument("--dry-run", action="store_true", help="with --promote or --record-covered: write nothing "
                   "(--promote shows what it would write)")
    k.add_argument("--set-aside", action="append", default=[], metavar="LABEL=REASON",
                   help="with --promote or --record-covered: do not let this label, not given to the report, refuse a "
                        "function; the reason is required, printed and stored with the digests (repeatable)")
    k.add_argument("--grid-label", default="", metavar="L,...",
                   help="labels of grid runs (run --grid): an open difference refuses its function (exit code 3), a "
                        "sorted one nothing; reported apart, their cases count for the required kinds, "
                        "they never promote")
    k.add_argument("--grid-triage", metavar="FILE",
                   help="sorted differences of the grid (default games/<game>/decomp/grid_triage.tsv): "
                        "<function> <label regular expression> <class> <registers> <writes> <reason>")
    k.add_argument("--carry-from", metavar="COMMIT",
                   help="read results produced from the sources of COMMIT, if twins of their executables made from "
                        "the current sources are identical (tools/decomp_carry.py; any doubt refuses)")
    k.add_argument("--carry-exe", action="append", default=[], metavar="LABEL=EXE",
                   help='with --carry-from: the twin made for each label (decomp_carry.py twin); "{version}" replaced by the ID')
    k.add_argument("--no-kinds", action="store_true", help="skip the required-kinds warnings (they read the disc)")
    g = sub.add_parser("cases", help="generate value grids for the leaves of the table (tools/decomp_grid.py)")
    g.add_argument("--grid", action="store_true", help="required: edge values by function shape")
    g.add_argument("--versions")
    g.add_argument("--functions", help="comma-separated table names (default: every row of --status)")
    g.add_argument("--status", default="verified", help="status of the rows (default %(default)s)")
    g.add_argument("--out", help="folder under build/ (default build/oracle-grid); files <out>/<ID>/grid_<function>.txt")
    g.add_argument("--list", action="store_true", help="print the counts, write nothing")
    g.add_argument("--verbose", action="store_true")
    g.add_argument("--manifest", default=None, help="tests only: a file under build/ that receives the digests of the written cases instead of the "
                   "shared manifest. Only the default (generated_manifest: build/oracle-generated-digests.tsv of the "
                   "main checkout) is read by the guard that refuses generated cases among the hand-written ones; "
                   "digests recorded elsewhere are invisible to it")
    sub.add_parser("hash", help="current hash of the sources and of the synthetic cases")
    b = sub.add_parser("labels", help="labels whose results fit the current sources and cases, newest first (chosen on "
                                      "the hashes, never on the outcome); none: a message on stderr")
    b.add_argument("--versions")
    b.add_argument("--grid", metavar="DIR", help="fit the generated cases of DIR/<ID> instead of the hand-written ones")
    c = sub.add_parser("cost", help="guest cost table of the enabled functions from the oracle's measurements")
    c.add_argument("--label", required=True, help="one or more labels, comma-separated (measurements added up)")
    c.add_argument("--versions")
    c.add_argument("--dry-run", action="store_true", help="print the table, write nothing")
    c.add_argument("--include", metavar="NAME,...",
                   help="with --dry-run: also show these disabled rows (oracle test functions)")
    c.add_argument("--allow-missing", action="store_true",
                   help="write the table even if an enabled function has no measured call ('-': nothing charged; "
                        "a production build then refuses it unless --allow-no-guest-cost)")
    c.add_argument("--merge", metavar="NAME,...",
                   help="merge only these functions into the tracked table, line by line (their rows and their "
                        "path-dependent lines; everything else kept byte for byte); with --dry-run, print the diff")
    c.add_argument("--after", metavar="NAME",
                   help="with --merge: put the new rows after this row (default: at the end of the table)")
    c.add_argument("--table", metavar="PATH", help="with --merge: merge into this file instead of the tracked table "
                                                   "(tests)")
    c.add_argument("--drift-alert", type=int, default=DRIFT_ALERT, metavar="CYCLES",
                   help="alert when one run's cycles differ from its calls x the charged mean by more than this "
                        f"(default {DRIFT_ALERT})")
    y = sub.add_parser("replay", help="offline replay of captured cases on the decompiled code")
    y.add_argument("--label")
    y.add_argument("--versions")
    y.add_argument("--cases", action="append", default=[], help="oracle jsonl file (repeatable)")
    y.add_argument("--negative", help="also build the wrong variants of DIR and replay them instead (negative test)")
    y.add_argument("--extra-source", action="append", default=[], help="more decompiled sources (tests)")
    y.add_argument("--mismatches", action="store_true", help="also replay the recorded mismatches")
    y.add_argument("--out", help="build folder of the replay executable (default build/oracle-replay)")
    y.add_argument("--verbose", action="store_true")
    m = sub.add_parser("mutate", help="mutants of the decompiled code judged by the captured cases "
                                      "(tools/decomp_mutants.py; never blocks, every survivor is to be sorted)")
    m.add_argument("--label", required=True, help="one or more labels, comma-separated (their cases are added up)")
    m.add_argument("--versions")
    m.add_argument("--functions", help="comma-separated table names (default: every row of --status)")
    m.add_argument("--status", default="verified", help="status of the rows to mutate (default %(default)s)")
    m.add_argument("--operators", help="comma-separated (default: all of tools/decomp_mutants.py OPERATORS)")
    m.add_argument("--only", metavar="REGEX", help="keep the mutants whose id matches")
    m.add_argument("--drop-synthetic", metavar="LABEL,...", help="leave these synthetic cases out (labels)")
    m.add_argument("--jobs", type=int, default=6)
    m.add_argument("--out", help="work folder, under build/ (default build/oracle-mutants/<label>)")
    m.add_argument("--report", help="name of the json report in the work folder (default mutants.json)")
    m.add_argument("--triage", help="sorted survivors (default games/<game>/decomp/oracle_mutants/triage.tsv)")
    m.add_argument("--prediction", metavar="NOTE", help="note written before the run, with the line 'mutants-prediction: "
                                                         "survivors=<n> gaps=<n>' (a batch without one gets a warning; "
                                                         "the output compares the figures)")
    m.add_argument("--list", action="store_true", help="list the mutants, build nothing")
    m.add_argument("--keep", action="store_true", help="keep each mutant's folder")
    args = p.parse_args()
    return {"run": cmd_run, "report": cmd_report, "replay": cmd_replay, "hash": cmd_hash,
            "cost": cmd_cost, "mutate": cmd_mutate, "cases": cmd_cases, "labels": cmd_labels}[args.cmd](args)


if __name__ == "__main__":
    sys.exit(main())
