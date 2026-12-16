"""Run the NT installer host suites against altered copies in a runner stage.

Pass the directory made by run-host-tests.ps1 -CheckStage for test_ntinst
and test_ext_ntw. Run this script with Python and gcc in WSL.
"""
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys


VARIANTS = (
    ("promote-disabled", "test_ntinst", "disabled refused", (
        ("value > 3UL", "value > 4UL"),
    )),
    ("restore-administrator-value", "test_ntinst", "keep administrator's value", (
        ("type == 4UL && value == 1UL ?", "type == 4UL ?"),
    )),
    ("record-after-write", "test_ext_ntw", "prior Start on disk before writing system start", (
        ("if (!failed && action == NTI_HOST_PROMOTE) {",
         "if (!failed && action == NTI_HOST_PROMOTE) {\n"
         "        int early = host_start_write(1, &before, &promoted);"),
        ("!host_start_write(1, &before, &promoted))", "!early)"),
    )),
    ("overwrite-prior-on-repeat", "test_ext_ntw", "repeat keeps the first prior Start", (
        ("if (!failed && action == NTI_HOST_PROMOTE) {\n        if (prior == 0) {",
         "if (!failed && (action == NTI_HOST_PROMOTE || (enable && before == 1 && prior != 0))) {\n"
         "        if (prior == 0 || before == 1) {"),
    )),
    ("skip-console-release", "test_ext_ntw", "console opt-out restores the prior Start", (
        ("(release && !host_start_release(r, &released))", "(r->NoTbNet && !host_start_release(r, &released))"),
    )),
    ("skip-rollback", "test_ext_ntw", "rollback on final save failure", (
        ("if (promoted && !host_start_write(before, NULL, &restored)) {",
         "if (0 && promoted && !host_start_write(before, NULL, &restored)) {"),
    )),
)


def run_variant(stage, work, variant):
    name, suite, expected, edits = variant
    directory = work / name
    directory.mkdir(exist_ok=True)
    tests = stage / "test"
    installer = stage / "installer"
    pure = installer / "rdcu_inst_nt.c"
    test_source = tests / (suite + ".c")
    if suite == "test_ntinst":
        original = pure
        pure = directory / pure.name
        sources = []
    else:
        original = tests / "ext_ntw_body.h"
        test_source = Path(shutil.copyfile(test_source, directory / test_source.name))
        sources = [installer / filename for filename in
                   ("rdcu_inst_ext.c", "rdcu_inst_stk.c", "rdcu_inst_wwdm.c")]
    mutant = directory / original.name
    source = original.read_text(encoding="ascii")
    for old, new in edits:
        if source.count(old) != 1:
            raise RuntimeError(f"{name}: expected exactly one mutation site for {old!r}")
        source = source.replace(old, new)
    mutant.write_bytes(source.replace("\n", "\r\n").encode("ascii"))

    binary = directory / suite
    env = dict(os.environ, TMPDIR=str(work), LC_ALL="C")
    command = [
        "gcc", "-m32", "-std=c89", "-DXHCI_HOST_TEST", "-D__stdcall=",
        "-D_POSIX_C_SOURCE=200809L", "-include", "strings.h",
        "-D_stricmp=strcasecmp", "-D_snprintf=snprintf", "-D_vsnprintf=vsnprintf",
        "-I", str(tests), "-I", str(installer), "-I", str(stage / "include"),
        str(test_source), str(pure), str(installer / "rdcu_inst_core.c"),
        *map(str, sources), "-o", str(binary),
    ]
    build = subprocess.run(command, cwd=tests, env=env, capture_output=True, text=True)
    (directory / "build.log").write_text(build.stdout + build.stderr, encoding="ascii")
    if build.returncode != 0:
        raise RuntimeError(f"{name}: mutant failed to build. See {directory / 'build.log'}")

    run = subprocess.run([str(binary)], cwd=tests, env=env, capture_output=True, text=True)
    output = run.stdout + run.stderr
    (directory / "run.log").write_text(output, encoding="ascii")
    if run.returncode != 1 or not any(line.startswith("FAIL ") and expected in line
                                      for line in output.splitlines()):
        raise RuntimeError(f"{name}: expected test failure. See {directory / 'run.log'}")
    result = re.search(r"\d+ checks, [1-9]\d* failures", output)
    if result is None:
        raise RuntimeError(f"{name}: no failure count")
    print(f"{name}: rejected ({result[0]})")


def main():
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    stage = Path(sys.argv[1]).resolve()
    work = stage / "nt-host-start-mutations"
    work.mkdir(exist_ok=True)
    for variant in VARIANTS:
        run_variant(stage, work, variant)
    print(f"{len(VARIANTS)} altered copies rejected.")


if __name__ == "__main__":
    main()
