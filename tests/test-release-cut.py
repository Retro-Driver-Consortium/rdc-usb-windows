"""Exercise the release cut without a compiler, signing key or guest."""

import argparse
from contextlib import redirect_stdout
from datetime import date
from hashlib import sha256
from io import StringIO
import json
import os
from pathlib import Path
import re
import runpy
import shutil
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import Mock, patch
from zipfile import ZipFile

SCRIPTS = Path(__file__).resolve().parents[1] / "scripts"
CUT = runpy.run_path(str(SCRIPTS / "release-cut.py"))
BUILD = CUT["BUILD"]
PACK = CUT["PACK"]
PS = CUT["PS"]
WORK = None
FLOPPY = runpy.run_path(str(SCRIPTS / "check-f6-oem.py"))["fixture_floppy"]


def floppy_members(files, version):
    images = {}
    for family, name in PACK["f6_image_names"](version).items():
        selected = {"txtsetup.oem", "rdcuxhci.sys", "rdcuxhci.inf"}
        selected.add("rdcuhlpr.sys" if family == "nt-x86" else "rdcuxhci.cat")
        payload = {name.lower().split("/")[1]: data for name, data in files.items()
                   if name.lower().startswith(family + "/")
                   and name.lower().split("/")[-1] in selected}
        images[name] = FLOPPY(payload)
    return images


