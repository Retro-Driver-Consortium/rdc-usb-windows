"""Move the function-driver class pin (and optionally both core pins) in one step.

  python -I -B scripts/class-pin-move.py --windows <checkout> --function <FD repo> [--commit <FD commit>] [--core <core repo> --core-commit <commit>]

--commit defaults to the head of the FD repo's current branch and must hold
releases/MANIFEST.md for the release version of this checkout. The step edits
src/wdm/class.commit, scripts/class-release-files.sha256 (pin, release header and
per-file hashes from that MANIFEST), $script:ClassReleaseDate in scripts/driverver.ps1,
Setup's four or five trust digests and their arrival row, as release-cut's
-BumpClassPin does, then refreshes the arrival manifests and runs the checks that
read the pin. With --core-commit it also moves src/wdm/core.commit and
src/wdm/ehci/core.commit. It writes the files only; the commit is the caller's.
"""

import argparse
from pathlib import Path
import re
import runpy
import subprocess
import sys
from types import SimpleNamespace

HERE = Path(__file__).resolve().parent
RUN = runpy.run_path(str(HERE / "cut-run.py"), run_name="cut_run_module")
git, require, read_pin = RUN["git"], RUN["require"], RUN["read_pin"]
PIN_PATHS, bump, inventory_at = RUN["PIN_PATHS"], RUN["bump"], RUN["inventory_at"]


def full(repo, rev):
    return git(repo, "rev-parse", "--verify", rev + "^{commit}")


def powershell(script, *args):
    code = subprocess.run(["powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
                           str(HERE / script), *map(str, args)], check=False).returncode
    require(code == 0, f"{script} exited {code}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--windows", type=Path, default=HERE.parent)
    parser.add_argument("--function", type=Path, required=True)
    parser.add_argument("--commit")
    parser.add_argument("--core", type=Path)
    parser.add_argument("--core-commit")
    args = parser.parse_args()
    root, fd = args.windows.resolve(), args.function.resolve()
    require(bool(args.core) == bool(args.core_commit), "--core and --core-commit go together")
    require(not git(root, "status", "--porcelain", "--untracked-files=no"), f"{root} has uncommitted changes")
    version = re.search(r"VERSION_MAJOR (\d+)\D+VERSION_MINOR (\d+)\D+VERSION_PATCH (\d+)\D+VERSION_BUILD (\d+)",
                        (root / "src/include/rdcu_version.h").read_text(encoding="ascii"), re.S)
    require(version, "src/include/rdcu_version.h: version not found")
    version = ".".join(version.groups())
    commit = full(fd, args.commit or "HEAD")
    manifest = git(fd, "show", f"{commit}:releases/MANIFEST.md")
    release = re.search(r"(?m)^## Release .+ \(([0-9.]+)\), \d{4}-\d\d-\d\d\s*$", manifest)
    require(release and release[1] == version,
            f"FD {commit}: releases/MANIFEST.md names release {release and release[1]}, this checkout is {version}")
    pins = {key: read_pin(root, key) for key in PIN_PATHS}
    old = dict(pins)
    pins["function"] = commit
    if args.core_commit:
        pins["core"] = pins["ehci"] = full(args.core, args.core_commit)
    ns = SimpleNamespace(bump_class_pin=True, bump_core_pins=bool(args.core_commit))
    bump(root, fd, pins, ns)
    require({key: read_pin(root, key) for key in PIN_PATHS} == pins, "written pins differ from the proposal")
    for key in PIN_PATHS:
        print(f"{PIN_PATHS[key]}: {old[key]} -> {pins[key]}")
    inventory_at(root, fd, pins["function"])
    powershell("refresh-arrival-sha.ps1", "-Root", root)
    powershell("check-arrival-sha.ps1", "-Root", root)
    powershell("check-driverver.ps1", "-Root", root, "-Source")
    print(git(root, "diff", "--stat"))
    print(f"pin moved to {commit}; review, run the host tests, commit")


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
