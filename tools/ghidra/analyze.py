"""Headless Ghidra analysis (analyzeHeadless) of a GameCube game described by `games/<game>/game.toml`.

Usage:
  py -3 tools/ghidra/analyze.py <game> [--version ID] import [--force] [--map auto|none|<path>] [--rels]
                                                         [--sda auto|none|R13,R2]
  py -3 tools/ghidra/analyze.py <game> [--version ID] export          # re-exports functions and registers
  py -3 tools/ghidra/analyze.py <game> [--version ID] attest [--dol file] [--language id]
  py -3 tools/ghidra/analyze.py <game> [--version ID] dump <target>... [-o file]
  py -3 tools/ghidra/analyze.py <game> [--version ID] script [--rels] <Script.java> [args...]

Ghidra project: `generated/<game>/<ID>/ghidra/<ID>.gpr`, program `/main.dol`
(and `/rels/<module>.rel` with `--rels`: the GameCube loader then puts the DOL and every REL of
the folder into a single program, the RELs following the end of the DOL).
Outputs: `generated/<game>/<ID>/ghidra/out/` (ignored by Git: contains information taken from the game).
  functions.tsv: functions (entry, size, name, callees); mmio.tsv: accesses to the hardware registers
  and to the OS low globals; disasm.txt: disassemblies requested by `dump`; attest.tsv: attestation of the program
  (below).

Provenance (tools/ghidra_provenance.py): every Ghidra run also runs AttestImage.java, which compares each loaded block
with the DOL, then the entry point and the language. Files written by the run's scripts then start with a header made
from what that attestation observed (DOL and map hashes, Ghidra and extension versions, language), and the readers
refuse one that does not match their version. A run whose attestation fails exits with 1 and its header says so.
Only files named on the command line can get the header: a `script` that picks its own output path does not.

Technical choices (see notes/decisions.md):
  - Ghidra scripts in Java (`tools/ghidra/scripts/`): Ghidra 12.1 compiles them itself in headless mode;
    Jython is now only shipped as an optional extension and PyGhidra requires installing
    `pyghidra` + JPype in a Python environment, which the Java version avoids;
  - "GameCubeLoader" loader (Cuyler36 extension) forced, with `-loader-autoloadMaps false`
    (otherwise a "Load Symbols?" dialog box blocks the import);
  - `stdin` closed: no prompt can wait for an answer;
  - small-data bases r13 and r2 set before analysis (`import --sda`, default `[rea] sda` of game.toml, else `auto`:
    the boot code scan of tools/dol2elf.py) by SetSmallDataBases.java over every executable block, DOL and RELs.
    These are the values the REA route (tools/rea.py) gives Ghidra, so both see d(r13)/d(r2) at the same addresses.
    The extension's own "(GameCube/Wii) Program Analyzer" does not leave them set in our projects
    (notes/passations/pyghidra-trial.md). `--sda none` sets nothing (projects made before this option).
"""

from __future__ import annotations

import argparse
import functools
import shutil
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import dol2elf  # noqa: E402
import ghidra_provenance as gp  # noqa: E402
import toolchain as tc  # noqa: E402

SCRIPTS = Path(__file__).resolve().parent / "scripts"
LOADER_ARGS = ["-loader", "GameCubeLoader", "-loader-autoloadMaps", "false"]
ATTEST: dict = {}  # filled by main(): version, dol, language, rel_dir, out


def version_of(game: dict, requested: str | None) -> str:
    vid = requested or game["game"]["default_version"]
    known = [v["game_id"] for v in game.get("versions", [])]
    if vid not in known:
        sys.exit(f"unknown version {vid} (known: {', '.join(known)})")
    return vid


def paths(slug: str, vid: str, game: dict) -> dict:
    base = tc.GENERATED / slug / vid
    code = game.get("code", {})
    return {
        "base": base,
        "disc": base / "disc",
        "dol": base / "disc" / code.get("dol", "sys/main.dol"),
        "rel_dir": base / "disc" / code.get("rel_dir", "rel"),
        "project_dir": base / "ghidra",
        "out": base / "ghidra" / "out",
        "stage": base / "ghidra" / "stage-rels",
    }


def default_map(game: dict, vid: str) -> Path | None:
    sym = game.get("symbols", {})
    rel = sym.get("map_dir", "symbols")
    candidate = game["_dir"] / rel / f"{vid}.map"
    return candidate if candidate.exists() else None


def small_data_args(ns, game: dict, dol: Path) -> list:
    """-preScript SetSmallDataBases.java r13 r2, from `--sda` or `[rea] sda` (auto: tools/dol2elf.py boot scan)."""
    mode = dol2elf.parse_sda(ns.sda or game.get("rea", {}).get("sda", "auto"))
    if mode == "none":
        return []
    if mode == "auto":
        found = dol2elf.find_sda_bases(dol2elf.DolImage(dol.read_bytes()))
        if set(found) != {2, 13}:
            sys.exit(f"small-data bases not found in the boot code of {dol} (found: {found}); "
                     "give them with --sda R13,R2, or --sda none")
        r13, r2 = found[13], found[2]
    else:
        r13, r2 = mode
    print(f"small-data bases: r13 = {r13:#010x}, r2 = {r2:#010x}")
    return ["-preScript", "SetSmallDataBases.java", f"{r13:08X}", f"{r2:08X}"]


