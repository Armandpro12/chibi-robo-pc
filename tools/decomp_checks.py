"""Light checks of a decompilation batch (stage 2), in every version: the controls a batch reruns by hand before its
tester, chained, one verdict line each. Never builds, never runs the oracle, the A/B bench or the game.

Usage:
  py -3 tools/decomp_checks.py [--game chibi-robo] [--versions GGTE01,GGTP01] [--bench-root CHECKOUT]
                               [--only NAME,...] [--skip NAME,...] [--keep-going] [--log-dir DIR]
                               [--proof-file PATH] [--config COPY --table COPY]

Checks, in this order (cheapest first):
  skeleton     no file tracked by Git under the game's decompiled sources ([decomp] dir of game.toml, the functions
               table included), nor the game's matching.toml (next to game.toml), holds a marker
               tools/decomp_skeleton.py writes for what is never committed (decomp_skeleton.SKELETON_MARKERS: the
               SKELETON_STUB of a stub not replaced, the SKELETON_DRAFT of any draft under #if 0, sister and cbr
               included, the "m2c draft" of an m2c draft, the "[hypothesis] candidate" of a TODO comment of the
               skeleton's matching.toml entry, the SKELETON_TODO of every TODO it writes; a human's plain TODO passes);
               one line per hit in the log
  readable     tools/decomp_progress.py --require-readable: no automatic name, no readability alert
  globals      tools/decomp_globals.py check, each version: every row of the globals table placed, none refused
  parity       tools/decomp_functions.py check --parity --strict, every version of game.toml whatever --versions says: each
               enabled row whose code differs between the versions has a stated reason in [decomp] version_parity or a
               version-differs comment next to its version condition. Skipped, and said so, when a version is not
               extracted in this checkout (generated/<game>/<ID>/manifest.json)
  struct-results  tests/decomp/check_struct_result_r3.py of the bench checkout, each version: no caller (executable and
               modules) reads r3 after a decompiled function that returns a structure through a hidden pointer. The
               oracle does not compare r3 for those (gc_oracle_compare.h), which is safe only if this holds. The
               functions are found in the sources; a return type it cannot classify, an address taken or a jump to
               the function fails. Needs generated/<game>/<ID>/disc: skipped, and said so, when this checkout has none
  matching     tools/mwcc_match.py diff --check-recorded, each version: decomp/matching.tsv equals a new measure with
               the original compiler (local only); then tools/mwcc_match.py stripped, each version: the reconstructed
               stripped functions (marks, absence from the original, the unit's data at their place). Skipped, and
               said so, when the game has no matching.toml, the compiler folder is missing or a version has no
               reference objects (mwcc_match.py split). An exit 2 of mwcc_match.py (compiler failed on the source,
               or a tool error) fails the check and its summary says "compile failed or tool error"
  proof        tools/decomp_progress.py --proof --require-fresh --json, with the ABSOLUTE digest file of the bench
               checkout ([decomp] proof_digests under --bench-root, which holds tests/): every verified row fresh in
               each version. Refuses stale-unit (as --require-fresh does) AND stale-shared and unknown (which
               --require-fresh only prints: they block the close of a batch, notes/decisions.md 2026-11-02)
  closure      tests/decomp/test_call_closure.py of the bench checkout (code and discs of both versions)
  group-heads  tests/decomp/check_group_heads.py of the bench checkout, each version: 0 disagreement between the
               oracle's cost group heads and the generated code. Needs generated/<game>/<ID>/recomp (the output of
               tools/build.py): skipped, and said so, when this checkout has none (no build is ever started here)
  selftest     tests/decomp/run_oracle_selftest.py of the bench checkout: the oracle's comparator and report on
               synthetic cases (no game data; one clang build of the offline replay)

The tests/ scripts are untracked: they are read from --bench-root (default: the main checkout, also from a worktree)
and run with --root set to this checkout. Each check's whole output goes to --log-dir (default
build/decomp-checks/<time>/<name>.txt); the screen gets one line per check. --config and --table (tests only) give
the matching check copies of matching.toml and decomp/matching.tsv, passed to tools/mwcc_match.py as its own options.

Exit codes: 0 every check run passed (skipped ones are listed); 1 a check failed (the first one, unless --keep-going);
2 usage error."""
from __future__ import annotations

import argparse
import json
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import decomp_oracle as do  # noqa: E402
import decomp_proof as dp  # noqa: E402
import toolchain as tc  # noqa: E402

