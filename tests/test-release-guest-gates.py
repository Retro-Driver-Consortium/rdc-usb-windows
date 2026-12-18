"""Host tests of scripts/release-guest-gates.py with stand-in suite entry points."""
import contextlib
import io
import json
from pathlib import Path
import runpy
import shutil
import sys
import tempfile
import unittest

SCRIPTS = Path(__file__).resolve().parent.parent / "scripts"
GATES = runpy.run_path(str(SCRIPTS / "release-guest-gates.py"))

FAKE = '''import json, sys
from pathlib import Path
suite = Path(__file__).resolve().parent.name
mode = sys.argv[1]
args = sys.argv[2:]
def opt(name):
    return args[args.index(name) + 1] if name in args else None
out = Path(opt("--out"))
out.mkdir(parents=True, exist_ok=True)
if mode == "plan":
    (out / "plan.json").write_text(json.dumps({"legs": [{"id": suite + "-a"}, {"id": suite + "-b"}]}))
    sys.exit(0)
assert mode == "run" and "--release-blocking" in args
(out / "args.json").write_text(json.dumps(args))
(out / "evidence" / (suite + "-a")).mkdir(parents=True)
(out / "evidence" / (suite + "-a") / "result.json").write_text("{}")
state = "FAIL" if (Path(__file__).parent / "fail").exists() else "PASS"
legs = [{"id": leg, "verdict": "PASS"} for leg in (suite + "-a", "98se-upg", "98se-uas", "xp-upg", "7x64-uas", "10x64-restage")]
if (Path(__file__).parent / "nativefail").exists():
    legs[1]["verdict"] = "FAIL"
(out / "verdict.json").write_text(json.dumps({"verdict": state, "legs": legs}))
sys.exit(3 if (Path(__file__).parent / "exit3").exists() else 0 if state == "PASS" else 1)
'''