def script_outputs(args: list, started: float) -> list[Path]:
    """Text files named among the arguments of the post-scripts and written since `started`."""
    out = []
    if "-postScript" in args:
        for a in args[args.index("-postScript"):]:
            path = Path(a)
            if path.suffix in (".tsv", ".txt") and path.is_file() and path.stat().st_mtime >= started:
                out.append(path)
    return out


def attested(run):
    """Adds the attestation to a Ghidra run, then stamps what the run wrote with what the attestation observed."""
    @functools.wraps(run)
    def wrapper(project_dir: Path, project: str, args: list, log: Path) -> int:
        rels = project.endswith("/rels")
        report = ATTEST["out"] / ("attest-rels.tsv" if rels else "attest.tsv")
        report.unlink(missing_ok=True)
        attest = ["-postScript", "AttestImage.java", ATTEST["dol"], ATTEST["language"], report]
        at = args.index("-postScript") if "-postScript" in args else len(args)
        started = time.time()
        rc = run(project_dir, project, [*args[:at], *attest, *args[at:]], log)
        if rc != 0:
            return rc
        found = gp.read_report(report)
        if found is None:
            print(f"attestation: no report ({report}): see {log}", file=sys.stderr)
            return 1
        print(f"attestation: {found['result']} ({len(found['blocks'])} blocks, language {found.get('language')})")
        for failure in found["failures"]:
            print(f"  {failure}", file=sys.stderr)
        extra = {"rels_sha256": gp.files_sha256(list(ATTEST["rel_dir"].glob("*.rel")))} if rels else None
        lines = gp.header(found, ATTEST["version"], extra)
        for path in script_outputs(args, started):
            gp.stamp(path, lines)
        return 0 if found["result"] == "pass" else 1
    return wrapper


@attested
def headless(project_dir: Path, project: str, args: list, log: Path) -> int:
    exe = tc.find_ghidra_headless()
    if not exe:
        sys.exit("analyzeHeadless not found (run tools/bootstrap.py --only ghidra)")
    project_dir.mkdir(parents=True, exist_ok=True)
    cmd = [str(exe), str(project_dir), project, *[str(a) for a in args]]
    print("+", " ".join(f'"{c}"' if " " in c else c for c in cmd), flush=True)
    log.parent.mkdir(parents=True, exist_ok=True)
    with log.open("w", encoding="utf-8", errors="replace") as f:
        proc = subprocess.run(cmd, stdin=subprocess.DEVNULL, stdout=f, stderr=subprocess.STDOUT)
    text = log.read_text(encoding="utf-8", errors="replace")
    # Useful summary: report lines, error lines and script outputs.
    for line in text.splitlines():
        if any(k in line for k in ("REPORT", "ERROR", "Exception", "ApplySymbolMap", "ExportFunctions",
                                   "ExportMmioRefs", "ExportJumpTables", "DumpDisasm", "SCRIPT")):
            print("  " + line.strip())
    if "ERROR" in text and "Abort" in text:
        return 1
    return proc.returncode


def program_exists(project_dir: Path, project: str) -> bool:
    # The project exists and contains at least one program file.
    rep = project_dir / f"{project}.rep" / "idata"
    return (project_dir / f"{project}.gpr").exists() and rep.exists() and any(rep.rglob("*.prp"))


def post_exports(out: Path) -> list:
    return ["-postScript", "ExportFunctions.java", out / "functions.tsv",
            "-postScript", "ExportMmioRefs.java", out / "mmio.tsv"]


def cmd_import(ns, game, vid, p) -> int:
    project = vid
    map_path = None
    if ns.map == "auto":
        map_path = default_map(game, vid)
    elif ns.map != "none":
        map_path = Path(ns.map).resolve()
    if program_exists(p["project_dir"], project) and not ns.force:
        print(f"project already present: {p['project_dir'] / (project + '.gpr')} (use --force to import again)")
    else:
        if not p["dol"].exists():
            sys.exit(f"DOL missing: {p['dol']} (run tools/extract.py {ns.game} --version {vid} first)")
        args = ["-import", p["dol"], "-overwrite", *LOADER_ARGS, "-scriptPath", SCRIPTS]
        if map_path:
            print(f"symbol map: {map_path}")
            args += ["-preScript", "ApplySymbolMap.java", map_path]
        args += small_data_args(ns, game, p["dol"])
        args += post_exports(p["out"])
        rc = headless(p["project_dir"], project, args, p["out"] / "import.log")
        if rc != 0:
            return rc
    if ns.rels:
        return import_rels(ns, game, p, project, map_path)
    return 0