CHECKS = ["skeleton", "readable", "globals", "parity", "struct-results", "matching", "proof", "closure", "group-heads",
          "selftest"]


def proof_verdict(text: str, versions: list[str]) -> tuple[bool, str]:
    """(passed, summary) of decomp_progress.py --proof --json: every verified row fresh in every version; stale-unit,
    stale-shared and unknown all refuse."""
    try:
        counts = json.loads(text)["proof"]["versions"]
    except (ValueError, KeyError):
        return False, "no proof report in the output"
    parts, good = [], True
    for v in versions:
        c = counts.get(v)
        if c is None:
            return False, f"{v}: not in the proof report"
        bad = {k: c.get(k, 0) for k in (dp.STALE_UNIT, dp.STALE_SHARED, dp.UNKNOWN) if c.get(k, 0)}
        good &= not bad and c.get(dp.FRESH, 0) == c.get("verified", 0)
        parts.append(f"{v} {c.get('verified', 0)} verified: {c.get(dp.FRESH, 0)} fresh"
                     + "".join(f", {n} {k}" for k, n in bad.items()))
    return good, "; ".join(parts)


def matching_inputs(game: str, versions: list[str]) -> tuple[list[str], str]:
    """(versions the matching check can run, reason for the others): it needs the game's matching.toml, the original
    compiler folder (local only, never downloaded) and the reference objects dtk split out of each version's DOL."""
    import os
    import mwcc_match as mm
    if not (tc.ROOT / "games" / game / "matching.toml").is_file():
        return [], f"no games/{game}/matching.toml"
    cfg = mm.load(game)
    comp = Path(os.environ.get("GC_MWCC_COMPILERS") or tc.ROOT / cfg["toolchain"]["compilers"])
    if not comp.is_dir():
        return [], f"no original compiler folder {comp.relative_to(tc.ROOT) if comp.is_relative_to(tc.ROOT) else comp}"
    have = [v for v in versions if (mm.out_dir(cfg, v) / "split" / "obj").is_dir()]
    missing = [v for v in versions if v not in have]
    return have, (f"no reference objects for {', '.join(missing)} (tools/mwcc_match.py split)" if missing else "")


# mwcc_match.py exits 2 when it measured nothing (compiler failed on the source, or a tool error): said as such,
# never as a stale row or a refusal.
COMPILE_FAILED = "compile failed or tool error (mwcc_match.py exit 2)"