class GuestGateTests(unittest.TestCase):
    def setUp(self):
        self.work = Path(tempfile.mkdtemp(prefix="rgg"))
        self.addCleanup(shutil.rmtree, self.work, True)
        self.root = self.work / "root"
        for suite in GATES["SUITES"]:
            gate = self.root / "tests/guests" / suite / "gate.py"
            gate.parent.mkdir(parents=True)
            gate.write_text(FAKE, encoding="ascii")
        (self.root / "out/dl/base/release").mkdir(parents=True)
        self.out = self.work / "cut"
        (self.out / "downloads").mkdir(parents=True)
        for name in GATES["PACK"]["download_files"]("1.2.3.4"):
            (self.out / "downloads" / name).write_bytes(b"download fixture")
        self.meta = {"root": str(self.root), "version": "1.2.3.4", "commit": "a" * 40,
                     "dry_run": False, "sign": "Release", "gates": "GATES PENDING"}
        self.save()
        (self.work / "site.json").write_text("{}")
        self.previous = self.work / "previous.zip"
        self.previous.write_bytes(b"old")

    def save(self):
        (self.out / "cut.json").write_text(json.dumps(self.meta), encoding="ascii")

    def run_main(self, *extra):
        argv = ["--out", str(self.out), "--site", str(self.work / "site.json"),
                "--queue", str(self.work / "q"), "--no-record", *extra]
        stdout, stderr = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(stdout), contextlib.redirect_stderr(stderr):
            code = GATES["main"](argv)
        return code, stdout.getvalue(), stderr.getvalue()

    def test_refuses_dry_run_unsigned_and_decided_cuts(self):
        for change in ({"dry_run": True}, {"sign": "None"}, {"gates": "GATES PASS"}):
            saved = dict(self.meta)
            self.meta.update(change)
            self.save()
            with self.assertRaises(GATES["GateError"]):
                GATES["load_cut"](self.out)
            self.meta = saved
        self.save()
        self.assertEqual(GATES["load_cut"](self.out)[1].name, "rdc-usb-windows-1.2.3.4.zip")

    def test_requires_f6_downloads_from_0190(self):
        version = "0.1.9.0"
        self.meta["version"] = version
        self.save()
        archive, sidecar, *images = GATES["PACK"]["download_files"](version)
        directory = self.out / "downloads"
        for name in (archive, sidecar, *images):
            (directory / name).write_bytes(b"download fixture")
        for name in (sidecar, *images):
            path = directory / name
            path.unlink()
            with self.assertRaisesRegex(GATES["GateError"], "no complete signed download"):
                GATES["load_cut"](self.out)
            path.write_bytes(b"download fixture")
        self.assertEqual(GATES["load_cut"](self.out)[1], directory / archive)
        self.meta["version"] = "0.1.8.0"
        self.save()
        archive = directory / "rdc-usb-windows-0.1.8.0.zip"
        archive.write_bytes(b"zip")
        self.assertEqual(GATES["load_cut"](self.out)[1], archive)

    def test_runs_all_suites_and_collects_evidence(self):
        code, text, _ = self.run_main("--place", "install-a=box2")
        self.assertEqual(code, 0, text)
        for suite in GATES["SUITES"]:
            args = json.loads((self.out / "guest-gates" / suite / "args.json").read_text())
            self.assertIn(f"rel-{'a' * 8}-{suite}", args)
            self.assertIn("--candidate-commit", args)
            self.assertNotIn("stress-a=box2", args)
            self.assertNotIn("--previous", args)
            self.assertTrue((self.out / "gate-evidence" / suite / f"{suite}-a" / "result.json").is_file())

    def test_previous_adds_native_legs_and_blocks_on_them(self):
        code, _, _ = self.run_main("--previous", str(self.previous))
        self.assertEqual(code, 0)
        args = json.loads((self.out / "guest-gates/upgrade/args.json").read_text())
        legs = args[args.index("--legs") + 1].split(",")
        self.assertEqual(legs, ["upgrade-a", "upgrade-b", *GATES["NATIVE_UPGRADE"]])
        shutil.rmtree(self.out / "guest-gates")
        shutil.rmtree(self.out / "gate-evidence")
        (self.root / "tests/guests/upgrade/nativefail").write_text("x")
        code, _, err = self.run_main("--previous", str(self.previous))
        self.assertEqual(code, 1)
        self.assertIn("native leg 98se-upg FAIL", err)
        self.assertFalse((self.out / "gate-evidence").exists())

    def test_previous_manifest_is_checked_against_the_pin_before_any_guest_is_queued(self):
        import hashlib
        import zipfile

        def archive(name, entry):
            path = self.work / name
            with zipfile.ZipFile(path, "w") as zf:
                zf.writestr(entry, "aa  file.txt\r\n")
            return path
        pin = hashlib.sha256(b"aa  file.txt\n").hexdigest()
        self.meta["previous_manifest"] = pin
        self.save()
        good = archive("good.zip", "SHA256.TXT")
        code, _, _ = self.run_main("--previous", str(good))
        self.assertEqual(code, 0)
        shutil.rmtree(self.out / "guest-gates")
        shutil.rmtree(self.out / "gate-evidence")
        self.meta["previous_manifest"] = "0" * 64
        self.save()
        with self.assertRaisesRegex(GATES["GateError"], "not the previous release's manifest the cut pinned"):
            self.run_main("--previous", str(good))
        self.assertFalse((self.out / "guest-gates").exists())  # nothing was queued
        self.meta["previous_manifest"] = pin
        self.save()
        with self.assertRaisesRegex(GATES["GateError"], "expected one root SHA256.TXT"):
            self.run_main("--previous", str(archive("wrapped.zip", "rdc/SHA256.TXT")))
        self.assertFalse((self.out / "guest-gates").exists())

    def test_failed_suite_refuses_and_records_nothing(self):
        (self.root / "tests/guests/stress/fail").write_text("x")
        code, _, err = self.run_main()
        self.assertEqual(code, 1)
        self.assertIn("stress: suite verdict FAIL", err)
        self.assertFalse((self.out / "gate-evidence").exists())

    def test_plan_only_needs_no_signed_cut(self):
        self.meta.update(dry_run=True, sign="Test", gates="GATES UNDECIDED")
        self.save()
        code, text, _ = self.run_main("--plan-only", "--previous", str(self.previous))
        self.assertEqual(code, 0)
        self.assertIn("upgrade: 7 legs planned", text)
        self.assertFalse((self.out / "gate-evidence").exists())

    def test_place_overrides_go_to_the_suite_that_plans_the_leg(self):
        code, text, err = self.run_main("--place", "install-a=box2", "--place", "stress-b=local")
        self.assertEqual(code, 0, err)
        install = json.loads((self.out / "guest-gates/install/args.json").read_text())
        stress = json.loads((self.out / "guest-gates/stress/args.json").read_text())
        upgrade = json.loads((self.out / "guest-gates/upgrade/args.json").read_text())
        self.assertEqual(install[install.index("--place") + 1], "install-a=box2")
        self.assertEqual(stress[stress.index("--place") + 1], "stress-b=local")
        self.assertNotIn("--place", upgrade)
        shutil.rmtree(self.out / "guest-gates")
        with self.assertRaises(GATES["GateError"]):
            self.run_main("--place", "nowhere=box2")

    def test_nonzero_gate_exit_refuses_even_with_a_pass_verdict(self):
        (self.root / "tests/guests/stress/exit3").write_text("x")
        code, _, err = self.run_main()
        self.assertEqual(code, 1)
        self.assertIn("exited 3", err)

    def test_rehearsal_marks_its_evidence(self):
        self.meta.update(dry_run=True, sign="Test", gates="GATES UNDECIDED")
        self.save()
        code, _, err = self.run_main("--rehearsal", "--suites", "install", "--suite-legs", "install=install-a")
        self.assertEqual(code, 0, err)
        evidence = self.out / "gate-evidence"
        self.assertTrue((evidence / "REHEARSAL.txt").is_file())
        self.assertTrue((evidence / "install" / "REHEARSAL.txt").is_file())
        # The raw suite evidence carries the marker too, before anything copies it.
        self.assertTrue((self.out / "guest-gates/install/evidence/REHEARSAL.txt").is_file())

    def test_round_names_are_checked(self):
        code = None
        with self.assertRaises(GATES["GateError"]):
            self.run_main("--round-prefix", "x" * 45)

    def test_existing_folders_are_refused(self):
        (self.out / "gate-evidence").mkdir()
        with self.assertRaises(GATES["GateError"]):
            self.run_main()


if __name__ == "__main__":
    unittest.main(verbosity=2)