def import_rels(ns, game, p, project, map_path: Path | None) -> int:
    """Imports the DOL + every REL into a single program `/rels/<first>.rel`."""
    rels = sorted(p["rel_dir"].glob("*.rel"))
    if not rels:
        print(f"no REL in {p['rel_dir']}")
        return 0
    stage = p["stage"]
    if stage.exists():
        shutil.rmtree(stage)
    stage.mkdir(parents=True)
    # Local copy (in generated/, ignored by Git): the loader reads the neighbors of the imported file.
    shutil.copy2(p["dol"], stage / p["dol"].name)
    for r in rels:
        shutil.copy2(r, stage / r.name)
    args = ["-import", stage / rels[0].name, "-overwrite", *LOADER_ARGS, "-scriptPath", SCRIPTS]
    if map_path:
        # The DOL addresses are the same in this program: the DOL map applies as is.
        args += ["-preScript", "ApplySymbolMap.java", map_path]
    args += small_data_args(ns, game, p["dol"])
    args += ["-postScript", "ExportFunctions.java", p["out"] / "functions-rels.tsv"]
    return headless(p["project_dir"], f"{project}/rels", args, p["out"] / "import-rels.log")


def cmd_export(ns, game, vid, p) -> int:
    args = ["-process", "main.dol", "-noanalysis", "-readOnly", "-scriptPath", SCRIPTS, *post_exports(p["out"])]
    return headless(p["project_dir"], vid, args, p["out"] / "export.log")


def cmd_dump(ns, game, vid, p) -> int:
    out = Path(ns.output).resolve() if ns.output else p["out"] / "disasm.txt"
    args = ["-process", "main.dol", "-noanalysis", "-readOnly", "-scriptPath", SCRIPTS,
            "-postScript", "DumpDisasm.java", out, *ns.targets]
    rc = headless(p["project_dir"], vid, args, p["out"] / "dump.log")
    print(f"disassembly: {out}")
    return rc


def cmd_attest(ns, game, vid, p) -> int:
    """Attests the imported program, against another DOL or language if asked (controls of the check itself)."""
    if ns.dol:
        ATTEST["dol"] = Path(ns.dol).resolve()
    if ns.language:
        ATTEST["language"] = ns.language
    args = ["-process", "main.dol", "-noanalysis", "-readOnly", "-scriptPath", SCRIPTS]
    return headless(p["project_dir"], vid, args, p["out"] / "attest.log")


def cmd_script(ns, game, vid, p) -> int:
    extra = [a.replace("{out}", str(p["out"])) for a in ns.args]
    # --rels: the program of `import --rels`, named after the first REL.
    target = sorted(p["rel_dir"].glob("*.rel"))[0].name if ns.rels else "main.dol"
    args = ["-process", target, "-noanalysis", "-scriptPath", SCRIPTS]
    if ns.read_only:
        args.append("-readOnly")
    args += ["-postScript", ns.script, *extra]
    return headless(p["project_dir"], f"{vid}/rels" if ns.rels else vid, args, p["out"] / "script.log")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("game")
    ap.add_argument("--version")
    sub = ap.add_subparsers(dest="cmd")
    imp = sub.add_parser("import", help="imports and analyzes the DOL (default)")
    imp.add_argument("--force", action="store_true", help="imports again even if the project exists")
    imp.add_argument("--map", default="auto", help="auto (games/<game>/symbols/<ID>.map), none, or a path")
    imp.add_argument("--rels", action="store_true", help="also imports DOL + REL into /rels/")
    imp.add_argument("--sda", help="small-data bases set before analysis: auto (boot code scan), none, or R13,R2 "
                     "(default: [rea] sda of game.toml, else auto)")
    sub.add_parser("export", help="re-exports functions.tsv and mmio.tsv")
    att = sub.add_parser("attest", help="compares the imported program with the DOL")
    att.add_argument("--dol", help="another DOL to compare with")
    att.add_argument("--language", help="another expected language")
    dmp = sub.add_parser("dump", help="disassembles functions (address, name or start-end range)")
    dmp.add_argument("targets", nargs="+")
    dmp.add_argument("-o", "--output")
    scr = sub.add_parser("script", help="runs a script from tools/ghidra/scripts on the program")
    scr.add_argument("script")
    scr.add_argument("args", nargs=argparse.REMAINDER)
    scr.add_argument("--read-only", action="store_true")
    scr.add_argument("--rels", action="store_true", help="the DOL + REL program of `import --rels`")
    ns = ap.parse_args()
    if ns.cmd is None:
        ns = ap.parse_args(sys.argv[1:] + ["import"])
    game = tc.load_game(ns.game)
    vid = version_of(game, ns.version)
    p = paths(ns.game, vid, game)
    ATTEST.update(version=vid, dol=p["dol"], rel_dir=p["rel_dir"], out=p["out"],
                  language=game.get("rea", {}).get("language", "-"))
    handler = {"import": cmd_import, "export": cmd_export, "dump": cmd_dump, "attest": cmd_attest,
               "script": cmd_script}[ns.cmd]
    return handler(ns, game, vid, p)


if __name__ == "__main__":
    sys.exit(main())
