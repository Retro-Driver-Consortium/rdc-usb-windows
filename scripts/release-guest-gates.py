"""Run the release guest gates on the signed ZIP of a finished real cut.

Roadmap tasks 13.15 and 13.17. The stress, upgrade and install suites (tests/guests)
install the signed release download in emulator guests through guestq, in parallel.
Their evidence is gathered as <evidence>/<suite> and recorded against the cut with
release-cut.py record-gates, which writes the install legs record into the release
record. The exit code is 0 only when every required leg passed on that exact ZIP.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import re
import runpy
import shutil
import subprocess
import sys
import time

HERE = Path(__file__).resolve().parent
CUT = runpy.run_path(str(HERE / "release-cut.py"))
PACK = CUT["PACK"]
SUITES = ("stress", "upgrade", "install")
# The upgrade suite's native legs need the previous release; the release makes them blocking.
NATIVE_UPGRADE = ("98se-upg", "98se-uas", "xp-upg", "7x64-uas", "10x64-restage")
PASSING = ("PASS", "FLAKE-PASS")
ROUND = re.compile(r"[A-Za-z0-9][A-Za-z0-9_-]{0,39}")


class GateError(Exception):
    pass


def require(condition, message):
    if not condition:
        raise GateError(message)


def previous_manifest_digest(archive):
    """SHA-256 of the previous release ZIP's SHA256.TXT, found the way release-cut.py record-gates finds it:
    exactly one root entry of that name (any case), line ends taken as LF."""
    import hashlib
    import zipfile
    with zipfile.ZipFile(archive) as zf:
        names = [name for name in zf.namelist() if name.lower() == "sha256.txt"]
        require(len(names) == 1, f"{archive.name}: expected one root SHA256.TXT")
        return hashlib.sha256(zf.read(names[0]).replace(b"\r\n", b"\n")).hexdigest()


def cut_downloads(out, meta):
    try:
        version = CUT["cut_version"](meta)
    except ValueError as error:
        raise GateError(str(error)) from error
    return [out / "downloads" / name for name in PACK["download_files"](version)]


def load_cut(out, rehearsal=False):
    meta = CUT["load_meta"](out)
    archive, *sidecars_and_images = cut_downloads(out, meta)
    require(archive.is_file(), f"The cut has no signed download {archive}")
    if rehearsal:
        # A dry-run cut signed with the test key: the guests run, nothing is recorded.
        require(meta["sign"] == "Test" and meta["dry_run"],
                "A rehearsal needs a dry-run cut signed with the test key")
    else:
        require(not meta["dry_run"] and meta["sign"] != "None",
                "Guest gates run on the signed ZIP of a real cut (a dry run has none to record)")
        require(meta.get("gates") == "GATES PENDING", f"The cut's gates are {meta.get('gates')}, not pending")
    if len(sidecars_and_images) > 1:
        for path in sidecars_and_images:
            require(path.is_file() and path.stat().st_size, f"The cut has no complete signed download: {path}")
    payload = Path(meta["root"]) / "out/dl/base/release"
    require(payload.is_dir(), f"The unsigned base download {payload} is missing")
    return meta, archive, payload


def gate_command(root, suite, mode, python=None):
    return [python or sys.executable, "-B", "-I", str(root / "tests/guests" / suite / "gate.py"), mode]


def plan_legs(root, suite, archive, work, previous=None, python=None):
    """The legs a suite selects by default (plan.json), plus the native upgrade legs when a previous exists."""
    out = work / f"plan-{suite}"
    command = gate_command(root, suite, "plan", python) + ["--candidate", str(archive), "--out", str(out)]
    done = subprocess.run(command, capture_output=True, text=True, check=False)
    require(done.returncode == 0, f"{suite} plan failed: {done.stdout[-400:]} {done.stderr[-400:]}")
    plan = json.loads((out / "plan.json").read_text(encoding="utf-8-sig"))
    ids = [leg["id"] for leg in plan["legs"]]
    if suite == "upgrade" and previous:
        ids += [leg for leg in NATIVE_UPGRADE if leg not in ids]
    return ids


def route_places(places, planned):
    """Give each LEG=PLACEMENT override to the one suite that plans that leg."""
    routed = {suite: [] for suite in planned}
    for place in places:
        # SUITE:LEG=PLACEMENT names the suite when a leg id is in two of them (98se-uas).
        qualified, _, rest = place.partition(":")
        suite, place = (qualified, rest) if rest and qualified in planned else (None, place)
        leg = place.split("=", 1)[0]
        owners = [name for name, ids in planned.items() if leg in ids and suite in (None, name)]
        require(len(owners) == 1,
                f"--place {place}: leg {leg} is in {len(owners)} suites, not one (write SUITE:LEG=PLACEMENT)")
        routed[owners[0]].append(place)
    return routed


def suite_arguments(args, meta, archive, payload, suite, work, python=None, places=()):
    root = Path(meta["root"])
    out = work / suite
    round_name = f"{args.round_prefix}-{suite}"
    require(ROUND.fullmatch(round_name), f"Round name {round_name} is not 1 to 40 letters, digits, _ or -")
    command = gate_command(root, suite, "run", python) + [
        "--candidate", str(archive), "--candidate-commit", meta["commit"],
        "--unsigned-payload", str(payload), "--out", str(out), "--site", str(args.site),
        "--queue", str(args.queue), "--round", round_name, "--owner", args.owner,
        "--release-blocking", "--max-hours", str(args.max_hours)]
    if args.suite_legs.get(suite):
        command += ["--legs", ",".join(args.suite_legs[suite])]
        if args.previous and suite == "upgrade":
            command += ["--previous", str(args.previous)]
    elif suite == "upgrade" and args.previous:
        legs = plan_legs(root, suite, archive, work, args.previous, python)
        command += ["--previous", str(args.previous), "--legs", ",".join(legs)]
    elif suite == "upgrade":
        # No previous release: the bridge legs alone, as the plain suite selects them.
        pass
    if places:
        # The shared parser keeps the last --place option, so the overrides go in one.
        command += ["--place", ",".join(places)]
    return command, out


def read_verdict(out):
    path = out / "verdict.json"
    require(path.is_file(), f"No verdict.json in {out}")
    return json.loads(path.read_text(encoding="utf-8-sig"))


def judge_suite(suite, verdict, previous, selected=None):
    """Return the failures of one suite's verdict: the suite decision and, for upgrade, the native legs.

    With `selected` (a rehearsal) only those legs are judged: each must PASS."""
    problems = []
    if selected:
        rows = {leg["id"]: leg for leg in verdict.get("legs", [])}
        for leg in selected:
            state = rows.get(leg, {}).get("verdict", "missing")
            if state not in PASSING:
                problems.append(f"{suite}: selected leg {leg} {state}")
        return problems
    if verdict.get("verdict") != "PASS":
        problems.append(f"{suite}: suite verdict {verdict.get('verdict')}")
    if suite == "upgrade" and previous:
        rows = {leg["id"]: leg for leg in verdict.get("legs", [])}
        for leg in NATIVE_UPGRADE:
            state = rows.get(leg, {}).get("verdict", "missing")
            if state not in PASSING:
                problems.append(f"{suite}: native leg {leg} {state}")
    return problems


def run_suite(command, out, log):
    out.parent.mkdir(parents=True, exist_ok=True)
    started = time.monotonic()
    with log.open("w", encoding="utf-8") as stream:
        stream.write(" ".join(command) + "\n")
        stream.flush()
        code = subprocess.run(command, stdout=stream, stderr=subprocess.STDOUT, check=False).returncode
    return code, time.monotonic() - started


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True, help="the finished real cut's output folder")
    parser.add_argument("--site", type=Path, required=True)
    parser.add_argument("--queue", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, help="default <out>/gate-evidence (must not exist)")
    parser.add_argument("--work", type=Path, help="default <out>/guest-gates (must not exist)")
    parser.add_argument("--round-prefix", help="default rel-<commit8>; one round per suite")
    parser.add_argument("--owner", default="relgates")
    parser.add_argument("--previous", type=Path, help="the previous release ZIP: adds the native upgrade legs")
    parser.add_argument("--max-hours", type=float, default=12)
    parser.add_argument("--place", action="append", default=[], metavar="LEG=PLACEMENT")
    parser.add_argument("--suites", default=",".join(SUITES))
    parser.add_argument("--rehearsal", action="store_true",
                        help="accept a dry-run cut signed with the test key; judge only the --suite-legs "
                             "legs; record nothing")
    parser.add_argument("--suite-legs", dest="suite_legs_list", action="append", default=[],
                        metavar="SUITE=LEG[,LEG]",
                        help="select these legs of a suite instead of its default selection")
    parser.add_argument("--gate-root", type=Path,
                        help="rehearsal only: take the suites from this checkout instead of the cut's candidate")
    parser.add_argument("--plan-only", action="store_true",
                        help="plan every suite on the ZIP and stop: no guest is queued, nothing is recorded")
    parser.add_argument("--no-record", action="store_true", help="collect evidence but skip record-gates")
    args = parser.parse_args(argv)
    out = args.out.resolve()
    args.site, args.queue = args.site.resolve(), args.queue.resolve()
    suites = [suite for suite in args.suites.split(",") if suite]
    args.suite_legs = {}
    for item in args.suite_legs_list:
        name, _, ids = item.partition("=")
        require(name in SUITES and ids, f"--suite-legs {item}: expected SUITE=LEG[,LEG]")
        require(name in suites, f"--suite-legs {item}: {name} is not in --suites")
        selected = [leg for leg in ids.split(",") if leg]
        require(selected and name not in args.suite_legs, f"--suite-legs {item}: no legs, or the suite is repeated")
        args.suite_legs[name] = selected
    require(not args.suite_legs or args.rehearsal, "--suite-legs is for a --rehearsal")
    require(suites and set(suites) <= set(SUITES), f"--suites must name some of {', '.join(SUITES)}")
    if args.previous:
        args.previous = args.previous.resolve()
        require(args.previous.is_file(), f"Previous release {args.previous} is missing")
    if args.plan_only:
        meta = CUT["load_meta"](out)
        archive = cut_downloads(out, meta)[0]
        payload = Path(meta["root"]) / "out/dl/base/release"
    else:
        meta, archive, payload = load_cut(out, args.rehearsal)
        require(args.rehearsal or set(suites) == set(SUITES), "A recorded cut needs all three suites")
    if not args.plan_only and not args.rehearsal:
        require(args.previous or not meta.get("previous"),
                f"The cut names the previous release {Path(meta.get('previous') or '-').name}: "
                "pass its ZIP with --previous so the native upgrade legs run")
    if args.previous and meta.get("previous_manifest"):
        # Before any guest is queued: the ZIP is the release the cut compared with.
        require(previous_manifest_digest(args.previous) == meta["previous_manifest"],
                f"{args.previous.name}: its SHA256.TXT is not the previous release's manifest the cut pinned")
    require(not (args.plan_only and args.suite_legs), "--suite-legs does not apply to --plan-only")
    args.round_prefix = args.round_prefix or f"rel-{meta['commit'][:8]}"
    if args.rehearsal and not args.round_prefix.startswith("rh-"):
        args.round_prefix = "rh-" + args.round_prefix  # the recorder refuses evidence of an rh-* round
    require(args.rehearsal or not args.round_prefix.startswith("rh-"), "rh-* round names are for rehearsals")
    work = (args.work or out / "guest-gates").resolve()
    evidence = (args.evidence or out / "gate-evidence").resolve()
    require(not work.exists() and not evidence.exists(), "The work and evidence folders must not exist")
    work.mkdir(parents=True)
    root = Path(meta["root"])
    if args.gate_root:
        require(args.rehearsal, "--gate-root is for a --rehearsal")
        root = args.gate_root.resolve()
        meta = dict(meta, root=str(root))
    report = work / "GUEST-GATES-REPORT.txt"
    started = time.monotonic()

    if args.plan_only:
        for suite in suites:
            ids = plan_legs(root, suite, archive, work, args.previous)
            print(f"{suite}: {len(ids)} legs planned: {', '.join(ids)}")
        return 0

    planned = {suite: args.suite_legs.get(suite) or plan_legs(root, suite, archive, work, args.previous)
               for suite in suites}
    routed = route_places(args.place, planned)
    jobs = {}
    for suite in suites:
        jobs[suite] = suite_arguments(args, meta, archive, payload, suite, work, places=routed[suite])
    with ThreadPoolExecutor(max_workers=len(suites)) as pool:
        futures = {suite: pool.submit(run_suite, command, folder, work / f"{suite}.log")
                   for suite, (command, folder) in jobs.items()}
        results = {suite: future.result() for suite, future in futures.items()}

    if args.rehearsal:
        # Mark the raw evidence first: whatever copies it later carries the marker with it.
        for suite in suites:
            folder = jobs[suite][1] / "evidence"
            if folder.is_dir():
                (folder / "REHEARSAL.txt").write_text(
                    "Rehearsal evidence from a dry-run cut. It cannot be recorded against a release.\n",
                    encoding="ascii")
    problems, lines = [], []
    for suite in suites:
        code, seconds = results[suite]
        folder = jobs[suite][1]
        try:
            verdict = read_verdict(folder)
            found = judge_suite(suite, verdict, args.previous, args.suite_legs.get(suite))
            state = verdict.get("verdict")
            if code != 0 and not (args.suite_legs.get(suite) and code in (1, 2)):
                found.append(f"{suite}: the gate exited {code} although the verdict reads {state}")
        except (GateError, ValueError) as error:
            found, state = [f"{suite}: {error}"], "NO VERDICT"
        problems += found
        lines.append(f"{suite} {state} exit {code} {seconds:.0f}s {folder}")
    lines.append(f"gate-wall {time.monotonic() - started:.0f}s")
    report.write_text("\n".join(lines) + "\n", encoding="ascii")
    print("\n".join(lines))
    if problems:
        print("Guest gates failed: recut after the fix. The raw evidence stays under " + str(work)
              + "\n" + "\n".join(problems), file=sys.stderr)
        return 1
    evidence.mkdir(parents=True)
    for suite in suites:
        shutil.copytree(jobs[suite][1] / "evidence", evidence / suite)
    if args.rehearsal:
        # release-cut.py record-gates refuses an evidence folder carrying this marker.
        for folder in (evidence, *(evidence / suite for suite in suites)):
            (folder / "REHEARSAL.txt").write_text(
                "Rehearsal evidence from a dry-run cut. It cannot be recorded against a release.\n",
                encoding="ascii")
    if args.no_record or args.rehearsal:
        return 0
    done = subprocess.run([sys.executable, "-I", "-B", str(HERE / "release-cut.py"), "record-gates",
                           "--out", str(out), "--gate-evidence", str(evidence)], check=False)
    return done.returncode


if __name__ == "__main__":
    try:
        sys.exit(main())
    except GateError as error:
        print(f"release-guest-gates: {error}", file=sys.stderr)
        sys.exit(3)