def skeleton_leftovers(root: Path, paths: list[Path]) -> list[str]:
    """'path:line: marker' for each marker of tools/decomp_skeleton.py (a stub not replaced, a draft, a [hypothesis]
    candidate) in a file tracked by Git under or at one of `paths` (folders or files: untracked files are not a commit's
    business; a tracked file is read as it is on disk)."""
    from decomp_skeleton import SKELETON_MARKERS
    r = subprocess.run(["git", "ls-files", "-z", "--", *(p.relative_to(root).as_posix() for p in paths)], cwd=root,
                       capture_output=True, text=True, encoding="utf-8", check=True)
    hits = []
    for rel in filter(None, r.stdout.split("\0")):
        path = root / rel
        if not path.is_file():
            continue  # deleted in the working tree
        for n, line in enumerate(path.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
            hits += [f"{rel}:{n}: {m}" for m in SKELETON_MARKERS if m in line]
    return hits


def last_line(text: str, *needles: str) -> str:
    """Last line of `text` holding one of `needles` (else its last non-empty line)."""
    lines = [l.strip() for l in text.splitlines() if l.strip()]
    for line in reversed(lines):
        if any(n in line for n in needles):
            return line
    return lines[-1] if lines else "(no output)"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--game")
    ap.add_argument("--versions", help="comma-separated version IDs (default: every version of game.toml)")
    ap.add_argument("--bench-root", help="checkout holding tests/ (default: the main checkout)")
    ap.add_argument("--only", help=f"comma-separated checks to run ({', '.join(CHECKS)})")
    ap.add_argument("--skip", help="comma-separated checks not to run")
    ap.add_argument("--keep-going", action="store_true", help="run every check even after a failure")
    ap.add_argument("--proof-file", help="digest file to read instead of the bench checkout's (tests)")
    ap.add_argument("--log-dir", help="folder of the full outputs (default build/decomp-checks/<time>)")
    ap.add_argument("--config", help="matching: this copy of matching.toml instead of the game's (tests only)")
    ap.add_argument("--table", help="matching: this copy of decomp/matching.tsv instead of the game's (tests only)")
    ns = ap.parse_args()
    game = do.game_name(ns.game)
    game_cfg = tc.load_game(game)
    versions = do.versions_of(game_cfg, ns.versions)
    bench = Path(ns.bench_root).resolve() if ns.bench_root else do.main_checkout()
    chosen = ns.only.split(",") if ns.only else list(CHECKS)
    chosen = [c for c in chosen if c not in (ns.skip.split(",") if ns.skip else [])]
    unknown = [c for c in chosen if c not in CHECKS]
    if unknown:
        print(f"error: unknown check(s) {', '.join(unknown)} (known: {', '.join(CHECKS)})", file=sys.stderr)
        return 2
    logs = Path(ns.log_dir).resolve() if ns.log_dir else tc.ROOT / "build" / "decomp-checks" / time.strftime(
        "%Y%m%d-%H%M%S")
    logs.mkdir(parents=True, exist_ok=True)
    root = str(tc.ROOT)
    py = sys.executable
    tests = bench / "tests" / "decomp"
    digests = Path(ns.proof_file).resolve() if ns.proof_file else dp.proof_path(game_cfg, bench)
    # Test copies handed to tools/mwcc_match.py (diff takes both, stripped only the configuration)
    config = ["--config", str(Path(ns.config).resolve())] if ns.config else []
    table = ["--table", str(Path(ns.table).resolve())] if ns.table else []

    def run(name: str, cmd: list[str], cwd: str = root) -> tuple[int, str]:
        r = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, encoding="utf-8", errors="replace")
        out = r.stdout + ("\n--- stderr ---\n" + r.stderr if r.stderr else "")
        with (logs / f"{name}.txt").open("a", encoding="utf-8") as f:
            f.write(f"$ {' '.join(cmd)}\n{out}\nexit {r.returncode}\n\n")
        return r.returncode, out

    results: list[tuple[str, str]] = []
    failed = False
    for name in chosen:
        start = time.monotonic()
        verdict, summary = "PASS", ""
        if name == "skeleton":
            decomp_dir = game_cfg["_dir"] / game_cfg.get("decomp", {}).get("dir", "decomp")
            # matching.toml sits next to game.toml, as tools/decomp_companion.py and decomp_progress.py read it.
            scanned = [decomp_dir, game_cfg["_dir"] / "matching.toml"]
            hits = skeleton_leftovers(tc.ROOT, scanned)
            with (logs / f"{name}.txt").open("a", encoding="utf-8") as f:
                f.write("".join(h + "\n" for h in hits) or "no skeleton marker\n")
            verdict = "FAIL" if hits else "PASS"
            where = " and ".join(p.relative_to(tc.ROOT).as_posix() for p in scanned)
            summary = (f"{len(hits)} skeleton marker(s) in tracked files ({hits[0]}...)" if hits else
                       f"0 skeleton marker in the tracked files of {where}")
        elif name == "readable":
            code, out = run(name, [py, "tools/decomp_progress.py", game, "--require-readable"])
            verdict = "PASS" if code == 0 else "FAIL"
            summary = last_line(out, "auto names", "readability") if code else "0 automatic name, 0 readability alert"
        elif name == "globals":
            parts = []
            for v in versions:
                code, out = run(name, [py, "tools/decomp_globals.py", "--version", v, game, "check"])
                parts.append(last_line(out, "placed", "refused"))
                verdict = "FAIL" if code else verdict
            summary = "; ".join(parts)
        elif name == "parity":
            missing = [v["game_id"] for v in game_cfg["versions"]
                       if not (tc.GENERATED / game / v["game_id"] / "manifest.json").is_file()]
            if missing:
                verdict, summary = "SKIP", f"no generated/{game}/<ID>/manifest.json for {', '.join(missing)}"
            else:
                code, out = run(name, [py, "tools/decomp_functions.py", game, "check", "--parity", "--strict"])
                refused = [l for l in out.splitlines() if l.startswith("--strict refused:")]
                verdict = "FAIL" if code else "PASS"
                summary = (f"{len(refused)} enabled row(s) refused ({refused[0][18:]}...)" if refused else
                           last_line(out) if code else last_line(out, " unknown; verified "))
        elif name == "struct-results":
            have = [v for v in versions if (tc.ROOT / "generated" / game / v / "disc").is_dir()]
            missing = [v for v in versions if v not in have]
            if have:
                code, out = run(name, [py, str(tests / "check_struct_result_r3.py"), "--root", root, "--versions",
                                       ",".join(have)], cwd=str(bench))
                bad = [l for l in out.splitlines() if l.startswith("FAIL")]
                verdict = "FAIL" if code else "PASS"
                summary = (f"{bad[0] if bad else last_line(out)}" if code else
                           out.splitlines()[0].split(" : ")[0] + f"; r3 read by no caller in {', '.join(have)}")
            if missing:
                verdict = "FAIL" if verdict == "FAIL" else "SKIP"
                summary += ("; " if summary else "") + f"no generated/{game}/<ID>/disc for {', '.join(missing)}"
        elif name == "matching":
            have, why = matching_inputs(game, versions)
            if why:
                verdict, summary = "SKIP", why
            parts = []
            for v in have:
                code, out = run(name, [py, "tools/mwcc_match.py", "diff", game, "--version", v, "--check-recorded",
                                       *config, *table])
                stale = [l for l in out.splitlines() if l.startswith("STALE")]
                parts.append(f"{v} {COMPILE_FAILED}: {last_line(out, 'error:')}" if code == 2 else
                             last_line(out, "rows as measured") + (f" ({stale[0]}...)" if stale else ""))
                verdict = "FAIL" if code else verdict
                # The reconstructed stripped functions (human decision of 2026-12-16): marks, absence, data in place.
                code, out = run(name, [py, "tools/mwcc_match.py", "stripped", game, "--version", v, *config])
                refused = [l for l in out.splitlines() if l.startswith("REFUSED")]
                parts.append(f"{v} " + (f"stripped {COMPILE_FAILED}: {last_line(out, 'error:')}" if code == 2 else
                                        f"stripped: {len(refused)} refused ({refused[0]}...)" if refused else
                                        last_line(out, "stripped:")))
                verdict = "FAIL" if code else verdict
            if why and verdict != "FAIL":
                verdict = "SKIP"  # a version left out is said, even when the others pass
            summary = "; ".join(parts + ([why] if why else []))
        elif name == "proof":
            if not digests or not digests.is_file():
                verdict, summary = "FAIL", f"no digest file {digests} (the proofs cannot be read: not fresh)"
            else:
                code, out = run(name, [py, "tools/decomp_progress.py", game, "--proof", "--require-fresh",
                                       "--proof-file", str(digests), "--json"])
                good, summary = proof_verdict(out.split("\n--- stderr ---\n")[0], versions)
                verdict = "PASS" if good and code == 0 else "FAIL"
        elif name == "closure":
            code, out = run(name, [py, str(tests / "test_call_closure.py"), "--root", root, "--data", str(bench)],
                            cwd=str(bench))
            verdict = "PASS" if code == 0 else "FAIL"
            summary = last_line(out, "PASS", "FAIL", "/")
        elif name == "group-heads":
            have = [v for v in versions if (tc.ROOT / "generated" / game / v / "recomp").is_dir()]
            missing = [v for v in versions if v not in have]
            if missing:
                verdict = "SKIP"
                summary = (f"no generated/{game}/<ID>/recomp for {', '.join(missing)} in this checkout (output of "
                           f"tools/build.py, never started here)")
            if have:
                code, out = run(name, [py, str(tests / "check_group_heads.py"), "--root", root, "--versions",
                                       ",".join(have)], cwd=str(bench))
                verdict = "FAIL" if code else ("SKIP" if missing else "PASS")
                per = [l.split(" -> ")[0].strip() for l in out.splitlines() if "call-site disagreements" in l]
                summary = ("; ".join(per) or last_line(out, "PASS", "FAIL")) + (
                    f"; {summary}" if missing else "")
        elif name == "selftest":
            code, out = run(name, [py, str(tests / "run_oracle_selftest.py"), "--root", root], cwd=str(bench))
            verdict = "PASS" if code == 0 else "FAIL"
            summary = last_line(out, "PASS", "FAIL", "/")
        seconds = time.monotonic() - start
        print(f"{verdict:4} {name:14} {summary}  [{seconds:.0f} s]", flush=True)
        results.append((name, verdict))
        if verdict == "FAIL":
            failed = True
            if not ns.keep_going:
                break
    skipped = [n for n, v in results if v == "SKIP"]
    print(f"{'FAILED' if failed else 'passed'}: {sum(v == 'PASS' for _, v in results)} passed, "
          f"{sum(v == 'FAIL' for _, v in results)} failed, {len(skipped)} skipped"
          f"{' (' + ', '.join(skipped) + ')' if skipped else ''}, {len(chosen) - len(results)} not run; "
          f"versions {', '.join(versions)}; full outputs in {logs}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