class CutTests(unittest.TestCase):
    def setUp(self):
        self.temp = TemporaryDirectory(dir=WORK)
        self.addCleanup(self.temp.cleanup)
        self.work = Path(self.temp.name)

    def test_worker_budget_peak(self):
        import threading
        import time
        for total in (1, 2, 5, 16, 64):
            for extra_core in (False, True):
                budget = CUT["worker_budget"](total, extra_core)
                names = ["shipped-build", "source-checks", "check-self-tests", "scheduler-fixtures", "windows-host", "core-host"]
                if extra_core:
                    names.append("ehci-core-host")
                weights = budget["weights"]
                self.assertTrue(all(1 <= weights[name] <= total for name in names))
                lock = threading.Lock()
                state = {"now": 0, "peak": 0}

                def work(job):
                    with lock:
                        state["now"] += weights[job[0]]
                        state["peak"] = max(state["peak"], state["now"])
                    time.sleep(0.05)
                    with lock:
                        state["now"] -= weights[job[0]]

                CUT["run_weighted"]([(name, None, None) for name in names], weights, total, work, lambda *_: None)
                self.assertLessEqual(state["peak"], total, (total, extra_core, weights))
                if total >= 64:
                    # a large budget runs the jobs together and the shares add up to the budget at most
                    self.assertLessEqual(sum(weights[name] for name in names), total)

    def test_scheduler_fixtures_have_logs_of_their_own_and_stay_in_their_share(self):
        import threading
        import time
        runner = CUT["run_scheduler_fixtures"]
        root = self.work / "root"
        (root / "tests").mkdir(parents=True)
        (root / "tests/test-stepsched.ps1").write_text("x", encoding="ascii")
        seen = []

        def fake(rc_second):
            def run(argv, cwd, log, env):
                seen.append((list(map(str, argv)), Path(log)))
                Path(log).write_text(f"log of {Path(log).stem}\n", encoding="ascii")
                return rc_second if len(seen) == 2 else 0
            return run

        out = self.work / "cut"
        (out / "logs").mkdir(parents=True)
        log = out / "logs/scheduler-fixtures.log"
        runner(root, out, log, {}, 6, run=fake(0))
        self.assertEqual(len(seen), 2)
        self.assertEqual(len({str(entry[1]) for entry in seen}), 2, "each command has a log of its own")
        for argv, part in seen:
            self.assertEqual(part.read_text(encoding="ascii"), f"log of {part.stem}\n")
        first, second = seen[0][0], seen[1][0]
        self.assertEqual(first[first.index("-Workers") + 1], "6")
        self.assertTrue(any(a.endswith("test-stepsched.ps1") for a in first))
        self.assertEqual(second[second.index("-Shard") + 1], "5/100")
        self.assertEqual(second[second.index("-Workers") + 1], "2")
        report = (out / "CUT-REPORT.txt").read_text(encoding="ascii")
        for _, part in seen:
            self.assertIn(str(part), report)
            self.assertIn(str(part), log.read_text(encoding="utf-8"))
        self.assertEqual(report.count("PASS"), 2)
        # One worker (a budget of one): both commands are given one, and an output folder with a letter outside ASCII works.
        seen.clear()
        odd = self.work / ("caf" + chr(0xe9))
        (odd / "logs").mkdir(parents=True)
        runner(root, odd, odd / "logs/scheduler-fixtures-index.log", {}, 1, run=fake(0))
        self.assertEqual([a[a.index("-Workers") + 1] for a, _ in seen], ["1", "1"])
        self.assertIn(str(seen[0][1]), (odd / "logs/scheduler-fixtures-index.log").read_text(encoding="utf-8"))
        seen.clear()
        # A failing second command is reported with its own log, and the first one's stays whole.
        seen.clear()
        with self.assertRaisesRegex(ValueError, "scheduler-fixtures-checks exited 1, see .*scheduler-fixtures-checks.log"):
            runner(root, out, log, {}, 6, run=fake(1))
        self.assertEqual(seen[0][1].read_text(encoding="ascii"), "log of scheduler-fixtures-stepsched\n")
        self.assertEqual(seen[1][1].read_text(encoding="ascii"), "log of scheduler-fixtures-checks\n")
        self.assertIn("FAIL", [row.split()[1] for row in (out / "CUT-REPORT.txt").read_text(encoding="ascii").splitlines()
                               if row.startswith("scheduler-fixtures-checks")])
        # The processes the commands are given never add up to more than the budget the job is weighed in.
        for total in (1, 2, 5, 6, 16):
            budget = CUT["worker_budget"](total, False)
            names = ["shipped-build", "source-checks", "check-self-tests", "scheduler-fixtures", "windows-host", "core-host"]
            lock = threading.Lock()
            state = {"now": 0, "peak": 0}

            rendezvous = threading.Barrier(2, timeout=10)
            met = []

            def hold(count, meet=False):
                with lock:
                    state["now"] += count
                    state["peak"] = max(state["peak"], state["now"])
                try:
                    if meet:
                        # Both jobs are counted as active before they wait for each other, and both waits must succeed.
                        try:
                            rendezvous.wait()
                            met.append(True)
                        except threading.BrokenBarrierError:
                            met.append(False)
                    time.sleep(0.05)
                finally:
                    with lock:
                        state["now"] -= count

            first = []

            def observed(argv, cwd, log, env):
                count = int(argv[list(map(str, argv)).index("-Workers") + 1])
                # Where the budget has room for another job beside the fixtures, one is running at the same time.
                hold(count, meet=total >= 7 and not first)
                first.append(True)
                return 0

            def work(job):
                if job[0] == "scheduler-fixtures":
                    scratch = self.work / f"fixtures-{total}"
                    (scratch / "logs").mkdir(parents=True, exist_ok=True)
                    runner(root, scratch, scratch / "logs/f.log", {}, budget["weights"]["scheduler-fixtures"], run=observed)
                else:
                    hold(budget["weights"][job[0]], meet=total >= 7 and job[0] == "source-checks")

            CUT["run_weighted"]([(name, None, None) for name in names], budget["weights"], total, work, lambda *_: None)
            self.assertLessEqual(state["peak"], total, (total, budget["weights"]))
            if total >= 7:
                self.assertEqual(met, [True, True], (total, met))
                self.assertGreaterEqual(state["peak"], budget["weights"]["scheduler-fixtures"] + budget["weights"]["source-checks"], total)

    def test_setenv_targets_share_a_lock_by_kit(self):
        import threading
        import time
        guard = BUILD["setenv_guard"]
        kits = BUILD["required_kits"]
        # the target matrix: which kits each target's setenv.bat touches
        matrix = {"xhci-x86": {"RDCU_WDK71", "RDCU_W2KDDK"}, "cm-x86": {"RDCU_WDK71", "RDCU_W2KDDK"},
                  "network-x86": {"RDCU_WDK71", "RDCU_W2KDDK"}, "xhci-amd64": {"RDCU_WDK71"},
                  "cm-amd64": {"RDCU_WDK71"}, "network-amd64": {"RDCU_WDK71"}, "ehci": {"RDCU_W2KDDK"},
                  "pfw-wdm": {"RDCU_W2KDDK"}, "class-msc": {"RDCU_W2KDDK", "RDCU_WDK71"},
                  "tree-x86": set(), "installer-x86": set(), "usbd": set(), "vxd": set(), "pages": set()}
        for name, expected in matrix.items():
            self.assertEqual(set(kits(name)), expected, name)
        # first use: kit folders with no dirs file yet, named by the environment
        env = {"RDCU_W2KDDK": str(self.work / "w2k"), "RDCU_WDK71": str(self.work / "wdk")}
        (self.work / "wdk").mkdir()
        (self.work / "w2k").mkdir()
        state = {"in": {}, "peak": {}}
        lock = threading.Lock()

        def hold(name):
            with guard(name, env, self.work):
                with lock:
                    for kit in kits(name):
                        state["in"][kit] = state["in"].get(kit, 0) + 1
                        state["peak"][kit] = max(state["peak"].get(kit, 0), state["in"][kit])
                time.sleep(0.05)
                with lock:
                    for kit in kits(name):
                        state["in"][kit] -= 1

        names = [name for name, expected in matrix.items() if expected]
        for _ in range(3):
            threads = [threading.Thread(target=hold, args=(name,)) for name in names]
            for thread in threads:
                thread.start()
            for thread in threads:
                thread.join()
        self.assertEqual(state["peak"], {"RDCU_WDK71": 1, "RDCU_W2KDDK": 1})
        # targets that name no kit are not held up, and the keys are taken in one order
        self.assertEqual(BUILD["kit_lock_keys"]("tree-x86", env, self.work), [])
        self.assertEqual(BUILD["kit_lock_keys"]("xhci-x86", env, self.work), sorted(BUILD["kit_lock_keys"]("xhci-x86", env, self.work)))
        state["peak"] = {}
        none = [threading.Thread(target=hold, args=(name,)) for name in ("tree-x86", "usbd", "vxd")]
        for thread in none:
            thread.start()
        for thread in none:
            thread.join()
        self.assertEqual(state["peak"], {})

    def test_a_report_that_fails_does_not_strand_the_dispatcher(self):
        import threading
        calls = []

        def report(job, error, seconds):
            calls.append(job[0])
            raise OSError("the log cannot be written")

        outcome = {}

        def run():
            try:
                CUT["run_weighted"]([("a",), ("b",)], {}, 1, lambda job: None, report)
            except ValueError as caught:
                outcome["error"] = caught

        thread = threading.Thread(target=run)
        thread.start()
        thread.join(10)
        self.assertFalse(thread.is_alive())
        self.assertIn("error", outcome)
        self.assertEqual(calls, ["a"])

    def test_weighted_run_stops_after_a_failure(self):
        ran = []

        def work(job):
            ran.append(job[0])
            if job[0] == "b":
                raise ValueError("bad")

        with self.assertRaises(ValueError):
            CUT["run_weighted"]([("a",), ("b",), ("c",), ("d",)], {}, 1, work, lambda *_: None)
        self.assertEqual(ran, ["a", "b"])

    def test_arguments_and_step_failure(self):
        common = ["-Out", self.work / "out", "-CacheDir", self.work / "cache",
                  "-ReleaseDate", "2024-01-02"]
        launch = PS(SCRIPTS / "release-cut.ps1", *common)
        cases = [
            (["-Sign", "Release", "-DryRun", "-Commit", "b" * 40], "Release signing is refused"),
            (["-DryRun", "-Commit", "cafebabe"], "requires 40 hexadecimal digits"),
            (["-Tag", "nonexistent/self-test"], "Release preparation failed"),
        ]
        for args, text in cases:
            result = subprocess.run(launch + args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            self.assertNotEqual(result.returncode, 0, result.stdout)
            self.assertIn(text, " ".join(result.stdout.split()), result.stdout)
        report = (self.work / "out/CUT-REPORT.txt").read_text(encoding="ascii")
        self.assertEqual([row.split()[:2] for row in report.splitlines()], [["checkout", "FAIL"], ["TOTAL", "FAIL"]])
        self.assertFalse((self.work / "out/src").exists())

    def test_test_signing_requires_a_thumbprint_before_preparation(self):
        launcher = self.work / "scripts"
        launcher.mkdir()
        for name in ("release-cut.ps1", "release-signing.ps1"):
            shutil.copyfile(SCRIPTS / name, launcher / name)
        (launcher / "release-cut.py").write_text("raise SystemExit('preparation started')\n", encoding="ascii")
        out = self.work / "out"
        launch = PS(launcher / "release-cut.ps1", "-Out", out, "-CacheDir", self.work / "cache",
                    "-ReleaseDate", "2024-01-02", "-DryRun", "-Commit", "a" * 40,
                    "-Sign", "Test", "-TestPfx", self.work / "test.pfx",
                    "-TestPasswordFile", self.work / "password.txt")
        result = subprocess.run(launch, capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Test signing requires -SignerThumbprint", " ".join(result.stderr.split()))
        self.assertFalse(out.exists())

        result = subprocess.run(launch + ["-SignerThumbprint", "ab" * 20], capture_output=True, text=True)
        self.assertIn("preparation started", result.stderr)

    def test_dry_run_reports_failures_after_signing_and_record(self):
        launcher = self.work / "scripts"
        launcher.mkdir()
        for name in ("release-cut.ps1", "release-signing.ps1"):
            (launcher / name).write_bytes((SCRIPTS / name).read_bytes())
        (launcher / "release-cut.py").write_text(
            "from pathlib import Path\nimport runpy, sys\n"
            f"cut = runpy.run_path({str(SCRIPTS / 'release-cut.py')!r})\n"
            "args = sys.argv[1:]\nout = Path(args[args.index('--out') + 1])\n"
            "step = cut['step']\n"
            "def fail(log):\n    raise ValueError('fixture check failed')\n"
            "if args[0] == 'prepare':\n"
            "    stage = out / 'signed-base'\n"
            "    stage.mkdir()\n"
            "    (stage / 'image').write_bytes(b'image')\n"
            "    cut['save_meta'](out, {'tooling': str(out), 'unsigned': {'image': 'fixture'}})\n"
            "    step(out, 'check-imports', fail, keep_going=True)\n"
            "    log = out / 'logs/check-imports.log'\n"
            "    with log.open('a') as output:\n"
            "        output.write('RELEASE AUDIT FAIL Warning suppression in assembled command: /IGNORE:4033\\n')\n"
            "    step(out, 'warning-audit', lambda audit: cut['audit_cut_warnings']({log}, audit),"
            " keep_going=True)\n"
            "else:\n"
            "    assert (out / 'logs/sign.log').is_file()\n"
            "    for name in ('repack', 'verify-final-downloads', 'record'):\n"
            "        step(out, name, lambda log: log.write_text('fixture passed'))\n",
            encoding="ascii")
        out = self.work / "out"
        result = subprocess.run(PS(launcher / "release-cut.ps1", "-Out", out,
                                   "-CacheDir", self.work / "cache", "-ReleaseDate", "2024-01-02",
                                   "-DryRun", "-Commit", "a" * 40),
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        self.assertEqual(result.returncode, 1, result.stdout)
        rows = (out / "CUT-REPORT.txt").read_text(encoding="ascii").splitlines()
        self.assertEqual([row.split()[:2] for row in rows],
                         [["check-imports", "FAIL"], ["warning-audit", "FAIL"], ["sign", "PASS"],
                          ["repack", "PASS"], ["verify-final-downloads", "PASS"], ["record", "PASS"],
                          ["TOTAL", "FAIL"]])
        self.assertIn("RELEASE AUDIT FAIL", (out / "logs/warning-audit.log").read_text())
        self.assertTrue(rows[-1].endswith("FAIL 2 WARN 0"), rows[-1])

    def test_output_check_uses_staged_98me_offers(self):
        check_outputs = CUT["check_outputs"]
        staged = self.work / "signed-base"
        baseline = self.work / "baseline"
        meta = {key: str(self.work / key) for key in ("root", "tooling", "core", "ehci", "function", "readme")}
        meta.update(dry_run=False, scope="98-up", version="0.1.9.0")
        env = {}
        log = self.work / "check-98me.log"
        command = Mock()
        checked_payload = Mock()
        inventory = {"example": "digest"}

        def step(out, name, action, *, keep_going):
            if name == "check-98me":
                action(log)

        with patch.dict(check_outputs.__globals__, step=step, check_version=Mock(),
                        checked_payload=checked_payload, expected_unsigned=Mock(return_value=inventory),
                        command=command):
            check_outputs(self.work, meta, env, staged, baseline)

        checked_payload.assert_called_once_with(staged, inventory)
        command.assert_called_once_with(PS(Path(meta["tooling"]) / "check-98me.ps1", "-Root", staged, "-RequireOffers"),
                                        Path(meta["root"]), log, env)

    def test_dirty_checkout(self):
        git = CUT["git"]
        root = self.work
        git(root, "init", "-q")
        (root / "input").write_text("original", encoding="ascii")
        git(root, "add", "input")
        git(root, "-c", "user.name=Fixture", "-c", "user.email=fixture@example.invalid",
            "-c", "commit.gpgsign=false", "commit", "-qm", "Fixture")
        commit = git(root, "rev-parse", "HEAD")
        checked = CUT["checkout"](root, root / "checked", commit)
        self.assertEqual(CUT["resolve_candidate"](root, "", commit, True, "None"), commit)
        with self.assertRaisesRegex(ValueError, "wrong commit"):
            CUT["assert_checkout"](checked, "0" * 40)
        (checked / "input").write_text("dirty", encoding="ascii")
        with self.assertRaisesRegex(ValueError, "dirty checkout"):
            CUT["assert_checkout"](checked, commit)
        (checked / "input").write_text("original", encoding="ascii")
        (checked / "untracked").touch()
        with self.assertRaisesRegex(ValueError, "dirty checkout"):
            CUT["assert_checkout"](checked, commit)

    def test_ignored_candidate_sources(self):
        git = CUT["git"]
        root = self.work / "repo"
        root.mkdir()
        git(root, "init", "-q")
        (root / ".gitignore").write_text("*.tmp\n", encoding="ascii")
        (root / "src").mkdir()
        (root / "src/tracked.tmp").touch()
        git(root, "add", "-f", ".gitignore", "src/tracked.tmp")
        git(root, "-c", "user.name=Fixture", "-c", "user.email=fixture@example.invalid",
            "-c", "commit.gpgsign=false", "commit", "-qm", "Fixture")
        commit = git(root, "rev-parse", "HEAD")
        out = self.work / "out"
        candidate = CUT["checkout"](root, out / "src/windows", commit)
        (candidate / "elsewhere.tmp").touch()
        CUT["assert_no_ignored_sources"](candidate)
        nested = candidate / "src/nested"
        nested.mkdir()
        (nested / "ignored source.tmp").touch()
        self.assertFalse(git(candidate, "status", "--porcelain=v1", "--untracked-files=all"))
        args = argparse.Namespace(out=out, launcher=root, tag="", commit=commit, dry_run=True, sign="None")
        with self.assertRaisesRegex(ValueError, "ignored files under src/: 'src/nested/ignored source.tmp'"):
            CUT["prepare"](args)

    def test_gates(self):
        commit = "a" * 40
        verdict = {"schema": 1, "suite": "stress", "verdict": "PASS",
                   "candidate": {"commit": commit, "payload_sha256": "b" * 64}}
        classify = CUT["gate_verdict"]
        self.assertEqual(classify(0, verdict, "stress", commit.upper(), "B" * 64), "PASS")
        # With a previous release in the evidence the optional native upgrade legs block the release.
        native = CUT["NATIVE_UPGRADE"]
        upgrade = dict(verdict, suite="upgrade", previous={"path": "p", "sha256": "e" * 64},
                       legs=[{"id": leg, "verdict": "PASS"} for leg in native])
        self.assertEqual(classify(0, upgrade, "upgrade", commit, "b" * 64), "PASS")
        failed = dict(upgrade, legs=[dict(upgrade["legs"][0], verdict="FAIL")] + upgrade["legs"][1:])
        self.assertEqual(classify(0, failed, "upgrade", commit, "b" * 64), "FAIL")
        short = dict(upgrade, legs=upgrade["legs"][1:])
        self.assertEqual(classify(0, short, "upgrade", commit, "b" * 64), "UNDECIDED")
        self.assertEqual(classify(0, dict(short, previous=None), "upgrade", commit, "b" * 64), "PASS")
        self.assertEqual(classify(0, verdict, "stress", commit, "c" * 64), "UNDECIDED")
        self.assertEqual(classify(1, verdict, "stress", commit), "FAIL")
        self.assertEqual(classify(1, verdict, "stress", "c" * 40, "d" * 64), "FAIL")
        self.assertEqual(classify(2, dict(verdict, verdict="INCOMPLETE"), "stress", commit), "UNDECIDED")
        self.assertEqual(classify(0, verdict, "stress", "c" * 40), "UNDECIDED")
        self.assertEqual(classify(0, dict(verdict, candidate={"commit": commit}), "stress", commit), "UNDECIDED")
        # Absent evidence: a dry run keeps its UNDECIDED status; a real cut signs first and
        # the gates are recorded afterwards, so it is PENDING.
        for dry in (True, False):
            out = self.work / str(dry)
            out.mkdir()
            log = out / "gates.log"
            self.assertEqual(CUT["judge"](self.work, out, None, commit, dry, log),
                             "GATES UNDECIDED" if dry else "GATES PENDING")
        self.assertEqual(classify(0, verdict, "stress", commit, "b" * 64, "e" * 64), "UNDECIDED")
        self.assertEqual(classify(0, verdict, "stress", commit, "b" * 64, "e" * 64), "UNDECIDED")
        self.assertEqual(classify(1, verdict, "stress", commit, "b" * 64, "e" * 64), "FAIL")
        evidence = self.work / "evidence"
        root = self.work / "candidate"
        for suite in CUT["GATE_SUITES"]:
            gate = root / "tests/guests" / suite / "gate.py"
            gate.parent.mkdir(parents=True)
            (evidence / suite).mkdir(parents=True)
            data = json.dumps(dict(verdict, suite=suite))
            gate.write_text("from pathlib import Path\nimport sys\n"
                            "assert Path(sys.argv[-1]).name == " + repr(suite) + "\n"
                            "Path(sys.argv[3], 'verdict.json').write_text(" + repr(data) + ")\n",
                            encoding="ascii")
        out = self.work / "with-gates"
        out.mkdir()
        # Evidence judged before signing names no signed ZIP: a real cut only needs no failure
        # from it and stays pending; a dry run and a judgement against a ZIP decide.
        self.assertEqual(CUT["judge"](root, out, evidence, commit, False, out / "gates.log"), "GATES PENDING")
        decided = self.work / "decided"
        decided.mkdir()
        self.assertEqual(CUT["judge"](root, decided, evidence, commit, True, decided / "gates.log"), "GATES PASS")
        # Evidence that names no package cannot pass a judgement against a signed ZIP.
        self.assertEqual(CUT["judge"](root, decided, evidence, commit, True, decided / "g2.log", None, "b" * 64,
                                      "again"), "GATES UNDECIDED")
        # Evidence that is there but cannot be judged is not absent.
        broken = self.work / "broken"
        broken.mkdir()
        (self.work / "file-evidence").mkdir()
        (self.work / "file-evidence" / "stress").write_text("not a folder")
        with self.assertRaisesRegex(ValueError, "GATES UNDECIDED"):
            CUT["judge"](root, broken, self.work / "file-evidence", commit, False, broken / "gates.log")
        mismatch = self.work / "mismatch"
        mismatch.mkdir()
        log = mismatch / "gates.log"
        self.assertEqual(CUT["judge"](root, mismatch, evidence, commit, True, log, "c" * 64),
                         "GATES UNDECIDED")
        self.assertIn("Payload SHA-256 mismatch", log.read_text())
        # Present but stale evidence is never PENDING: a real cut refuses it.
        stale = self.work / "stale"
        stale.mkdir()
        with self.assertRaisesRegex(ValueError, "GATES UNDECIDED"):
            CUT["judge"](root, stale, evidence, commit, False, stale / "gates.log", "c" * 64)
        other = self.work / "other-commit"
        other.mkdir()
        with self.assertRaisesRegex(ValueError, "GATES UNDECIDED"):
            CUT["judge"](root, other, evidence, "c" * 40, False, other / "gates.log")
        # Evidence for one suite only: the absent suite is pending, the present one decides.
        (evidence / "upgrade").rename(self.work / "upgrade-away")
        half = self.work / "half"
        half.mkdir()
        self.assertEqual(CUT["judge"](root, half, evidence, commit, False, half / "gates.log"),
                         "GATES PENDING")
        half_stale = self.work / "half-stale"
        half_stale.mkdir()
        with self.assertRaisesRegex(ValueError, "GATES UNDECIDED"):
            CUT["judge"](root, half_stale, evidence, commit, False, half_stale / "gates.log", "c" * 64)
        (self.work / "upgrade-away").rename(evidence / "upgrade")
        gate = root / "tests/guests/stress/gate.py"
        gate.write_text(gate.read_text() + "sys.exit(1)\n", encoding="ascii")
        failed = self.work / "failed"
        failed.mkdir()
        with self.assertRaisesRegex(ValueError, "GATES FAIL"):
            CUT["judge"](root, failed, evidence, commit, True, failed / "gates.log")
        # A failing suite refuses a real cut as well, whatever the other suite's evidence is.
        (evidence / "upgrade").rename(self.work / "upgrade-away")
        failed_real = self.work / "failed-real"
        failed_real.mkdir()
        with self.assertRaisesRegex(ValueError, "GATES FAIL"):
            CUT["judge"](root, failed_real, evidence, commit, False, failed_real / "gates.log")

    def report_state(self, result):
        out = self.work / ("state-" + result.replace(" ", "-"))
        (out / "logs").mkdir(parents=True)
        CUT["step"](out, "gates", lambda log: result)
        tokens = (out / "CUT-REPORT.txt").read_text(encoding="ascii").split()
        return " ".join(tokens[1:-2])

    def test_tagged_tooling_check_names_the_gate_script(self):
        text = (SCRIPTS / "release-cut.py").read_text(encoding="ascii")
        self.assertIn('"release-cut-gates.ps1"', text[text.index("for leaf in ("):text.index("for leaf in (") + 400])
        self.assertTrue((SCRIPTS / "release-cut-gates.ps1").is_file())

    def test_pending_status_and_no_waiver(self):
        self.assertEqual(self.report_state("GATES PENDING"), "WARN (PENDING)")
        self.assertEqual(self.report_state("GATES UNDECIDED"), "WARN (UNDECIDED)")
        self.assertEqual(self.report_state("GATES PASS"), "PASS")
        text = (SCRIPTS / "release-cut.ps1").read_text(encoding="ascii")
        self.assertNotIn("Waive", text)
        self.assertNotIn("waive", (SCRIPTS / "release-cut.py").read_text(encoding="ascii").lower())
        # No gate evidence is needed to sign: the password prompt stays a SecureString.
        self.assertIn("Read-Host", text)
        self.assertIn("-AsSecureString", text)

    def gate_repo(self):
        """A candidate checkout whose gate.py copies the verdict-src.json of its evidence folder."""
        git = CUT["git"]
        root = self.work / "source"
        root.mkdir()
        git(root, "init", "-q")
        (root / "releases").mkdir()
        (root / "releases/README.md").write_bytes(b"# releases\r\n")
        for suite in CUT["GATE_SUITES"]:
            gate = root / "tests/guests" / suite / "gate.py"
            gate.parent.mkdir(parents=True)
            gate.write_text("import json, sys\nfrom pathlib import Path\n"
                            "src = json.loads((Path(sys.argv[-1]) / 'verdict-src.json').read_text())\n"
                            "code = src.pop('exit', 0)\n"
                            "Path(sys.argv[3], 'verdict.json').write_text(json.dumps(src))\n"
                            "sys.exit(code)\n", encoding="ascii")
        git(root, "add", "releases/README.md", "tests/guests")
        git(root, "-c", "user.name=Fixture", "-c", "user.email=fixture@example.invalid",
            "-c", "commit.gpgsign=false", "commit", "-qm", "Fixture")
        commit = git(root, "rev-parse", "HEAD")
        git(root, "checkout", "--quiet", "--detach", commit)
        return root, commit

    def write_evidence(self, folder, commit, payload, package, verdict="PASS", code=0):
        for suite in CUT["GATE_SUITES"]:
            (folder / suite).mkdir(parents=True, exist_ok=True)
            (folder / suite / "verdict-src.json").write_text(json.dumps(
                {"schema": 1, "suite": suite, "verdict": verdict, "exit": code,
                 "candidate": {"commit": commit, "payload_sha256": payload, "sha256": package},
                 "legs": [{"id": "leg-" + suite, "os": "7x64", "controller": "xhci", "required": True,
                           "verdict": "PASS", "reason": ""}]}))

    def pending_cut(self, payload):
        """A finished real cut (gates pending): its output folder, candidate commit and ZIP hash."""
        version = "0.1.8.0"
        out = self.work / "out"
        (out / "logs").mkdir(parents=True)
        downloads = out / "downloads"
        downloads.mkdir()
        archive = downloads / PACK["downloads"](version)[0]
        root, commit = self.gate_repo()
        final = out / "verified-final/base"
        final.mkdir(parents=True)
        (final / "readme.txt").write_bytes(b"release\r\n")
        (final / "SHA256.TXT").write_bytes(
            f"{PACK['zip_digest'](final / 'readme.txt')}  readme.txt\r\n".encode("ascii"))
        import zipfile
        with zipfile.ZipFile(archive, "w") as zf:
            for name in ("readme.txt", "SHA256.TXT"):
                zf.write(final / name, name)
        (out / "signing-plan.json").write_text(json.dumps({"Thumbprint": "AB" * 20}), encoding="ascii")
        meta = {"root": str(root), "version": version, "commit": commit, "scope": "98-up",
                "pins": {name: "0" * 40 for name in CUT["PIN_FILES"]}, "gates": "GATES PENDING",
                "sign": "Test", "dry_run": False, "previous": "", "unsigned_payload_sha256": payload,
                "final_zip_sha256": PACK["zip_digest"](archive)}
        CUT["save_meta"](out, meta)
        # A finished signed cut passed its signed download check.
        CUT["report"](out, "signed-fd-check", True, 1.0, out / "signed-fd-check.log")
        CUT["record_cut"](out, meta, final, downloads, out / "record.log")
        return out, commit, PACK["zip_digest"](archive)

    def test_gates_recorded_against_signed_zip(self):
        payload = "b" * 64
        out, commit, package = self.pending_cut(payload)
        pending = (out / "record/release-section.md").read_text(encoding="ascii")
        self.assertIn("GATES PENDING.", pending)
        evidence = self.work / "evidence"
        # The candidate checkout must still be the cut commit and clean before anything is judged.
        root = Path(CUT["load_meta"](out)["root"])
        (root / "stray.txt").write_text("x")
        with self.assertRaisesRegex(ValueError, "dirty checkout"):
            CUT["record_gates"](out, evidence)
        (root / "stray.txt").unlink()
        meta = CUT["load_meta"](out)
        CUT["save_meta"](out, dict(meta, commit="e" * 40))
        with self.assertRaisesRegex(ValueError, "wrong commit"):
            CUT["record_gates"](out, evidence)
        CUT["save_meta"](out, meta)
        # Evidence for another ZIP or payload is undecided: the cut stays pending and untouched.
        for bad in (("f" * 64, package), (payload, "f" * 64)):
            self.write_evidence(evidence, commit, *bad)
            with self.assertRaisesRegex(ValueError, "GATES UNDECIDED"):
                CUT["record_gates"](out, evidence)
            self.assertEqual(CUT["load_meta"](out)["gates"], "GATES PENDING")
            self.assertFalse((out / "record-pending").exists())
        # A failing suite refuses the cut.
        self.write_evidence(evidence, commit, payload, package, "FAIL", 1)
        with self.assertRaisesRegex(ValueError, "GATES FAIL"):
            CUT["record_gates"](out, evidence)
        self.assertEqual(CUT["load_meta"](out)["gates"], "GATES PENDING")
        # Evidence for the signed ZIP passes: the record is rewritten and says so.
        self.write_evidence(evidence, commit, payload, package)
        CUT["record_gates"](out, evidence)
        self.assertEqual(CUT["load_meta"](out)["gates"], "GATES PASS")
        self.assertTrue((out / "record-pending").is_dir())
        section = (out / "record/release-section.md").read_text(encoding="ascii")
        self.assertIn(f"Gates passed on the signed download (SHA-256 `{package}`).", section)
        self.assertNotIn("PENDING", section)
        self.assertIn("docs/testing/release-install-0.1.8.0.md", section)
        install = (out / "record/docs/testing/release-install-0.1.8.0.md").read_text(encoding="ascii")
        self.assertIn(f"SHA-256 `{package}`", install)
        self.assertIn("| install | leg-install | Windows 7 | x64 |", install)
        self.assertIn("docs/testing/release-install-0.1.8.0.md", (out / "record/release-record.patch").read_text())
        self.assertTrue((out / "record/release-record.patch").stat().st_size)
        report = (out / "CUT-REPORT.txt").read_text(encoding="ascii")
        self.assertEqual(len(re.findall(r"(?m)^gates-signed-\d+ FAIL ", report)), 1)
        self.assertEqual(len(re.findall(r"(?m)^gates-signed-\d+ WARN \(UNDECIDED\) ", report)), 2)
        self.assertRegex(report, r"(?m)^gates-signed-4 PASS ")
        # The record is written once; a dry-run or unsigned cut has no signed release to gate.
        with self.assertRaisesRegex(ValueError, "not pending"):
            CUT["record_gates"](out, evidence)
        CUT["save_meta"](out, dict(CUT["load_meta"](out), gates="GATES PENDING", sign="None"))
        with self.assertRaisesRegex(ValueError, "not signed"):
            CUT["record_gates"](out, evidence)
        CUT["save_meta"](out, dict(CUT["load_meta"](out), sign="Test"))
        # A ZIP other than the one the cut verified is refused, whatever the evidence says.
        (out / "downloads" / PACK["downloads"]("0.1.8.0")[0]).write_bytes(b"another zip")
        with self.assertRaisesRegex(ValueError, "differs from the one the cut verified"):
            CUT["record_gates"](out, evidence)
        CUT["save_meta"](out, dict(CUT["load_meta"](out), dry_run=True))
        with self.assertRaisesRegex(ValueError, "dry-run"):
            CUT["record_gates"](out, evidence)

    def test_previous_zip_must_carry_the_snapshots_manifest(self):
        import zipfile
        snapshot = self.work / "snap"
        snapshot.mkdir()
        (snapshot / "SHA256.TXT").write_bytes(b"aa  one.txt\r\n")
        good = self.work / "good.zip"
        with zipfile.ZipFile(good, "w") as zf:
            zf.writestr("SHA256.TXT", b"aa  one.txt\n")
        other = self.work / "other.zip"
        with zipfile.ZipFile(other, "w") as zf:
            zf.writestr("SHA256.TXT", b"bb  one.txt\n")
        check = CUT["previous_zip_matches_snapshot"]
        check({"path": str(good), "sha256": PACK["zip_digest"](good)}, self.work, snapshot)
        # The manifest the cut pinned wins over whatever the snapshot folder holds now.
        pinned = CUT["sha256"](b"aa  one.txt\n").hexdigest()
        (snapshot / "SHA256.TXT").write_bytes(b"changed afterwards\r\n")
        check({"path": str(good), "sha256": PACK["zip_digest"](good)}, self.work, snapshot, pinned)
        with self.assertRaisesRegex(ValueError, "manifest is not"):
            check({"path": str(good), "sha256": PACK["zip_digest"](good)}, self.work, snapshot)
        (snapshot / "SHA256.TXT").write_bytes(b"aa  one.txt\r\n")
        with self.assertRaisesRegex(ValueError, "manifest is not"):
            check({"path": str(other), "sha256": PACK["zip_digest"](other)}, self.work, snapshot)
        with self.assertRaisesRegex(ValueError, "not available"):
            check({"path": str(good), "sha256": "0" * 64}, self.work, snapshot)

    def test_tree_must_match_the_signed_zip(self):
        out, commit, package = self.pending_cut("b" * 64)
        final = out / "verified-final/base"
        version = CUT["load_meta"](out)["version"]
        archive = out / "downloads" / PACK["downloads"](version)[0]
        CUT["zip_matches_tree"](archive, final)
        # A file and its manifest line changed together still differ from the signed ZIP.
        (final / "readme.txt").write_bytes(b"altered\r\n")
        (final / "SHA256.TXT").write_bytes(
            f"{PACK['zip_digest'](final / 'readme.txt')}  readme.txt\r\n".encode("ascii"))
        with self.assertRaisesRegex(ValueError, "differ from the signed ZIP"):
            CUT["zip_matches_tree"](archive, final)
        (final / "extra.txt").write_bytes(b"x")
        with self.assertRaisesRegex(ValueError, "differ from the signed ZIP"):
            CUT["zip_matches_tree"](archive, final)

    def test_evidence_of_a_rehearsal_round_is_refused_whatever_its_files(self):
        payload = "b" * 64
        out, commit, package = self.pending_cut(payload)
        evidence = self.work / "evidence"
        self.write_evidence(evidence, commit, payload, package)
        (evidence / "stress" / "gate-inputs.json").write_text(json.dumps({"round": "rh-rel-1234-stress"}))
        with self.assertRaisesRegex(ValueError, "rehearsal round"):
            CUT["record_gates"](out, evidence)

    def test_rehearsal_evidence_is_refused_for_a_real_cut(self):
        payload = "b" * 64
        out, commit, package = self.pending_cut(payload)
        evidence = self.work / "evidence"
        self.write_evidence(evidence, commit, payload, package)
        (evidence / "install").mkdir(parents=True, exist_ok=True)
        (evidence / "install" / "REHEARSAL.txt").write_text("x")
        with self.assertRaisesRegex(ValueError, "rehearsal evidence"):
            CUT["record_gates"](out, evidence)
        self.assertEqual(CUT["load_meta"](out)["gates"], "GATES PENDING")

    def test_cache_and_warning_audit(self):
        root = self.work / "target"
        root.mkdir()
        log = root / "build.log"
        called = []
        output = root / "image"
        cache = self.work / "cache"

        def build():
            called.append(True)
            output.write_bytes(b"result")
            log.write_text("clean\n", encoding="ascii")

        def run(input_bytes, build_fn=build):
            return BUILD["target_cache"]({"source": BUILD["stamp"](input_bytes)}, cache, root, ["image"], log, build_fn)

        self.assertEqual(run("source a"), "built")
        output.unlink()
        self.assertEqual(run("source a"), "cache hit")
        output.unlink()
        self.assertEqual(run("source b"), "built")
        self.assertEqual(len(called), 2)
        self.assertEqual(output.read_bytes(), b"result")

        def warn():
            build()
            log.write_text("link: warning LNK4044: ignored\n", encoding="ascii")

        with self.assertRaisesRegex(ValueError, "warning"):
            run("warning", warn)
        self.assertFalse((cache / BUILD["stamp"]({"source": BUILD["stamp"]("warning")})).exists())
        inputs = {"source": BUILD["stamp"]("rehearsal warning")}
        entry = cache / BUILD["stamp"](inputs)
        self.assertEqual(BUILD["target_cache"](inputs, cache, root, ["image"], log, warn,
                                              defer_warnings=True), "built")
        self.assertTrue(output.is_file())
        manifest = entry / "key-manifest.json"
        self.assertEqual(json.loads(manifest.read_text(encoding="ascii")), inputs)
        output.unlink()
        self.assertEqual(BUILD["target_cache"](inputs, cache, root, ["image"], log,
                                              lambda: self.fail("rebuilt"), defer_warnings=True), "cache hit")
        self.assertEqual(BUILD["warning_lines"](log), ["link: warning LNK4044: ignored"])
        with self.assertRaisesRegex(ValueError, "warning"):
            BUILD["target_cache"](inputs, cache, root, ["image"], log, lambda: self.fail("rebuilt"))

    def test_target_keys_follow_same_candidate_across_output_roots(self):
        git = CUT["git"]
        candidate = self.work / "candidate"
        candidate.mkdir()
        git(candidate, "init", "-q")
        (candidate / "input").write_bytes(b"candidate source")
        (candidate / ".gitignore").write_bytes(b"tools/\r\n")
        git(candidate, "add", "input", ".gitignore")
        git(candidate, "-c", "user.name=Fixture", "-c", "user.email=fixture@example.invalid",
            "-c", "commit.gpgsign=false", "commit", "-qm", "Fixture")
        commit = git(candidate, "rev-parse", "HEAD")
        manifests = []
        for label in ("cold", "warm"):
            out = self.work / label
            root = CUT["checkout"](candidate, out / "src/windows", commit)
            args = argparse.Namespace(root=root, core=out / "src/core", ehci=out / "src/core",
                                      function=out / "src/function",
                                      logs=out / "logs/build", scope="98-up")
            ddk = root / "tools/ntddk"
            (ddk / "bin").mkdir(parents=True)
            (ddk / "bin/setenv.bat").write_bytes(b"kit setup")
            if label == "warm":
                (ddk / "src").mkdir()
                (ddk / "dirs").write_bytes(b"generated root index")
                (ddk / "src/dirs").write_bytes(b"generated sample index")
            files = BUILD["tool_inventory"](ddk, ddk)
            self.assertEqual(set(files), {"bin/setenv.bat"})
            environment = {"RDCU_W2KDDK": str(ddk), "TEMP": str(out / "tmp"),
                           "RDCU_CORE_ROOT": str(args.core), "PATH": "",
                           "RDCU_DRIVERVER_DATE": "01/02/2024"}
            common = BUILD["cache_key_inputs"](args, {}, {}, {}, {str(ddk): files}, environment)
            declared = BUILD["shared_repo_inputs"](root)
            dependencies = {name: {"source": BUILD["stamp"](name)} for name in ("core", "ehci", "function")}
            manifest = {job[0]: BUILD["target_key_inputs"](args, job, common, declared, dependencies, {})
                        for job in BUILD["build_targets"](args)}
            manifests.append(manifest)

        self.assertEqual(manifests[0], manifests[1])
        self.assertEqual({name: BUILD["stamp"](row) for name, row in manifests[0].items()},
                         {name: BUILD["stamp"](row) for name, row in manifests[1].items()})
        self.assertIn("@root", next(iter(common["tool files"])))
        (ddk / "bin/setenv.bat").write_bytes(b"changed setup")
        self.assertNotEqual(BUILD["tool_inventory"](ddk, ddk), files)

    def test_tool_environment_and_target_inputs(self):
        self.assertEqual(BUILD["env_lookup"]({"cOmSpEc": "shell"}, "ComSpec"), "shell")
        select = BUILD["effective_environment"]
        baseline = {"PATH": "", "WATCOM": "watcom", "RDCU_DRIVERVER_DATE": "01/02/2024"}
        self.assertEqual(select(dict(baseline, TERM_SESSION_ID="new", RDCU_EXTERNAL_DIR="retired")),
                         select(baseline))
        self.assertNotEqual(select(dict(baseline, USER_C_FLAGS="/O1")), select(baseline))
        self.assertNotEqual(select(dict(baseline, AMD64_INCLUDE="other")), select(baseline))
        root = self.work
        args = argparse.Namespace(root=root, core=root, ehci=root, function=root, scope="98-up")
        targets = {job[0]: job for job in BUILD["build_targets"](args)}
        self.assertIn("-IndependentArch", targets["mark-amd64"][5])
        for job, filename in (("ehci", "src/wdm/rdcu_dname.c"),
                              ("pfw-wdm", "src/vxd/pfw/rdcu_pfw_scan.c")):
            source = root / filename
            source.parent.mkdir(parents=True, exist_ok=True)
            source.write_bytes(b"input")
            declared = BUILD["input_files"](root, targets[job][2])
            self.assertIn(filename, declared)
            stage = self.work / source.name
            stage.write_bytes(source.read_bytes())
            BUILD["check_staged_inputs"](root, [stage], declared, declared)
            with self.assertRaisesRegex(ValueError, "outside the target"):
                BUILD["check_staged_inputs"](root, [stage], {}, declared)
        image = self.work / "image"
        for create in (lambda: None, image.touch):
            create()
            with self.assertRaisesRegex(ValueError, "Missing or empty"):
                BUILD["require_outputs"](self.work, ["image"])
        image.write_bytes(b"image")
        self.assertEqual(len(BUILD["require_outputs"](self.work, ["image"])), 1)

    def test_non_source_files_in_target_cache_inputs(self):
        root = self.work
        CUT["git"](root, "init", "-q")
        provenance = root / "docs/legal-provenance.md"
        provenance.parent.mkdir()
        provenance.write_text("first BOOT pin")
        table = root / "scripts/build-inputs.tsv"
        table.parent.mkdir()
        table.write_text("first table")
        source = root / "src/tree/read-in-place.c"
        source.parent.mkdir(parents=True)
        source.write_text("first source")
        CUT["git"](root, "add", "docs", "scripts", "src")
        args = argparse.Namespace(root=root, core=root, ehci=root, function=root, scope="full")
        targets = {job[0]: job for job in BUILD["build_targets"](args)}
        self.assertIn("docs/legal-provenance.md", targets["bootconv"][2])
        self.assertNotIn("scripts/build-inputs.tsv", targets["ehci"][2])
        self.assertNotIn("src/tree/read-in-place.c", BUILD["input_files"](root, targets["ehci"][2]))

        def key(target):
            shared = BUILD["shared_repo_inputs"](root)
            return BUILD["stamp"](BUILD["target_input_files"](root, targets[target][2], shared))

        bootconv, ehci = key("bootconv"), key("ehci")
        provenance.write_text("changed BOOT pin")
        self.assertNotEqual(key("bootconv"), bootconv)
        self.assertNotEqual(key("ehci"), ehci)
        ehci = key("ehci")
        table.write_text("changed table")
        self.assertNotEqual(key("ehci"), ehci)
        ehci = key("ehci")
        new_input = root / "new-root-input.list"
        new_input.write_text("new input")
        self.assertNotEqual(key("ehci"), ehci)
        before = {name: key(name) for name in targets}
        source.write_text("changed source read without staging")
        for name, old in before.items():
            self.assertNotEqual(key(name), old, name)

    def test_winwdm_import_cache_inputs(self):
        root = self.work / "rdc-winwdm"
        function = self.work / "function"
        inputs = BUILD["winwdm_import_inputs"]
        self.assertEqual(inputs(function, {}), {})
        root.mkdir()
        CUT["git"](root, "init", "-q")
        csv = root / "docs/testing/wdm-10-surface/coverage.csv"
        kernel = root / "src/kernel/vxd_wdm.c"
        for path in (csv, kernel):
            path.parent.mkdir(parents=True)
            path.write_text("one")
        CUT["git"](root, "add", ".")
        git = ["-c", "user.name=Fixture", "-c", "user.email=fixture@example.invalid"]
        CUT["git"](root, *git, "commit", "-qm", "initial")
        initial = inputs(function, {})
        self.assertEqual(inputs(function, {"rdcu_winwdm": str(root)}), initial)
        self.assertEqual(inputs(function, {"RDCU_WINWDM": root.name}, self.work), initial)
        for path in (csv, kernel):
            path.write_text("two")
            self.assertNotEqual(inputs(function, {}), initial)
            path.write_text("one")
        CUT["git"](root, *git, "commit", "--allow-empty", "-qm", "new ancestry")
        self.assertNotEqual(inputs(function, {})["HEAD"], initial["HEAD"])

    def test_warning_demotions_and_nasm_enables(self):
        check = BUILD["check_default_inputs"]
        script = self.work / "sources"
        log = self.work / "build.log"
        for command in ("cl /w14013", "cl /w24013", "cl /w34013", "cl /w44013",
                        "cl /W0", "cl /W1", "cl /W2", "cl /W4 /W3", "wcc -w3",
                        "wcc386 -w2", "wcl -w1", "wcl386 -w0", "wcc -wcd303",
                        "wlink op disable=1027", "wlink option disable", "wlink disa 1027",
                        "wlink disab=1027", "wlink disabl 1027", "wlink opti disa=1027"):
            with self.subTest(command=command):
                script.write_text(command, encoding="ascii")
                log.write_text(command, encoding="ascii")
                with self.assertRaisesRegex(ValueError, "warning suppression"):
                    check([script], {}, (), self.work)
                self.assertEqual(BUILD["warning_lines"](log), [command])
        for command in ("nasm -w+error", "nasm -w+macro-params", "cl /W3", "wcc -w4", "wcc -wx"):
            with self.subTest(command=command):
                script.write_text(command, encoding="ascii")
                log.write_text(command, encoding="ascii")
                check([script], {}, (), self.work)
                self.assertEqual(BUILD["warning_lines"](log), [])

    @unittest.skipUnless(os.name == "nt", "The program wrapper launches cmd.exe")
    def test_runtime_program_command_and_environment(self):
        script = self.work / "invoke.ps1"
        module = SCRIPTS / "build-programs.psm1"
        script.write_text(
            f'Import-Module "{module}" -Force\n'
            '$ErrorActionPreference = "Stop"\n'
            '$env:RDCU_RELEASE_BUILD = "1"\n'
            '$bad = "/" + "w" + "d" + "4603"\n'
            'if ($args[0] -eq "env") { $env:_CL_ = $bad; $bad = "" }\n'
            'if ($args[0] -eq "variable") { $env:FIXTURE = $bad; $bad = "%FIXTURE%" }\n'
            'if ($args[0] -eq "clean") { $bad = "" }\n'
            '$r = Invoke-ToolCmd @{ Msvc6 = $PSScriptRoot } msvc6 $PSScriptRoot '
            '("echo fixture " + $bad + " > launched")\n'
            'exit $r.Code\n',
            encoding="ascii")
        env = dict(os.environ, RDCU_RELEASE_AUDIT_PYTHON=sys.executable)
        log = self.work / "target.log"
        sentinel = self.work / "launched"
        for dry in ("0", "1"):
            for mode in ("argument", "variable", "env", "clean"):
                sentinel.unlink(missing_ok=True)
                with self.subTest(dry=dry, mode=mode):
                    result = subprocess.run(PS(script, mode),
                                            env=dict(env, RDCU_RELEASE_DRY_RUN=dry),
                                            text=True, capture_output=True)
                    blocked = dry == "0" and mode != "clean"
                    self.assertEqual(result.returncode, int(blocked), result.stdout + result.stderr)
                    self.assertIn("RELEASE COMMAND echo fixture", result.stdout)
                    self.assertIn("RELEASE ENV WLINK=", result.stdout)
                    self.assertEqual(sentinel.exists(), not blocked)
                    log.write_text(result.stdout, encoding="ascii")
                    findings = BUILD["warning_lines"](log)
                    if mode == "clean":
                        self.assertEqual(findings, [])
                    elif mode != "env":
                        self.assertEqual(findings,
                                         ["RELEASE AUDIT FAIL Warning suppression in assembled command: /wd4603"])
                    else:
                        self.assertIn("RELEASE AUDIT FAIL Warning suppression in environment variable _CL_",
                                      findings)

    @unittest.skipUnless(os.name == "nt", "Requires cmd.exe")
    def test_program_command_list_audit(self):
        script = self.work / "program.ps1"
        script.write_text(
            f'Import-Module "{SCRIPTS / "build-programs.psm1"}" -Force\n'
            '$ErrorActionPreference = "Stop"\n'
            '$bad = "/" + "wd" + "4603"\n'
            '$first = "echo fixture > first-output"\n'
            '$second = "echo fixture > final-output"\n'
            'if ($args[0] -eq "argument") { $second += " " + $bad }\n'
            'if ($args[0] -eq "response") {\n'
            '    $first = "copy /y payload.txt generated.rsp"\n'
            '    $second += " @generated.rsp"\n'
            '}\n'
            '$p = @{ Name = "fixture"; Tool = "msvc6"; Dir = "."; Units = @(); Output = "final-output";\n'
            '    Steps = @(@{Command=$first;Reads=@()}, @{Command=$second;Reads=@()}) }\n'
            '$r = Invoke-Program @{Msvc6=$PSScriptRoot} $PSScriptRoot $p\n'
            'if (!$r.Built) { exit 1 }\n',
            encoding="ascii")
        kit_bin = self.work / "VC98/Bin"
        kit_bin.mkdir(parents=True)
        (kit_bin / "cl.exe").touch()
        (self.work / "payload.txt").write_bytes(b"/" + b"wd4603")
        for mode, dry, blocked, first in (("clean", "0", False, True),
                                          ("argument", "0", True, False),
                                          ("argument", "1", False, True),
                                          ("response", "0", True, False)):
            with self.subTest(mode=mode, dry=dry):
                final = self.work / "final-output"
                initial = self.work / "first-output"
                final.unlink(missing_ok=True)
                initial.unlink(missing_ok=True)
                (self.work / "generated.rsp").unlink(missing_ok=True)
                env = dict(os.environ, RDCU_RELEASE_BUILD="1", RDCU_RELEASE_DRY_RUN=dry,
                           RDCU_RELEASE_AUDIT_PYTHON=sys.executable)
                result = subprocess.run(PS(script, mode), env=env, text=True, capture_output=True)
                output = result.stdout + result.stderr
                self.assertEqual(result.returncode != 0, blocked, output)
                self.assertEqual(final.exists(), not blocked, output)
                self.assertEqual(initial.exists(), first, output)
                self.assertEqual(output.count("RELEASE COMMAND "), 2, output)
                self.assertEqual("RELEASE AUDIT FAIL" in output, mode != "clean", output)
                if mode == "response":
                    self.assertIn("generated.rsp:1:", output)

    def test_response_files_after_punctuation(self):
        audit = BUILD["runtime_audit"]
        for command, name in (("cl /c;@d.rsp", "d.rsp"), ("x.c+@e.rsp", "e.rsp"),
                              ("-x:@f.rsp", "f.rsp"), ("x.c@12.rsp", "12.rsp")):
            with self.subTest(command=command):
                with self.assertRaisesRegex(ValueError, "response file not found"):
                    audit(command, {}, self.work)
                (self.work / name).write_text("-wd4005", encoding="ascii")
                with self.assertRaisesRegex(ValueError, "warning suppression supplied by build input"):
                    audit(command, {}, self.work)

    def test_decorated_linker_entry_is_not_a_response_file(self):
        audit = BUILD["runtime_audit"]
        command = "link -entry:DriverEntry@8 _Foo@12"
        audit(command, {}, self.work)
        with self.assertRaisesRegex(ValueError, "response file not found"):
            audit(command + " @missing.rsp", {}, self.work)
        (self.work / "link options.rsp").write_text("-ignore:4070", encoding="ascii")
        with self.assertRaisesRegex(ValueError, "warning suppression supplied by build input"):
            audit(command + ' @"link options.rsp"', {}, self.work)

    def test_driver_stage_runtime_inputs(self):
        audit = BUILD["runtime_audit"]
        sources = self.work / "sources"
        sources.write_text("USER_C_FLAGS=/w44013", encoding="ascii")
        with self.assertRaisesRegex(ValueError, "suppression supplied by build input"):
            audit("build -cZ", {}, self.work, stage=True)
        sources.write_text("SOURCES=driver.c", encoding="ascii")
        for name, flags in (("CL", "/wd4603"), ("WCC_EXTRA", "-w3"),
                            ("USER_C_FLAGS", "/W2"), ("COMPILER_WARNINGS", "/FIabsent.h")):
            with self.subTest(name=name), redirect_stdout(StringIO()) as trace:
                with self.assertRaisesRegex(ValueError, "suppression|force-included file not found"):
                    audit("build -cZ", {name: flags}, self.work, stage=True)
                self.assertIn(f"RELEASE ENV {name}={flags}", trace.getvalue())

    def test_joined_flags_and_force_includes(self):
        check = BUILD["check_default_inputs"]
        for filename, flag in (
                ("sources", "USER_C_FLAGS=$(USER_C_FLAGS)/wd4603"),
                ("sources", "X=/wd + $(X)4603"), ("run.cmd", "%V%/wd4627"),
                ("build.ps1", '"${a}/wd4627"'), ("opts.rsp", "X=/wd4999"),
                ("build.cmd", "X=wd4999"), ("sources", "X=prefixignore:4001"),
                ("build.cmd", "X=%OPTS%/w0"), ("build.cmd", "X=%OPTS%-w"),
                ("build.cmd", "X=%OPTS%-w=0"), ("build.cmd", "X=%OPTS%-wcd"),
                ("nasm.cmd", "X=%OPTS%-w-macro-params"), ("link.lnk", "disable 1014")):
            with self.subTest(flag=flag):
                item = self.work / filename
                item.write_text(flag, encoding="ascii")
                with self.assertRaisesRegex(ValueError, "suppression supplied by build input"):
                    check([item], {}, (), self.work)
                log = self.work / "build.log"
                command = flag.removeprefix("X=%OPTS%")
                if command in ("-w=0", "-wcd", "-w-macro-params", "disable 1014"):
                    log.write_text(f"tool {command}\n", encoding="ascii")
                    self.assertTrue(BUILD["warning_lines"](log))

        header = self.work / "forced header.h"
        header.write_text("#pragma warning(push)\n# pragma warning( disable : 4996 )\n", encoding="ascii")
        opts = self.work / "options.rsp"
        opts.write_text('/FI "forced header.h"\n', encoding="ascii")
        for files, env in (([opts], {}), ([], {"CL": '/FI"forced header.h"'}),
                           ([], {"_CL_": "@options.rsp"})):
            with self.assertRaisesRegex(ValueError, "force-included warning suppression pragma"):
                check(files, env, (), self.work)
        inc = self.work / "include dir"
        inc.mkdir()
        header.rename(inc / "probe.h")
        with self.assertRaisesRegex(ValueError, "force-included warning suppression pragma"):
            check([], {"CL": '/I"include dir" /FIprobe.h'}, (), self.work)
        for flag, pragma in (
                ('-fi="forced header.h"', "#pragma disable_message(303)"),
                ('"-fi=forced header.h"', "#pragma warning 303 4"),
                ('"/FI forced header.h"', "#pragma warning(push, 0)"),
                ('/FI"forced header.h"', "#pragma warning(4: 4013)")):
            with self.subTest(flag=flag, pragma=pragma):
                header.write_text(pragma, encoding="ascii")
                opts.write_text(flag, encoding="ascii")
                with self.assertRaisesRegex(ValueError, "force-included warning suppression pragma"):
                    check([opts], {}, (), self.work)
        with self.assertRaisesRegex(ValueError, "force-included file not found"):
            check([], {"CL": "/FIabsent.h"}, (), self.work)
        header.write_text("#pragma warning(push)\n#pragma warning(pop)\n", encoding="ascii")
        check([opts], {}, (), self.work)

    def test_recursive_force_include_pragmas(self):
        forced = self.work / "forced.h"
        inc = self.work / "include dir"
        middle = inc / "outer/nested/middle.h"
        middle.parent.mkdir(parents=True)
        leaf = inc / "outer/leaf.h"
        forced.write_text('#include /* compiler search path */ "outer/first.h"\n', encoding="ascii")
        (inc / "outer/first.h").write_text('#include "nested/middle.h"\n', encoding="ascii")
        middle.write_text('#include "leaf.h"\n#include "../../../forced.h"\n', encoding="ascii")
        for pragma, level in (
                ("#define QUIET __pragma(warning(disable:4013))", 3),
                ('#define QUIET _Pragma("warning(disable:4013)")', 3),
                ('_Pragma(L"warning(suppress:4013)")', 3),
                ("#pragma warning(push, 2)", 3),
                ("#pragma warning(push, 3)", 4),
                ("#pragma warning(/* message\n */ suppress: 4013)", 3),
                ("#pragma warning * 0", 4)):
            with self.subTest(pragma=pragma), redirect_stdout(StringIO()):
                leaf.write_text(pragma, encoding="ascii")
                cmd = f'cl /W{level} /I"include dir" /FIforced.h sample.c'
                with self.assertRaisesRegex(ValueError, r"leaf\.h: force-included warning suppression pragma"):
                    BUILD["runtime_audit"](cmd, {}, self.work)
        leaf.write_text('#pragma warning(push, 3)\n/* __pragma(warning(disable:4013)) */\n'
                        'const char *example = "_Pragma(\\"warning(disable:4013)\\")";\n'
                        '#pragma warning(pop)\n', encoding="ascii")
        with redirect_stdout(StringIO()):
            BUILD["runtime_audit"]('cl /W3 /I"include dir" /FIforced.h sample.c', {}, self.work)

    def test_release_control_overrides(self):
        for name in ("RDCU_RELEASE_DRY_RUN", "RDCU_RELEASE_AUDIT_PYTHON"):
            for filename, assignment in (("build.cmd", f'@set "{name}=value"'),
                                         ("build.ps1", f'$env:{name.lower()} = "value"'),
                                         ("sources", f"{name}=value")):
                with self.subTest(assignment=assignment):
                    file = self.work / filename
                    file.write_text(assignment, encoding="ascii")
                    with self.assertRaisesRegex(ValueError, "warning suppression supplied by build input"):
                        BUILD["check_default_inputs"]([file], {}, (), self.work)

    @unittest.skipUnless(os.name == "nt", "NT BOOT provider uses Windows batches")
    def test_ntboot_release_commands(self):
        tools = self.work / "tools"
        msvc = tools / "msvc/VC98/BIN"
        ddk = tools / "ddk/bin/i386/free"
        inputs = self.work / "hosted"
        for directory in (msvc, ddk, tools / "ddk/inc", inputs, self.work / "src/ntboot",
                          self.work / "src/installer"):
            directory.mkdir(parents=True)
        for name in ("hosted/rdcuxhci.sys", "hosted/rdcuxhcw.inf", "tools/ddk/inc/MAKEFILE.DEF",
                     "src/installer/rdcu_inst_nt.c", "src/installer/rdcu_inst_nt.h"):
            (self.work / name).touch()
        src = self.work / "src/ntboot"
        for name in ("rdcukeys.c", "rdcukeys.h", "rdcuboot.c", "rdcubtp.c", "rdcubtp.h",
                     "SOURCES", "MAKEFILE", "rdcuboot.tag"):
            (src / name).touch()
        (src / "txtsetup.oem").write_text("[Config.wdmhost]\n", encoding="ascii")
        # The key-generator stand-in uses cmd.exe with stdin closed to exit
        # successfully. The mock cl writes the two files it would generate.
        (msvc / "cl.cmd").write_text(
            '@echo off\ncopy "%ComSpec%" rdcukeys.exe >nul\necho keys>rdcukeys.txt\n'
            'type nul >config.txt\necho mock cl output\nexit /b 0\n', encoding="ascii")
        (ddk / "build.cmd").write_text(
            "@echo off\necho mock build %*\necho mock DDK trace>build.log\n"
            r"echo image>obj\i386\free\rdcuboot.sys" "\nexit /b 0\n", encoding="ascii")
        # Pass the kit-file preflight, then let the generated batches resolve
        # the stand-ins. Both batches and the audit helpers execute normally.
        harness = self.work / "run-ntboot.ps1"
        harness.write_text(
            'param([string]$Script, [string]$Root, [string]$Winwdm, [string]$Out, '
            '[string]$Msvc, [string]$Ddk)\n'
            'function cmd {\n'
            '    foreach ($file in @("$Msvc\\VC98\\BIN\\CL.EXE", "$Ddk\\bin\\i386\\free\\BUILD.EXE")) {\n'
            '        if (Test-Path -LiteralPath $file) { Remove-Item -LiteralPath $file }\n'
            '    }\n'
            '    & $env:ComSpec @args\n'
            '}\n'
            '& $Script -Root $Root -Winwdm $Winwdm -Out $Out -Msvc $Msvc -Ddk $Ddk\n'
            'exit $LASTEXITCODE\n', encoding="ascii")

        for release in ("0", "1"):
            (msvc / "CL.EXE").touch()
            (ddk / "BUILD.EXE").touch()
            out = self.work / f"provider-{release}"
            env = {key: value for key, value in os.environ.items()
                   if key.upper() not in {"RDCU_RELEASE_BUILD", "RDCU_RELEASE_DRY_RUN", "RDCU_RELEASE_AUDIT_PYTHON"}}
            env.update(RDCU_RELEASE_BUILD=release, RDCU_RELEASE_AUDIT_PYTHON=sys.executable)
            result = subprocess.run(
                PS(harness, SCRIPTS / "build-ntboot.ps1", self.work, inputs, out,
                   tools / "msvc", tools / "ddk"), cwd=self.work, env=env, stdin=subprocess.DEVNULL,
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=30)
            self.assertEqual(result.returncode, 0, result.stdout)
            self.assertEqual((out / "rdcuboot.sys").read_text(encoding="ascii"), "image\n")
            options = "-cZ -nmake TARGETPATH=obj -nmake DRIVER_ALIGNMENT=0x200"
            for evidence in ("RELEASE COMMAND cl /nologo /W3 /WX /Za", "RELEASE ENV _CL_=",
                             f"RELEASE COMMAND build {options}", "mock cl output",
                             f"mock build {options}", "mock DDK trace"):
                with self.subTest(release=release, evidence=evidence):
                    self.assertEqual(evidence in result.stdout, release == "1", result.stdout)

    def test_wdk_link_suffix_expansion(self):
        body = """DEFAULT_LINK_LIB_IGNORE=4001,4002
!IF $(IA64) || $(AMD64)
LINK_LIB_IGNORE_FLAG= $(LINK_LIB_IGNORE_FLAG),4111
!ENDIF
!if defined(LINK_TIME_CODE_GENERATION) && !defined(FORCENATIVEOBJECT)
# Applies when the linker restarts.
LINK_LIB_IGNORE_FLAG= $(LINK_LIB_IGNORE_FLAG),4222,4333
!endif
"""
        expand = BUILD["expanded_kit_defaults"]
        values = expand("bin/makefile.new", body, "set LINK_LIB_IGNORE=4000")
        self.assertEqual(values, {"/IGNORE:4000,4001,4002", "/IGNORE:4000,4001,4002,4111,4222,4333"})

    def test_kit_forced_header_expansion_and_trace(self):
        kit = "RDCU_W2KDDK"
        flag = r"-FI$(BASEDIR)\inc\warning.h"
        pragma = "#pragma warning(disable:4274)"
        files = [
            ("bin/makefile.def", "force-include", flag,
             "COMPILER_WARNINGS=-FI$(SDK_INC_PATH)\\warning.h"),
            ("bin/setenv.bat", "setup", "", "set SDK_INC_PATH=%BASEDIR%\\inc"),
            ("inc/warning.h", "header", "", pragma),
        ]
        rows = []
        for name, kind, text, body in files:
            path = self.work / name
            path.parent.mkdir(exist_ok=True)
            path.write_bytes((body + "\r\n").encode("ascii"))
            rows.append([kit, name, sha256(path.read_bytes()).hexdigest(), kind, text])
        table = self.work / "kit.json"

        def load():
            table.write_text(json.dumps(rows), encoding="ascii")
            return list(BUILD["kit_defaults"](self.work, {kit: str(self.work)}, table))

        defaults = load()
        header = self.work / "inc/warning.h"
        token = f"-FI{header}"
        self.assertEqual([row[-1] for row in defaults], [token, pragma])
        self.assertIn(f"{pragma} (ntddk/inc/warning.h {rows[-1][2]})",
                      BUILD["default_report"](defaults[-1]))
        log = self.work / "target.log"
        trace = f"cl -nologo {token} sample.c\n"

        def findings(trace, driver=True):
            prefix = "--- stage/buildfre.log ---\n" if driver else ""
            log.write_text(prefix + trace, encoding="ascii")
            return BUILD["warning_lines"](log, defaults)

        self.assertEqual(findings(trace * 2), [])
        self.assertTrue(any("found 2" in line for line in findings(f"cl {token} {token} sample.c\n")))
        self.assertTrue(any("found 0" in line for line in findings("cl sample.c\n")))
        self.assertTrue(findings(trace, driver=False))
        summary = self.work / "shipped-build.log"
        summary.write_text(BUILD["default_report"](defaults[0]) + "\n", encoding="ascii")
        CUT["audit_cut_warnings"]({summary}, self.work / "warning-audit.log", defaults=defaults)
        sources = self.work / "sources"
        sources.write_text(f"USER_C_FLAGS={token}\n", encoding="ascii")
        with self.assertRaisesRegex(ValueError, "force-included warning suppression pragma"):
            BUILD["check_default_inputs"]([sources], {}, defaults, self.work)
        with self.assertRaisesRegex(ValueError, "force-included warning suppression pragma"):
            BUILD["check_default_inputs"]([], {"PROJECT_COMPILER_WARNINGS": token}, defaults, self.work)
        rows[0][-1] = flag.replace("-FI", "/FI")
        with self.assertRaisesRegex(ValueError, "expansion changed"):
            load()
        rows[0][-1] = flag
        header.write_text("#pragma warning(disable:4996)", encoding="ascii")
        with self.assertRaisesRegex(ValueError, "provenance changed"):
            load()

    def test_worker_path_cleanup(self):
        missing = str(self.work / "missing")
        path = os.pathsep.join([missing, f'"{self.work}"', missing])
        self.assertEqual(BUILD["clean_path"](path), str(self.work))
        if os.name == "nt":
            (self.work / "build.cmd").write_text("@echo off\necho %PATH%\nexit /b 17\n", encoding="ascii")
            run = subprocess.run(PS(SCRIPTS / "invoke-kit-build.ps1", "-CleanPath"), text=True, capture_output=True,
                                 env=dict(os.environ, PATH=os.pathsep.join([missing, str(self.work)])))
            self.assertEqual(run.returncode, 17, run.stdout + run.stderr)
            self.assertEqual(run.stdout.strip(), str(self.work))

    def test_kit_warning_provenance_and_patterns(self):
        make = self.work / "bin/makefile.def"
        make.parent.mkdir()
        flag = "-IGNORE:4001,4037"
        make.write_bytes(f"LINK_LIB_IGNORE_FLAG={flag}\r\n".encode("ascii"))
        table = self.work / "kit.json"
        row = ["RDCU_W2KDDK", "bin/makefile.def", sha256(make.read_bytes()).hexdigest(), "flag", flag]

        def load(entries):
            table.write_text(json.dumps(entries), encoding="ascii")
            return list(BUILD["kit_defaults"](self.work, {"RDCU_W2KDDK": str(self.work)}, table))

        defaults = load([row])
        self.assertIn(f"KIT DEFAULT {flag}", BUILD["default_report"](row))
        with self.assertRaisesRegex(ValueError, "text changed"):
            load([row[:-1] + ["-IGNORE:4001"]])
        make.write_bytes(b"changed")
        with self.assertRaisesRegex(ValueError, "provenance changed"):
            load([row])
        for name in ("sources", "makefile.inc", "options.rsp", "build.ps1"):
            item = self.work / name
            item.write_text(f"USER_C_FLAGS={flag}\n", encoding="ascii")
            with self.assertRaisesRegex(ValueError, "warning suppression supplied"):
                BUILD["check_default_inputs"]([item], {}, defaults)
        for name in ("USER_C_FLAGS", "LINKER_FLAGS", "C_DEFINES", "CL"):
            with self.assertRaisesRegex(ValueError, "environment variable"):
                BUILD["check_default_inputs"]([], {name: flag}, defaults)
        banner = "WARNING: x64 Native compiling isn't supported. Using cross compilers."
        defaults += [["RDCU_WDK71", "bin/setenv.bat", "fixture", "banner", banner]]
        log = self.work / "build.log"
        log.write_text(f"{banner}\n--- stage/buildfre.log ---\nlink -out:test.sys -machine:ix86 @link.rsp\n{flag}\n", encoding="ascii")
        self.assertEqual(BUILD["warning_lines"](log, defaults), [])
        for line in (" /IGNORE:4070", "cl /w file.c", "x.asm(1): warning A4011: alignment",
                     " 3 files compiled - 8 Warnings", banner + " (changed)", flag):
            with self.subTest(line=line):
                log.write_text(line, encoding="ascii")
                self.assertEqual(BUILD["warning_lines"](log, defaults), [line])
        diagnostic = "sample.c(1): warning C4005: one diagnostic"
        log.write_text(f"4 files compiled - 1 Warning\n--- stage/buildfre.wrn ---\n{diagnostic}\n",
                       encoding="ascii")
        self.assertEqual(BUILD["warning_lines"](log), [diagnostic])

    def test_wdk_cflags_and_path_notice_evidence(self):
        relative = "bin/i386mk.inc"
        make = self.work / relative
        make.parent.mkdir()
        make.write_text("CFLAGS=$(USER_C_FLAGS) /wd4603 /wd4627\n", encoding="ascii")
        row = ["RDCU_WDK71", relative, sha256(make.read_bytes()).hexdigest(), "flag", "/wd4627"]
        table = self.work / "kit.json"
        table.write_text(json.dumps([row]), encoding="ascii")
        defaults = list(BUILD["kit_defaults"](self.work, {"RDCU_WDK71": str(self.work)}, table))
        sources = self.work / "sources"
        sources.write_text("USER_C_FLAGS=/wd4627", encoding="ascii")
        with self.assertRaisesRegex(ValueError, "supplied by build input"):
            BUILD["check_default_inputs"]([sources], {}, defaults)
        with self.assertRaisesRegex(ValueError, "environment variable"):
            BUILD["check_default_inputs"]([], {"USER_C_FLAGS": "/wd4627"}, defaults)

        log = self.work / "build.log"
        summary = "    1 file compiled - 1 Warning"
        run = ("path contains nonexistant c:\\missing, removing\n"
               "BUILD: Compiling and Linking c:\\stage directory\n")
        sidecar = "\n--- c:\\stage\\buildfre.log ---\n1> cl @i386/cl.rsp\n1> /wd4627\n"
        log.write_text(run + summary + sidecar, encoding="ascii")
        self.assertEqual(BUILD["warning_lines"](log, defaults), [])
        log.write_text(run + summary, encoding="ascii")
        self.assertEqual(BUILD["warning_lines"](log, defaults), [summary])
        log.write_text(run + "    1 file compiled\n"
                       "BUILD: Compiling and Linking c:\\other directory\n" + summary
                       + sidecar + "\n--- c:\\other\\buildfre.log ---\n", encoding="ascii")
        self.assertEqual(BUILD["warning_lines"](log, defaults), [summary])
        warning = "sample.c(1): warning C4161: mismatched pack"
        error = "sample.c(1): error C2220: warning treated as error"
        log.write_text(run + summary + sidecar + warning + "\n" + error
                       + "\n--- c:\\stage\\buildfre.err ---\nunparsed diagnostic\n", encoding="ascii")
        findings = BUILD["warning_lines"](log, defaults)
        self.assertIn(warning, findings)
        self.assertIn(error, findings)
        self.assertTrue(any("Nonempty diagnostic sidecar" in line for line in findings))

    def test_kit_flag_count_per_command(self):
        flag = "/wd4627"
        link = "/IGNORE:4000,4001,4002"
        defaults = [["RDCU_WDK71", "bin/amd64mk.inc", "fixture", "flag", flag],
                    ["RDCU_WDK71", "bin/makefile.new", "fixture", "flag", link]]
        log = self.work / "build.log"
        compile_trace = f"1> cl @c:/obj/amd64/cl.rsp\n1> {flag}\n"
        link_trace = f"1> link.exe /machine:amd64 @lnk.rsp\n1>{link}\n"
        restart = "1>file.obj : restarting link with /LTCG\n"
        clean = compile_trace * 2 + link_trace + restart + f"1>{link}\n"

        def findings(trace):
            log.write_text("--- c:/stage/buildfre.log ---\n" + trace, encoding="ascii")
            return BUILD["warning_lines"](log, defaults)

        self.assertEqual(findings(clean), [])
        self.assertTrue(any("found 2" in line for line in findings(compile_trace + f"1> {flag}\n")))
        self.assertTrue(any("found 2" in line for line in findings(link_trace + f"1>{link}\n")))
        self.assertTrue(any("found 0" in line for line in findings(compile_trace.splitlines()[0] + "\n")))
        self.assertEqual(findings(f"1> {flag}\n"), [f"1> {flag}"])

    def test_key_check_scans_native_payload_without_exclusions(self):
        payload = self.work / "base"
        payload.mkdir()
        fixture = payload / "driver.sys"
        fixture.write_bytes(b"first-party")
        check = PS(SCRIPTS / "check-keys.ps1", "-Root", self.work, "-Path", payload)
        result = subprocess.run(check, capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("1 file(s)", result.stdout)
        fixture.write_bytes(b"-----BEGIN " + b"EC PRIVATE KEY-----")
        result = subprocess.run(check, capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("driver.sys holds a PEM", result.stdout + result.stderr)

    def test_shipped_names_inventory(self):
        marker = self.work / "src/wdm/cm/sources"
        marker.parent.mkdir(parents=True)
        marker.touch()
        for arch in ("x86", "amd64"):
            image = self.work / f"out/wdm/{arch}/release/cm/rdcucm.sys"
            image.parent.mkdir(parents=True)
            image.write_bytes(b"rdcucm.sys")
        check = PS(SCRIPTS / "check-names.ps1", "-Root", self.work)
        shipped = subprocess.run(check + ["-ReleaseOnly"], capture_output=True, text=True)
        self.assertEqual(shipped.returncode, 0, shipped.stdout + shipped.stderr)
        developer = subprocess.run(check, capture_output=True, text=True)
        self.assertNotEqual(developer.returncode, 0)
        self.assertIn(r"out\wdm\x86\qemu\cm\rdcucm.sys is missing", developer.stdout + developer.stderr)
        for arch in ("x86", "amd64"):
            qemu = self.work / f"out/wdm/{arch}/qemu/cm/rdcucm.sys"
            qemu.parent.mkdir(parents=True)
            qemu.write_bytes(b"xhcicm present")
        shipped = subprocess.run(check + ["-ReleaseOnly"], capture_output=True, text=True)
        self.assertEqual(shipped.returncode, 0, shipped.stdout + shipped.stderr)
        developer = subprocess.run(check, capture_output=True, text=True)
        self.assertNotEqual(developer.returncode, 0)
        self.assertIn("names xhcicm", developer.stdout + developer.stderr)
        image.unlink()
        shipped = subprocess.run(check + ["-ReleaseOnly"], capture_output=True, text=True)
        self.assertNotEqual(shipped.returncode, 0)
        self.assertIn(r"out\wdm\amd64\release\cm\rdcucm.sys is missing", shipped.stdout + shipped.stderr)

    def test_build_warning_fixtures_with_release_flag(self):
        suite = SCRIPTS.parent / "tests/test-checks.ps1"
        result = subprocess.run(
            PS(suite, "-WorkDir", self.work, "-Shard", "3/100"),
            env=dict(os.environ, RDCU_RELEASE_BUILD="1"), capture_output=True, text=True,
        )
        output = result.stdout + result.stderr
        self.assertEqual(result.returncode, 0, output)
        self.assertIn("PASS  build-ehci clean reaches the image step with pending output", output)
        self.assertIn("PASS  build-ehci clean publishes fresh output and clears its marker", output)
        self.assertIn("PASS  build-ehci image reports the failure", output)

    def test_shard_inventory(self):
        shard = CUT["verify_check_shards"]
        inventory = CUT["check_case_inventory"]
        expected = inventory("CASE 0.100.1\nCASE 0.200.1\nCASE 1.500.1\n", {0, 1})
        outputs = ["CASE 0.100.1: red\nCASE 0.200.1: blue\nAll 2 cases passed\n",
                   "CASE 1.500.1: green\nAll 1 cases passed\n"]
        self.assertEqual(shard(outputs, expected), 3)
        for changed in ([outputs[0], ""], [outputs[0], outputs[0]],
                        [outputs[0].replace("0.200.1", "0.100.1"), outputs[1]],
                        [outputs[0].replace("0.200.1", "0.300.1"), outputs[1]],
                        ["CASE 0.100.1: red\nAll 1 cases passed\n", outputs[1]]):
            with self.assertRaises(ValueError):
                shard(changed, expected)
        # A case skipped because Windows refused a symbolic link for lack of
        # privilege counts as seen; a skip for any other reason fails.
        skipped = ["CASE 0.100.1: red\nSKIP 0.200.1: blue: symbolic links need a privilege this shell lacks\n"
                   "All 1 cases passed\n", outputs[1]]
        self.assertEqual(shard(skipped, expected), 3)
        self.assertEqual(shard([skipped[0].replace("\n", "\r\n"), outputs[1]], expected), 3)
        with self.assertRaises(ValueError):
            shard(["CASE 0.100.1: red\nCASE 0.200.1: blue\n"
                   "SKIP 0.200.1: blue: symbolic links need a privilege this shell lacks\nAll 2 cases passed\n",
                   outputs[1]], expected)
        for reason in ("a symbolic link could not be made: access denied", "not run",
                       "symbolic links need a privilege this shell lacks, and more"):
            with self.subTest(reason=reason), self.assertRaises(ValueError):
                shard([skipped[0].replace("symbolic links need a privilege this shell lacks", reason), outputs[1]],
                      expected)
        with self.assertRaises(ValueError):
            shard([skipped[0] + "SKIP 0.200.1: blue: symbolic links need a privilege this shell lacks\n",
                   outputs[1]], expected)
        suite = SCRIPTS.parent / "tests/test-checks.ps1"
        count_only = subprocess.run(PS(suite, "-CaseInventory", "-WorkDir", self.work / "absent"),
                                    text=True, capture_output=True, check=True)
        self.assertGreater(len(inventory(count_only.stdout, CUT["check_shard_groups"](suite))), 1000)
        self.assertFalse((self.work / "absent").exists())

    def test_finish_uses_launcher_signing_verifiers_with_an_older_candidate(self):
        out = self.work
        root = out / "candidate"
        scripts = root / "scripts"
        scripts.mkdir(parents=True)
        verifier = scripts / "verify-downloads.py"
        verifier.write_bytes(b"# Older interface with --root\r\n")
        plan = out / "signing-plan.json"
        plan.write_text(json.dumps({"Thumbprint": "AB" * 20}), encoding="ascii")
        meta = dict(root=str(root), tooling=str(scripts), core=str(root), ehci=str(root),
                    function=str(root), version="0.1.8.0", date="2024-01-02", scope="noboot",
                    sign="Test", dry_run=True)
        finish = CUT["finish_cut"]

        def verify_steps(out, name, action, *, keep_going):
            if name in ("verify-final-downloads", "final-base-authenticode", "signed-fd-check"):
                action(out / (name + ".log"))

        for override in (None, "CD" * 20):
            with self.subTest(override=override):
                command = Mock()
                with patch.dict(finish.__globals__, load_meta=Mock(return_value=meta),
                                step=verify_steps, check_version=Mock(), command=command,
                                require_files=Mock(), manifest_at=Mock(), checked_payload=Mock()):
                    finish(out, signer_thumbprint=override)
                verify, ps, helper = [call.args[0] for call in command.call_args_list]
                self.assertIn(verifier, verify)
                self.assertNotIn("--candidate", verify)
                self.assertIn(str(SCRIPTS / "verify-release-signing.ps1"), ps)
                self.assertIn(SCRIPTS / "fill-sign-win.py", helper)
                for args, flag in ((ps, "-SignerThumbprint"), (helper, "--signer-thumbprint")):
                    if override is None:
                        self.assertNotIn(flag, args)
                    else:
                        self.assertEqual(args[-2:], [flag, override])

    def test_empty_or_missing_cut_inputs(self):
        for empty in (False, True):
            out = self.work / str(empty)
            logs = out / "logs"
            logs.mkdir(parents=True)
            root = out / "source"
            root.mkdir()
            base = out / "signed-base"
            final = out / "verified-final"
            if empty:
                for directory in (base, final / "base"):
                    directory.mkdir(parents=True)
                    (directory / "SHA256.TXT").touch()
            readme = out / "readme.txt"
            readme.write_bytes(b"fixture\r\n")
            meta = dict(root=str(root), tooling=str(SCRIPTS), core=str(root), ehci=str(root),
                        function=str(root), version="1.2.3.4",
                        date="2024-01-02", scope="98-up", readme=str(readme), sign="None",
                        dry_run=True)
            CUT["save_meta"](out, meta)
            CUT["finish_cut"](out)
            rows = (out / "CUT-REPORT.txt").read_text().splitlines()
            for name in ("check-signing-changes", "repack", "verify-final-downloads",
                         "final-version", "final-base-catalogs",
                         "final-key-check", "final-warning-audit", "record"):
                self.assertTrue(any(row.startswith(name + " FAIL ") for row in rows), rows)
            self.assertFalse((out / "downloads").exists())
            with self.assertRaisesRegex(ValueError, "No check or build logs"):
                CUT["audit_cut_warnings"](set(), logs / "audit.log")
            blank = logs / "blank.log"
            blank.touch()
            with self.assertRaisesRegex(ValueError, "Missing or empty input"):
                CUT["audit_cut_warnings"]({blank}, logs / "audit.log", required=[blank])
            with self.assertRaisesRegex(ValueError, "Base payload is missing"):
                PACK["input_files"](base, readme, root)

    def with_guide(self, files, data=None):
        """Fixture members with actual root text where the verifier requires it."""
        guide = self.work / "guide-fixture.txt"
        guide.write_bytes((SCRIPTS.parent / "docs/using/integrate.txt").read_bytes() if data is None else data)
        files = {name: guide if name.lower() == "integrate.txt" else path for name, path in files.items()}
        if any(name.lower() == "settings.txt" for name in files):
            settings = self.work / "settings-fixture.txt"
            settings.write_bytes(b"Settings\r\n")
            files = {name: settings if name.lower() == "settings.txt" else path for name, path in files.items()}
        if "usbdrv/serial/95/rdcuserw.inf" in files:
            files["usbdrv/serial/95/rdcuserw.inf"] = self.serial_95_inf()
        return files

    def serial_95_inf(self):
        path = self.work / "serial95-fixture.inf"
        path.write_bytes(b"%Port% = RDCUSER.Port,RDCUSER\\PORT\r\n[RDCUSER.Port]\r\nAddReg=RDCUSER.Port.AddReg\r\n"
                         b"[RDCUSER.Port.AddReg]\r\nHKR,,DevLoader,,*vcomm\r\nHKR,,PortDriver,,rdcusrpd.vxd\r\n")
        return path

    def write_floppies(self, directory, files, version):
        family_files = {name: path.read_bytes() for name, path in files.items()
                        if name.lower().startswith(("nt-x86/", "nt-x64/"))}
        for name, data in floppy_members(family_files, version).items():
            (directory / name).write_bytes(data)
            (directory / (name + ".sha256")).write_bytes(PACK["manifest"]({name: sha256(data).hexdigest()}))

    def copy_f6_templates(self, root):
        for template, _ in PACK["F6"]["F6_TEMPLATES"].values():
            target = root / template
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(SCRIPTS.parent / template, target)

    def repack_source(self):
        root = self.work / "repack-source"
        self.copy_f6_templates(root)
        for name in ("LICENSE", "LICENSE-docs.md", PACK["VERIFY"]["INTEGRATE_SOURCE"]):
            target = root / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(SCRIPTS.parent / name, target)
        (root / PACK["SETTINGS_SOURCE"]).write_bytes(b"Settings fixture\r\n")
        return root

    def with_f6(self, files):
        src = SCRIPTS.parent / "src/wdm"
        return {**files, "nt-x86/txtsetup.oem": src / "txtsetup.oem",
                "nt-x64/txtsetup.oem": src / "txtsetup-amd64.oem",
                "nt-x86/rdcuxhci.sys": files["setup.exe"], "nt-x86/rdcuhlpr.sys": files["setup.exe"],
                "nt-x64/rdcuxhci.sys": files["setup.exe"],
                "nt-x86/rdcuxhci.inf": src / "rdcuxhci.inf",
                "nt-x64/rdcuxhci.inf": src / "rdcuxhci-amd64.inf",
                "nt-x64/rdcuxhci.cat": files["setup.exe"],
                "nt-x64/rdcutest.cer": files["setup.exe"]}

    def test_verify_requires_the_f6_cut_guide(self):
        verify = PACK["VERIFY"]
        payload = self.work / "payload"
        payload.write_bytes(b"fixture")
        names = verify["REQUIRED"] | verify["TREE_REQUIRED"] | verify["PUBLISHED_ROOT"]
        names |= {"boot/readme.txt", "98-me/fe/rdcuxhci.inf", "integrate.txt"}
        names |= verify["OLDER_REQUIRED"]  # a full download from 0.1.5.0 on
        names.add("SETTINGS.TXT")
        path = self.work / "rdc-usb-windows-0.1.9.0.zip"

        def run(label, data):
            if path.exists():
                path.unlink()
            files = self.with_f6(self.with_guide(dict.fromkeys(names, payload), data))
            self.write_floppies(self.work, files, "0.1.9.0")
            PACK["write_zip"](path, files, date(2024, 1, 2))
            return subprocess.run([sys.executable, "-I", "-B", SCRIPTS / "verify-downloads.py",
                                   self.work, self.work / label, "--version", "0.1.9.0",
                                   "--release-scope", "full"],
                                  capture_output=True, text=True)

        self.assertEqual(run("good", (SCRIPTS.parent / "releases/0.1.9.0/INTEGRATE.TXT").read_bytes()).returncode, 0)
        with self.subTest(label="unapproved guide with valid hashes"):
            result = run("draft", b"Draft, not approved.\r\n")
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("INTEGRATE.TXT differs from", result.stderr)
        for label, data in (("nul", b"Guide\x00\r\n"), ("ff", b"Guide \xff\r\n"), ("lf", b"Guide\r\nbare\n"), ("cr", b"Guide\rmore\r\n"),
                            ("noeol", b"Guide")):
            with self.subTest(label):
                result = run(label, data)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("INTEGRATE.TXT must be ASCII with CRLF", result.stderr)

    def test_verify_requires_the_published_historical_guide(self):
        verify = PACK["VERIFY"]
        payload = self.work / "payload"
        payload.write_bytes(b"fixture")
        names = verify["REQUIRED"] | verify["TREE_REQUIRED"] | verify["PUBLISHED_ROOT"] | verify["OLDER_REQUIRED"]
        names |= {"boot/readme.txt", "98-me/fe/rdcuxhci.inf", "integrate.txt"}
        members = dict.fromkeys(names, payload)

        root = self.work / "source"
        for version in ("0.1.5.0", "0.1.6.0", "0.1.7.0", "0.1.8.0"):
            relative = Path("releases") / version / "INTEGRATE.TXT"
            guide = root / relative
            guide.parent.mkdir(parents=True)
            shutil.copyfile(SCRIPTS.parent / relative, guide)
            path = self.work / PACK["downloads"](version)[0]
            with self.subTest(version=version):
                PACK["write_zip"](path, {**members, "integrate.txt": guide}, date(2024, 1, 2))
                verify["verify_versioned_archive"](path, version, "full", root)
                path.unlink()
                files = self.with_guide(members, b"Draft, not approved.\r\n")
                PACK["write_zip"](path, files, date(2024, 1, 2))
                with self.assertRaisesRegex(ValueError, re.escape(f"INTEGRATE.TXT differs from {guide}")):
                    verify["verify_versioned_archive"](path, version, "full", root)
                guide.unlink()
                missing = f"Missing historical INTEGRATE.TXT snapshot: {guide}"
                with self.assertRaisesRegex(ValueError, re.escape(missing)):
                    verify["verify_versioned_archive"](path, version, "full", root)

    def test_verify_uses_the_candidate_texts_for_a_rehearsal(self):
        version = "0.1.9.0"
        verify = PACK["VERIFY"]
        names = verify["REQUIRED"] | verify["TREE_REQUIRED"] | verify["PUBLISHED_ROOT"] | verify["OLDER_REQUIRED"]
        names |= {"boot/readme.txt", "98-me/fe/rdcuxhci.inf", "integrate.txt", "settings.txt"}
        fixture = self.work / "payload"
        fixture.write_bytes(b"fixture")
        source_guide = SCRIPTS.parent / "docs/using/integrate.txt"
        root = self.work / "candidate"
        self.copy_f6_templates(root)
        guide = root / "docs/using/integrate.txt"
        guide.parent.mkdir(parents=True)
        guide.write_bytes(source_guide.read_bytes() + b"Rehearsal wording.\r\n")
        settings = root / verify["SETTINGS_SOURCE"]
        settings.write_bytes(b"Candidate settings.\r\n")
        files = self.with_f6(self.with_guide(dict.fromkeys(names, fixture)))
        published_settings = files["settings.txt"]
        self.write_floppies(self.work, files, version)
        path = self.work / PACK["downloads"](version)[0]
        launch = [sys.executable, "-I", "-B", SCRIPTS / "verify-downloads.py", self.work]

        snapshot = root / "releases" / version / "INTEGRATE.TXT"
        snapshot.parent.mkdir(parents=True)
        shutil.copyfile(source_guide, snapshot)
        for label, flags, expected in (("candidate", ["--candidate"], guide),
                                       ("published", [], snapshot)):
            for source in (guide, snapshot):
                for settings_member in (settings, published_settings):
                    with self.subTest(mode=label, guide=source, settings=settings_member):
                        path.unlink(missing_ok=True)
                        members = {**files, "integrate.txt": source, "settings.txt": settings_member}
                        PACK["write_zip"](path, members, date(2024, 1, 2))
                        dest = self.work / f"verified-{label}-{source.parent.name}-{settings_member.name}"
                        result = subprocess.run([*launch, dest, "--version", version,
                                                 "--release-scope", "full", "--root", root, *flags],
                                                capture_output=True, text=True)
                        if source != expected:
                            self.assertNotEqual(result.returncode, 0)
                            self.assertIn(f"INTEGRATE.TXT differs from {expected}", result.stderr)
                        elif flags and settings_member != settings:
                            self.assertNotEqual(result.returncode, 0)
                            self.assertIn(f"SETTINGS.TXT differs from {settings}", result.stderr)
                        else:
                            self.assertEqual(result.returncode, 0, result.stderr)

    def test_verify_requires_ascii_crlf_settings_from_0_1_9_0(self):
        verify = PACK["VERIFY"]
        payload = self.work / "payload"
        payload.write_bytes(b"fixture")
        names = verify["REQUIRED"] | verify["TREE_REQUIRED"] | verify["PUBLISHED_ROOT"] | verify["OLDER_REQUIRED"]
        names |= {"98-me/fe/rdcuxhci.inf", "INTEGRATE.TXT", "98-me/rdcuxhci.sys",
                  "98-me/rdcuxhci.inf", "98-me/rdcumsio.pdr"}
        names.update(f"tools/rdcuinst/{name}.exe" for name in
                     ("rdcudi", "rdcuwiz", "rdcuscr", "rdcufin", "rdcuin64",
                      "rdcuwz64", "rdcusc64", "rdcufn64", "rdcuwz31"))
        files = self.with_guide(dict.fromkeys(names, payload))
        settings = self.work / "settings.txt"

        def run(version, members, label):
            zip_dir = self.work / label
            zip_dir.mkdir()
            PACK["write_zip"](zip_dir / f"rdc-usb-windows-{version}.zip", members, date(2024, 1, 2))
            if version == "0.1.9.0":
                self.write_floppies(zip_dir, members, version)
            return subprocess.run([sys.executable, "-I", "-B", SCRIPTS / "verify-downloads.py",
                                   zip_dir, self.work / f"extracted-{label}", "--version", version],
                                  capture_output=True, text=True)

        historical_guide = SCRIPTS.parent / "releases/0.1.8.0/INTEGRATE.TXT"
        result = run("0.1.8.0", {**files, "boot/readme.txt": payload, "INTEGRATE.TXT": historical_guide}, "old")
        self.assertEqual(result.returncode, 0, result.stderr)
        files = self.with_f6(files)
        files["INTEGRATE.TXT"] = SCRIPTS.parent / "releases/0.1.9.0/INTEGRATE.TXT"
        result = run("0.1.9.0", files, "missing")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("Incomplete release base: ['settings.txt']", result.stderr)
        files["SETTINGS.TXT"] = settings
        settings.write_bytes(b"Settings\n")
        result = run("0.1.9.0", files, "bare-lf")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("SETTINGS.TXT must be ASCII with CRLF line endings", result.stderr)
        settings.write_bytes(b"Settings\r\n")
        result = run("0.1.9.0", files, "current")
        self.assertEqual(result.returncode, 0, result.stderr)

    def test_older_versions_need_no_guide(self):
        root = self.work / "root"
        (root / "docs/using").mkdir(parents=True)
        for name in ("LICENSE", "LICENSE-docs.md"):
            (root / name).write_bytes(b"licence\r\n")
        readme = self.work / "readme.txt"
        readme.write_bytes(b"Fixture\r\n")
        base = self.work / "base"
        base.mkdir()
        (base / "a.bin").write_bytes(b"a")
        files = PACK["input_files"](base, readme, root, "0.1.4.0")
        self.assertNotIn("INTEGRATE.TXT", files)
        (root / "docs/using/integrate.txt").write_bytes(b"Guide\r\n")
        self.assertNotIn("INTEGRATE.TXT", PACK["input_files"](base, readme, root, "0.1.4.0"))
        self.assertIn("INTEGRATE.TXT", PACK["input_files"](base, readme, root, "0.1.5.0"))
        (root / "docs/using/integrate.txt").unlink()
        with self.assertRaisesRegex(ValueError, "Missing or empty root documentation"):
            PACK["input_files"](base, readme, root, "0.1.5.0")

    def test_make_packages_older_version_needs_no_guide_source(self):
        root = self.work / "root"
        (root / "docs/using").mkdir(parents=True)
        (root / "src/include").mkdir(parents=True)
        (root / "src/include/rdcu_version.h").write_text(
            "".join(f"#define RDCU_VERSION_{part} {value}\n"
                    for part, value in (("MAJOR", 0), ("MINOR", 1), ("PATCH", 4), ("BUILD", 0))), encoding="ascii")
        (root / "docs/using/otherpkgs.txt").write_bytes(b"Format: 1\r\n")
        payload = self.work / "payload"
        payload.mkdir()
        (payload / "a.bin").write_bytes(b"a")
        readme = self.work / "readme.txt"
        readme.write_bytes(b"Fixture\r\n")
        out = self.work / "out"
        out.mkdir()
        result = subprocess.run(PS(SCRIPTS / "make-packages.ps1", "-Root", root, "-ReleaseZip", "-Version", "0.1.4.0",
                                   "-ReleaseDate", "2024-01-02", "-Payload", payload, "-Readme", readme, "-ZipOut", out),
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        text = " ".join(result.stdout.split())
        self.assertNotIn("integrate.txt is missing", text)
        self.assertIn("exists; give a new folder", text)

    def test_verify_refuses_extdrv_and_retired_archive(self):
        verify = PACK["VERIFY"]
        payload = self.work / "payload"
        payload.write_bytes(b"fixture")
        names = verify["REQUIRED"] | verify["TREE_REQUIRED"] | verify["PUBLISHED_ROOT"]
        names |= {"boot/readme.txt", "98-me/fe/rdcuxhci.inf", "integrate.txt"}
        names |= verify["OLDER_REQUIRED"]  # a full download from 0.1.5.0 on
        names |= verify["SERIAL_9X"] | verify["SERIAL_NT_X86"] | verify["SERIAL_95"]
        base = self.with_f6(self.with_guide(dict.fromkeys(names | {"SETTINGS.TXT"}, payload)))
        path = self.work / "rdc-usb-windows-1.2.3.4.zip"
        stamp = date(2024, 1, 2)

        def run(label):
            return subprocess.run([sys.executable, "-I", "-B", SCRIPTS / "verify-downloads.py",
                                   self.work, self.work / label, "--version", "1.2.3.4",
                                   "--release-scope", "full"],
                                  capture_output=True, text=True)

        self.write_floppies(self.work, base, "1.2.3.4")
        PACK["write_zip"](path, base, stamp)
        result = run("base")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

        for suffix in ("ZIP", "ZIP.sha256"):
            with self.subTest(retired_suffix=suffix):
                extra = self.work / f"rdc-usb-windows-1.2.3.4-EXTERNAL.{suffix}"
                extra.write_bytes(b"retired download file")
                result = run(f"retired-{suffix}")
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(f"unexpected external download: {extra.name}", result.stderr)
                extra.unlink()

        for index, member in enumerate(("eXtDrV/vendor/driver.inf", "tools/eXtDrV/driver.inf")):
            with self.subTest(member=member):
                path.unlink()
                PACK["write_zip"](path, base | {member: payload}, stamp)
                result = run(f"vendor-{index}")
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("EXTDRV is forbidden", result.stderr)

    def test_verify_instructions_include_unsigned_build_option(self):
        readme = (SCRIPTS / "README.md").read_text(encoding="ascii")
        verifier = readme.split("- `verify-downloads.py` extracts", 1)[1].split("\n- ", 1)[0]
        self.assertIn("`--build-version <version>`", verifier)
        self.assertIn("`--allow-unsigned`", verifier)

    def test_verify_f6_layout_by_version(self):
        verify = PACK["VERIFY"]
        names = verify["REQUIRED"] | verify["TREE_REQUIRED"] | verify["PUBLISHED_ROOT"]
        names |= verify["OLDER_REQUIRED"] | verify["CM_OLDER"]
        names |= set().union(*verify["STORAGE_OLDER"])
        names |= {"98-me/fe/rdcuxhci.inf", "integrate.txt", "settings.txt", "98-me/rdcuxhci.sys",
                  "98-me/rdcuxhci.inf", "98-me/rdcumsio.pdr",
                  "nt-x86/rdcuxhci.sys", "nt-x86/rdcuxhci.inf", "nt-x86/rdcuhlpr.sys",
                  "nt-x64/rdcuxhci.sys", "nt-x64/rdcuxhci.inf"}
        names.update(f"tools/rdcuinst/{name}.exe" for name in
                     ("rdcudi", "rdcuwiz", "rdcuscr", "rdcufin", "rdcuin64",
                      "rdcuwz64", "rdcusc64", "rdcufn64", "rdcuwz31"))
        payload = self.work / "payload"
        payload.write_bytes(b"fixture")
        base = self.with_guide(dict.fromkeys(names, payload))
        src = SCRIPTS.parent / "src/wdm"
        base["nt-x64/rdcuxhci.inf"] = src / "rdcuxhci-amd64.inf"
        with_f6 = {**base, "nt-x86/txtsetup.oem": src / "txtsetup.oem",
                   "nt-x64/TXTSETUP.OEM": src / "txtsetup-amd64.oem"}

        def run(version, files, label, mutation=None, *, build=False, stray_image=None,
                stray_in_image_dir=False, scope="noboot", unsigned=False):
            downloads = self.work / ("downloads-" + label)
            downloads.mkdir()
            archive = "rdcu-release.zip" if build else f"rdc-usb-windows-{version}.zip"
            if version == "0.1.9.0" and not build:
                files = {**files, "integrate.txt": SCRIPTS.parent / "releases/0.1.9.0/INTEGRATE.TXT"}
            PACK["write_zip"](downloads / archive, files, date(2024, 1, 2))
            images = downloads / "f6/release" if build else downloads
            if tuple(map(int, version.split("."))) >= verify["F6_FROM"] or build:
                family = {name: path.read_bytes() for name, path in files.items()}
                images.mkdir(parents=True, exist_ok=True)
                for name, data in floppy_members(family, version).items():
                    x86 = name == PACK["f6_image_names"](version)["nt-x86"]
                    if x86:
                        if mutation == "missing image":
                            continue
                        if mutation in ("different bytes", "missing tag", "extra file", "CD file"):
                            reader = runpy.run_path(str(SCRIPTS / "check-f6-oem.py"))
                            members, _, _ = reader["read_floppy"](data, name)
                            if mutation == "different bytes":
                                members["rdcuhlpr.sys"] += b"changed"
                            elif mutation == "missing tag":
                                del members["rdcuxhci.sys"]
                            elif mutation == "extra file":
                                members["extra.txt"] = b"extra"
                            else:
                                members["usbd.sy_"] = b"CD file"
                            data = FLOPPY(members)
                        elif mutation == "wrong jump":
                            data = b"\xff\xff\xff" + data[3:]
                        elif mutation == "wrong label":
                            data = data[:9728] + b"BAD_LABEL  " + data[9739:]
                    (images / name).write_bytes(data)
                    if mutation == "missing hash" and x86:
                        continue
                    digest = "0" * 64 if mutation == "wrong hash" else sha256(data).hexdigest()
                    (images / (name + ".sha256")).write_bytes(PACK["manifest"]({name: digest}))
            if build and scope == "full":
                for flavour in ("release", "qemu"):
                    target = downloads / f"base/{flavour}/BOOT/IMAGES/RDCUXP.IMG"
                    target.parent.mkdir(parents=True)
                    target.write_bytes(b"unpacked BOOT image")
            if stray_image:
                directory = images if stray_in_image_dir else downloads
                path = directory / stray_image
                path.parent.mkdir(parents=True, exist_ok=True)
                if stray_image in ("unexpected.ima", "unexpected.dat"):
                    approved = PACK["f6_image_names"](version)["nt-x86"]
                    path.write_bytes((images / approved).read_bytes())
                else:
                    path.write_bytes(b"stray")
            options = ["--release-scope", scope] if scope is not None else []
            if build or unsigned:
                options.append("--allow-unsigned")
            return subprocess.run([sys.executable, "-I", "-B", SCRIPTS / "verify-downloads.py",
                                   downloads, self.work / label, "--build-version" if build else "--version",
                                   version, *options], capture_output=True, text=True)

        large = self.work / "large-driver"
        large.write_bytes(b"x" * 1350000)
        signed = {**with_f6, "nt-x64/rdcutest.cer": payload, "nt-x64/rdcuxhci.cat": payload}
        for version, files, label, mutation, problem in (
                ("0.1.8.0", {**base, "integrate.txt": SCRIPTS.parent / "releases/0.1.8.0/INTEGRATE.TXT"},
                 "old", None, None),
                ("0.1.9.0", base, "missing", None, "nt-x86/txtsetup.oem"),
                ("0.1.9.0", with_f6, "missing-catalog-and-cert", None, "missing catalog nt-x64/rdcuxhci.cat"),
                ("0.1.9.0", with_f6, "unsigned-candidate", None, None),
                ("0.1.9.0", signed, "signed", None, None),
                ("0.1.9.0", {**with_f6, "nt-x64/rdcuxhci.cat": payload},
                 "signed-no-cert", None, "nt-x64/rdcutest.cer"),
                ("0.1.9.0", signed, "missing-image", "missing image", "rdc-usb-f6-2kxp-x86-0.1.9.0.img"),
                ("0.1.9.0", signed, "missing-hash", "missing hash", "rdc-usb-f6-2kxp-x86-0.1.9.0.img.sha256"),
                ("0.1.9.0", signed, "wrong-hash", "wrong hash", "SHA-256"),
                ("0.1.9.0", signed, "differing", "different bytes", "FAT12 bytes differ for rdcuhlpr.sys"),
                ("0.1.9.0", signed, "tag", "missing tag", "missing [Disks] d1 tag rdcuxhci.sys"),
                ("0.1.9.0", signed, "extra", "extra file", "unexpected FAT12 file extra.txt"),
                ("0.1.9.0", signed, "cd", "CD file", "CD file usbd.sy_"),
                ("0.1.9.0", signed, "label", "wrong label", "wrong FAT12 label"),
                ("0.1.9.0", signed, "jump", "wrong jump", "wrong FAT12 boot jump"),
                ("0.1.9.0", {**signed, "nt-x86/rdcuxhci.sys": large}, "full", None, "131072 free bytes"),
                ("0.1.9.0", {**with_f6, "nt-x64/rdcutest.cer": payload},
                 "signed-no-cat", None, "nt-x64/rdcuxhci.cat")):
            with self.subTest(label=label):
                result = run(version, files, label, mutation,
                             unsigned=label in ("unsigned-candidate", "signed-no-cat"))
                output = result.stdout + result.stderr
                if problem:
                    self.assertNotEqual(result.returncode, 0, output)
                    self.assertIn(problem, output)
                else:
                    self.assertEqual(result.returncode, 0, output)
        for version in ("0.1.8.0", "0.1.9.0"):
            with self.subTest(build_version=version):
                result = run(version, with_f6, "build-" + version, build=True)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        # A build archive of an earlier release holds that release's own 64-bit txtsetup.oem.
        preserved = {**with_f6,
                     "nt-x64/TXTSETUP.OEM": SCRIPTS.parent / "releases/0.1.9.0/nt-x64/txtsetup.oem"}
        serial = dict.fromkeys(verify["SERIAL_9X"] | verify["SERIAL_NT_X86"] | verify["SERIAL_95"], payload)
        serial["usbdrv/serial/95/rdcuserw.inf"] = self.serial_95_inf()
        for version, files, accepted in (("0.1.9.0", preserved, True), ("0.2.0.0", {**preserved, **serial}, True),
                                         ("0.2.1.0", {**preserved, **serial}, False),
                                         ("0.2.1.0", {**with_f6, **serial}, True)):
            label = "build-preserved" if files["nt-x64/TXTSETUP.OEM"] != with_f6["nt-x64/TXTSETUP.OEM"] else "build-current"
            with self.subTest(earlier_build=version, label=label):
                result = run(version, files, f"{label}-{version}", build=True)
                output = result.stdout + result.stderr
                self.assertEqual(result.returncode == 0, accepted, output)
                if not accepted:
                    self.assertIn("nt-x64/txtsetup.oem differs from its source template", output)
        full = {**signed, "boot/readme.txt": payload, "boot/images/rdcuxp.img": payload}
        result = run("0.1.8.0", full, "full-build", build=True, scope="full")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        for version in ("0.1.9.0", "0.1.10.0"):
            with self.subTest(default_scope=version):
                result = run(version, full, "boot-default-" + version, scope=None)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("Legacy payload under noboot: boot/", result.stderr)
        result = run("0.1.9.0", full, "full-published", scope="full")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        f6_name = PACK["f6_image_names"]("0.1.9.0")["nt-x86"]
        for stray in (f"BOOT/IMAGES/{f6_name}", f"BOOT/IMAGES/{f6_name}.sha256"):
            result = run("0.1.9.0", {**full, stray: payload}, stray.replace("/", "-"), scope="full")
            self.assertNotEqual(result.returncode, 0)
            self.assertIn(stray, result.stderr)

        root = self.work / "full-source"
        stage = self.work / "full-stage"
        for name, source in full.items():
            if name == "readme.txt":
                continue
            if name == "integrate.txt":
                target = root / verify["INTEGRATE_SOURCE"]
            elif name == "settings.txt":
                target = root / PACK["SETTINGS_SOURCE"]
            else:
                folder = root if name in verify["PUBLISHED_ROOT"] else stage
                target = folder / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, target)
        self.copy_f6_templates(root)
        header = root / "src/include/rdcu_version.h"
        header.parent.mkdir()
        header.write_bytes(
            b"#define RDCU_VERSION_MAJOR 0\r\n#define RDCU_VERSION_MINOR 1\r\n"
            b"#define RDCU_VERSION_PATCH 9\r\n#define RDCU_VERSION_BUILD 0\r\n")
        readme = self.work / "full-readme.txt"
        readme.write_bytes(b"Fixture\r\n")
        for scope in ("full", "noboot"):
            out = self.work / ("repack-" + scope)
            result = subprocess.run(PS(SCRIPTS / "make-packages.ps1", "-ReleaseZip", "-Root", root,
                                       "-Payload", stage, "-Readme", readme,
                                       "-ZipOut", out, "-ReleaseDate", "2024-01-02", "-ReleaseScope", scope),
                                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            self.assertNotEqual(result.returncode, 0, result.stdout)
            if scope == "full":
                # The fixture programs have no version resources. Reaching that
                # gate proves both packing and archive extraction accepted BOOT.
                self.assertIn("payload files verified", result.stdout)
                self.assertIn("fail the version and date check", result.stdout)
            else:
                self.assertIn("Legacy payload under noboot: boot/", result.stdout)
            self.assertFalse(out.exists())
            self.assertFalse(list(out.parent.glob(".repack-*")))

        for stray_image in (PACK["f6_image_names"]("0.1.8.0")["nt-x86"],
                            "rdc-f6-x86-2000-xp.img", "rdc-f6-x64-xp-2003.img", "OTHER.IMG",
                            "OTHER.IMG.SHA256", "extra/stray.img", f"extra/{f6_name}.sha256",
                            "unexpected.ima", "unexpected.dat"):
            with self.subTest(stray_image=stray_image):
                label = "beside-" + stray_image.replace("/", "-")
                result = run("0.1.9.0", signed, label, stray_image=stray_image)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(f"Unexpected floppy image in {self.work / ('downloads-' + label)}:"
                              f" {stray_image}", result.stderr)
        for stray_image in ("OTHER.IMG", "OTHER.IMG.SHA256", f"extra/{f6_name}"):
            with self.subTest(build_stray_image=stray_image):
                label = "image-dir-" + stray_image.replace("/", "-")
                result = run("0.1.9.0", with_f6, label, build=True, stray_image=stray_image,
                             stray_in_image_dir=True)
                output_dir = self.work / ("downloads-" + label)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(f"Unexpected floppy image in {output_dir}: f6/release/{stray_image}", result.stderr)
        # The x64 image name follows the release: 2kxp-x64 up to 0.2.0.0, xp-x64 from 0.2.1.0.
        result = run("0.1.9.0", signed, "x64-name-0.1.9.0", stray_image="rdc-usb-f6-xp-x64-0.1.9.0.img")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(f"Unexpected floppy image in {self.work / 'downloads-x64-name-0.1.9.0'}:"
                      " rdc-usb-f6-xp-x64-0.1.9.0.img", result.stderr)
        inventory = PACK["F6"]["check_image_inventory"]
        for version, old_name, new_name in (
                ("0.2.0.0", "rdc-usb-f6-xp-x64-0.2.0.0.img", "rdc-usb-f6-2kxp-x64-0.2.0.0.img"),
                ("0.2.1.0", "rdc-usb-f6-2kxp-x64-0.2.1.0.img", "rdc-usb-f6-xp-x64-0.2.1.0.img")):
            with self.subTest(x64_name=version):
                images = PACK["f6_image_names"](version)
                self.assertEqual(images["nt-x64"], new_name)
                folder = self.work / ("x64-inventory-" + version)
                folder.mkdir()
                for name in images.values():
                    data = FLOPPY({"txtsetup.oem": b"fixture"})
                    (folder / name).write_bytes(data)
                    (folder / (name + ".sha256")).write_bytes(PACK["manifest"]({name: sha256(data).hexdigest()}))
                inventory(folder, images)
                (folder / old_name).write_bytes(FLOPPY({"txtsetup.oem": b"fixture"}))
                with self.assertRaises(ValueError) as caught:
                    inventory(folder, images)
                self.assertIn(f"Unexpected floppy image in {folder}: {old_name}", str(caught.exception))
        renamed = self.work / "renamed"
        renamed.write_bytes(FLOPPY({"txtsetup.oem": b"fixture"}))
        for name in ("tools/unexpected.ima", "tools/unexpected.dat"):
            with self.subTest(name=name):
                result = run("0.1.9.0", {**signed, name: renamed}, Path(name).name)
                self.assertNotEqual(result.returncode, 0, result.stdout)
                self.assertIn(f"unexpected F6 media file: {name}", result.stderr)
        ordinary = with_f6
        for stray in ("BOOT/SETUP-NT/X86/TXTSETUP.OEM", "nt3-4/txtsetup.oem",
                      "USBDRV/hid/nt-x86/txtsetup.oem", "98-me/txtsetup.oem", "cm/txtsetup.oem",
                      "tools/RDCUBOOT", "nt-x86/HIDCLASS.SY_", "nt-x86/rdcuf632.img",
                      "USBDRV/floppy/extra.img", "rdcu-f6-x86.img", "rdcuf632.img",
                      "nt-x86/WDMHOST.SYS", f"nt-x86/{f6_name}.sha256",
                      PACK["f6_image_names"]("0.1.9.0")["nt-x86"]):
            with self.subTest(stray=stray):
                result = run("0.1.9.0", {**ordinary, stray: payload}, stray.replace("/", "-"))
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(stray.lower(), result.stderr.lower())

    def test_sign_changes_cover_only_planned_payload(self):
        root = self.work / "source"
        unsigned = root / "out/dl/base/release"
        signed = self.work / "signed-base"
        src = SCRIPTS.parent / "src/wdm"
        driver = bytearray(128)
        driver[:2] = b"MZ"
        struct.pack_into("<I", driver, 60, 64)
        driver[64:68] = b"PE\0\0"
        files = {"nt-x86/txtsetup.oem": (src / "txtsetup.oem").read_bytes(),
                 "nt-x64/txtsetup.oem": (src / "txtsetup-amd64.oem").read_bytes(),
                 "nt-x86/rdcuxhci.sys": b"x86", "nt-x64/rdcuxhci.sys": bytes(driver),
                 "nt-x86/rdcuhlpr.sys": b"helper", "nt-x86/rdcuxhci.inf": b"[Version]\r\n",
                 "nt-x64/rdcuxhci.inf": b"[Version]\r\nCatalogFile=rdcuxhci.cat\r\n",
                 "nt-x86/unrelated.txt": b"ordinary file"}
        for folder in (unsigned, signed):
            for name, data in files.items():
                path = folder / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)
        plan = self.work / "signing-plan.json"
        plan.write_text(json.dumps({"Images": ["nt-x64/rdcuxhci.sys"],
                                    "Catalogs": [{"Path": "nt-x64/rdcuxhci.cat"}]}), encoding="ascii")
        meta = dict(root=str(root), tooling=str(SCRIPTS), sign="Test", version="0.1.9.0",
                    scope="98-up", unsigned={name: sha256(data).hexdigest() for name, data in files.items()})
        delta = {"nt-x64/rdcuxhci.sys": bytes(driver) + b"signature",
                 "nt-x64/rdcuxhci.cat": b"catalog", "nt-x64/rdcutest.cer": b"certificate"}
        for name, data in delta.items():
            (signed / name).write_bytes(data)
        check = CUT["verify_sign_changes"]
        (signed / "SHA256.TXT").write_bytes(b"rewritten sums")
        check(signed, meta, plan)
        for name, data, problem in (
                ("nt-x64/rdcuxhci.sys", files["nt-x64/rdcuxhci.sys"], "Signing changed bytes"),
                ("nt-x86/unrelated.txt", b"changed", "Signing changed bytes"),
                ("nt-x64/rdcuxhci.cat", None, "Signing changed the release inventory"),
                (PACK["f6_image_names"]("0.1.9.0")["nt-x64"], b"stray", "Signing changed the release inventory")):
            with self.subTest(name=name):
                file = signed / name
                original = file.read_bytes() if file.exists() else None
                if data is None:
                    file.unlink()
                else:
                    file.write_bytes(data)
                with self.assertRaisesRegex(ValueError, problem):
                    check(signed, meta, plan)
                if original is None:
                    file.unlink()
                else:
                    file.write_bytes(original)

        # The cut's packer reads the signed family folders and publishes the
        # two images after writing the zip.
        files = PACK["tree"](signed)
        readme = self.work / "readme.txt"
        readme.write_bytes(b"Fixture\r\n")
        files["readme.txt"] = readme
        downloads = self.work / "downloads"
        PACK["repack"](downloads, "0.1.9.0", date(2024, 1, 2), files, base=signed, source_root=SCRIPTS.parent)
        self.assertEqual({path.name for path in downloads.iterdir()},
                         set(PACK["download_files"]("0.1.9.0")))
        with ZipFile(downloads / PACK["downloads"]("0.1.9.0")[0]) as archive:
            self.assertFalse(any(name.lower().endswith(".img") for name in archive.namelist()))
            self.assertEqual(archive.read("nt-x64/rdcuxhci.sys"), delta["nt-x64/rdcuxhci.sys"])
        for family, name in PACK["f6_image_names"]("0.1.9.0").items():
            image = downloads / name
            result = subprocess.run([sys.executable, "-I", SCRIPTS / "check-f6-oem.py",
                                     "--image", image, "--folder", signed / family], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        result = subprocess.run([sys.executable, "-I", SCRIPTS / "check-f6-oem.py",
                                 "--image", downloads / PACK["f6_image_names"]("0.1.9.0")["nt-x64"],
                                 "--folder", downloads / "rdc-usb-windows-0.1.9.0.zip"],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)

        source_root = self.repack_source()
        version = "0.1.9.0"
        day = date(2024, 1, 2)
        invalid = self.work / "invalid-downloads"
        invalid.mkdir()
        archive = invalid / PACK["downloads"](version)[0]
        for item in downloads.iterdir():
            if item.name not in (archive.name, archive.name + ".sha256"):
                shutil.copyfile(item, invalid / item.name)
        for scope, name in (("noboot", "cm/txtsetup.oem"), ("noboot", "USBD.SY_"),
                            ("noboot", "BOOT/rdcuboot.tag"), ("full", "cm/txtsetup.oem"),
                            ("full", "USBD.SY_")):
            with self.subTest(scope=scope, name=name):
                extra = signed / name
                extra.parent.mkdir(parents=True, exist_ok=True)
                extra.write_bytes(b"extra payload")
                output = self.work / (scope + "-" + extra.name)
                args = ["--base", signed, "--readme", readme, "--root", source_root,
                        "--version", version, "--date", day.isoformat(), "--release-scope", scope]
                try:
                    PACK["write_zip"](archive, PACK["input_files"](signed, readme, source_root, version), day)
                    for mode, dest in (("verify", invalid), ("pack", output)):
                        with self.subTest(mode=mode):
                            result = subprocess.run([sys.executable, "-I", "-B", SCRIPTS / "repack-release.py",
                                                     mode, "--out", dest, *args], capture_output=True, text=True)
                            self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)
                            self.assertIn(name, result.stderr)
                            self.assertFalse(output.exists())
                            self.assertFalse(list(output.parent.glob(".repack-*")))
                finally:
                    extra.unlink()
                    archive.unlink()

        self.copy_f6_templates(root)
        (root / "releases").mkdir()
        (root / "releases/README.md").write_bytes(b"# releases\r\n")
        out = self.work / "cut"
        out.mkdir()
        record = CUT["record_cut"]
        meta.update(sign="None", commit="a" * 40, pins=dict.fromkeys(("core", "ehci", "function"), "a" * 40),
                    gates="GATES PASS", dry_run=False, previous="")

        def fixture_git(args, *, env, **kwargs):
            if "read-tree" in args:
                Path(env["GIT_INDEX_FILE"]).touch()

        for name in ("OTHER.IMG", "OTHER.IMG.SHA256"):
            stray = downloads / name
            stray.write_bytes(b"stray download after the gates started")
            with self.assertRaisesRegex(ValueError, f"Unexpected floppy image.*{re.escape(name)}"):
                record(out, meta, signed, downloads, out / "record.log")
            self.assertFalse((out / "record").exists())
            stray.unlink()
        tree = "040000 tree " + "c" * 40 + "\tsrc\n040000 tree " + "d" * 40 + "\tscripts"
        with patch.dict(record.__globals__, git=Mock(return_value=tree), assert_checkout=Mock(), assert_no_ignored_sources=Mock()):
            with patch.object(subprocess, "run", side_effect=fixture_git):
                record(out, meta, signed, downloads, out / "record.log")
        section = (out / "record/release-section.md").read_text(encoding="ascii")
        # A squash keeps the trees; the cut's own commit does not reach main.
        self.assertIn(f"the Git trees `src` `{'c' * 40}`, `scripts` `{'d' * 40}`.", section)
        self.assertNotIn(meta["commit"], section.replace("is pinned at `" + "a" * 40, ""))
        for name in PACK["downloads"]("0.1.9.0"):
            asset = downloads / name
            self.assertIn(f"| `{name}` | {asset.stat().st_size} | `{sha256(asset.read_bytes()).hexdigest()}` |",
                          section)
        self.assertFalse(any((out / "record/releases/0.1.9.0").rglob("*.img")))

    def test_direct_repack_requires_the_f6_test_certificate(self):
        base = self.work / "base"
        payload = self.work / "payload"
        payload.write_bytes(b"fixture")
        files = self.with_f6({"setup.exe": payload})
        del files["nt-x64/rdcutest.cer"]
        for name, source in files.items():
            target = base / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, target)
        readme = self.work / "readme.txt"
        readme.write_bytes(b"Fixture\r\n")
        out = self.work / "downloads"
        args = [sys.executable, "-I", "-B", SCRIPTS / "repack-release.py", "pack",
                "--base", base, "--readme", readme, "--root", self.repack_source(),
                "--out", out, "--version", "0.1.9.0", "--date", "2024-01-02"]

        result = subprocess.run(args, capture_output=True, text=True)
        self.assertFalse(out.exists(), result.stdout + result.stderr)
        self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn("missing nt-x64/rdcutest.cer", result.stderr)

        result = subprocess.run([*args, "--allow-unsigned"], capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual({path.name for path in out.iterdir()}, set(PACK["download_files"]("0.1.9.0")))

    def test_f6_package_checker(self):
        root = self.work / "package"
        src = SCRIPTS.parent / "src/wdm"
        files = {"nt-x86/txtsetup.oem": (src / "txtsetup.oem").read_bytes(),
                 "nt-x64/txtsetup.oem": (src / "txtsetup-amd64.oem").read_bytes(),
                 "nt-x86/rdcuxhci.sys": b"driver", "nt-x64/rdcuxhci.sys": b"driver",
                 "nt-x86/rdcuhlpr.sys": b"helper", "nt-x86/rdcuxhci.inf": b"[Version]\r\n",
                 "nt-x64/rdcuxhci.inf": (src / "rdcuxhci-amd64.inf").read_bytes()}

        def run(package=root, *options, allow_unsigned=True):
            if allow_unsigned:
                options += ("--allow-unsigned",)
            result = subprocess.run([sys.executable, "-I", SCRIPTS / "check-f6-oem.py",
                                     "--package", package, *options], capture_output=True, text=True)
            return result.returncode, result.stdout + result.stderr

        for rel, data in files.items():
            path = root / rel
            path.parent.mkdir(exist_ok=True, parents=True)
            path.write_bytes(data)
        code, output = run()
        self.assertEqual(code, 0, output)
        self.assertIn("unsigned", output)
        signed = self.work / "signed.zip"
        certificate = "nt-x64/rdcutest.cer"
        for data in (b"certificate", b""):
            with self.subTest(certificate_size=len(data)):
                with ZipFile(signed, "w") as archive:
                    for rel, contents in files.items():
                        archive.writestr(rel, contents)
                    archive.writestr("nt-x64/rdcuxhci.cat", b"catalog")
                    archive.writestr(certificate, data)
                for allow_unsigned in (False, True):
                    with self.subTest(allow_unsigned=allow_unsigned):
                        code, output = run(signed, allow_unsigned=allow_unsigned)
                        self.assertEqual(code, 0 if data else 1, output)
                        if not data:
                            self.assertIn(f"FAIL: empty {certificate}", output)
        source = self.work / "empty-source"
        source.mkdir()
        code, output = run(root, "--root", source)
        self.assertNotEqual(code, 0, output)
        self.assertIn(str(source / "src/wdm/txtsetup.oem"), output)
        self.assertIn(str(source / "src/wdm/txtsetup-amd64.oem"), output)

        template = source / "src/wdm/txtsetup.oem"
        template.parent.mkdir(parents=True)
        template.write_bytes(files["nt-x86/txtsetup.oem"])
        image_name = PACK["f6_image_names"]("0.1.9.0")["nt-x86"]
        image = self.work / image_name
        image.write_bytes(floppy_members(files, "0.1.9.0")[image_name])
        result = subprocess.run([sys.executable, "-I", SCRIPTS / "check-f6-oem.py",
                                 "--image", image, "--folder", root / "nt-x86", "--root", source],
                                capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(str(source / "src/wdm/txtsetup-amd64.oem"), result.stderr)
        full = self.work / "full.zip"
        with ZipFile(full, "w") as archive:
            for rel, data in files.items():
                archive.writestr(rel, data)
            for rel in ("BOOT/SETUP-NT/NT4/TXTSETUP.OEM", "BOOT/CONVERT/NT/TXTSETUP.OEM",
                        "BOOT/IMAGES/RDCUN35X.IMG"):
                archive.writestr(rel, b"boot fixture")
        for rel, data, problem in (
                ("cm/TXTSETUP.OEM.", b"stray", "Unsafe archive path"),
                ("setup.exe", b"\\BOOT\\W9X\\SETUP.EXE", "9x USB boot front end")):
            with self.subTest(archive_member=rel):
                scoped = self.work / "scoped.zip"
                with ZipFile(scoped, "w") as archive:
                    for name, content in {**files, rel: data}.items():
                        archive.writestr(name, content)
                code, output = run(scoped, "--release-scope", "noboot")
                self.assertNotEqual(code, 0, output)
                self.assertIn(problem, output)
        code, output = run(full, "--release-scope", "full")
        self.assertEqual(code, 0, output)
        code, output = run(full)
        self.assertNotEqual(code, 0, output)
        self.assertIn("BOOT/SETUP-NT/NT4/TXTSETUP.OEM", output)
        for rel, data, problem in (
                ("nt-x86/txtsetup.oem", None, "missing"),
                ("nt-x86/txtsetup.oem", files["nt-x86/txtsetup.oem"] + b"# changed\r\n", "template"),
                ("nt-x86/rdcuxhci.sys", None, "tag"),
                ("nt-x86/rdcuhlpr.sys", None, "rdcuhlpr.sys"),
                ("nt-x64/rdcuxhci.inf", None, "rdcuxhci.inf"),
                ("nt3-4/txtsetup.oem", b"stray", "nt3-4/txtsetup.oem"),
                ("BOOT/SETUP-NT/X86/txtsetup.oem", b"stray", "BOOT/SETUP-NT/X86/txtsetup.oem"),
                ("nt-x86/usbd.sy_", b"stray", "usbd.sy_"),
                ("tools/floppy.img", b"stray", "floppy.img")):
            with self.subTest(rel=rel, problem=problem):
                path = root / rel
                path.parent.mkdir(exist_ok=True, parents=True)
                if data is None:
                    path.unlink()
                else:
                    path.write_bytes(data)
                try:
                    code, output = run()
                    self.assertNotEqual(code, 0, output)
                    self.assertIn(problem, output)
                finally:
                    if rel in files:
                        path.write_bytes(files[rel])
                    else:
                        path.unlink()

    def test_f6_rejects_catalogs_outside_the_ordinary_inventory(self):
        checker = SCRIPTS / "check-f6-oem.py"
        source = SCRIPTS.parent / "src/wdm"
        baseline = {"nt-x86/txtsetup.oem": (source / "txtsetup.oem").read_bytes(),
                    "nt-x64/txtsetup.oem": (source / "txtsetup-amd64.oem").read_bytes(),
                    "nt-x86/rdcuxhci.sys": b"x86 driver", "nt-x86/rdcuhlpr.sys": b"helper",
                    "nt-x64/rdcuxhci.sys": b"x64 driver", "nt-x64/rdcuxhci.cat": b"catalog",
                    "nt-x64/rdcutest.cer": b"certificate",
                    "nt-x86/rdcuxhci.inf": b"[Version]\r\n",
                    "nt-x64/rdcuxhci.inf": b"[Version]\r\nCatalogFile=rdcuxhci.cat\r\n"}
        for family, decoration, catalog, accepted in (
                ("nt-x86", "NTamd64", "rdcuxhci.cat", True),
                ("nt-x64", "NTx86", "usbd.sys", True),
                ("nt-x86", "NTx86", "rdcuxhci.cat", False),
                ("nt-x64", "NTamd64", "usbd.sys", False)):
            files = dict(baseline)
            files[f"{family}/rdcuxhci.inf"] += f"CatalogFile.{decoration}={catalog}\r\n".encode("ascii")
            files[f"{family}/usbd.sys"] = b"synthetic unrelated file"
            package = self.work / f"{family}-{decoration}" / "package"
            for name, data in files.items():
                path = package / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)
            image = package.parent / "extra.img"
            with self.subTest(family=family, mode="writer"):
                options = ("-NoCdFiles",) if family == "nt-x86" else ()
                result = subprocess.run(PS(SCRIPTS / "make-f6-floppy.ps1", "-Package", package / family,
                                           "-Out", image, *options), capture_output=True, text=True)
                self.assertEqual(result.returncode == 0, accepted, result.stdout + result.stderr)
                if not accepted:
                    self.assertIn("unexpected catalog", result.stdout + result.stderr)
            if not accepted:
                image.write_bytes(FLOPPY({name.split("/")[1]: data for name, data in files.items()
                                          if name.startswith(family + "/") and not name.endswith("/usbd.sys")}))
            for args in (("--package", package),
                         ("--image", image, "--folder", package / family)):
                with self.subTest(family=family, mode=args[0]):
                    result = subprocess.run([sys.executable, "-I", checker, *args],
                                            capture_output=True, text=True)
                    self.assertEqual(result.returncode == 0, accepted, result.stdout + result.stderr)
                    if not accepted:
                        self.assertIn("unexpected catalog", result.stdout + result.stderr)

    def test_verify_takes_the_64_bit_serial_set_whole_or_not_at_all(self):
        verify = PACK["VERIFY"]
        payload = self.work / "payload"
        payload.write_bytes(b"fixture")
        names = (verify["REQUIRED"] | verify["TREE_REQUIRED"] | verify["PUBLISHED_ROOT"]
                 | verify["OLDER_REQUIRED"] |
                 {"98-me/fe/rdcuxhci.inf", "boot/readme.txt", "integrate.txt", "settings.txt"})
        serial = verify["SERIAL_9X"] | verify["SERIAL_NT_X86"] | verify["SERIAL_95"]
        x64 = verify["SERIAL_NT_X64"]
        self.assertEqual(len(x64), 4)
        files = self.with_f6(self.with_guide(dict.fromkeys(names, payload)))

        def verify_with(present):
            archive = self.work / "base.zip"
            archive.unlink(missing_ok=True)
            members = {**files, **dict.fromkeys(present, payload),
                       "usbdrv/serial/95/rdcuserw.inf": self.serial_95_inf(),
                       "integrate.txt": SCRIPTS.parent / "releases/0.2.0.0/INTEGRATE.TXT"}
            PACK["write_zip"](archive, members, date(2024, 1, 2))
            return verify["verify_versioned_archive"](archive, "0.2.0.0", "full")

        verify_with(serial)
        verify_with(serial | x64)
        for missing in sorted(x64):
            with self.subTest(missing=missing), self.assertRaisesRegex(ValueError, "serial/nt-x64: incomplete"):
                verify_with(serial | (x64 - {missing}))

    def test_verify_requires_serial_triplet_from_0_2_0_0(self):
        verify = PACK["VERIFY"]
        payload = self.work / "payload"
        payload.write_bytes(b"fixture")
        names = (verify["REQUIRED"] | verify["TREE_REQUIRED"] | verify["PUBLISHED_ROOT"]
                 | verify["OLDER_REQUIRED"] |
                 {"98-me/fe/rdcuxhci.inf", "boot/readme.txt", "integrate.txt", "settings.txt"})
        serial = verify["SERIAL_9X"] | verify["SERIAL_NT_X86"] | verify["SERIAL_95"]
        files = self.with_f6(self.with_guide(dict.fromkeys(names, payload)))

        def verify_with(version, present):
            archive = self.work / "base.zip"
            archive.unlink(missing_ok=True)
            members = {**files, **dict.fromkeys(present, payload)}
            if "usbdrv/serial/95/rdcuserw.inf" in present:
                members["usbdrv/serial/95/rdcuserw.inf"] = self.serial_95_inf()
            if version in ("0.1.9.0", "0.2.0.0"):
                members["integrate.txt"] = SCRIPTS.parent / f"releases/{version}/INTEGRATE.TXT"
            PACK["write_zip"](archive, members, date(2024, 1, 2))
            return verify["verify_versioned_archive"](archive, version, "full")

        for family, members in (("98-me", verify["SERIAL_9X"]), ("nt-x86", verify["SERIAL_NT_X86"])):
            for missing in sorted(members):
                with self.subTest(missing=missing), self.assertRaisesRegex(ValueError, f"serial/{family}:"):
                    verify_with("0.2.0.0", serial - {missing})
        verify_with("0.1.9.0", serial - {"usbdrv/serial/98-me/rdcusrpd.vxd",
                                         "usbdrv/serial/nt-x86/rdcuserc.inf"})
        verify_with("0.1.9.0", set())
        verify_with("0.2.0.0", serial)
        for member in sorted(verify["SERIAL_95"]):
            with self.subTest(member=member):
                with self.assertRaisesRegex(ValueError, "Incomplete release base: .*" + re.escape(member)):
                    verify_with("0.2.0.0", serial - {member})

        placeholder = self.work / "placeholder.inf"
        placeholder.write_bytes(b"; RDCU_SERIAL_PORTS_PLACEHOLDER_BEGIN\r\n")
        archive = self.work / "placeholder.zip"
        members = {**files, **dict.fromkeys(serial, payload),
                   "usbdrv/serial/95/rdcuserw.inf": placeholder}
        PACK["write_zip"](archive, members, date(2024, 1, 2))
        with self.assertRaisesRegex(ValueError, "still has the Ports placeholder"):
            verify["verify_versioned_archive"](archive, "0.2.0.0", "full")
        for member, data, fault in (
                ("95/rdcuserw.inf", b"[SerModels]\r\n;95 [RDCUSER.Port]\r\n", "no Ports child in use"),
                ("95/rdcuserw.inf", self.serial_95_inf().read_bytes() + b";95 x\r\n", "no Ports child in use"),
                ("95/rdcuserw.inf", self.serial_95_inf().read_bytes().replace(b"*vcomm", b"*WDMKIT"), "no Ports child in use"),
                ("nt3-4/rdcuserw.inf", b"%Port%=RDCUSER.Port,RDCUSER\\PORT\r\n", "has the Windows 95 Ports child"),
                ("nt3-4/rdcuserw.inf", b"[SerModels]\r\n[RDCUSER.Port]\r\n", "has the Windows 95 Ports child"),
                ("95/rdcusrpd.vxd", b"another VxD", "is not the pinned release's")):
            with self.subTest(fault=fault):
                placeholder.write_bytes(data)
                archive.unlink()
                PACK["write_zip"](archive, {**files, **dict.fromkeys(serial, payload),
                                            "usbdrv/serial/95/rdcuserw.inf": self.serial_95_inf(),
                                            "usbdrv/serial/" + member: placeholder}, date(2024, 1, 2))
                with self.assertRaisesRegex(ValueError, fault):
                    verify["verify_versioned_archive"](archive, "0.2.0.0", "full")

    def test_verify_selects_the_uas_layout_by_version(self):
        verify = PACK["VERIFY"]
        payload = self.work / "payload"
        payload.write_bytes(b"fixture")
        current = verify["REQUIRED"] | verify["TREE_REQUIRED"] | verify["PUBLISHED_ROOT"]
        current |= {"boot/readme.txt", "98-me/fe/rdcuxhci.inf", "integrate.txt"}
        current |= verify["OLDER_REQUIRED"]  # a full download from 0.1.5.0 on
        stamp = date(2024, 1, 2)

        def run(version, names, label):
            path = self.work / f"rdc-usb-windows-{version}.zip"
            if path.exists():
                path.unlink()
            files = self.with_guide(dict.fromkeys(names, payload))
            guide = SCRIPTS.parent / "releases" / version / "INTEGRATE.TXT"
            if "integrate.txt" in files and guide.is_file():
                files["integrate.txt"] = guide
            PACK["write_zip"](path, files, stamp)
            return subprocess.run([sys.executable, "-I", "-B", SCRIPTS / "verify-downloads.py",
                                   self.work, self.work / label, "--version", version],
                                  capture_output=True, text=True)

        # The published downloads, as their recorded inventories list them,
        # keep USBDRV/uas/ and pass with the scope their version implies.
        # These four take the 98-up scope by default.
        self.assertEqual(verify["PUBLISHED_98UP"], {"0.1.1.0", "0.1.2.0", "0.1.3.0", "0.1.4.0"})
        for version in sorted(verify["PUBLISHED_98UP"]):
            with self.subTest(published=version):
                recorded = (SCRIPTS.parent / "releases" / version / "SHA256.TXT").read_text(encoding="ascii")
                names = {line.split("  ", 1)[1] for line in recorded.splitlines() if line.strip()}
                self.assertTrue(any(name.lower().startswith("usbdrv/uas/") for name in names))
                result = run(version, names, "published-" + version)
                self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        historical = names
        result = run("0.1.4.0", historical | {"nt-x64/rdcuas.cat"}, "historical-relocated")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("UAS files outside usbdrv/uas/", result.stderr)
        # 0.1.5.0 is read in the full scope: its boot/readme.txt would be refused in 98-up.
        result = run("0.1.5.0", current, "current")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        result = run("0.1.5.0", current - {"integrate.txt"}, "no-integrate")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("integrate.txt", result.stderr)
        for missing in sorted(verify["UAS_FAMILY"]):
            with self.subTest(missing=missing):
                result = run("0.1.5.0", current - {missing}, "missing-" + missing.replace("/", "-"))
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(missing, result.stderr)
        for stray in ("usbdrv/uas/nt-x64/rdcuas.cat", "usbdrv/uas/readme.txt", "nt-x86/rdcuas.cat",
                      "nt-x64/rdcuasio.inf"):
            with self.subTest(stray=stray):
                result = run("0.1.5.0", current | {stray}, "stray-" + stray.replace("/", "-"))
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("UAS files outside the family folders", result.stderr)
                self.assertIn(stray, result.stderr)

    def test_signed_cut_records_only_after_the_signed_fd_check(self):
        out = self.work / "signed-fd"
        out.mkdir()
        signed, unsigned = {"sign": "Release"}, {"sign": "None"}
        CUT["require_signed_fd"](out, unsigned)
        with self.assertRaisesRegex(ValueError, "has not passed signed-fd-check"):
            CUT["require_signed_fd"](out, signed)
        (out / "CUT-REPORT.txt").write_text("signed-fd-check FAIL 1.0s log\r\n", encoding="ascii")
        with self.assertRaisesRegex(ValueError, "has not passed signed-fd-check"):
            CUT["require_signed_fd"](out, signed)
        (out / "CUT-REPORT.txt").write_text("signed-fd-check PASS 1.0s log\r\n", encoding="ascii")
        CUT["require_signed_fd"](out, signed)
        source = (SCRIPTS / "release-cut.py").read_text(encoding="ascii")
        finish = source[source.index("def finish_cut("):source.index("GUEST_NAMES = ")]
        self.assertLess(finish.index('run("signed-fd-check", signed_fd)'), finish.index('run("record", record)'))
        self.assertIn('"--check-signed", archive, out', finish)
        record = finish[finish.index("    def record(log):"):]
        self.assertIn("require_signed_fd(out, meta)", record[:record.index("run(\"record\", record)")])
        gates = source[source.index("def record_gates("):]
        self.assertIn("require_signed_fd(out, meta)", gates[:gates.index("\ndef ")])

    def test_audit_refuses_extdrv(self):
        audit = runpy.run_path(str(SCRIPTS / "audit-release.py"))
        base = self.work / "base"
        path = base / "eXtDrV/driver.inf"
        path.parent.mkdir(parents=True)
        path.write_bytes(b"fixture")
        bus = base / "nt-x64/rdcuxhci.sys"
        bus.parent.mkdir()
        bus.write_bytes(b"MZ" + bytes(58) + struct.pack("<I", 64) + b"PE\0\0" + bytes(8))
        with self.assertRaisesRegex(ValueError, "EXTDRV is forbidden"):
            audit["inspect_payload"](base, SCRIPTS.parent, base, base, date(2024, 1, 2), "1.2.3.4")
        archive = self.work / "release.zip"
        PACK["write_zip"](archive, {"eXtDrV/driver.inf": path}, date(2024, 1, 2))
        with self.assertRaisesRegex(ValueError, "EXTDRV is forbidden"):
            audit["verify_unsigned"](archive, {"eXtDrV/driver.inf": path}, date(2024, 1, 2))

    def test_cut_refuses_retired_download_label(self):
        archived = self.work / "rdc-usb-windows-1.2.3.3-external.zip"
        archived.write_bytes(b"previous release archive")
        (self.work / "SHA256.TXT").write_bytes(b"previous base inventory")
        out = self.work / "out"
        out.mkdir()
        readme = self.work / "approved.txt"
        args = argparse.Namespace(readme=readme, previous=self.work, out=out, dry_run=False)
        self.assertEqual(CUT["previous_snapshot"](args, self.work, "1.2.3.4"), self.work)
        text = b"rdc-usb-windows-1.2.3.4.zip\r\nPreviously: rdc-usb-windows-1.2.3.3-external.zip\r\n"
        readme.write_bytes(text)
        self.assertEqual(CUT["readme_for"](args, self.work, "1.2.3.4", self.work).read_bytes(), text)
        readme.write_bytes(text + b"RDC-USB-WINDOWS-1.2.3.4-EXTERNAL.ZIP\r\n")
        with self.assertRaisesRegex(ValueError, r"release readme names .*1\.2\.3\.4-external\.zip"):
            CUT["readme_for"](args, self.work, "1.2.3.4", self.work)

    def test_readme_placeholder_is_allowed_only_in_dry_runs(self):
        readme = self.work / "readme-draft.txt"
        text = b"Changes: TO BE WRITTEN.\r\n"
        readme.write_bytes(text)
        args = argparse.Namespace(readme=readme, out=self.work, dry_run=False)
        with self.assertRaisesRegex(ValueError, "release readme contains TO BE WRITTEN"):
            CUT["readme_for"](args, self.work, "0.1.9.0", None)
        self.assertFalse((self.work / "readme.txt").exists())
        args.dry_run = True
        self.assertEqual(CUT["readme_for"](args, self.work, "0.1.9.0", None).read_bytes(), text)

    def test_cut_refuses_removed_external_dir(self):
        result = subprocess.run(PS(SCRIPTS / "release-cut.ps1", "-ExternalDir", self.work,
                                   "-Out", self.work / "out", "-CacheDir", self.work / "cache",
                                   "-ReleaseDate", "2024-01-02"),
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        self.assertNotEqual(result.returncode, 0)
        output = " ".join(result.stdout.split())
        self.assertIn("cannot be found that matches parameter name 'ExternalDir'", output, result.stdout)
        self.assertIn("NamedParameterNotFound", output, result.stdout)
        self.assertFalse((self.work / "out").exists())

    def test_pending_steps_do_not_run_after_failure(self):
        ran = []
        reported = []

        def work(job):
            ran.append(job)
            if job == "failure":
                raise ValueError("failure")

        def report(job, error, _seconds):
            reported.append((job, bool(error)))

        with self.assertRaisesRegex(ValueError, "parallel steps failed"):
            BUILD["run_batch"](["ok", "failure", "skipped"], work, 1, report)
        self.assertEqual(ran, ["ok", "failure"])
        self.assertEqual(reported, [("ok", False), ("failure", True)])

    def test_mock_signer_secret_never_logged(self):
        log = self.work / "sign.log"
        signer = self.work / "mock.ps1"
        caller = self.work / "invoke.ps1"
        plan = self.work / "signing-plan.json"
        secret = "fixture-password-never-in-output"
        signer.write_text(
            "param([Security.SecureString]$ReleasePassword, [string]$CutPlan, [switch]$Fail)\n"
            'if ($ReleasePassword.Length -lt 10) { throw "missing secure input" }\n'
            "if ($Fail) { throw ([Net.NetworkCredential]::new('', $ReleasePassword).Password) }\n"
            '[IO.File]::WriteAllText($CutPlan, "{}")\n'
            "Write-Host $ReleasePassword\n", encoding="ascii")
        caller.write_text(
            "param([string]$Library,[string]$Signer,[string]$Log,[string]$Plan,[switch]$Fail)\n"
            "$ErrorActionPreference = 'Stop'\n"
            ". $Library\n"
            "$p = ConvertTo-SecureString ([Console]::ReadLine()) -AsPlainText -Force\n"
            "try { Invoke-ReleaseCutSigning $Signer @{ CutPlan = $Plan; Fail = $Fail } $Log $p }\n"
            "finally { $p.Dispose() }\n", encoding="ascii")
        launch = PS(caller, "-Library", SCRIPTS / "release-signing.ps1", "-Signer", signer,
                    "-Log", log, "-Plan", plan)
        for args, status in (([], 0), (["-Fail"], 1)):
            result = subprocess.run(launch + args, input=(secret + "\n").encode("ascii"),
                                    stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            self.assertEqual(result.returncode, status, result.stdout)
            blobs = [path.read_bytes() for path in self.work.rglob("*") if path.is_file()]
            for blob in [result.stdout, *blobs]:
                for encoding in ("ascii", "utf-16-le"):
                    self.assertNotIn(secret.encode(encoding), blob)

    def test_record_patch_applies_without_dirtying_candidate(self):
        git = CUT["git"]
        root = self.work / "source"
        root.mkdir()
        git(root, "init", "-q")
        (root / "releases").mkdir()
        (root / "releases/README.md").write_bytes(b"# releases\r\n")
        git(root, "add", "releases/README.md")
        git(root, "-c", "user.name=Fixture", "-c", "user.email=fixture@example.invalid",
            "-c", "commit.gpgsign=false", "commit", "-qm", "Fixture")
        commit = git(root, "rev-parse", "HEAD")
        git(root, "checkout", "--quiet", "--detach", commit)
        out = self.work / "out"
        out.mkdir()
        snapshot = out / "snapshot"
        snapshot.mkdir()
        (snapshot / "readme.txt").write_bytes(b"release\r\n")
        downloads = out / "downloads"
        downloads.mkdir()
        for download in PACK["downloads"]("0.1.8.0"):
            (downloads / download).write_bytes(b"zip fixture")
        meta = {"root": str(root), "version": "0.1.8.0", "commit": commit, "scope": "98-up",
                "pins": {name: "0" * 40 for name in CUT["PIN_FILES"]}, "gates": "GATES PASS",
                "sign": "None", "dry_run": False, "previous": "", "scope_strip_reason": "fixture exception"}
        CUT["record_cut"](out, meta, snapshot, downloads, out / "record.log")
        self.assertIn("strips folders by exception: fixture exception",
                      (out / "record/release-section.md").read_text(encoding="ascii"))
        self.assertFalse(git(root, "status", "--porcelain"))
        self.assertTrue((out / "record/releases/0.1.8.0/readme.txt").is_file())
        self.assertTrue((out / "record/release-record.patch").stat().st_size)

    def test_repack_carries_the_other_packages_list(self):
        root = self.work / "root"
        (root / "docs/using").mkdir(parents=True)
        for name in ("LICENSE", "LICENSE-docs.md"):
            (root / name).write_bytes(b"licence\r\n")
        readme = self.work / "readme.txt"
        readme.write_bytes(b"Fixture\r\n")
        base = self.work / "base"
        base.mkdir()
        (base / "a.bin").write_bytes(b"a")
        (root / "docs/using/integrate.txt").write_bytes(b"Integrate\r\n")
        self.assertNotIn("otherpkgs.txt", PACK["input_files"](base, readme, root, "0.1.8.0"))
        listing = root / "docs/using/otherpkgs.txt"
        listing.write_bytes(b"Format: 1\r\n")
        self.assertEqual(PACK["input_files"](base, readme, root, "0.1.8.0")["otherpkgs.txt"], listing)
        (root / "docs/using/settings-download.txt").write_bytes(b"Settings\r\n")
        # From 0.1.9.0 the release zip leaves the list out, whether or not the source tree holds it.
        self.assertNotIn("otherpkgs.txt", PACK["input_files"](base, readme, root, "0.1.9.0"))
        self.assertNotIn("otherpkgs.txt", PACK["input_files"](base, readme, root))
        listing.write_bytes("caf\u00e9\r\n".encode("utf-8"))
        with self.assertRaisesRegex(ValueError, "must be ASCII"):
            PACK["input_files"](base, readme, root, "0.1.8.0")
        listing.write_bytes(b"Format: 1\r\n")
        (base / "otherpkgs.txt").write_bytes(b"x")
        with self.assertRaisesRegex(ValueError, "Base already has"):
            PACK["input_files"](base, readme, root, "0.1.8.0")

    def test_current_header_repack_filters_developer_oem_files(self):
        root = SCRIPTS.parent
        header = (root / "src/include/rdcu_version.h").read_text(encoding="ascii")
        version = ".".join(re.search(rf"(?m)^#define RDCU_VERSION_{part}\s+(\d+)", header)[1]
                           for part in ("MAJOR", "MINOR", "PATCH", "BUILD"))
        base = self.work / "base"
        verify = PACK["VERIFY"]
        names = verify["REQUIRED"] | verify["TREE_REQUIRED"] | verify["OLDER_REQUIRED"]
        names |= verify["SERIAL_9X"] | verify["SERIAL_NT_X86"] | verify["SERIAL_95"]
        names |= {"98-me/fe/rdcuxhci.inf", "98-me/rdcuxhci.sys", "98-me/rdcuxhci.inf",
                  "98-me/rdcumsio.pdr"}
        names.update(f"tools/rdcuinst/{name}.exe" for name in
                     ("rdcudi", "rdcuwiz", "rdcuscr", "rdcufin", "rdcuin64",
                      "rdcuwz64", "rdcusc64", "rdcufn64", "rdcuwz31"))
        for name in names:
            path = base / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"fixture")
        shutil.copyfile(self.serial_95_inf(), base / "usbdrv/serial/95/rdcuserw.inf")
        for name, (template, _) in PACK["F6"]["F6_TEMPLATES"].items():
            (base / name).write_bytes((root / template).read_bytes())
        published = root / "releases/0.1.1.0/nt-x64"
        for name in ("rdcuxhci.sys", "rdcuxhci.inf", "rdcuxhci.cat", "rdcutest.cer"):
            shutil.copyfile(published / name, base / "nt-x64" / name)
        for name in ("rdcuxhci.inf", "rdcuxhci.sys", "rdcuhlpr.sys"):
            (base / "nt-x86" / name).write_bytes(b"fixture")
        readme = self.work / "readme.txt"
        readme.write_bytes(b"Fixture\r\n")
        root = self.repack_source()
        kit = PACK["input_files"](base, readme, root)
        self.assertTrue(verify["F6_REQUIRED"] <= {name.lower() for name in kit})
        release = PACK["input_files"](base, readme, root, version)
        out = self.work / "downloads"
        PACK["repack"](out, version, date(2024, 1, 2), release, base=base, source_root=root,
                       release_scope="noboot")
        expected_oem = verify["F6_REQUIRED"] if tuple(map(int, version.split("."))) >= (0, 1, 9, 0) else set()
        with ZipFile(out / PACK["downloads"](version)[0]) as archive:
            payload, _ = verify["verify_versioned_archive"](archive, version, "noboot", root, candidate=True)
            self.assertEqual(archive.read("INTEGRATE.TXT"), (root / verify["INTEGRATE_SOURCE"]).read_bytes())
            if PACK["settings_wanted"](version):
                self.assertEqual(archive.read("SETTINGS.TXT"), (root / PACK["SETTINGS_SOURCE"]).read_bytes())
        self.assertEqual(payload.keys() & verify["F6_REQUIRED"], expected_oem)
        self.assertTrue(all((base / name).is_file() for name in verify["F6_REQUIRED"]))

    def test_release_cut_verifies_the_packed_0_1_8_0_guide(self):
        checkout = SCRIPTS.parent
        version = "0.1.8.0"
        snapshot = checkout / "releases" / version
        root = self.work / "source"
        header = root / "src/include/rdcu_version.h"
        header.parent.mkdir(parents=True)
        header.write_bytes(b"#define RDCU_VERSION_MAJOR 0\r\n#define RDCU_VERSION_MINOR 1\r\n"
                           b"#define RDCU_VERSION_PATCH 8\r\n#define RDCU_VERSION_BUILD 0\r\n")
        source = root / PACK["VERIFY"]["INTEGRATE_SOURCE"]
        source.parent.mkdir(parents=True)
        source.write_bytes(b"Candidate integration guide.\r\n")
        historical = root / "releases" / version / "INTEGRATE.TXT"
        historical.parent.mkdir(parents=True)
        shutil.copyfile(snapshot / historical.name, historical)
        for name in ("LICENSE", "LICENSE-docs.md", "otherpkgs.txt"):
            relative = Path("docs/using", name) if name == "otherpkgs.txt" else Path(name)
            shutil.copyfile(snapshot / name, root / relative)
        base = self.work / "base"
        shutil.copytree(snapshot, base)
        for name in ("LICENSE", "LICENSE-docs.md", "otherpkgs.txt", "readme.txt", "INTEGRATE.TXT", "SHA256.TXT"):
            (base / name).unlink()
        readme = snapshot / "readme.txt"
        day = re.search(r"(?m)^Released ([0-9-]+)\.$", readme.read_text(encoding="ascii"))[1]
        out = self.work / "downloads"
        common = ["-Root", root, "-Version", version, "-ReleaseDate", day, "-ZipOut", out,
                  "-ReleaseScope", "noboot"]
        pack = subprocess.run(PS(SCRIPTS / "make-packages.ps1", *common, "-ReleaseZip",
                                 "-Payload", base, "-Readme", readme), capture_output=True, text=True)
        self.assertEqual(pack.returncode, 0, pack.stdout + pack.stderr)
        with ZipFile(out / PACK["downloads"](version)[0]) as archive:
            self.assertEqual(archive.read("INTEGRATE.TXT"), source.read_bytes())

        (self.work / "logs").mkdir()
        CUT["save_meta"](self.work, dict(root=str(root), tooling=str(SCRIPTS),
                                        core=str(root), ehci=str(root), function=str(root),
                                        version=version, scope="noboot", date=day,
                                        sign="None", dry_run=True))
        finish = CUT["finish_cut"]

        def verify_final_only(directory, name, action, *, keep_going):
            if name == "verify-final-downloads":
                CUT["step"](directory, name, action)

        with patch.dict(finish.__globals__, step=verify_final_only, check_version=Mock()):
            finish(self.work)
        verified = self.work / "verified-final/base/INTEGRATE.TXT"
        self.assertEqual(verified.read_bytes(), source.read_bytes())

        published = subprocess.run(PS(SCRIPTS / "make-packages.ps1", *common, "-CheckReleaseZip"),
                                   capture_output=True, text=True)
        self.assertNotEqual(published.returncode, 0, published.stdout)
        self.assertIn("INTEGRATE.TXT differs from", published.stdout + published.stderr)

    def test_make_packages_release_zip_refusals(self):
        root = self.work / "root"
        (root / "docs/using").mkdir(parents=True)
        (root / "src/include").mkdir(parents=True)
        (root / "src/include/rdcu_version.h").write_text(
            "".join(f"#define RDCU_VERSION_{part} {value}\n"
                    for part, value in (("MAJOR", 1), ("MINOR", 2), ("PATCH", 3), ("BUILD", 4))), encoding="ascii")
        payload = self.work / "payload"
        payload.mkdir()
        (payload / "a.bin").write_bytes(b"a")
        readme = self.work / "readme.txt"
        readme.write_bytes(b"Fixture\r\n")
        out = self.work / "out"
        common = ["-Root", root, "-ReleaseZip", "-Version", "1.2.3.4", "-ReleaseDate", "2024-01-02"]
        full = ["-Payload", payload, "-Readme", readme, "-ZipOut", out]
        cases = [
            (common + ["-Payload", payload, "-Readme", readme], "need -ZipOut"),
            ([*common[:-1], "2024-1-2"] + full, "is not yyyy-MM-dd"),
            (common + ["-Readme", readme, "-ZipOut", out], "needs -Payload and -Readme"),
            (common + ["-Payload", self.work / "absent", "-Readme", readme, "-ZipOut", out], "is not a folder"),
        ]
        (root / "LICENSE").write_bytes(b"x")
        for args, text in cases:
            with self.subTest(text=text):
                result = subprocess.run(PS(SCRIPTS / "make-packages.ps1", *args), stdout=subprocess.PIPE,
                                        stderr=subprocess.STDOUT, text=True)
                self.assertNotEqual(result.returncode, 0, result.stdout)
                self.assertIn(text, " ".join(result.stdout.split()), result.stdout)
        result = subprocess.run(PS(SCRIPTS / "make-packages.ps1", *(common + full)), stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True)
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("docs/using/integrate.txt is missing from the source tree", " ".join(result.stdout.split()), result.stdout)
        (root / "docs/using/integrate.txt").write_bytes(b"Integrate\r\n")
        result = subprocess.run(PS(SCRIPTS / "make-packages.ps1", *(common + full)), stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True)
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("docs/using/settings-download.txt is missing from the source tree", " ".join(result.stdout.split()))
        (root / "docs/using/settings-download.txt").write_bytes(b"Settings\r\n")
        out.mkdir()
        result = subprocess.run(PS(SCRIPTS / "make-packages.ps1", *(common + full)), stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True)
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("exists; give a new folder", " ".join(result.stdout.split()), result.stdout)
        out.rmdir()
        check = ["-Root", root, "-CheckReleaseZip", "-Version", "1.2.3.4", "-ReleaseDate", "2024-01-02", "-ZipOut", out]
        result = subprocess.run(PS(SCRIPTS / "make-packages.ps1", *check), stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True)
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("the release zip is missing", " ".join(result.stdout.split()), result.stdout)

    def test_make_packages_release_zip_needs_the_list_before_0_1_9_0(self):
        root = self.work / "root"
        (root / "docs/using").mkdir(parents=True)
        (root / "src/include").mkdir(parents=True)
        (root / "src/include/rdcu_version.h").write_text(
            "".join(f"#define RDCU_VERSION_{part} {value}\n"
                    for part, value in (("MAJOR", 0), ("MINOR", 1), ("PATCH", 8), ("BUILD", 0))), encoding="ascii")
        payload = self.work / "payload"
        payload.mkdir()
        (payload / "a.bin").write_bytes(b"a")
        readme = self.work / "readme.txt"
        readme.write_bytes(b"Fixture\r\n")
        (root / "LICENSE").write_bytes(b"x")
        result = subprocess.run(PS(SCRIPTS / "make-packages.ps1", "-Root", root, "-ReleaseZip", "-Version", "0.1.8.0",
                                   "-ReleaseDate", "2024-01-02", "-Payload", payload, "-Readme", readme,
                                   "-ZipOut", self.work / "out"), stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True)
        self.assertNotEqual(result.returncode, 0, result.stdout)
        self.assertIn("otherpkgs.txt is missing from the source tree", " ".join(result.stdout.split()))

    def test_make_packages_check_release_zip_exit_codes(self):
        root = self.work / "root"
        (root / "src/include").mkdir(parents=True)
        (root / "src/include/rdcu_version.h").write_text(
            "".join(f"#define RDCU_VERSION_{part} {value}\n"
                    for part, value in (("MAJOR", 1), ("MINOR", 2), ("PATCH", 3), ("BUILD", 4))), encoding="ascii")
        verify = PACK["VERIFY"]
        payload = self.work / "payload"
        payload.write_bytes(b"fixture")
        names = verify["REQUIRED"] | verify["TREE_REQUIRED"] | verify["PUBLISHED_ROOT"]
        names |= {"boot/readme.txt", "98-me/fe/rdcuxhci.inf", "integrate.txt"}
        names |= verify["OLDER_REQUIRED"]  # a full download from 0.1.5.0 on
        names |= verify["SERIAL_9X"] | verify["SERIAL_NT_X86"] | verify["SERIAL_95"]
        out = self.work / "out"
        out.mkdir()
        archive = out / "rdc-usb-windows-1.2.3.4.zip"
        names.add("SETTINGS.TXT")
        self.copy_f6_templates(root)
        source = root / "docs/using/integrate.txt"
        source.parent.mkdir(parents=True)
        source.write_bytes((SCRIPTS.parent / "docs/using/integrate.txt").read_bytes())
        files = self.with_f6(self.with_guide(dict.fromkeys(names, payload)))
        self.write_floppies(out, files, "1.2.3.4")
        PACK["write_zip"](archive, files, date(2024, 1, 2))
        base = ["-Root", root, "-CheckReleaseZip", "-ZipOut", out, "-ReleaseDate", "2024-01-02"]

        def run(*args):
            result = subprocess.run(PS(SCRIPTS / "make-packages.ps1", *base, *args), stdout=subprocess.PIPE,
                                    stderr=subprocess.STDOUT, text=True)
            return result.returncode, " ".join(result.stdout.split())

        # The archive's inventory is whole but its readme and programs are not
        # the release's: the check must say so in its exit code.
        code, text = run("-Version", "1.2.3.4")
        self.assertNotEqual(code, 0, text)
        self.assertIn("fail the version and date check", text)
        archive.unlink()
        archive.with_suffix(".zip.sha256").unlink()
        draft = self.with_f6(self.with_guide(dict.fromkeys(names, payload), b"Draft, not approved.\r\n"))
        PACK["write_zip"](archive, draft, date(2024, 1, 2))
        code, text = run("-Version", "1.2.3.4")
        self.assertNotEqual(code, 0, text)
        self.assertIn("INTEGRATE.TXT differs from", text)
        # From 0.1.9.0 the zip holds no otherpkgs.txt, and the check refuses one.
        archive.unlink()
        archive.with_suffix(".zip.sha256").unlink()
        PACK["write_zip"](archive, self.with_guide(dict.fromkeys(names | {"otherpkgs.txt"}, payload)),
                          date(2024, 1, 2))
        code, text = run("-Version", "1.2.3.4")
        self.assertNotEqual(code, 0, text)
        self.assertIn("otherpkgs.txt is at the root", text)
        archive.unlink()
        archive.with_suffix(".zip.sha256").unlink()
        PACK["write_zip"](archive, self.with_guide(dict.fromkeys(names, payload)), date(2024, 1, 2))
        code, text = run("-Version", "1.2.3.5")
        self.assertNotEqual(code, 0, text)
        self.assertIn("differs from the source header", text)
        archive.with_suffix(".zip.sha256").write_bytes(b"0" * 64 + b"  rdc-usb-windows-1.2.3.4.zip\r\n")
        code, text = run("-Version", "1.2.3.4")
        self.assertNotEqual(code, 0, text)
        self.assertIn("does not hold the zip's SHA-256", text)

    def test_make_packages_check_release_zip_requires_root_settings(self):
        root = self.work / "root"
        (root / "src/include").mkdir(parents=True)
        (root / "src/include/rdcu_version.h").write_bytes(
            b"#define RDCU_VERSION_MAJOR 0\r\n#define RDCU_VERSION_MINOR 1\r\n"
            b"#define RDCU_VERSION_PATCH 9\r\n#define RDCU_VERSION_BUILD 0\r\n")
        payload = self.work / "payload"
        payload.write_bytes(b"Settings\r\n")
        archive = self.work / "rdc-usb-windows-0.1.9.0.zip"
        for members in ({}, {"tools/SETTINGS.TXT": payload}):
            with self.subTest(members=members):
                PACK["write_zip"](archive, members, date(2024, 1, 2))
                result = subprocess.run(PS(SCRIPTS / "make-packages.ps1", "-Root", root, "-CheckReleaseZip",
                                           "-ZipOut", self.work, "-Version", "0.1.9.0", "-ReleaseDate", "2024-01-02"),
                                        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
                self.assertNotEqual(result.returncode, 0, result.stdout)
                self.assertIn(f"{archive.name}: SETTINGS.TXT is not at the root", " ".join(result.stdout.split()))
                archive.unlink()

    def test_download_inventory_adds_both_f6_images(self):
        self.assertEqual(PACK["downloads"]("0.1.8.0"), ["rdc-usb-windows-0.1.8.0.zip"])
        self.assertEqual(PACK["downloads"]("0.1.9.0"), [
            "rdc-usb-windows-0.1.9.0.zip", "rdc-usb-f6-2kxp-x86-0.1.9.0.img",
            "rdc-usb-f6-2kxp-x64-0.1.9.0.img"])
        # Windows 2000 has no 64-bit version: from 0.2.1.0 the x64 image is named for XP alone.
        self.assertEqual(PACK["downloads"]("0.2.0.0")[1:], [
            "rdc-usb-f6-2kxp-x86-0.2.0.0.img", "rdc-usb-f6-2kxp-x64-0.2.0.0.img"])
        for version in ("0.2.1.0", "0.2.10.0", "0.3.0.0"):
            with self.subTest(version=version):
                self.assertEqual(PACK["downloads"](version)[1:], [
                    f"rdc-usb-f6-2kxp-x86-{version}.img", f"rdc-usb-f6-xp-x64-{version}.img"])

    def test_preserved_x64_txtsetup_by_version(self):
        # 0.1.9.0 and 0.2.0.0 shipped nt-x64\txtsetup.oem naming rdc-usb-f6-2kxp-x64; such a
        # copy still verifies at its own version, and from 0.2.1.0 the source's own form is needed.
        repo = SCRIPTS.parent
        current = (repo / "src/wdm/txtsetup-amd64.oem").read_bytes()

        def template_faults(data, version):
            files = {"nt-x64/txtsetup.oem": "oem"}
            faults = PACK["F6"]["family_members"]("nt-x64/txtsetup.oem", files, lambda _: data, repo,
                                                  require_catalogs=False, version=version)[2]
            return [fault for fault in faults if "differs from its source template" in fault]

        for version in ("0.1.9.0", "0.2.0.0"):
            preserved = (repo / f"releases/{version}/nt-x64/txtsetup.oem").read_bytes()
            with self.subTest(preserved=version):
                self.assertIn(b"rdc-usb-f6-2kxp-x64-<version>.img", preserved)
                self.assertNotEqual(preserved, current)
                self.assertEqual(template_faults(preserved, version), [])
                self.assertEqual(template_faults(current, version), [])
                self.assertNotEqual(template_faults(preserved, "0.2.1.0"), [])
                self.assertNotEqual(template_faults(preserved, None), [])
        self.assertIn(b"rdc-usb-f6-xp-x64-<version>.img", current)
        self.assertEqual(template_faults(current, "0.2.1.0"), [])
        self.assertEqual(template_faults(current, None), [])
        # A published 0.2.0.0 guide names the earlier image; the source guide names the new one.
        self.assertIn(b"rdc-usb-f6-2kxp-x64-<version>.img",
                      (repo / "releases/0.2.0.0/INTEGRATE.TXT").read_bytes())
        self.assertIn(b"rdc-usb-f6-xp-x64-<version>.img",
                      (repo / PACK["VERIFY"]["INTEGRATE_SOURCE"]).read_bytes())

    def test_f6_checker_takes_the_release_version(self):
        # The checker's own command line: a release before 0.2.1.0 keeps its 64-bit txtsetup.oem.
        repo = SCRIPTS.parent
        files = {"nt-x86/txtsetup.oem": (repo / "src/wdm/txtsetup.oem").read_bytes(),
                 "nt-x64/txtsetup.oem": (repo / "releases/0.2.0.0/nt-x64/txtsetup.oem").read_bytes(),
                 "nt-x86/rdcuxhci.sys": b"driver", "nt-x64/rdcuxhci.sys": b"driver",
                 "nt-x86/rdcuhlpr.sys": b"helper", "nt-x86/rdcuxhci.inf": b"[Version]\r\n",
                 "nt-x64/rdcuxhci.inf": b"[Version]\r\nCatalogFile=rdcuxhci.cat\r\n",
                 "nt-x64/rdcuxhci.cat": b"catalog", "nt-x64/rdcutest.cer": b"certificate"}
        package = self.work / "package"
        archive = self.work / "package.zip"
        with ZipFile(archive, "w") as z:
            for name, data in files.items():
                path = package / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)
                z.writestr(name, data)
        fault = "nt-x64/txtsetup.oem differs from its source template"

        def run(expected, *options):
            result = subprocess.run([sys.executable, "-I", SCRIPTS / "check-f6-oem.py", *options],
                                    capture_output=True, text=True)
            output = result.stdout + result.stderr
            with self.subTest(options=[str(option) for option in options]):
                self.assertEqual(result.returncode, expected, output)
                if expected == 1:
                    self.assertIn(fault, output)

        for source in (package, archive):
            run(0, "--package", source, "--version", "0.2.0.0")
            run(1, "--package", source, "--version", "0.2.1.0")
            run(1, "--package", source)
        for version, expected in (("0.2.0.0", 0), ("0.2.1.0", 1)):
            images = self.work / ("images-" + version)
            images.mkdir()
            for name, data in floppy_members(files, version).items():
                (images / name).write_bytes(data)
                (images / (name + ".sha256")).write_bytes(PACK["manifest"]({name: sha256(data).hexdigest()}))
            run(expected, "--package", package, "--kit-images", images, "--version", version)
            run(expected, "--package", package, "--kit-images", self.work / ("made-" + version),
                "--version", version, "--make-images")
            image = images / PACK["f6_image_names"](version)["nt-x64"]
            plain = self.work / f"plain-{version}.img"
            shutil.copyfile(image, plain)
            for folder in (package / "nt-x64", archive):
                run(expected, "--image", image, "--folder", folder)
                run(expected, "--image", plain, "--folder", folder, "--family", "nt-x64", "--version", version)
                run(1, "--image", plain, "--folder", folder, "--family", "nt-x64")
        # A versioned file name must be the one its release gave the image.
        fault = "names this image"
        for wrong, version in (("rdc-usb-f6-xp-x64-0.2.0.0.img", "0.2.0.0"),
                               ("rdc-usb-f6-2kxp-x64-0.2.1.0.img", "0.2.1.0")):
            image = self.work / wrong
            shutil.copyfile(self.work / f"plain-{version}.img", image)
            run(1, "--image", image, "--folder", package / "nt-x64")
        image = self.work / "rdc-usb-f6-xp-x86-0.2.1.0.img"
        shutil.copyfile(self.work / "images-0.2.1.0/rdc-usb-f6-2kxp-x86-0.2.1.0.img", image)
        run(1, "--image", image, "--folder", package / "nt-x86")
        # Options that contradict a versioned file name are refused before any check.
        named = self.work / "images-0.2.1.0/rdc-usb-f6-xp-x64-0.2.1.0.img"
        run(2, "--image", named, "--folder", package / "nt-x64", "--version", "0.2.0.0")
        named = self.work / "rdc-usb-f6-2kxp-x86-0.2.0.0.img"
        shutil.copyfile(self.work / "plain-0.2.0.0.img", named)
        run(2, "--image", named, "--folder", package / "nt-x64", "--family", "nt-x64")
        run(2, "--version", "0.2.0.0")
        run(2, "--package", package, "--version", "0.2")

    def test_repack_is_deterministic(self):
        date = CUT["release_day"]("2024-01-02")
        a, b = self.work / "one", self.work / "two"
        readme = self.work / "readme.txt"
        file = self.work / "one.bin"
        readme.write_bytes(b"Fixture\r\n")
        file.write_bytes(b"payload")
        base = {"readme.txt": readme, "z/one.bin": file}
        self.assertEqual(PACK["downloads"]("0.1.8.0"), ["rdc-usb-windows-0.1.8.0.zip"])
        for dest in (a, b):
            PACK["repack"](dest, "0.1.8.0", date, base)
            self.assertEqual({path.name for path in dest.iterdir()},
                             {"rdc-usb-windows-0.1.8.0.zip", "rdc-usb-windows-0.1.8.0.zip.sha256"})
        for name in PACK["downloads"]("0.1.8.0"):
            self.assertEqual((a / name).read_bytes(), (b / name).read_bytes())
            with ZipFile(a / name) as archive:
                self.assertTrue(all(entry.create_system == 0 and entry.external_attr == 0
                                    for entry in archive.infolist()))


    def scope_texts(self, scope, text):
        return CUT["check_scope_texts"]([("readme.txt", text)], SCRIPTS, scope)

    def test_scope_text_allows_only_family_f6_paths(self):
        for scope in ("98-up", "noboot"):
            with self.subTest(scope=scope):
                self.scope_texts(scope, r"See nt-x86\txtsetup.oem and nt-x64\TXTSETUP.OEM.")
                for path in (r"BOOT\SETUP-NT\X86\TXTSETUP.OEM", r"nt3-4\txtsetup.oem",
                             r"USBDRV\hid\nt-x64\TXTSETUP.OEM", r"98-me\txtsetup.oem"):
                    with self.assertRaisesRegex(ValueError, re.escape(path)):
                        self.scope_texts(scope, f"See {path}.")

    def test_scope_refuses_readme_naming_stripped_folder(self):
        text = "Windows 98 and later.\n\nThe package folders are 98-me\\ and 95\\ (see Install).\n"
        with self.assertRaisesRegex(ValueError, r"names 95\\, which this scope strips"):
            self.scope_texts("98-up", text)
        with self.assertRaisesRegex(ValueError, r"nt3-4\\"):
            self.scope_texts("98-up", "Run USBDRV\\<class>\\nt3-4\\ files.\n")
        # A path on Windows media is no package folder.
        self.scope_texts("98-up", "Delete <media>\\boot\\bcd and efi\\microsoft\\boot\\bcd.\n")

    def test_scope_refuses_claim_of_stripped_system_family(self):
        text = "  - Windows 95 (retail and OSR2) and Windows NT 3.1, 3.5 and 4.0.\n  - Windows 98.\n"
        with self.assertRaisesRegex(ValueError, "claims Windows 95"):
            self.scope_texts("98-up", text)
        with self.assertRaisesRegex(ValueError, "claims Windows NT 3.1 to 4.0"):
            self.scope_texts("98-up", text)
        self.scope_texts("98-up", "Windows 95 is not supported by this download.\n")

    def test_full_scope_passes_the_same_text(self):
        text = ("  - Windows 95 and Windows NT 4.0 from the 95\\ and nt3-4\\ folders.\n"
                "USB boot: run BOOT\\CONVERT\\RDCUBOOT.EXE.\n")
        self.assertIn("agree with scope full", self.scope_texts("full", text))
        self.scope_texts("noboot", "Windows 95 from the 95\\ folder.\n")

    def test_noboot_scope_refuses_boot_text(self):
        with self.assertRaisesRegex(ValueError, r"names BOOT\\CONVERT\\RDCUBOOT.EXE"):
            self.scope_texts("noboot", "Run BOOT\\CONVERT\\RDCUBOOT.EXE to convert.\n")
        with self.assertRaisesRegex(ValueError, "claims USB boot"):
            self.scope_texts("noboot", "You can boot Windows from a USB boot disk.\n")
        self.scope_texts("noboot", "USB system-disk boot is outside this release.\n")

    def test_scope_guard_from_0150(self):
        guard = CUT["check_scope_guard"]
        make = lambda scope, allow=False, reason="": argparse.Namespace(
            scope=scope, allow_scope_strip=allow, scope_strip_reason=reason)
        self.assertEqual(guard("0.1.5.0", make("noboot")), "")
        for scope in ("98-up", "full"):
            with self.assertRaisesRegex(ValueError, "cut with scope noboot"):
                guard("0.1.5.0", make(scope))
        with self.assertRaisesRegex(ValueError, "cut with scope noboot"):
            guard("0.1.5.0", make("98-up", True))
        with self.assertRaisesRegex(ValueError, "cut with scope noboot"):
            guard("0.1.6.0", make("98-up", False, "why"))
        self.assertEqual(guard("0.1.5.0", make("98-up", True, "rehearsal")), "rehearsal")
        self.assertEqual(guard("0.1.4.0", make("98-up")), "")
        self.assertEqual(guard("0.1.1.0", make("noboot")), "")

    def test_shipped_package_texts_under_their_own_scope(self):
        # Every published download was cut 98-up; each text of it (USBDRV and INSTALL.BAT
        # included) is read under that scope. 0.1.3.0's readme and tool texts claim
        # Windows 95 and NT 3.1 to 4.0 although the download strips them: a real defect
        # of that readme, kept as an expected failure, not excused by the rule.
        for version, fails in (("0.1.2.0", False), ("0.1.3.0", True), ("0.1.4.0", True)):
            texts = CUT["package_texts"](SCRIPTS.parent / "releases" / version)
            self.assertTrue(any(name == "INSTALL.BAT" for name, _ in texts))
            if fails:
                with self.assertRaisesRegex(ValueError, "disagrees with release scope 98-up"):
                    CUT["check_scope_texts"](texts, SCRIPTS, "98-up")
            else:
                self.assertIn("agree with scope 98-up", CUT["check_scope_texts"](texts, SCRIPTS, "98-up"))
            self.assertIn("agree with scope noboot", CUT["check_scope_texts"](texts, SCRIPTS, "noboot"))

    def test_shipped_deferral_wording_passes_noboot_and_98_up(self):
        for text in ("rem USB boot will be available in release 2.\n",
                     "USB boot is not in this release.\n", "USB boot is release 2.\n",
                     "USB boot and Windows 3.x are outside this release.\n",
                     "Start the computer from a USB stick after the next boot.\n",
                     "Secure Boot may keep it from loading; edit BOOT.INI for USB disks.\n"):
            self.scope_texts("noboot", text)
            self.scope_texts("98-up", text)

    def test_deferral_clears_its_sentence_a_known_limit(self):
        # Known limit of the tripwire: a sentence that defers one family and claims
        # another passes. Documented in scripts/README.md.
        self.scope_texts("98-up", "USB boot is for release 2, but this release supports Windows 95.\n")
        # The line of the 0.1.2.0 readme.
        self.scope_texts("98-up", "Windows 95, NT 3.1 to 4.0 and USB boot are outside this release.\n")
        with self.assertRaisesRegex(ValueError, "claims Windows 95"):
            self.scope_texts("98-up", "This release supports Windows 95. USB boot is for release 2.\n")

    def test_usb_boot_claim_in_either_order(self):
        with self.assertRaisesRegex(ValueError, "claims USB boot"):
            self.scope_texts("noboot", "To boot Windows from USB, run Setup.\n")
        with self.assertRaisesRegex(ValueError, "claims USB boot"):
            self.scope_texts("noboot", "Setup makes a USB boot stick.\n")

    def test_forward_slashes_and_trailing_punctuation(self):
        for text in ("Open the 95/ folder.\n", "Open the 95\\.\n", "See nt3-4/readme.txt, then go on.\n",
                     "Run (BOOT\\CONVERT\\RDCUBOOT.EXE).\n"):
            with self.assertRaisesRegex(ValueError, "which this scope strips"):
                self.scope_texts("98-up", text)
        with self.assertRaisesRegex(ValueError, "which this scope strips"):
            self.scope_texts("noboot", "Run (BOOT/CONVERT/RDCUBOOT.EXE).\n")

    def test_draft_marker_patterns(self):
        guard = CUT["draft_marker_problems"]
        cases = (
            ("Before **DRAFT.** after\n", 1, "**DRAFT.**"),
            ("Before __DRAFT.__ after\n", 1, "__DRAFT.__"),
            ("Before __DRAFT. after\n", 1, "__DRAFT."),
            ("First line\r\n \tDRAFT.\r\n", 2, "DRAFT."),
            ("A sentence. DRAFT.", 1, "DRAFT."),
            ("A question? DRAFT.", 1, "DRAFT."),
            ("An exclamation!\r\nDRAFT.", 2, "DRAFT."),
            ("Use this (DrAfT status).", 1, "(DrAfT"),
            ("First line\n(draft\nwording)", 2, "(draft"),
            ("Includes DRAFT \r\n\twording.", 1, "DRAFT wording"),
            ("Changes:\r\n\r\n  - DRAFT. Windows 95 networking.\r\n", 3, "DRAFT."),
            ("* DRAFT. A starred bullet.", 1, "DRAFT."),
            ("+ DRAFT. x", 1, "DRAFT."),
            ("# DRAFT. Overview", 1, "DRAFT."),
            ("First line\r\n## DRAFT. What changed", 2, "DRAFT."),
            ("  ######\tDRAFT. Details", 1, "DRAFT."),
            ("1. DRAFT. x", 1, "DRAFT."),
            ("  12.\tDRAFT. x", 1, "DRAFT."),
            ("1) DRAFT. x", 1, "DRAFT."),
            ("- ## DRAFT. x", 1, "DRAFT."),
            ("> DRAFT. x", 1, "DRAFT."),
            ("> - DRAFT. x", 1, "DRAFT."),
            ("1. > ## DRAFT. x", 1, "DRAFT."),
            (">>+ 2) >DRAFT. x", 1, "DRAFT."),
            ("- [ ] DRAFT. x", 1, "DRAFT."),
            ("* [x] DRAFT. x", 1, "DRAFT."),
            ("> + [X] ## DRAFT. x", 1, "DRAFT."),
            ("- **DRAFT. USB4 networking.** Works.", 1, "**DRAFT."),
            ("Value. **DRAFT.** On Windows 95.", 1, "**DRAFT.**"),
        )
        for text, line, marker in cases:
            with self.subTest(text=text):
                self.assertEqual(guard("guide.txt", text), [f"guide.txt:{line}: draft marker {marker}"])

    def test_draft_marker_overlaps_and_repeated_positions(self):
        self.assertEqual(CUT["draft_marker_problems"]("guide.txt", "(draft wording) (draft wording)"),
                         ["guide.txt:1: draft marker (draft"] * 2)

    def test_draft_marker_ignores_other_uses(self):
        text = ("A draftsman withdrew the draft. It was withdrawn. DRAFTING\n(drafters) redraft wording.\n"
                "## Draft. Overview\n1. draft. x\n1) Draft. x\n####### DRAFT. x\n> - Draft. x\n"
                "__draft.__\n- [X] Draft. x\n[ ] DRAFT. x\n- [?] DRAFT. x")
        self.assertEqual(CUT["draft_marker_problems"]("guide.txt", text), [])

    def assert_draft_marker_step(self, out, name, dry_run, hits):
        rows = (out / "CUT-REPORT.txt").read_text(encoding="ascii").splitlines()
        state = "PASS" if dry_run else "FAIL"
        self.assertIn(state, [row.split()[1] for row in rows if row.split()[0] == name])
        log = out / "logs" / f"{name}.log"
        lines = log.read_text(encoding="ascii").splitlines()
        if dry_run:
            self.assertCountEqual([line for line in lines if line.startswith("warning: ")],
                                  ["warning: " + hit for hit in hits])
            CUT["audit_cut_warnings"]({log}, log.with_name("warning-audit.log"), dry_run=True)
        else:
            self.assertIn("draft wording must be approved before a release cut", lines)
            for hit in hits:
                self.assertIn(hit, lines)

    def test_staged_draft_marker_step(self):
        staged = self.work / "package"
        (staged / "USBDRV/audio/98-me").mkdir(parents=True)
        (staged / "USBDRV/audio/98-me/README.TXT").write_bytes(b"Guide.\r\n(draft\r\nwording)\r\n")
        (staged / "install.bat").write_bytes(b"REM First sentence. DRAFT.\r\n")
        hits = ["USBDRV/audio/98-me/README.TXT:2: draft marker (draft",
                "install.bat:1: draft marker DRAFT."]
        for dry_run in (False, True):
            with self.subTest(dry_run=dry_run):
                out = self.work / str(dry_run)
                (out / "logs").mkdir(parents=True)
                meta = dict.fromkeys(("root", "core", "ehci", "function", "readme"), str(self.work))
                meta.update(dry_run=dry_run, scope="full", tooling=str(SCRIPTS), version="0.1.9.0")

                def step(out, name, action, *, keep_going):
                    if name == "package-text-scope":
                        return CUT["step"](out, name, action, keep_going=keep_going)

                check = CUT["check_outputs"]
                with patch.dict(check.__globals__, step=step, check_version=Mock()):
                    if dry_run:
                        check(out, meta, {}, staged, self.work / "baseline")
                    else:
                        with self.assertRaisesRegex(ValueError, "draft wording must be approved"):
                            check(out, meta, {}, staged, self.work / "baseline")
                self.assert_draft_marker_step(out, "package-text-scope", dry_run, hits)

    def test_usbdrv_texts_are_scanned(self):
        tree = self.work / "pkg"
        (tree / "USBDRV/audio/98-me").mkdir(parents=True)
        (tree / "USBDRV/audio/98-me/README.TXT").write_text("Works on Windows 95 too.\r\n", encoding="ascii")
        (tree / "readme.txt").write_text("Windows 98.\r\n", encoding="ascii")
        texts = CUT["package_texts"](tree)
        self.assertIn("USBDRV/audio/98-me/README.TXT", [name for name, _ in texts])
        with self.assertRaisesRegex(ValueError, r"USBDRV/audio/98-me/README.TXT: claims Windows 95"):
            CUT["check_scope_texts"](texts, SCRIPTS, "98-up")

    def test_output_check_scans_the_staged_texts(self):
        staged = self.work / "signed-base"
        (staged / "tools").mkdir(parents=True)
        (staged / "tools/README.TXT").write_bytes(b"Folder 95\\ holds Windows 95 files.\r\n")
        pointer_paths = [f"tools/pointer.{suffix}" for suffix in ("txt", "bat", "cmd", "md")]
        for path in pointer_paths:
            (staged / path).write_bytes(b"See docs/x.md.\r\n")
        meta = {key: str(self.work / key) for key in ("root", "tooling", "core", "ehci", "function", "readme")}
        meta.update(dry_run=True, scope="98-up", tooling=str(SCRIPTS), version="0.1.9.0")
        names = []

        def step(out, name, action, *, keep_going):
            log = self.work / (name + ".log")
            log.touch()
            names.append(name)
            if name == "package-text-scope":
                with self.assertRaisesRegex(ValueError, "names source references") as error:
                    action(log)
                if meta["scope"] == "98-up":
                    self.assertIn("disagrees with release scope 98-up", str(error.exception))
                for path in pointer_paths:
                    self.assertIn(f"{path}:1: names source reference docs/x.md", str(error.exception))
            if name == "package-draft-markers":
                action(log)

        for scope in ("98-up", "full"):
            with self.subTest(scope=scope):
                meta["scope"] = scope
                names.clear()
                command = Mock()
                with patch.dict(CUT["check_outputs"].__globals__, step=step, check_version=Mock(),
                                checked_payload=Mock(), expected_unsigned=Mock(return_value={}), command=command):
                    CUT["check_outputs"](self.work, meta, {}, staged, self.work / "baseline")
                self.assertIn("package-text-scope", names)
                root = Path(meta["root"])
                command.assert_called_once_with(
                    PS(SCRIPTS / "check-draft-markers.ps1", "-Root", root, "-PackageDir", staged),
                    root, self.work / "package-draft-markers.log", {})

    def convert_settings(self, root, *args):
        return subprocess.run([sys.executable, "-I", "-B", SCRIPTS / "md2txt.py", "--root", root,
                               "--out", "docs/using/settings.txt", *args], capture_output=True, text=True)

    def prepare_fixture(self, version, readme_text, integrate=(SCRIPTS.parent / "docs/using/integrate.txt").read_bytes(),
                        settings=None, stale=False, fixture=None, source_readmes=(), **options):
        git = CUT["git"]
        fixture = self.work if fixture is None else fixture
        root = fixture / "repo"
        (root / "src/include").mkdir(parents=True)
        (root / "releases").mkdir()
        (root / "releases/.gitkeep").write_bytes(b"")
        (root / "docs/using").mkdir(parents=True)
        (root / "README.md").write_bytes(b"Package documentation\r\n")
        (root / "src/installer").mkdir()
        (root / "src/installer/README.TXT").write_bytes(b"Installer instructions\r\n")
        for name, content in source_readmes:
            path = root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(content)
        if integrate:
            (root / "docs/using/integrate.txt").write_bytes(integrate)
        if PACK["settings_wanted"](version):
            (root / "docs/using/settings.md").write_bytes(b"# USB 3 settings\r\n\r\nA driver setting.\r\n")
            if settings is not None:
                (root / PACK["SETTINGS_SOURCE"]).write_bytes(settings)
            (root / "docs/using/settings-ehci.md").write_bytes(b"# USB 2.0 settings\r\n")
            result = self.convert_settings(root)
            self.assertEqual(result.returncode, 0, result.stderr)
            if stale:
                (root / "docs/using/settings.txt").write_bytes(b"Outdated reference\r\n")
        major, minor, patch_, build = version.split(".")
        header = "".join(f"#define RDCU_VERSION_{name} {value}\r\n" for name, value in
                         (("MAJOR", major), ("MINOR", minor), ("PATCH", patch_), ("BUILD", build)))
        (root / "src/include/rdcu_version.h").write_bytes(header.encode("ascii"))
        if options.get("dry_run") is False:
            (root / "scripts").mkdir()
            for name in ("release-cut.ps1", "release-cut.py", "release-signing.ps1",
                         "build-release.py", "repack-release.py", "verify-downloads.py", "check-f6-oem.py",
                         "stamp-pe.py", "make-packages.ps1", "make-f6-floppy.ps1",
                         "check-version.ps1", "check-draft-markers.ps1",
                         "release-cut-gates.ps1", "md2txt.py", "release-scope-deny-noboot.txt"):
                (root / "scripts" / name).write_bytes((SCRIPTS / name).read_bytes())
        git(root, "init", "-q")
        git(root, "add", "README.md", "releases/.gitkeep", "src")
        if options.get("dry_run") is False:
            git(root, "add", "scripts")
        if integrate or PACK["settings_wanted"](version):
            git(root, "add", "docs/using")
        git(root, "-c", "user.name=Fixture", "-c", "user.email=fixture@example.invalid",
            "-c", "commit.gpgsign=false", "commit", "-qm", "Fixture")
        readme = fixture / "approved-readme.txt"
        readme.write_bytes(readme_text.encode("ascii"))
        out = fixture / "out"
        (out / "logs").mkdir(parents=True)
        values = dict(out=out, launcher=root, tag="", commit=git(root, "rev-parse", "HEAD"), version="",
                      previous=None, dry_run=True, sign="None", readme=readme, scope="noboot",
                      allow_scope_strip=False, scope_strip_reason="", date=date(2024, 1, 2))
        values.update(options)
        prepare = CUT["prepare"]
        resolve = CUT["resolve_candidate"] if values["dry_run"] else Mock(return_value=values["commit"])
        with patch.dict(prepare.__globals__, resolve_candidate=resolve):
            try:
                prepare(argparse.Namespace(**values))
            except (ValueError, OSError):
                pass  # the fixture has no pins; the steps before them are what is read
        rows = (out / "CUT-REPORT.txt").read_text(encoding="ascii").splitlines()
        return {row.split()[0]: row.split()[1] for row in rows}

    def test_prepare_runs_the_scope_gates(self):
        clean = "Windows 98 and later.\r\n"
        rows = self.prepare_fixture("0.1.5.0", clean, integrate=b"Integration instructions.\r\n")
        self.assertEqual((rows["scope-guard"], rows["readme-scope"], rows["check-draft-markers"]),
                         ("PASS", "PASS", "PASS"))

    def test_readme_scope_draft_marker_step(self):
        for dry_run in (False, True):
            with self.subTest(dry_run=dry_run):
                fixture = self.work / str(dry_run)
                self.prepare_fixture(
                    "0.1.9.0", "Instructions. DRAFT.\r\n", fixture=fixture, dry_run=dry_run,
                    integrate=b"**DRAFT.**\r\n", settings=b"Tuning (draft wording).\r\n",
                    source_readmes=(("src/tree/README.TXT", b"(draft\r\nwording)\r\n"),))
                out = fixture / "out"
                settings = (fixture / "repo" / PACK["SETTINGS_SOURCE"]).read_text(encoding="ascii")
                line = next(number for number, text in enumerate(settings.splitlines(), 1)
                            if "(draft wording)" in text)
                self.assert_draft_marker_step(out, "readme-scope", dry_run, [
                    "readme.txt:1: draft marker DRAFT.", "INTEGRATE.TXT:1: draft marker **DRAFT.**",
                    f"SETTINGS.TXT:{line}: draft marker (draft", "src/tree/README.TXT:1: draft marker (draft",
                ])

    def test_readme_scope_release_notes_draft_marker_step(self):
        version = "0.1.5.0"
        draft = b"- **DRAFT. Something.** text\r\n> DRAFT.\r\n- __DRAFT.__ x\r\n"
        clean = b"See [the test record](docs/testing/standby.md).\r\n"
        for name in ("docs/using/release-notes.md", f"docs/using/release-notes-{version}.md"):
            for dry_run in (False, True):
                with self.subTest(name=name, dry_run=dry_run):
                    fixture = self.work / f"{Path(name).stem}-{dry_run}"
                    self.prepare_fixture(version, "Instructions.\r\n", fixture=fixture, dry_run=dry_run,
                                         source_readmes=((name, draft),))
                    self.assert_draft_marker_step(fixture / "out", "readme-scope", dry_run,
                                                  [f"{name}:1: draft marker **DRAFT.",
                                                   f"{name}:2: draft marker DRAFT.",
                                                   f"{name}:3: draft marker __DRAFT.__"])

        rows = self.prepare_fixture(
            version, "Instructions.\r\n", dry_run=False,
            source_readmes=(("docs/using/release-notes.md", clean),
                            (f"docs/using/release-notes-{version}.md", clean),
                            ("docs/using/release-notes-0.1.4.0.md", draft)))
        self.assertEqual(rows["readme-scope"], "PASS")

    def test_source_pointer_guard_reports_files_and_lines(self):
        guard = CUT["source_pointer_problems"]
        for pointer in ("docs/using/x.md", r"docs\using\x.txt", "tuning.md", "other.md", "license-docs.md",
                        "src/include/rdcu_sfr.h", r"SRC\include\rdcu_sfr.h", "Design Record",
                        "DESIGN RECORDS", "roadmap", "RoAdMaP"):
            with self.subTest(pointer=pointer):
                self.assertEqual(guard("readme.txt", f"Instructions.\nSee {pointer}.\n"),
                                 [f"readme.txt:2: names source reference {pointer}"])
        self.assertEqual(guard("readme.txt", "See LICENSE-docs.md.\n"), [])

    def test_staged_rdcuqual_guide_reports_source_pointer(self):
        name = "tools/rdcuqual/RDCUQUAL.TXT"
        text = "Run the test.\r\n`docs/legal-provenance.md` of rdc-usb-core.\r\n"
        self.assertEqual(CUT["package_pointer_problems"]([(name, text)]),
                         [f"{name}:2: names source reference docs/legal-provenance.md"])

    def test_settings_and_release_pointer_checks_agree(self):
        using = self.work / "docs/using"
        using.mkdir(parents=True)
        (using / "settings.md").write_bytes(b"# USB 3 settings\r\n")
        source = using / "settings-ehci.md"
        cases = (
            ("docs/using/help.txt", True), (r"DOCS\using\help.txt", True),
            ("src/include/rdcu_sfr.h", True), (r"SRC\include\rdcu_sfr.h", True),
            ("guide.MD", True), ("Design Record 0261", True), ("DESIGN RECORDS", True),
            (("x" * 69) + " design records", True),
            ("roadmap question 54", True), ("See ROADMAP-usb4.", True),
            ("LICENSE-docs.md", False), ("ports 1 and 2", False),
        )
        for sample, blocked in cases:
            with self.subTest(sample=sample):
                source.write_bytes(f"# USB 2.0 settings\r\n<!-- hidden -->\r\n\r\n{sample}\r\n".encode("ascii"))
                result = self.convert_settings(self.work)
                self.assertEqual(result.returncode, int(blocked), result.stderr)
                self.assertEqual(bool(CUT["source_pointer_problems"]("SETTINGS.TXT", sample)), blocked)
                if blocked:
                    self.assertIn("docs/using/settings-ehci.md:4: rendered text names source reference",
                                  result.stderr)

    def test_settings_renderer_rejects_roadmap_references(self):
        using = self.work / "docs/using"
        using.mkdir(parents=True)
        (using / "settings.md").write_bytes(b"# USB 3 settings\r\n")
        (using / "settings-ehci.md").write_bytes(b"# USB 2.0 settings\r\n\r\nSee the roadmap.\r\n")
        result = self.convert_settings(self.work)
        self.assertEqual(result.returncode, 1)
        self.assertIn("docs/using/settings-ehci.md:3: rendered text names source reference roadmap", result.stderr)

    def test_shipped_texts_have_no_source_pointers(self):
        root = SCRIPTS.parent
        shipped = ("docs/using/readme-0.1.9.0.txt", "docs/using/integrate.txt",
                   "src/installer/README.TXT", "src/installer/INSTALL.BAT",
                   "src/installer/rdcuson.bat", "src/installer/rdcusoff.bat",
                   "src/tree/README.TXT", "src/wdm/mark/README.TXT",
                   "src/bootconv/README.TXT", "src/bootconv/README-98UP.TXT")
        for name in shipped:
            with self.subTest(name=name):
                content = (root / name).read_text(encoding="ascii")
                self.assertEqual(CUT["source_pointer_problems"](name, content), [])

    def test_prepare_refuses_source_pointers_in_readme_scope(self):
        clean = "Instructions.\r\n"
        pointer = b"See other.md.\r\n"
        cases = (
            ("readme.txt", {"readme_text": clean + pointer.decode("ascii")}),
            ("INTEGRATE.TXT", {"integrate": clean.encode("ascii") + pointer}),
            *((name, {"source_readmes": [(name, clean.encode("ascii") + pointer)]})
              for name in ("src/installer/README.TXT", "src/tree/README.TXT", "src/wdm/mark/README.TXT")),
        )
        for index, (name, options) in enumerate(cases):
            with self.subTest(name=name):
                fixture = self.work / str(index)
                rows = self.prepare_fixture("0.1.5.0", fixture=fixture, **({"readme_text": clean} | options))
                self.assertEqual(rows["readme-scope"], "FAIL")
                log = (fixture / "out/logs/readme-scope.log").read_text(encoding="ascii")
                self.assertIn(f"{name}:2: names source reference other.md", log)

    def test_prepare_refuses_draft_marker_in_download_readme(self):
        rows = self.prepare_fixture("0.1.5.0", "Windows 98 and later. DRAFT, NOT APPROVED.\r\n")
        self.assertEqual(rows["check-draft-markers"], "FAIL")

    def test_prepare_refuses_wrong_scope_for_0150(self):
        shutil_rmtree = __import__("shutil").rmtree
        rows = self.prepare_fixture("0.1.5.0", "Windows 98 and later.\r\n", scope="98-up")
        self.assertEqual(rows["scope-guard"], "FAIL")
        shutil_rmtree(self.work / "repo", ignore_errors=True)
        shutil_rmtree(self.work / "out", ignore_errors=True)
        rows = self.prepare_fixture("0.1.5.0", "Windows 98 and later.\r\n", scope="98-up",
                                    allow_scope_strip=True, scope_strip_reason="rehearsal")
        self.assertEqual(rows["scope-guard"], "PASS")

    def test_prepare_refuses_readme_the_scope_contradicts(self):
        rows = self.prepare_fixture("0.1.5.0", "Run BOOT\\CONVERT\\RDCUBOOT.EXE for USB boot.\r\n")
        self.assertEqual((rows["scope-guard"], rows["readme-scope"]), ("PASS", "FAIL"))

    def test_prepare_reads_integrate_txt_under_the_scope(self):
        clean = "Windows 98 and later.\r\n"
        rows = self.prepare_fixture("0.1.5.0", clean, integrate=b"Run BOOT\\CONVERT\\RDCUBOOT.EXE for USB boot.\r\n")
        self.assertEqual((rows["scope-guard"], rows["readme-scope"]), ("PASS", "FAIL"))
        self.assertIn("INTEGRATE.TXT", (self.work / "out/logs/readme-scope.log").read_text(encoding="ascii"))
        shutil.rmtree(self.work / "repo", ignore_errors=True)
        shutil.rmtree(self.work / "out", ignore_errors=True)
        rows = self.prepare_fixture("0.1.5.0", clean, integrate=b"")
        self.assertEqual((rows["scope-guard"], rows["readme-scope"]), ("PASS", "FAIL"))

    def test_prepare_checks_settings_freshness_and_scope(self):
        readme = "Windows 98 and later.\r\n"
        cases = (
            ("fresh", b"A driver setting.\r\n", False, "PASS", "3 package text(s) agree with scope noboot"),
            ("stale", b"A driver setting.\r\n", True, "FAIL", "differs from generated settings text"),
            ("boot", b"Run BOOT\\CONVERT\\RDCUBOOT.EXE for USB boot.\r\n", False, "FAIL", "SETTINGS.TXT: names"),
            ("missing", None, False, "FAIL", "settings-download.txt: file is missing"),
        )
        for name, settings, stale, expected, detail in cases:
            with self.subTest(name=name):
                fixture = self.work / name
                rows = self.prepare_fixture("0.1.9.0", readme, settings=settings, stale=stale, fixture=fixture)
                self.assertEqual((rows["scope-guard"], rows["readme-scope"]), ("PASS", expected))
                self.assertIn(detail, (fixture / "out/logs/readme-scope.log").read_text(encoding="ascii"))

    def test_repository_settings_matches_generator(self):
        root = SCRIPTS.parent
        result = self.convert_settings(root, "--check")
        self.assertEqual(result.returncode, 0, result.stderr)
        data = (root / "docs/using/settings.txt").read_bytes()
        self.assertTrue(PACK["VERIFY"]["ascii_crlf"](data))
        generated = data.decode("ascii")
        self.assertIn("LICENSE-docs.md", generated)
        for line in generated.splitlines():
            if len(line) > 76:
                self.assertEqual(len(line.split()), 1, line)
        text = (root / PACK["SETTINGS_SOURCE"]).read_text(encoding="ascii")
        self.assertEqual(CUT["source_pointer_problems"]("SETTINGS.TXT", text), [])
        self.assertIn("agree with scope noboot",
                      CUT["check_scope_texts"]([("SETTINGS.TXT", text)], SCRIPTS, "noboot"))

    def test_settings_download_check(self):
        using = self.work / "docs/using"
        using.mkdir(parents=True)
        (using / "settings.md").write_bytes(
            b"# USB 3 settings\r\n\r\nRdcUsbValue\r\n\r\n<!-- RdcUsbComment -->\r\n")
        (using / "settings-ehci.md").write_bytes(b"# USB 2.0 settings\r\n\r\nRdcUsbEhci_Value1\r\n")
        result = self.convert_settings(self.work)
        self.assertEqual(result.returncode, 0, result.stderr)

        good = b"RdcUsbValue\r\nRdcUsbComment\r\nRdcUsbEhci_Value1\r\n" + b"x" * 300 + b"\r\n"
        download = self.work / PACK["SETTINGS_SOURCE"]
        download.write_bytes(good)
        result = self.convert_settings(self.work, "--check")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(result.stdout.splitlines(), [
            "OK: settings.txt is current", "OK: settings-download.txt names every setting",
        ])

        cases = (
            (None, ["file is missing"]),
            (b"", ["file is empty"]),
            (good.replace(b"RdcUsbComment\r\n", b""), ["missing names: RdcUsbComment"]),
            (good + b"RdcUsbExtra\r\n", ["extra names: RdcUsbExtra"]),
            (b"RdcUsbValue\r\nRdcUsbZulu RdcUsbAlpha\r\n", [
                "missing names: RdcUsbComment, RdcUsbEhci_Value1",
                "extra names: RdcUsbAlpha, RdcUsbZulu",
            ]),
            (good + b"Bare LF\nMore\r\n", ["every line must end with CRLF"]),
            (good + b"Bare CR\rMore\r\n", ["every line must end with CRLF"]),
            (good + b"Unterminated", ["every line must end with CRLF"]),
            (good + b"\x80\r\n", ["file must use ASCII"]),
            (good + b"\t\r\n", ["file contains a control byte"]),
            (good + b"\x7f\r\n", ["file contains a control byte"]),
            (good + b"See LICENSE-docs.md.\r\n", ["names source reference LICENSE-docs.md"]),
            (good + b"See design\r\nrecord 12.\r\n", ["names source reference design record"]),
        )
        for content, errors in cases:
            with self.subTest(errors=errors, content=content):
                if content is None:
                    download.unlink()
                else:
                    download.write_bytes(content)
                result = self.convert_settings(self.work, "--check")
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertEqual(result.stderr.splitlines(), [f"settings-download.txt: {error}" for error in errors])

    def test_settings_converter_formats_and_regenerates_table_values(self):
        using = self.work / "docs/using"
        using.mkdir(parents=True)
        source = using / "settings.md"
        markdown = (b"# USB 3 settings\r\n\r\n<!-- hidden\r\ncomment -->\r\n\r\n"
                    b"## A heading\r\n\r\n- **Outer**\r\n  1. *Inner* with a [label](other.md) and \x60RdcUsb\x60.\r\n"
                    b"     The continuation belongs to item one.\r\n\r\n"
                    b"| Setting | Default |\r\n|---|---|\r\n| \x60RdcUsbValue\x60 | 12 |\r\n\r\n"
                    b"\x60\x60\x60text\r\n  command with \x60literal marks\x60\r\n\r\n"
                    b"<!-- literal code -->\r\n\x60\x60\x60\r\n")
        source.write_bytes(markdown)
        (using / "settings-ehci.md").write_bytes(b"# USB 2.0 settings\r\n")
        result = self.convert_settings(self.work)
        self.assertEqual(result.returncode, 0, result.stderr)
        output = using / "settings.txt"
        original = output.read_bytes()
        self.assertIn(b"USB 3 settings\r\n==============", original)
        self.assertIn(b"A heading\r\n---------", original)
        self.assertIn(b"- Outer\r\n  1. Inner with a label and RdcUsb. The continuation belongs to item one.", original)
        self.assertIn(b"RdcUsbValue\r\n  Default: 12", original)
        self.assertIn(b"      command with \x60literal marks\x60\r\n\r\n    <!-- literal code -->", original)
        self.assertIn(b"\r\n" + b"=" * 76 + b"\r\n\r\nUSB 2.0 settings", original)
        self.assertNotIn(b"hidden", original)
        self.assertNotIn(b"other.md", original)
        source.write_bytes(markdown.replace(b"| 12 |", b"| 34 |"))
        result = self.convert_settings(self.work, "--check")
        self.assertEqual(result.returncode, 1, result.stderr)
        self.assertIn("settings.txt", result.stderr)
        self.assertEqual(output.read_bytes(), original)
        result = self.convert_settings(self.work)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(output.read_bytes(), original.replace(b"Default: 12", b"Default: 34"))

    def test_settings_converter_drops_comments_without_splitting_table(self):
        using = self.work / "docs/using"
        using.mkdir(parents=True)
        (using / "settings.md").write_bytes(
            b"# USB 3 settings\r\n\r\nA <!-- hidden | prose -->paragraph.\r\n\r\n"
            b"| Setting | Default |\r\n|---|---|\r\n| First | 12 |\r\n"
            b"  <!-- hidden table note\r\n  split over two lines -->  \r\n"
            b"| Second <!-- hidden | cell -->| 34 |\r\n")
        (using / "settings-ehci.md").write_bytes(b"# USB 2.0 settings\r\n")
        result = self.convert_settings(self.work)
        self.assertEqual(result.returncode, 0, result.stderr)
        text = (using / "settings.txt").read_bytes()
        self.assertIn(b"A paragraph.", text)
        self.assertIn(b"First\r\n  Default: 12\r\n\r\nSecond\r\n  Default: 34", text)
        self.assertNotIn(b"hidden", text)

    def test_settings_converter_rejects_unclosed_comment_with_source_line(self):
        using = self.work / "docs/using"
        using.mkdir(parents=True)
        (using / "settings.md").write_bytes(b"# USB 3 settings\r\n\r\nBefore <!-- unclosed\r\n")
        (using / "settings-ehci.md").write_bytes(b"# USB 2.0 settings\r\n")
        result = self.convert_settings(self.work)
        self.assertEqual(result.returncode, 1)
        self.assertIn("settings.md:3: unclosed HTML comment", result.stderr)
        self.assertFalse((using / "settings.txt").exists())

    def test_settings_converter_rejects_non_ascii_with_source_line(self):
        using = self.work / "docs/using"
        using.mkdir(parents=True)
        (using / "settings.md").write_bytes(b"# USB 3 settings\r\n\r\nBad byte: \xff\r\n")
        (using / "settings-ehci.md").write_bytes(b"# USB 2.0 settings\r\n")
        result = self.convert_settings(self.work)
        self.assertEqual(result.returncode, 1)
        self.assertIn("settings.md:3: byte 0xFF is not ASCII", result.stderr)
        self.assertFalse((using / "settings.txt").exists())

    def test_shipped_integrate_txt_agrees_with_noboot(self):
        source = SCRIPTS.parent / "docs/using/integrate.txt"
        data = source.read_bytes()
        self.assertTrue(data.isascii() and data.endswith(b"\r\n") and data.count(b"\n") == data.count(b"\r\n"))
        # The two WinPE registry copy commands must stay on single lines for pasting.
        copy_commands = {
            rf'  reg copy "HKLM\SOFTWARE\Microsoft\SystemCertificates\{store}\Certificates\<thumbprint>" '
            rf'"HKLM\RdcWinPE\Microsoft\SystemCertificates\{store}\Certificates\<thumbprint>" /s /f'
            for store in ("Root", "TrustedPublisher")
        }
        for line in data.decode("ascii").splitlines():
            if line not in copy_commands:
                self.assertLessEqual(len(line), 76, line)
        self.assertIn("agree with scope noboot",
                      CUT["check_scope_texts"]([("INTEGRATE.TXT", data.decode("ascii"))], SCRIPTS, "noboot"))

    def test_shipped_integrate_txt_content(self):
        # Each statement the gate asked for, and the text with that statement taken out must fail it.
        source = (SCRIPTS.parent / "docs/using/integrate.txt").read_text(encoding="ascii")

        def problems(text):
            flat = " ".join(text.split())
            want = (("F8 step", r"On Vista or 7 x64, press F8 at each start of the installed Windows, Setup's own "
                                r"restarts included, and choose Disable Driver Signature Enforcement"),
                    ("EHCI restriction", r"Add rdcuehci\.inf \(nt-x86 only\) only for Windows 2000 before Service "
                                         r"Pack 4 or XP before Service Pack 1"),
                    ("Vista in the WIM step", r"Windows Vista .{0,90}to 10, put rdcuxhci\.inf in install\.wim and in "
                                              r"both images of the media's boot\.wim"),
                    ("x86 TXTSETUP.OEM path", r"nt-x86\\TXTSETUP\.OEM"),
                    ("x64 TXTSETUP.OEM path", r"nt-x64\\TXTSETUP\.OEM"),
                    ("F6 key", r"\bpress F6\b"),
                    ("x86 floppy image", r"\brdc-usb-f6-2kxp-x86-<version>\.img\b"),
                    ("x64 floppy image", r"\brdc-usb-f6-xp-x64-<version>\.img\b"),
                    ("separate release files", r"as separate files on its release page, beside this download"),
                    ("sidecar hash", r"its SHA-256 is in the \.sha256 file beside it"),
                    ("copy the four CD files", r"copy USBD\.SY_, HIDCLASS\.SY_, HIDPARSE\.SY_ and "
                                               r"USBSTOR\.SY_ from the I386 folder"),
                    ("copy to the floppy root", r"\bto the root of the floppy\b"),
                    ("signing and F8 agree", r"only in test-signing mode or on a start with signature enforcement "
                                             r"disabled by F8"))
            return [name for name, pattern in want if not re.search(pattern, flat)]

        self.assertEqual(problems(source), [])
        cuts = (("F8 step", "press F8"), ("EHCI restriction", "Service Pack 4"),
                ("x86 floppy image", "rdc-usb-f6-2kxp-x86-<version>.img"),
                ("x64 floppy image", "rdc-usb-f6-xp-x64-<version>.img"),
                ("separate release files", "as separate files on its release page, beside this download"),
                ("sidecar hash", "its SHA-256 is in the .sha256 file beside it"),
                ("copy the four CD files", "USBSTOR.SY_"), ("copy to the floppy root", "root of the floppy"),
                ("Vista in the WIM step", "Windows Vista"), ("x86 TXTSETUP.OEM path", r"nt-x86\TXTSETUP.OEM"),
                ("x64 TXTSETUP.OEM path", r"nt-x64\TXTSETUP.OEM"), ("F6 key", "press F6"),
                ("signing and F8 agree", "disabled by F8"))
        for name, needle in cuts:
            with self.subTest(name):
                self.assertIn(needle, " ".join(source.split()))
                self.assertIn(name, problems(" ".join(source.split()).replace(needle, "X")))
        self.assertNotIn("Vista too", source)

    def test_settings_txt_is_required_in_the_release_zip_from_0_1_9_0(self):
        root = self.work / "root"
        (root / "docs/using").mkdir(parents=True)
        for name in ("LICENSE", "LICENSE-docs.md", "docs/using/integrate.txt"):
            (root / name).write_bytes(b"Fixture\r\n")
        readme = self.work / "readme.txt"
        readme.write_bytes(b"Fixture\r\n")
        base = self.work / "base"
        base.mkdir()
        (base / "a.bin").write_bytes(b"a")
        source = root / "docs/using/settings-download.txt"
        self.assertNotIn("SETTINGS.TXT", PACK["input_files"](base, readme, root, "0.1.8.0"))
        with self.assertRaisesRegex(ValueError, r"Missing or empty root documentation.*settings-download\.txt"):
            PACK["input_files"](base, readme, root, "0.1.9.0")
        source.write_bytes(b"One\r\nTwo\n")
        with self.assertRaisesRegex(ValueError, "SETTINGS.TXT must use ASCII and CRLF"):
            PACK["input_files"](base, readme, root, "0.1.9.0")
        source.write_bytes(b"One\r\n")
        self.assertNotIn("SETTINGS.TXT", PACK["input_files"](base, readme, root, "0.1.8.0"))
        self.assertEqual(PACK["input_files"](base, readme, root, "0.1.9.0")["SETTINGS.TXT"], source)
        self.assertEqual(PACK["input_files"](base, readme, root)["SETTINGS.TXT"], source)
        (base / "Settings.txt").write_bytes(b"x")
        with self.assertRaisesRegex(ValueError, "Base already has"):
            PACK["input_files"](base, readme, root, "0.1.9.0")

    def test_integrate_txt_is_required_in_the_release_zip(self):
        root = self.work / "root"
        (root / "docs/using").mkdir(parents=True)
        for name in ("LICENSE", "LICENSE-docs.md"):
            (root / name).write_bytes(b"licence\r\n")
        readme = self.work / "readme.txt"
        readme.write_bytes(b"Fixture\r\n")
        base = self.work / "base"
        base.mkdir()
        (base / "a.bin").write_bytes(b"a")
        with self.assertRaisesRegex(ValueError, "Missing or empty root documentation"):
            PACK["input_files"](base, readme, root)
        (root / "docs/using/settings-download.txt").write_bytes(b"Settings\r\n")
        source = root / "docs/using/integrate.txt"
        source.write_bytes(b"One\r\nTwo\n")
        with self.assertRaisesRegex(ValueError, "ASCII and CRLF"):
            PACK["input_files"](base, readme, root)
        source.write_bytes(b"One\r\n")
        self.assertEqual(PACK["input_files"](base, readme, root)["INTEGRATE.TXT"], source)
        (base / "Integrate.txt").write_bytes(b"x")
        with self.assertRaisesRegex(ValueError, "Base already has"):
            PACK["input_files"](base, readme, root)
        # verify-downloads: a 0.1.5.0 download without INTEGRATE.TXT is incomplete (see the uas layout test).

    def test_published_versions_are_not_bound_to_a_scope(self):
        rows = self.prepare_fixture("0.1.4.0", "Windows 98 and later.\r\n", scope="98-up")
        self.assertEqual((rows["scope-guard"], rows["readme-scope"]), ("PASS", "PASS"))

    def test_wrapper_passes_a_quoted_reason_in_the_environment(self):
        launcher = self.work / "scripts"
        launcher.mkdir()
        for name in ("release-cut.ps1", "release-signing.ps1"):
            (launcher / name).write_bytes((SCRIPTS / name).read_bytes())
        (launcher / "release-cut.py").write_text(
            "import json, os, sys\nfrom pathlib import Path\n"
            "out = Path(sys.argv[sys.argv.index('--out') + 1])\n"
            "(out / 'seen.json').write_text(json.dumps({'argv': sys.argv, "
            "'reason': os.environ.get('RDCU_SCOPE_STRIP_REASON'), "
            "'marker': os.environ.get('RDCU_SCOPE_STRIP_FROM_WRAPPER')}))\nsys.exit(1)\n", encoding="ascii")
        reason = 'say "no" and \'maybe\''
        out = self.work / "out"
        # A stray value of the user's own is put back after the cut, and none is left behind.
        driver = self.work / "driver.ps1"
        driver.write_text(
            "param($Cut, $Out, $Cache, $Reason)\r\n$env:RDCU_SCOPE_STRIP_REASON = 'mine'\r\n"
            "try { & $Cut -Out $Out -CacheDir $Cache -ReleaseDate 2024-01-02 -DryRun -Commit ('a' * 40) "
            "-AllowScopeStrip -ScopeStripReason $Reason } catch { }\r\n"
            "Write-Output ('AFTER:' + $env:RDCU_SCOPE_STRIP_REASON + ':' + "
            "[string]$env:RDCU_SCOPE_STRIP_FROM_WRAPPER)\r\n", encoding="ascii", newline="")
        result = subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", str(driver),
                                 str(launcher / "release-cut.ps1"), str(out), str(self.work / "cache"), reason],
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        self.assertIn("AFTER:mine:", result.stdout)
        seen = json.loads((out / "seen.json").read_text(encoding="ascii"))
        self.assertEqual((seen["reason"], seen["marker"]), (reason, "1"))
        self.assertIn("--allow-scope-strip", seen["argv"])
        self.assertFalse(any("maybe" in arg for arg in seen["argv"]))
        for wrapper_name in ("release-run.ps1", "release-cut.ps1"):
            text = (SCRIPTS / wrapper_name).read_text(encoding="ascii")
            self.assertIn("AllowScopeStrip", text)
            self.assertIn("ScopeStripReason", text)

    def test_environment_reason_is_taken_only_from_the_wrapper(self):
        base = ["release-cut.py", "prepare", "--out", str(self.work), "--launcher", str(self.work),
                "--core", str(self.work), "--function", str(self.work), "--cache", str(self.work),
                "--sign", "None", "--date", "2024-01-02", "--scope", "98-up", "--jobs", "1"]

        def read(extra, environment):
            seen = []
            with patch.dict(CUT["main"].__globals__, prepare_cut=seen.append),                     patch.object(sys, "argv", base + extra),                     patch.dict(os.environ, environment):
                CUT["main"]()
            return seen[0].scope_strip_reason

        stray = {"RDCU_SCOPE_STRIP_REASON": "stray"}
        marked = dict(stray, RDCU_SCOPE_STRIP_FROM_WRAPPER="1")
        self.assertEqual(read(["--allow-scope-strip"], marked), "stray")
        self.assertEqual(read(["--allow-scope-strip"], stray), "")
        self.assertEqual(read([], marked), "")
        self.assertEqual(read(["--allow-scope-strip", "--scope-strip-reason", "own"], marked), "own")

    def test_published_0140_readme_disagrees_with_98_up(self):
        text = (SCRIPTS.parent / "releases/0.1.4.0/readme.txt").read_text(encoding="ascii")
        with self.assertRaises(ValueError) as caught:
            self.scope_texts("98-up", text)
        message = str(caught.exception)
        for part in ("names 95\\", "names nt3-4\\", "claims Windows 95", "claims Windows NT 3.1 to 4.0"):
            self.assertIn(part, message)
        self.scope_texts("full", text)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--work-dir", type=Path)
    args = parser.parse_args()
    if args.work_dir:
        WORK = args.work_dir.resolve()
        WORK.mkdir(parents=True, exist_ok=True)
    unittest.main(argv=[__file__], verbosity=2)
