"""Host-only release gate self-tests."""
import contextlib
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
import zipfile


HERE = Path(__file__).resolve().parent
ENGINE = Path(sys.argv.pop(2)) if sys.argv[1:2] == ["--engine"] else HERE / "gate.py"
if sys.argv[1:2] == ["--engine"]:
    sys.argv.pop(1)
SPEC = importlib.util.spec_from_file_location("engine", ENGINE)
gate = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(gate)
FIXTURES = HERE / "fixtures"
rerun = gate.rerun


class GateTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.suite = self.root / "suite"
        self.suite.mkdir()
        for file in ("suite.json", "judge.py", "leg.ps1"):
            shutil.copy2(FIXTURES / file, self.suite)
        self.out = self.root / "out"
        self.candidate = self.root / "candidate.zip"
        with zipfile.ZipFile(self.candidate, "w") as archive:
            archive.writestr("driver.sys", b"fixture driver")
        self.sha = hashlib.sha256(self.candidate.read_bytes()).hexdigest()

    def invoke(self, mode, *args):
        output = io.StringIO()
        with contextlib.redirect_stdout(output), contextlib.redirect_stderr(output):
            try:
                status = gate.main(self.suite, [mode, "--out", str(self.out), *map(str, args)])
            except SystemExit as exc:
                status = exc.code
        return status, output.getvalue()

    def expect(self, expected, *args):
        status, output = self.invoke(*args)
        self.assertEqual(status, expected, output)
        return output

    def catalog(self, update):
        path = self.suite / "suite.json"
        suite = gate.read_json(path)
        update(suite)
        gate.write_json(path, suite)

    def offline(self, scenario, expected):
        self.expect(expected, "judge", "--candidate", self.candidate,
                    "--evidence", FIXTURES / "evidence" / scenario)
        return gate.read_json(self.out / "verdict.json")

    def test_verdict_matrix(self):
        for scenario, status, verdict, counts in (
            ("pass", 0, "PASS", (2, 1, 0, 0)),
            ("fail", 1, "FAIL", (0, 1, 2, 0)),
            ("incomplete", 2, "INCOMPLETE", (1, 0, 2, 0)),
            ("flake", 0, "PASS", (1, 0, 1, 1)),
        ):
            with self.subTest(scenario=scenario):
                result = self.offline(scenario, status)
                self.assertEqual(result["verdict"], verdict)
                self.assertEqual(tuple(result["counts"].values()), counts)
                self.assertEqual(result["candidate"]["sha256"], self.sha)
                if scenario == "flake":
                    self.assertEqual(result["legs"][0]["verdict"], "FLAKE-PASS")
                if scenario == "fail":
                    self.assertEqual(result["legs"][1]["reason"], "missing result.json")

    def test_stress_required_clean_load_decides_gate(self):
        suite = gate.read_json(HERE.parent / "stress" / "suite.json")
        legs = [dict(leg, verdict="PASS") for leg in suite["legs"]]
        forced = next(leg for leg in legs if leg["id"] == "98se-load")
        clean = next(leg for leg in legs if leg["id"] == "98se-load-clean")
        for forced["verdict"] in ("FAIL", "INCOMPLETE"):
            for clean["verdict"] in ("PASS", "FAIL", "INCOMPLETE"):
                with self.subTest(forced=forced["verdict"], clean=clean["verdict"]):
                    self.assertEqual(clean["verdict"], gate.suite_verdict(legs))

    def test_stress_omitting_required_clean_load_is_incomplete(self):
        stress = HERE.parent / "stress"
        suite = gate.read_json(stress / "suite.json")
        metadata = dict(schema=1, suite=suite["suite"], round=None, previous=None,
                        candidate=dict(path=str(self.candidate), sha256=self.sha),
                        legs=[leg for leg in suite["legs"] if leg["id"] != "98se-load-clean"])
        self.out.mkdir()

        def judge_selected(suite_dir, leg, *args):
            self.assertNotEqual("98se-load-clean", leg["id"])
            verdict = "FAIL" if leg["id"] == "98se-load" else "PASS"
            return dict(verdict=verdict, reason="fixture")

        output = io.StringIO()
        with patch.object(gate, "judge_leg", side_effect=judge_selected), contextlib.redirect_stdout(output):
            status = gate.write_verdict(stress, suite, self.out, self.root / "evidence", metadata)
        self.assertEqual(2, status)
        self.assertIn("98se-load FAIL fixture", output.getvalue())
        self.assertIn("98se-load-clean INCOMPLETE leg was not selected", output.getvalue())
        self.assertEqual("INCOMPLETE", gate.read_json(self.out / "verdict.json")["verdict"])

    def test_optional_only_suite_is_incomplete(self):
        self.catalog(lambda suite: [leg.update(required=False) for leg in suite["legs"]])
        report = self.offline("pass", 2)
        self.assertEqual("INCOMPLETE", report["verdict"])

    def test_folder_plan_requires_staged_zip_hash(self):
        folder = self.root / "build"
        folder.mkdir()
        (folder / "driver.sys").write_bytes(b"fixture driver")
        self.expect(0, "plan", "--candidate", folder)
        self.assertIn("folder candidate has no staged ZIP hash", self.expect(
            2, "judge", "--evidence", FIXTURES / "evidence" / "pass"))
        plan = self.out / "plan.json"
        old = gate.read_json(plan)
        old["candidate"].pop("folder", None)
        gate.write_json(plan, old)
        folder.rename(self.root / "old-build")
        self.assertIn("folder candidate has no staged ZIP hash", self.expect(
            2, "judge", "--evidence", FIXTURES / "evidence" / "pass"))

    def test_judge_contract(self):
        shutil.copy2(FIXTURES / "lying_judge.py", self.suite / "judge.py")
        evidence = self.root / "fixture"
        shutil.copytree(FIXTURES / "evidence" / "pass", evidence)
        for claimed, checks, flakes, exit_code, verdict in (
            ("PASS", {}, [], 2, "INCOMPLETE"),
            ("PASS", {"step": None}, [], 2, "INCOMPLETE"),
            ("FLAKE-PASS", {"step": 1}, [], 2, "INCOMPLETE"),
            ("PASS", {"step": True}, ["FLAKE-OTHER detail"], 2, "INCOMPLETE"),
            ("FLAKE-PASS", {"step": True}, ["FLAKE-0031 detail"], 0, "FLAKE-PASS"),
            ("FLAKE-PASS", {"step": True}, [], 2, "INCOMPLETE"),
            ("PASS", {"step": True}, ["FLAKE-0031 detail"], 0, "FLAKE-PASS"),
            ("PASS", {"step": False}, [], 1, "FAIL"),
            ("PASS", {"step": True, "extra": False}, ["FLAKE-OTHER detail"], 1, "FAIL"),
            ("INCOMPLETE", {"step": False}, [], 1, "FAIL"),
            ("FAIL", {}, ["FLAKE-OTHER detail"], 1, "FAIL"),
        ):
            with self.subTest(claimed=claimed, checks=checks, flakes=flakes):
                gate.write_json(evidence / "first" / "result.json",
                                {"verdict": claimed, "checks": checks, "flakes": flakes})
                self.expect(exit_code, "judge", "--candidate", self.candidate,
                            "--evidence", evidence)
                result = gate.read_json(self.out / "verdict.json")["legs"][0]
                self.assertEqual(result["verdict"], verdict)
                self.assertEqual(result["checks"], checks)
                self.assertEqual(result["flakes"], flakes)

    def test_judge_exception_is_incomplete(self):
        (self.suite / "judge.py").write_text(
            "def judge_leg(*args):\n    raise IndexError('fixture index')\n", encoding="ascii")
        result = self.offline("pass", 2)
        self.assertEqual(result["legs"][0]["verdict"], "INCOMPLETE")
        self.assertEqual(result["legs"][0]["reason"], "judge error: IndexError: fixture index")

    def test_judge_system_exit_is_incomplete(self):
        (self.suite / "exiting_judge.py").write_text(
            "import sys\n\ndef judge_leg(*args):\n    sys.exit(1)\n", encoding="ascii")
        self.catalog(lambda s: s["legs"][0].update(judge="exiting_judge.py"))
        result = self.offline("pass", 2)
        self.assertEqual(result["legs"][0]["verdict"], "INCOMPLETE")
        self.assertEqual(result["legs"][0]["reason"], "judge error: SystemExit: 1")
        self.assertEqual(result["legs"][1]["verdict"], "PASS")

    def test_main_exception_is_usage_error(self):
        (self.suite / "suite_load.py").write_text(
            "raise RuntimeError('fixture\\nloader')\n", encoding="ascii")
        output = self.expect(3, "plan", "--candidate", self.candidate)
        self.assertEqual(output.splitlines(), ["gate: RuntimeError: fixture loader"])
        with patch.object(gate, "load_suite", side_effect=SystemExit(1)):
            output = self.expect(3, "plan", "--candidate", self.candidate)
        self.assertEqual(output.splitlines(), ["gate: SystemExit: 1"])

    def test_plan_zip_and_folder(self):
        output = self.expect(0, "plan", "--candidate", self.candidate, "--legs", "first")
        self.assertEqual(output.splitlines(), ["first required local"])
        plan = gate.read_json(self.out / "plan.json")
        self.assertEqual(plan["candidate"], {"path": str(self.candidate), "sha256": self.sha})
        self.assertEqual(plan["schema"], 1)
        self.assertEqual(plan["legs"][0]["id"], "first")
        self.assertIsNone(plan["previous"])
        folder = self.root / "build"
        (folder / "nested").mkdir(parents=True)
        (folder / "z.sys").write_bytes(b"z")
        (folder / "nested" / "a.sys").write_bytes(b"a")
        a = hashlib.sha256(b"a").hexdigest()
        z = hashlib.sha256(b"z").hexdigest()
        digest = hashlib.sha256(f"nested/a.sys\0{a}\nz.sys\0{z}\n".encode("ascii")).hexdigest()
        payload = hashlib.sha256(f"{a}  nested/a.sys\r\n{z}  z.sys\r\n".encode("ascii")).hexdigest()
        self.expect(0, "plan", "--candidate", folder, "--unsigned-payload", folder,
                    "--candidate-commit", "f" * 40)
        plan = gate.read_json(self.out / "plan.json")
        self.assertEqual(plan["candidate"]["sha256"], digest)
        self.assertEqual(plan["candidate"]["payload_sha256"], payload)
        self.assertEqual(plan["candidate"]["commit"], "f" * 40)
        stage = self.root / "stage"
        stage.mkdir()
        gate.stage_inputs(stage, plan)
        record = gate.read_json(stage / "inputs" / "inputs.json")["candidate"]
        with zipfile.ZipFile(stage / "inputs" / "candidate.zip") as archive:
            self.assertEqual(archive.read("nested/a.sys"), b"a")
        self.assertEqual(record["sha256"], digest)
        self.assertEqual(record["zip_sha256"], gate.hash_file(stage / "inputs" / "candidate.zip"))
        (folder / "z.sys").write_bytes(b"changed")
        different_stage = self.root / "different"
        different_stage.mkdir()
        with self.assertRaisesRegex(gate.GateError, "hash changed"):
            gate.stage_inputs(different_stage, plan)

    def test_usage_and_previous(self):
        self.expect(3, "plan")
        self.expect(3, "plan", "--candidate", self.candidate, "--legs", "unknown")
        self.expect(3, "plan", "--candidate", self.root / "absent.zip")
        self.catalog(lambda suite: suite["legs"][1].update(needs=["candidate", "previous"]))
        self.expect(3, "plan", "--candidate", self.candidate)
        self.expect(0, "plan", "--candidate", self.candidate, "--legs", "first")
        self.expect(0, "plan", "--candidate", self.candidate, "--previous", self.candidate)
        plan = gate.read_json(self.out / "plan.json")
        self.assertEqual(plan["previous"]["sha256"], self.sha)

    def test_offline_defaults_skip_explicit_previous_input(self):
        self.catalog(lambda suite: suite["legs"][2].update(
            explicit_only=True, needs=["candidate", "previous"]))
        result = self.offline("pass", 0)
        self.assertEqual(result["legs"][2]["reason"], "leg was not selected")
        self.assertIsNone(result["previous"])
        self.expect(0, "judge", "--candidate", self.candidate, "--previous", self.candidate,
                    "--evidence", FIXTURES / "evidence" / "pass")
        result = gate.read_json(self.out / "verdict.json")
        self.assertEqual(result["legs"][2]["verdict"], "FAIL")
        self.assertEqual(result["previous"]["sha256"], self.sha)

    def test_invalid_suite(self):
        mutations = (
            ("duplicate", lambda s: s["legs"].append(s["legs"][0])),
            ("unknown allowed flake", lambda s: s["legs"][0].update(allowed_flakes=["unknown"])),
            ("missing wrapper", lambda s: s["legs"][0].update(wrapper="absent.ps1")),
            ("required_checks", lambda s: s["legs"][0].update(required_checks=[])),
            ("schema", lambda s: s.update(schema=2)),
        )
        for reason, update in mutations:
            with self.subTest(reason=reason):
                shutil.copy2(FIXTURES / "suite.json", self.suite)
                self.catalog(update)
                output = self.expect(3, "plan", "--candidate", self.candidate)
                self.assertIn(reason, output)
        (self.suite / "suite.json").write_text("{", encoding="ascii")
        self.expect(3, "plan", "--candidate", self.candidate)

    def test_load_hook_and_placeholders(self):
        self.catalog(lambda suite: (
            suite["legs"][0].update(judge="nested/judge.py"),
            suite["legs"][1].update(placeholder=True, reason="missing media",
                                    wrapper="missing.ps1", required_checks=[])
        ))
        (self.suite / "suite.json").rename(self.suite / "nested-catalog.json")
        hook = (
            "import json\n"
            "def load_suite(suite_dir):\n"
            "    return json.loads((suite_dir / 'nested-catalog.json').read_text())\n"
        )
        (self.suite / "suite_load.py").write_text(hook, encoding="ascii")
        nested = self.suite / "nested"
        nested.mkdir()
        judge = (FIXTURES / "judge.py").read_text(encoding="ascii")
        (nested / "judge.py").write_text(judge.replace("synthetic", "alternate"), encoding="ascii")
        result = self.offline("pass", 2)
        self.assertEqual(result["legs"][0]["reason"], "alternate")
        self.assertEqual(result["legs"][1]["reason"], "missing media")
        self.expect(0, "plan", "--candidate", self.candidate)

    def queue(self):
        self.queue_dir = self.root / "queue"
        for folder in ("inbox", "deferred", "running", "done", "failed"):
            (self.queue_dir / folder).mkdir(parents=True)
        shutil.copy2(FIXTURES / "submit.py", self.queue_dir)
        remote = self.root / "remote stage"
        transfer = [sys.executable, str(FIXTURES / "transfer.py"), "{src}", "{dst}"]
        common = {"bases": "bases", "qemu": "qemu", "python": sys.executable}
        site = {"machines": {
            "local": {**common, "queue_machine": "local", "stage_root": str(self.root / "local-stage")},
            "remote-tcg": {**common, "queue_machine": "remote-worker", "stage_root": remote.as_posix(),
                     "stage_command": transfer, "fetch_command": transfer},
            "box2": {**common, "queue_machine": "whpx-worker",
                     "stage_root": (self.root / "whpx stage").as_posix(),
                     "stage_command": transfer, "fetch_command": transfer,
                     "stage_tools": {"sample": str(self.root / "shared.txt")}},
        }}
        self.site = self.root / "site.json"
        gate.write_json(self.site, site)
        (self.root / "shared.txt").write_text("shared\n", encoding="ascii")
        self.catalog(lambda s: s.update(shared=["shared.txt"]))

    def submit_args(self, round_name):
        return ("--round", round_name, "--candidate", self.candidate, "--queue",
                self.queue_dir, "--site", self.site, "--release-blocking",
                "--candidate-commit", "a" * 40, "--unsigned-payload", self.candidate)

    def finish(self, receipt, lid, folder, state, code, scenario):
        job = receipt["jobs"][lid]
        source = self.queue_dir / "inbox" / (job["id"] + ".json")
        data = gate.read_json(source)
        data["result"] = {"state": state, "exit": code}
        gate.write_json(self.queue_dir / folder / source.name, data)
        source.unlink()
        if scenario is None:
            return
        run = Path(job["stage"]["path"]) / "runs" / job["id"]
        shutil.copytree(FIXTURES / "evidence" / scenario / lid, run)
        run.with_suffix(run.suffix + ".log").write_text(f"exit {code}; end 00:00:00; seconds 0\n",
                                                       encoding="ascii")

    def test_submit_collect_and_offline_receipt(self):
        self.queue()
        args = self.submit_args("synthetic")
        probe = self.root / "tool name.exe"
        probe.write_bytes(b"fixture tool")
        self.expect(0, "submit", *args, "--priority", "2", "--stage-tool", f"probe={probe}")
        receipt = gate.read_json(self.out / "submitted.json")
        self.assertEqual(set(receipt["jobs"]), {"first", "second", "optional"})
        log = (self.queue_dir / "calls.jsonl").read_text(encoding="ascii").splitlines()
        dry, real = map(json.loads, log)
        self.assertTrue(dry["dry_run"])
        self.assertFalse(real["dry_run"])
        self.assertEqual(dry["jobs"], real["jobs"])
        self.assertEqual([job["machine"] for job in dry["jobs"]],
                         ["local", "remote-worker", "local"])
        remote = Path(receipt["jobs"]["second"]["stage"]["path"])
        staged_site = gate.read_json(remote / "site.json")
        self.assertEqual(staged_site["placement"], "remote-tcg")
        self.assertEqual(staged_site["queue_machine"], "remote-worker")
        self.assertEqual(dry["jobs"][0]["bases"], ["test.qcow2"])
        self.assertEqual(dry["jobs"][0]["args"], ["first", "arg with spaces"])
        self.assertEqual(dry["jobs"][0]["priority"], 2)
        self.assertTrue(dry["jobs"][0]["release_blocking"])
        for job in receipt["jobs"].values():
            stage = Path(job["stage"]["path"])
            self.assertTrue((stage / "suite" / "leg.ps1").is_file())
            self.assertTrue((stage / "guests" / "shared.txt").is_file())
            self.assertEqual(gate.hash_file(stage / "inputs" / "candidate.zip"), self.sha)
            staged = gate.read_json(stage / "site.json")
            self.assertNotIn("stage_command", staged)
            self.assertEqual(probe.read_bytes(), Path(staged["tools"]["probe"]).read_bytes())
        self.expect(3, "submit", *args)
        original_out = self.out
        self.out = self.root / "other"
        self.expect(3, "submit", *args)
        self.out = original_out
        self.assertIn("still queued/running", self.expect(2, "collect", "--queue", self.queue_dir))
        self.finish(receipt, "first", "done", "done", 0, "pass")
        self.finish(receipt, "second", "failed", "timeout", None, "pass")
        self.finish(receipt, "optional", "failed", "failed", 1, "pass")
        self.expect(2, "collect", "--queue", self.queue_dir)
        result = gate.read_json(self.out / "verdict.json")
        self.assertEqual(result["round"], "synthetic")
        self.assertEqual(result["legs"][1]["queue_state"], "timeout")
        self.assertEqual(result["legs"][1]["reason"], "queue state timeout / exit None")
        self.assertEqual(result["legs"][2]["exit"], 1)
        self.assertEqual(result["legs"][2]["verdict"], "FAIL")
        evidence = self.out / "evidence"
        self.assertTrue((evidence / "second" / (receipt["jobs"]["second"]["id"] + ".log")).is_file())
        self.out = self.root / "offline"
        self.expect(2, "judge", "--evidence", evidence)
        offline = gate.read_json(self.out / "verdict.json")
        self.assertEqual(offline, result)
        self.assertEqual(offline["candidate"]["commit"], "a" * 40)
        self.assertEqual(offline["candidate"]["payload_sha256"],
                         hashlib.sha256((hashlib.sha256(b"fixture driver").hexdigest()
                                         + "  driver.sys\r\n").encode("ascii")).hexdigest())

    def test_plan_places_xp_on_box2_and_remote_tcg(self):
        suite = HERE.parent / "stress"
        argv = ["plan", "--out", str(self.out), "--candidate", str(self.candidate)]
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(gate.main(suite, [*argv, "--place",
                                             "xp-xhci=box2,xp-ehci=remote-tcg"]), 0)
        planned = {leg["id"]: leg["machine"] for leg in gate.read_json(self.out / "plan.json")["legs"]}
        self.assertEqual(planned["xp-xhci"], "box2")
        self.assertEqual(planned["xp-ehci"], "remote-tcg")
        self.assertEqual(planned["xp-load"], "local")
        self.assertEqual(planned["98se-xhci"], "remote-tcg")

    def test_plan_places_tcg_only_guests_on_box2_and_accepts_local_under_tcg(self):
        for guest in ("95", "98", "98se", "me", "nt31", "nt35", "nt351", "nt4", "nt40",
                      "2000", "xp64", "2003x64", "vista64"):
            with self.subTest(guest=guest):
                self.catalog(lambda suite: suite["legs"][1].update(os=guest, machine="remote-tcg"))
                args = ("plan", "--candidate", self.candidate, "--legs", "second")
                self.expect(0, *args, "--place", "second=box2")
                plan = gate.read_json(self.out / "plan.json")
                self.assertEqual(plan["legs"][0]["machine"], "box2")
                self.assertEqual(gate.q.placement_accel("box2", guest, "second"), "tcg")
                self.assertEqual(gate.q.placement_accel("local", guest, "second"), "tcg")
                self.expect(0, *args, "--place", "second=local")
                self.assertEqual(gate.read_json(self.out / "plan.json")["legs"][0]["machine"], "local")
                self.catalog(lambda suite: suite["legs"][1].update(machine="local"))
                self.expect(0, *args)

    def test_site_fallback_stages_tcg_legs_on_box2(self):
        self.queue()
        site = gate.read_json(self.site)
        args = ("--candidate", self.candidate, "--legs", "second", "--site", self.site)
        self.assertIn("second required remote-tcg", self.expect(0, "plan", *args))
        del site["machines"]["remote-tcg"]
        gate.write_json(self.site, site)
        self.assertIn("second required box2", self.expect(0, "plan", *args))
        self.assertIn("second required remote-tcg",
                      self.expect(0, "plan", *args, "--place", "second=remote-tcg"))
        self.expect(0, "submit", *self.submit_args("tcg-fallback"), "--legs", "second")
        job = gate.read_json(self.out / "submitted.json")["jobs"]["second"]
        self.assertEqual(job["machine"], "box2")
        stage = Path(job["stage"]["path"])
        self.assertEqual(gate.read_json(stage / "site.json")["placement_overrides"], ["second"])
        queued = gate.read_json(self.queue_dir / "inbox" / (job["id"] + ".json"))
        self.assertEqual(queued["machine"], "whpx-worker")

    def test_plan_refuses_site_forcing_whpx_for_a_tcg_guest(self):
        self.queue()
        site = gate.read_json(self.site)
        site["machines"]["box2"]["accel"] = "whpx"
        gate.write_json(self.site, site)
        self.assertIn("second: box2 requires tcg for 98se; site accel is 'whpx'",
                      self.expect(3, "plan", "--candidate", self.candidate, "--legs", "second",
                                  "--site", self.site, "--place", "second=box2"))

    def test_override_requires_distinct_selected_leg_ids(self):
        for value, message in (("first=local,first=box2", "duplicate placement"),
                               ("second=local", "second is not a selected leg"),
                               ("first=elsewhere", "expected LEG=PLACEMENT"),
                               ("first", "expected LEG=PLACEMENT")):
            with self.subTest(value=value):
                self.assertIn(message, self.expect(3, "plan", "--candidate", self.candidate,
                                                   "--legs", "first", "--place", value))

    def test_box2_stages_and_fetches_evidence_for_override(self):
        self.queue()
        self.catalog(lambda suite: suite["legs"][0].update(os="xp"))
        self.expect(2, "run", *self.submit_args("whpx-round"), "--max-hours", "0",
                    "--place", "first=box2")
        receipt = gate.read_json(self.out / "submitted.json")
        job = receipt["jobs"]["first"]
        self.assertEqual(job["machine"], "box2")
        self.assertEqual(receipt["jobs"]["second"]["machine"], "remote-tcg")
        self.assertEqual(receipt["jobs"]["optional"]["machine"], "local")
        self.assertEqual(Path(job["stage"]["local_path"]), self.out / "stage-box2" / "whpx-round")
        stage = Path(job["stage"]["path"])
        config = gate.read_json(stage / "site.json")
        self.assertEqual(config["placement"], "box2")
        self.assertEqual(config["placement_overrides"], ["first"])
        self.assertEqual(config["queue_machine"], "whpx-worker")
        self.assertEqual(Path(config["tools"]["sample"]).read_text(encoding="ascii"), "shared\n")
        self.assertEqual(gate.hash_file(stage / "inputs" / "candidate.zip"), self.sha)
        queued = gate.read_json(self.queue_dir / "inbox" / (job["id"] + ".json"))
        self.assertEqual(queued["machine"], "whpx-worker")
        self.finish(receipt, "first", "done", "done", 0, "pass")
        self.finish(receipt, "second", "done", "done", 0, "pass")
        self.expect(0, "collect", "--queue", self.queue_dir)
        evidence = self.out / "evidence" / "first"
        self.assertTrue((evidence / "result.json").is_file())
        self.assertTrue((evidence / (job["id"] + ".log")).is_file())

    def test_box2_only_round_reserves_local_marker_before_transfer(self):
        self.queue()
        self.catalog(lambda suite: suite["legs"][0].update(os="xp"))
        args = (*self.submit_args("whpx-only"), "--legs", "first", "--place", "first=box2")
        marker = self.root / "local-stage" / "whpx-only.lock"
        first_out = str(self.out)

        def refuse_transfer(*_):
            self.assertEqual(marker.read_text(encoding="utf-8"), first_out)
            raise gate.GateError("fixture transfer failed")

        with patch.object(gate, "transfer", side_effect=refuse_transfer):
            self.assertIn("fixture transfer failed", self.expect(3, "submit", *args))
        self.assertFalse(marker.with_suffix("").exists())
        self.out = self.root / "other-out"
        with patch.object(gate, "transfer") as transfer:
            self.assertIn("round marker already exists", self.expect(3, "submit", *args))
            transfer.assert_not_called()
        self.assertEqual(marker.read_text(encoding="utf-8"), first_out)
        self.assertFalse((self.queue_dir / "calls.jsonl").exists())

    def test_folder_evidence_uses_staged_zip_hash(self):
        self.queue()
        folder = self.root / "build"
        folder.mkdir()
        (folder / "driver.sys").write_bytes(b"fixture driver")
        args = list(self.submit_args("folder")[:-2])
        args[args.index("--candidate") + 1] = folder
        self.expect(0, "submit", *args)
        receipt = gate.read_json(self.out / "submitted.json")
        candidate = receipt["candidate"]
        self.assertNotEqual(candidate["sha256"], candidate["zip_sha256"])
        self.assertEqual(candidate["payload_sha256"],
                         hashlib.sha256((hashlib.sha256(b"fixture driver").hexdigest()
                                         + "  driver.sys\r\n").encode("ascii")).hexdigest())
        for lid in ("first", "second"):
            self.finish(receipt, lid, "done", "done", 0, "pass")
            job = receipt["jobs"][lid]
            run = Path(job["stage"]["path"]) / "runs" / job["id"]
            path = run / "result.json"
            gate.write_json(path, {**gate.read_json(path), "candidate_sha256": candidate["zip_sha256"]})
        self.expect(0, "collect", "--queue", self.queue_dir)
        self.assertEqual(gate.read_json(self.out / "verdict.json")["candidate"], candidate)

    def test_collect_queue_and_evidence_verdicts(self):
        self.queue()
        for index, (state, code, scenario, verdict, reason) in enumerate((
            ("failed", 4, "fail", "FAIL", "synthetic"),
            ("failed", 4, "pass", "INCOMPLETE", "queue state failed / exit 4"),
            ("failed", 0, "pass", "INCOMPLETE", "queue state failed / exit 0"),
            ("failed", 4, "flake", "INCOMPLETE", "queue state failed / exit 4"),
            ("failed", 4, None, "INCOMPLETE", "queue state failed / exit 4"),
            ("timeout", None, "fail", "FAIL", "synthetic"),
            ("killfailed", None, "fail", "FAIL", "synthetic"),
            ("lost", None, "pass", "INCOMPLETE", "queue state lost / exit None"),
            ("cancelled", None, None, "INCOMPLETE", "queue state cancelled / exit None"),
            ("held", None, None, "INCOMPLETE", "queue state held / exit None"),
            ("failed", 1, "pass", "INCOMPLETE", "exit contradicts evidence"),
            ("failed", 1, "fail", "FAIL", "synthetic"),
            ("failed", -1, "pass", "INCOMPLETE", "queue state failed / exit -1"),
            ("cancelled", 0, "pass", "INCOMPLETE", "queue state cancelled / exit 0"),
            ("done", 0, "fail", "FAIL", "synthetic"),
        )):
            with self.subTest(state=state, code=code, scenario=scenario):
                round_name = f"queue-{index}"
                self.out = self.root / round_name
                self.expect(0, "submit", *self.submit_args(round_name), "--legs", "first")
                receipt = gate.read_json(self.out / "submitted.json")
                folder = "done" if state == "done" else "failed"
                self.finish(receipt, "first", folder, state, code, scenario)
                self.expect(1 if verdict == "FAIL" else 2, "collect", "--queue", self.queue_dir)
                result = gate.read_json(self.out / "verdict.json")["legs"][0]
                self.assertEqual(result["queue_state"], state)
                self.assertEqual(result["exit"], code)
                self.assertEqual(result["verdict"], verdict)
                self.assertEqual(result["reason"], reason)
                if scenario is not None:
                    self.assertIn("step", result["checks"])

    def test_collect_requires_wrapper_and_queue_exit_to_agree(self):
        self.queue()
        self.expect(0, "submit", *self.submit_args("different-exit"))
        receipt = gate.read_json(self.out / "submitted.json")
        self.finish(receipt, "first", "done", "done", 0, "pass")
        job = receipt["jobs"]["first"]
        log = Path(job["stage"]["path"]) / "runs" / (job["id"] + ".log")
        log.write_text("exit 0; end 00:00:00; seconds 0\n"
                       "exit -1; end 00:00:01; seconds 1\n", encoding="ascii")
        self.assertIn("wrapper log exit differs from queue exit",
                      self.expect(2, "collect", "--queue", self.queue_dir))

    def test_collect_keeps_evidence_without_an_end_line(self):
        self.queue()
        self.expect(0, "submit", *self.submit_args("missing-end"))
        receipt = gate.read_json(self.out / "submitted.json")
        self.finish(receipt, "first", "done", "done", 0, "pass")
        job = receipt["jobs"]["first"]
        log = Path(job["stage"]["path"]) / "runs" / (job["id"] + ".log")
        log.write_text("truncated log\n", encoding="ascii")
        self.assertIn("wrapper log has no end line",
                      self.expect(2, "collect", "--queue", self.queue_dir))
        self.assertTrue((self.out / "evidence" / "first" / "result.json").is_file())

    def test_dry_run_refusal(self):
        self.queue()
        (self.queue_dir / "refuse").touch()
        output = self.expect(3, "submit", *self.submit_args("refused"))
        self.assertIn("refused synthetic dry-run", output)
        calls = (self.queue_dir / "calls.jsonl").read_text(encoding="ascii").splitlines()
        self.assertEqual(len(calls), 1)
        self.assertTrue(json.loads(calls[0])["dry_run"])
        self.assertFalse((self.out / "submitted.json").exists())
        self.assertFalse((self.out / ".submit.lock").exists())
        self.assertTrue((self.root / "local-stage" / "refused").is_dir())
        (self.queue_dir / "refuse").unlink()
        self.assertIn("Use a new round name",
                      self.expect(3, "submit", *self.submit_args("refused")))
        self.expect(0, "submit", *self.submit_args("retry"))
        marker = self.root / "local-stage" / "retry.lock"
        self.assertEqual(marker.read_text(encoding="utf-8"), str(self.out.resolve()))

    def test_remote_only_round_is_reserved_across_outputs(self):
        self.queue()
        (self.queue_dir / "refuse").touch()
        args = (*self.submit_args("remote-tcg-only"), "--legs", "second")
        self.assertIn("refused synthetic dry-run", self.expect(3, "submit", *args))
        marker = self.root / "local-stage" / "remote-tcg-only.lock"
        first_out = self.out.resolve()
        self.assertEqual(marker.read_text(encoding="utf-8"), str(first_out))
        self.assertFalse(marker.with_suffix("").exists())
        self.assertEqual(list((self.queue_dir / "inbox").iterdir()), [])

        self.out = self.root / "other-out"
        with patch.object(gate, "stage_machine", side_effect=AssertionError("round already staged")) as stage:
            output = self.expect(3, "submit", *args)
            stage.assert_not_called()
        self.assertIn(f"round marker already exists: {marker}", output)
        self.assertEqual(marker.read_text(encoding="utf-8"), str(first_out))
        self.assertFalse((self.out / "submitted.json").exists())

    def test_submission_lock_lives_in_output(self):
        self.queue()
        lock = self.out / ".submit.lock"
        lock.mkdir(parents=True)
        output = self.expect(3, "submit", *self.submit_args("locked"))
        self.assertIn(f"submission lock already exists: {lock}", output)
        lock.rmdir()
        def crash(*args):
            self.assertTrue(lock.is_dir())
            self.assertEqual(list(self.queue_dir.glob("*.lock")), [])
            raise RuntimeError("fixture crash")

        with patch.object(gate, "stage_machine", side_effect=crash):
            self.assertIn("fixture crash", self.expect(3, "submit", *self.submit_args("locked")))
        self.assertFalse(lock.exists())
        self.assertEqual(list(self.queue_dir.glob("*.lock")), [])

    def test_submission_requires_identity_and_valid_owner(self):
        self.queue()
        args = self.submit_args("required")
        for mode in ("submit", "run"):
            with self.subTest(mode=mode):
                self.assertIn("--candidate-commit is required", self.expect(3, mode, *args[:-4]))
                self.assertIn("--unsigned-payload is required", self.expect(3, mode, *args[:-2]))
                self.assertIn("invalid owner name", self.expect(3, mode, *args, "--owner", "a.b"))
        self.assertFalse((self.queue_dir / "calls.jsonl").exists())

    def test_transfer_preserves_quoted_paths(self):
        template = r'"C:\Program Files\Python\python.exe" "transfer helper.py" {src} "{dst}"'
        with patch.object(gate, "checked") as command:
            gate.transfer(template, "E:/path with spaces", "C:/path with spaces")
        command.assert_called_once_with([r"C:\Program Files\Python\python.exe", "transfer helper.py",
                                         "E:/path with spaces", "C:/path with spaces"])

    def test_failed_transfer_stops_before_submit(self):
        self.queue()
        site = gate.read_json(self.site)
        site["machines"]["remote-tcg"]["stage_command"] = [
            sys.executable, "-c", "raise SystemExit('synthetic transfer failed')", "{src}", "{dst}"]
        gate.write_json(self.site, site)
        self.assertIn("synthetic transfer failed",
                      self.expect(3, "submit", *self.submit_args("unshipped")))
        self.assertFalse((self.queue_dir / "calls.jsonl").exists())

    def test_run_with_poll_budget_exhausted(self):
        self.queue()
        self.expect(2, "run", *self.submit_args("poll"), "--max-hours", "0")
        with patch.object(gate.time, "monotonic", side_effect=[0, 0, 60, 120]), \
                patch.object(gate.time, "sleep") as sleep:
            from types import SimpleNamespace
            args = SimpleNamespace(max_hours=2 / 60, queue=self.queue_dir)
            receipt = gate.read_json(self.out / "submitted.json")
            gate.wait_for_jobs(args, receipt)
            self.assertEqual([call.args[0] for call in sleep.call_args_list], [60, 60])

    def finish_leg(self, receipt, lid, scenario):
        """A stalled leg ends as the rig's INCOMPLETE does: a failed queue job, exit 4."""
        if scenario.startswith("stall"):
            self.finish(receipt, lid, "failed", "failed", 4, scenario)
        else:
            self.finish(receipt, lid, "done", "done", 0, scenario)

    def stall_verdict(self, **fields):
        return {"verdict": "INCOMPLETE", "checks": {"step": None}, "flakes": [],
                "reason": "late-pnp: Windows did not shut down cleanly",
                "queue_state": "failed", "exit": 4, **fields}

    def test_rerun_recognises_only_the_me_stall_signature(self):
        me = {"id": "first", "os": "me"}
        evidence = FIXTURES / "evidence"
        self.assertTrue(rerun.is_stall_only(me, self.stall_verdict(), evidence / "stall" / "first"))
        for scenario in ("stall-ebx", "stall-halted", "stall-address", "stall-message",
                         "stall-check", "stall-suffix", "stall-otherboot", "stall-noboot",
                         "stall-qemuexit", "stall-boterror", "stall-noreceipt", "stall-sameboot"):
            with self.subTest(scenario=scenario):
                folder = evidence / scenario / "first"
                reason = gate.read_json(folder / "result.json")["rig_error"]
                self.assertFalse(rerun.is_stall_only(me, self.stall_verdict(reason=reason), folder))
        stalled = evidence / "stall" / "first"
        # The judge says stall but the rig's own error says another failure.
        self.assertFalse(rerun.is_stall_only(me, self.stall_verdict(),
                                             evidence / "stall-message" / "first"))
        self.assertFalse(rerun.is_stall_only({"os": "98se"}, self.stall_verdict(), stalled))
        self.assertFalse(rerun.is_stall_only(me, self.stall_verdict(verdict="FAIL"), stalled))
        self.assertFalse(rerun.is_stall_only(me, self.stall_verdict(flakes=["FLAKE-0031"]), stalled))
        # The wrapper and the queue must agree it was the rig's own INCOMPLETE exit.
        for fields in ({"exit": 0}, {"exit": 1}, {"exit": None}, {"queue_state": "done"},
                       {"queue_state": "timeout"}):
            self.assertFalse(rerun.is_stall_only(me, self.stall_verdict(**fields), stalled), fields)
        for reason in ("late-pnp: Windows did not shut down cleanly (invalid shutdown receipt)",
                       "final: Windows did not shut down cleanly", "synthetic", None):
            self.assertFalse(rerun.is_stall_only(me, self.stall_verdict(reason=reason), stalled))
        self.assertFalse(rerun.is_stall_only(me, self.stall_verdict(checks={"step": False}), stalled))
        self.assertFalse(rerun.is_stall_only(me, self.stall_verdict(), self.root / "missing"))

    def rerun_round(self, first_scenario, second_scenario, os_name="me", extra=(), before=None):
        """Run round r1 with a stall in the first leg, then rerun_stalled with a second round."""
        self.queue()
        self.catalog(lambda suite: suite["legs"][0].update(os=os_name))
        self.expect(0, "submit", *self.submit_args("r1"))
        receipt = gate.read_json(self.out / "submitted.json")
        self.finish_leg(receipt, "first", first_scenario)
        self.finish(receipt, "second", "done", "done", 0, "pass")
        self.finish(receipt, "optional", "done", "done", 0, "pass")
        self.invoke("collect", "--queue", self.queue_dir)
        args = gate.parser().parse_args(["run", "--out", str(self.out),
                                         *map(str, self.submit_args("r1")), "--max-hours", "0", *extra])
        rounds = []

        def finish_rerun(rargs, receipt2):
            rounds.append((rargs.round, sorted(receipt2["jobs"])))
            for lid in receipt2["jobs"]:
                self.finish_leg(receipt2, lid, second_scenario)

        suite = gate.load_suite(self.suite)
        if before:
            before()
        with patch.object(gate, "wait_for_jobs", side_effect=finish_rerun):
            with contextlib.redirect_stdout(io.StringIO()):
                code = gate.rerun_stalled(self.suite, suite, args, receipt)
        return code, rounds, receipt

    def test_rerun_once_after_a_stall_and_pass(self):
        code, rounds, receipt = self.rerun_round("stall", "pass")
        self.assertEqual(rounds, [("r1-r2", ["first"])])
        verdict = gate.read_json(self.out / "verdict.json")
        first = verdict["legs"][0]
        self.assertEqual(first["verdict"], "PASS")
        self.assertEqual([a["run"] for a in first["attempts"]], [1, 2])
        self.assertEqual([a["stall"] for a in first["attempts"]], [True, False])
        self.assertEqual([a["verdict"] for a in first["attempts"]], ["INCOMPLETE", "PASS"])
        self.assertTrue(first["attempts"][0]["evidence"].endswith("first"))
        self.assertNotEqual(first["attempts"][0]["evidence"], first["attempts"][1]["evidence"])
        self.assertIn("issue 0074", first["reason"])
        self.assertEqual(verdict["reruns"], {"first": "r1-r2"})
        self.assertEqual(verdict["verdict"], "PASS")
        self.assertEqual(code, 0)
        # The rerun is a new queue job on its own stage: a fresh overlay.
        again = gate.read_json(self.out / "rerun" / "submitted.json")
        self.assertNotEqual(again["jobs"]["first"]["id"], receipt["jobs"]["first"]["id"])
        self.assertNotEqual(again["jobs"]["first"]["stage"]["path"],
                            receipt["jobs"]["first"]["stage"]["path"])
        self.assertIn("r1-r2", again["jobs"]["first"]["id"])

    def test_collect_again_keeps_the_merged_verdict(self):
        self.rerun_round("stall", "pass")
        status, _ = self.invoke("collect", "--queue", self.queue_dir)
        self.assertEqual(status, 0)
        verdict = gate.read_json(self.out / "verdict.json")
        self.assertEqual(verdict["legs"][0]["verdict"], "PASS")
        self.assertEqual(len(verdict["legs"][0]["attempts"]), 2)
        self.assertEqual(verdict["reruns"], {"first": "r1-r2"})

    def test_rerun_ignores_place_overrides_of_other_legs(self):
        code, rounds, _ = self.rerun_round("stall", "pass", extra=("--place", "optional=local"))
        self.assertEqual(rounds, [("r1-r2", ["first"])])
        self.assertEqual(code, 0)

    def test_no_rerun_when_the_candidate_changed_between_rounds(self):
        def change():
            with zipfile.ZipFile(self.candidate, "w") as archive:
                archive.writestr("driver.sys", b"another driver")
        code, rounds, _ = self.rerun_round("stall", "pass", before=change)
        self.assertEqual(rounds, [])
        self.assertFalse((self.out / "rerun" / "submitted.json").exists())
        verdict = gate.read_json(self.out / "verdict.json")
        self.assertEqual(verdict["legs"][0]["verdict"], "INCOMPLETE")
        self.assertIn("changed since the first round", verdict["legs"][0]["reason"])
        self.assertNotIn("reruns", verdict)

    def test_a_changed_input_is_stopped_before_anything_is_queued(self):
        real = gate.inputs
        calls = []

        def inputs(args, legs):
            result = real(args, legs)
            calls.append(1)
            if len(calls) > 1:
                result = {**result, "candidate": {**result["candidate"], "commit": "b" * 40}}
            return result

        self.queue()
        self.catalog(lambda suite: suite["legs"][0].update(os="me"))
        self.expect(0, "submit", *self.submit_args("r1"))
        receipt = gate.read_json(self.out / "submitted.json")
        self.finish_leg(receipt, "first", "stall")
        self.finish_leg(receipt, "second", "pass")
        self.finish_leg(receipt, "optional", "pass")
        self.invoke("collect", "--queue", self.queue_dir)
        args = gate.parser().parse_args(["run", "--out", str(self.out),
                                         *map(str, self.submit_args("r1")), "--max-hours", "0"])
        before = sorted(p.name for p in (self.queue_dir / "inbox").glob("*"))
        # The first call is the preflight, the later ones are submit's own planning pass.
        with patch.object(gate, "inputs", side_effect=inputs):
            with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
                gate.rerun_stalled(self.suite, gate.load_suite(self.suite), args, receipt)
        self.assertEqual(sorted(p.name for p in (self.queue_dir / "inbox").glob("*")), before)
        self.assertFalse((self.out / "rerun" / "submitted.json").exists())
        verdict = gate.read_json(self.out / "verdict.json")
        self.assertEqual(verdict["legs"][0]["verdict"], "INCOMPLETE")
        self.assertIn("staged other inputs", verdict["legs"][0]["reason"])

    def test_the_merge_judges_the_first_run_again(self):
        self.rerun_round("stall", "pass")
        evidence = Path(gate.read_json(self.out / "verdict.json")["legs"][0]["first_evidence"])
        result = gate.read_json(evidence / "result.json")
        result["checks"] = {"step": False}
        gate.write_json(evidence / "result.json", result)
        status, _ = self.invoke("collect", "--queue", self.queue_dir)
        verdict = gate.read_json(self.out / "verdict.json")
        self.assertEqual(verdict["legs"][0]["verdict"], "FAIL")
        self.assertNotIn("attempts", verdict["legs"][0])

    def test_a_rerun_receipt_of_another_round_is_refused(self):
        self.rerun_round("stall", "pass")
        path = self.out / "rerun" / "submitted.json"
        receipt = gate.read_json(path)
        receipt["round"] = "elsewhere-r2"
        gate.write_json(path, receipt)
        status, output = self.invoke("collect", "--queue", self.queue_dir)
        self.assertEqual(status, 3, output)
        self.assertIn("does not belong to this round", output)

    def test_a_receipt_left_by_a_failed_rerun_submit_is_not_merged_later(self):
        self.queue()
        self.catalog(lambda suite: suite["legs"][0].update(os="me"))
        self.expect(0, "submit", *self.submit_args("r1"))
        receipt = gate.read_json(self.out / "submitted.json")
        self.finish_leg(receipt, "first", "stall")
        self.finish_leg(receipt, "second", "pass")
        self.finish_leg(receipt, "optional", "pass")
        self.invoke("collect", "--queue", self.queue_dir)
        args = gate.parser().parse_args(["run", "--out", str(self.out),
                                         *map(str, self.submit_args("r1")), "--max-hours", "0"])
        real = gate.checked

        def failing(command):
            if "--from" in command and "--dry-run" not in command and "r1-r2" in command:
                raise gate.GateError("synthetic queue refusal")
            return real(command)

        with patch.object(gate, "checked", side_effect=failing):
            with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
                gate.rerun_stalled(self.suite, gate.load_suite(self.suite), args, receipt)
        self.assertFalse((self.out / "rerun" / "submitted.json").exists())
        self.assertTrue((self.out / "rerun" / "submitted.failed.json").is_file())
        status, _ = self.invoke("collect", "--queue", self.queue_dir)
        verdict = gate.read_json(self.out / "verdict.json")
        self.assertEqual(verdict["legs"][0]["verdict"], "INCOMPLETE")
        self.assertNotIn("attempts", verdict["legs"][0])

    def test_second_stall_fails_the_leg(self):
        code, rounds, _ = self.rerun_round("stall", "stall")
        self.assertEqual(len(rounds), 1)
        verdict = gate.read_json(self.out / "verdict.json")
        first = verdict["legs"][0]
        self.assertEqual(first["verdict"], "FAIL")
        self.assertEqual([a["stall"] for a in first["attempts"]], [True, True])
        self.assertIn("stall again", first["reason"])
        self.assertEqual((verdict["verdict"], code), ("FAIL", 1))

    def test_no_rerun_without_the_signature_or_for_another_guest(self):
        for scenario, os_name in (("stall-ebx", "me"), ("stall-check", "me"), ("stall", "xp")):
            with self.subTest(scenario=scenario, os=os_name):
                self.setUp()
                code, rounds, _ = self.rerun_round(scenario, "pass", os_name)
                self.assertIsNone(code)
                self.assertEqual(rounds, [])
                self.assertFalse((self.out / "rerun").exists())

    def test_mutations(self):
        original = ENGINE.read_text(encoding="ascii")
        mutations = (
            ('            merged = rerun.merge(leg, result, True, stall)',
             '            merged = rerun.merge(leg, result, True, False)', "test_second_stall_fails_the_leg"),
            ('{"reruns": {lid: receipt2["round"] for lid in receipt2["jobs"]}}', '{"reruns": {}}',
             "test_rerun_once_after_a_stall_and_pass"),
            ('            same_inputs(receipt, plan), "the rerun round staged other inputs than the first"))',
             '            True, "x"))', "test_a_changed_input_is_stopped_before_anything_is_queued"),
            ('    if (args.out / "rerun" / "submitted.json").is_file():', '    if False:',
             "test_collect_again_keeps_the_merged_verdict"),
            ('    second.place = placed', '    pass', "test_rerun_ignores_place_overrides_of_other_legs"),
            ('            left.replace(second.out / "submitted.failed.json")', '            pass',
             "test_a_receipt_left_by_a_failed_rerun_submit_is_not_merged_later"),
            ('        require(same_inputs(receipt, planned, ("sha256", "commit", "payload_sha256")),',
             '        require(True or same_inputs(receipt, planned, ("sha256", "commit", "payload_sha256")),',
             "test_no_rerun_when_the_candidate_changed_between_rounds"),
            ('    if "FAIL" in required:', '    if False:', "test_verdict_matrix"),
            (' for leg in legs if leg["required"]', ' for leg in legs', "test_verdict_matrix"),
            ('        return "INCOMPLETE"\n    return "PASS"',
             '        return "PASS"\n    return "PASS"', "test_verdict_matrix"),
            ('    problem = queue_problem(queued)',
             '    if queued and queued["exit"] == 4:\n'
             '        return incomplete("rig exit")\n'
             '    problem = queue_problem(queued)', "test_collect_queue_and_evidence_verdicts"),
            ('    if state not in FINISHED or exit_code not in (0, 1) or (state == "failed" and exit_code == 0):',
             '    if state not in FINISHED:', "test_collect_queue_and_evidence_verdicts"),
            ('            if value is False:', '            if False:', "test_judge_contract"),
            ('            if checks.get(name) is not True:', '            if False:',
             "test_judge_contract"),
            ('            if flake.partition(" ")[0] not in leg.get("allowed_flakes", []):',
             '            if False:', "test_judge_contract"),
            ('        if result["flakes"]:\n'
             '            result = {**result, "verdict": "FLAKE-PASS"}\n'
             '        elif result["verdict"] == "FLAKE-PASS":\n'
             '            return {**result, "verdict": "INCOMPLETE", "reason": "FLAKE-PASS has no flakes"}\n',
             '', "test_judge_contract"),
        )
        rerun_mutations = (
            ('item["ebx"] == SIGNATURE_EBX and ', '', "test_rerun_recognises_only_the_me_stall_signature"),
            ('    if boots[tag].get("error") not in (None, message):', '    if False:',
             "test_rerun_recognises_only_the_me_stall_signature"),
            ('result.get("rig_error") != message', 'False',
             "test_rerun_recognises_only_the_me_stall_signature"),
            ('f"{tag}-shutdown-*-registers.txt"', 'f"*-shutdown-*-registers.txt"',
             "test_rerun_recognises_only_the_me_stall_signature"),
            (' and item["hlt"] == 0', '', "test_rerun_recognises_only_the_me_stall_signature"),
            ('            and any(SITE_CODE[0] <= item["eip"] <= SITE_CODE[1] for item in parsed))',
             '            and True)', "test_rerun_recognises_only_the_me_stall_signature"),
            ('STALL_ERROR.fullmatch(message)', 'STALL_ERROR.match(message)',
             "test_rerun_recognises_only_the_me_stall_signature"),
            ('    if leg.get("os") != "me" or verdict.get("verdict") != "INCOMPLETE":',
             '    if verdict.get("verdict") != "INCOMPLETE":',
             "test_no_rerun_without_the_signature_or_for_another_guest"),
            ('    if second_stall:\n        merged["verdict"] = "FAIL"',
             '    if False:\n        merged["verdict"] = "FAIL"',
             "test_second_stall_fails_the_leg"),
        )
        mutant = self.root / "gate" / "gate.py"
        mutant.parent.mkdir()
        for shared in ("placement.json", "qemuguest.py"):
            shutil.copyfile(HERE.parent / shared, self.root / shared)
        (self.root / "rigcore").mkdir()
        for shared in ("__init__.py", "rerun.py"):
            shutil.copyfile(HERE.parent / "rigcore" / shared, self.root / "rigcore" / shared)
        for old, new, case in mutations:
            with self.subTest(mutation=old):
                self.assertEqual(original.count(old), 1)
                mutant.write_text(original.replace(old, new), encoding="ascii")
                result = subprocess.run(
                    [sys.executable, "-B", "-I", str(Path(__file__).resolve()), "--engine",
                     str(mutant), f"GateTest.{case}"],
                    capture_output=True, text=True,
                )
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertIn(f"FAIL: {case}", result.stderr)
        mutant.write_text(original, encoding="ascii")
        shared = (HERE.parent / "rigcore" / "rerun.py").read_text(encoding="ascii")
        for old, new, case in rerun_mutations:
            with self.subTest(rerun_mutation=old):
                self.assertEqual(shared.count(old), 1)
                (self.root / "rigcore" / "rerun.py").write_text(shared.replace(old, new), encoding="ascii")
                result = subprocess.run(
                    [sys.executable, "-B", "-I", str(Path(__file__).resolve()), "--engine",
                     str(mutant), f"GateTest.{case}"],
                    capture_output=True, text=True,
                )
                self.assertEqual(result.returncode, 1, result.stderr)
                self.assertIn(f"FAIL: {case}", result.stderr)


if __name__ == "__main__":
    unittest.main()
