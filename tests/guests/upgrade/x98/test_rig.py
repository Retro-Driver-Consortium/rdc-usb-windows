"""Host tests for staging, the no-key boot protocol and FAT32 evidence."""
from argparse import Namespace
from base64 import b64encode
from concurrent.futures import Future
from hashlib import sha256
from itertools import chain, repeat
import contextlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from collections import deque
from threading import Event
import unittest
from unittest.mock import ANY, MagicMock, Mock, call, patch

sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_leg as rig
from helper_stream import Records
import seed


class Wrapper(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.stage = self.root / "stage"
        here = self.stage / "rig" / "tests" / "guests" / "upgrade" / "x98"
        here.mkdir(parents=True)
        shutil.copyfile(rig.HERE / "legs.json", here / "legs.json")
        for name in ("placement.json", "qemuguest.py"):
            shutil.copyfile(rig.HERE.parents[1] / name, here.parents[1] / name)
        self.wrapper = self.stage / "x98leg.ps1"
        shutil.copyfile(rig.HERE / self.wrapper.name, self.wrapper)
        self.site = self.stage / "gate-site.json"
        self.work = self.stage / "private work"
        self.settings = dict(python=str(self.stage / "host tools" / "python.exe"),
                             qemu=str(self.stage / "host tools" / "qemu-system-x86_64.exe"),
                             bases=str(self.stage / "site bases"),
                             isos={"98se": r"media\site-98se.iso"})
        self.env = os.environ.copy()
        for key in ("RDCU_X98_SITE", "RDCU_X98_WORK", "GUESTQ_MACHINE", "GUESTQ_ID",
                    "GUESTQ_PORTBASE", "RDCU_QEMU_ACCEL"):
            self.env.pop(key, None)
        self.env["X98_TEST_WRAPPER"] = str(self.wrapper)

    def stage_under_remote_root(self, machine):
        remote = self.root / machine
        stage = remote / "stage"
        shutil.copytree(self.stage, stage)
        policy_file = stage / "rig/tests/guests/placement.json"
        policy = json.loads(policy_file.read_text(encoding="ascii"))
        policy["x98_standalone_roots"][machine] = str(remote)
        policy_file.write_text(json.dumps(policy), encoding="ascii")
        self.env["X98_TEST_WRAPPER"] = str(stage / self.wrapper.name)
        return stage

    def preview(self, leg, placement=""):
        command = f"& $env:X98_TEST_WRAPPER {leg} 011 -Print {placement}"
        command += "; $code = $LASTEXITCODE; Write-Output $env:RDCU_QEMU_ACCEL; exit $code"
        result = subprocess.run(["powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass",
                                 "-Command", command], env=self.env, capture_output=True,
                                text=True, timeout=30)
        self.assertEqual(result.stderr, "")
        return result.returncode, result.stdout.splitlines()

    def enable_site(self, machine):
        self.env.update(RDCU_X98_SITE=str(self.site), RDCU_X98_WORK=str(self.work),
                        GUESTQ_MACHINE=machine, GUESTQ_ID="gate-job", GUESTQ_PORTBASE="5900")
        self.site.write_text(json.dumps(self.settings), encoding="ascii")

    def test_legacy_previews(self):
        cases = (
            ("98se-present", "box3", "98se", r"C:\remote-usage\scratch\x98upg\stage",
             r"C:\remote-usage\vm\x98upg", r"C:\remote-usage\bases",
             r"C:\remote-usage\tools\python\python.exe",
             r"C:\remote-usage\vm\qemu-models\rdc-models2\qemu-system-x86_64.exe",
             "win98-clean.qcow2", "E0CM.EXE", "win98se-4.10.2222.iso", "tcg"),
            ("xp-present", "local", "xp", r"E:\rdc-usb-scratch\x98upg\stage",
             r"E:\rdc-usb-vm\x98upg", r"E:\rdc-usb-vm\x98upg\bases",
             r"C:\Users\yeokm1\scoop\apps\python\current\python.exe",
             r"C:\Users\yeokm1\scoop\apps\qemu\current\qemu-system-x86_64.exe",
             "winxp-base.qcow2", r"tool\x86\RDCUDEV.EXE", None, "whpx"),
        )
        for leg, machine, guest, stage, work, bases, python, qemu, base, tree, cd, accel in cases:
            with self.subTest(leg=leg):
                status, lines = self.preview(leg, f"-Placement {machine}")
                args = [python, "-B", "-u", fr"{stage}\rig\tests\guests\upgrade\x98\run_leg.py",
                        leg, "--base", fr"{bases}\{base}", "--package", fr"{stage}\pkg\011",
                        "--x98", fr"{stage}\x98", "--probe", fr"{stage}\tool\probe86.exe",
                        "--tree", fr"{stage}\{tree}", "--seed", fr"{stage}\seeds\{guest}.qcow2",
                        "--fixtures", fr"{stage}\fixtures", "--work", fr"{work}\print",
                        "--qemu", qemu, "--port", "47100"]
                if cd:
                    args += ["--cd", fr"{bases}\{cd}"]
                self.assertEqual(status, 0)
                self.assertEqual(lines[:2], [f"{leg} 011 {machine} (queued placement {machine})",
                                             " ".join(f'"{arg}"' for arg in args)])
                self.assertEqual(lines[-1], accel)
                actual_stage = self.stage
                if machine == "box3":
                    actual_stage = self.stage_under_remote_root(machine)
                    args = [arg.replace(stage, str(actual_stage)).replace(
                        r"C:\remote-usage", str(actual_stage.parent)) for arg in args]
                else:
                    args = [arg.replace(stage, str(actual_stage)) for arg in args]
                status, lines = self.preview(leg)
                self.assertEqual(status, 0)
                self.assertEqual(lines[:2], [f"{leg} 011 {machine} (queued placement {machine})",
                                             " ".join(f'"{arg}"' for arg in args)])
                self.assertEqual(lines[-1], accel)
                self.env["X98_TEST_WRAPPER"] = str(self.wrapper)

    def test_snapshot_variables_reach_the_runner(self):
        self.env["RDCU_X98_SNAP"] = str(self.root / "snaps")
        status, lines = self.preview("xp-present", "-Placement local")
        self.assertEqual(status, 0)
        self.assertIn(f'"--snap-dir" "{self.root / "snaps" / "print"}"', lines[1])
        self.assertNotIn("--resume-from", lines[1])
        self.env["RDCU_X98_RESUME_STORE"] = str(self.root / "snaps" / "old")
        status, lines = self.preview("xp-present", "-Placement local")
        self.assertNotEqual(status, 0)
        self.env["RDCU_X98_RESUME_TAG"] = "final"
        status, lines = self.preview("xp-present", "-Placement local")
        self.assertEqual(status, 0)
        self.assertIn(f'"--resume-store" "{self.root / "snaps" / "old"}" "--resume-from" "final"', lines[1])
        for name in ("RDCU_X98_SNAP", "RDCU_X98_RESUME_STORE", "RDCU_X98_RESUME_TAG"):
            self.env.pop(name)
        status, lines = self.preview("xp-present", "-Placement local")
        self.assertNotIn("--snap-dir", lines[1])

    def test_site_previews(self):
        for iso in (self.settings["isos"]["98se"], str(self.stage / "other media" / "98se.iso")):
            with self.subTest(iso=iso):
                self.settings["isos"]["98se"] = iso
                self.enable_site("box3")
                status, lines = self.preview("98se-late")
                self.assertEqual(status, 0)
                self.assertEqual(lines[0], "98se-late 011 box3 (queued placement box3)")
                self.assertEqual(lines[-1], "tcg")
                runner = self.stage / "rig/tests/guests/upgrade/x98/run_leg.py"
                self.assertTrue(lines[1].startswith(f'"{self.settings["python"]}" "-B" "-u" "{runner}" '))
                for switch, value in (("base", Path(self.settings["bases"]) / "win98-clean.qcow2"),
                                      ("qemu", self.settings["qemu"]), ("work", self.work / "gate-job"),
                                      ("package", self.stage / "pkg" / "011"), ("port", 5900),
                                      ("x98", self.stage / "x98"), ("probe", self.stage / "tool/probe86.exe"),
                                      ("tree", self.stage / "E0CM.EXE"),
                                      ("seed", self.stage / "seeds/98se.qcow2"),
                                      ("fixtures", self.stage / "fixtures"),
                                      ("cd", Path(self.settings["bases"]) / iso)):
                    self.assertIn(f'"--{switch}" "{value}"', lines[1])
        del self.settings["isos"]
        self.enable_site("local")
        status, lines = self.preview("xp-late")
        self.assertEqual(status, 0)
        self.assertEqual(lines[0], "xp-late 011 local (queued placement local)")
        self.assertEqual(lines[-1], "whpx")
        self.assertNotIn('"--cd"', lines[1])

    def test_box2_preview_uses_site_queue_key_and_whpx(self):
        self.stage_under_remote_root("box2")
        self.settings.update(placement="box2", queue_machine="whpx-worker",
                             placement_overrides=["x98-xp-present", "x98-7x64-present", "x98-10x64-present"],
                             qemu_storejet=str(self.stage / "StoreJet QEMU" / "qemu-system-x86_64.exe"))
        self.enable_site("whpx-worker")
        for leg, qemu in (("xp-present", self.settings["qemu"]),
                          ("7x64-present", self.settings["qemu"]),
                          ("10x64-present", self.settings["qemu_storejet"])):
            with self.subTest(leg=leg):
                status, lines = self.preview(leg)
                self.assertEqual(status, 0)
                self.assertEqual(lines[0], f"{leg} 011 whpx-worker (queued placement box2)")
                self.assertIn(f'"--qemu" "{qemu}"', lines[1])
                self.assertEqual(lines[-1], "whpx")
        self.env["GUESTQ_MACHINE"] = "wrong-worker"
        status, lines = self.preview("xp-present")
        self.assertEqual(status, 4)
        self.assertIn("site JSON must match", lines[0])

    def test_box2_standalone_tree_previews_whpx_and_requires_gate_site_for_run(self):
        stage = self.stage_under_remote_root("box2")
        status, lines = self.preview("xp-present")
        self.assertEqual(status, 0, lines)
        self.assertEqual(lines[0], "xp-present 011 box2 (queued placement local)")
        self.assertEqual(lines[-1], "whpx")

        status, lines = self.preview("98se-present")
        self.assertEqual(status, 0, lines)
        self.assertEqual(lines[-1], "tcg")

        self.env.update(GUESTQ_MACHINE="box3", GUESTQ_ID="standalone")
        result = subprocess.run(["powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass",
                                 "-File", str(stage / self.wrapper.name), "98se-present", "011"],
                                env=self.env, capture_output=True, text=True, timeout=30)
        self.assertEqual(result.returncode, 4, result.stdout + result.stderr)
        self.assertIn("box2 stage requires a gate site", result.stdout)

    def test_site_allows_tcg_on_box2_and_rejects_conflicting_placements(self):
        self.settings["qemu_storejet"] = str(self.stage / "StoreJet QEMU" / "qemu-system-x86_64.exe")
        for guest in ("98se", "me", "2000"):
            leg = f"{guest}-present"
            self.settings.update(placement="box2", queue_machine="box2-worker",
                                 placement_overrides=[f"x98-{leg}"])
            self.enable_site("box2-worker")
            status, lines = self.preview(leg)
            self.assertEqual(status, 0, lines)
            self.assertEqual(lines[-1], "tcg")
            for placement, settings, diagnostic in (
                ("local", {"accel": "whpx"}, f"local requires tcg for {guest}; site accel is 'whpx'"),
                ("box2", {"accel": "whpx"}, f"box2 requires tcg for {guest}; site accel is 'whpx'"),
            ):
                with self.subTest(placement=placement, guest=guest):
                    self.settings.update(placement=placement, **settings)
                    self.enable_site("box2-worker")
                    status, lines = self.preview(leg)
                    self.assertEqual(status, 4)
                    self.assertEqual(lines[0], f"Blocked: {leg}: {diagnostic}")
                    self.assertEqual(len(lines), 2)
                    self.assertTrue(lines[1].startswith("exit 4;"))
                    self.settings.pop("accel", None)

    def test_standalone_local_preview_runs_tcg_only_leg_under_tcg(self):
        status, lines = self.preview("98se-present")
        self.assertEqual(status, 0, lines)
        self.assertEqual(lines[-1], "tcg")

    def test_bad_site(self):
        self.enable_site("box3")
        valid = json.dumps(self.settings)
        for content, diagnostic in ((None, "cannot read site JSON"),
                                    ('{"python": ', "cannot parse site JSON"),
                                    ("[]", "must contain an object"), ("{}", "python"),
                                    (valid.replace('"python":', "python:"), "invalid syntax"),
                                    (valid.replace('"python":', "'python':"), "invalid syntax"),
                                    ('{"extra": NaN, ' + valid[1:], "invalid syntax"),
                                    (json.dumps(dict(self.settings, qemu=7)), "qemu"),
                                    (json.dumps(dict(self.settings, isos={})), "isos.98se")):
            with self.subTest(content=content):
                if content is None:
                    self.site.unlink()
                else:
                    self.site.write_text(content, encoding="ascii")
                status, lines = self.preview("98se-present")
                self.assertEqual(status, 4)
                self.assertIn("Blocked:", lines[0])
                self.assertIn(diagnostic, lines[0])

    def test_unknown_gate_placement_is_blocked(self):
        for placement in ("unknown", "BOX2"):
            with self.subTest(placement=placement):
                self.settings.update(placement=placement, queue_machine="whpx-worker")
                self.enable_site("whpx-worker")
                status, lines = self.preview("xp-present")
                self.assertEqual(status, 4)
                self.assertIn(f"unknown placement '{placement}'", lines[0])

    def test_missing_placement_policy_names_staged_file(self):
        policy = self.stage / "rig/tests/guests/placement.json"
        policy.unlink()
        status, lines = self.preview("xp-present")
        self.assertEqual(status, 4)
        self.assertEqual(lines[0], f"Blocked: missing placement policy {policy}")

    def test_site_requires_work_and_machine(self):
        for key, value, reason in (("RDCU_X98_WORK", "", "is required"),
                                   ("RDCU_X98_SITE", "", "is required"),
                                   ("GUESTQ_MACHINE", "remote", "must be box3 or local")):
            with self.subTest(key=key):
                self.enable_site("box3")
                self.env[key] = value
                status, lines = self.preview("98se-present")
                self.assertEqual(status, 4)
                self.assertIn(f"{key} {reason}", lines[0])

    def test_site_run_keeps_stage_artifacts(self):
        self.settings["python"] = sys.executable
        bases = Path(self.settings["bases"])
        cd = bases / self.settings["isos"]["98se"]
        qemu = Path(self.settings["qemu"])
        runner = self.stage / "rig/tests/guests/upgrade/x98/run_leg.py"
        runner.write_text(
            "import os, sys\n"
            "from pathlib import Path\n"
            "args = sys.argv\n"
            "work = Path(args[args.index('--work') + 1])\n"
            "assert work == Path(os.environ['RDCU_X98_WORK']) / 'gate-job'\n"
            "assert os.environ['RDCU_QEMU_ACCEL'] == 'tcg'\n"
            "(work / 'result.json').write_text('{}', encoding='ascii')\n"
            "(work / 'challenge.bin').write_bytes(b'challenge')\n"
            "(work / 'A1U.BIN.disk').write_bytes(b'readback')\n"
            "(work / 'other.disk').write_bytes(b'private')\n"
            "print('synthetic runner finished')\n", encoding="ascii")
        for path in (qemu, qemu.with_name("qemu-img.exe"), bases / "win98-clean.qcow2",
                     *(self.stage / name for name in (
                         "x98/INSTALL.BAT", "E0CM.EXE", "tool/probe86.exe", "tool/x98hb.exe", "tool/work86.exe",
                         "tool/x98tree.exe", "seeds/98se.qcow2",
                         "seeds/98se.json", "pkg/011/SETUP.EXE", "pkg/011/tools/rdcuinst/RDCUWIZ.EXE",
                         "pkg/011/SHA256.TXT", "fixtures/uas.img", "fixtures/bot.img",
                         "fixtures/evidence.img"))):
            path.parent.mkdir(parents=True, exist_ok=True)
            path.touch()
        command = ["powershell.exe", "-NoProfile", "-ExecutionPolicy", "Bypass",
                   "-File", str(self.wrapper), "98se-late", "011"]
        self.enable_site("local")
        result = subprocess.run(command, env=self.env, capture_output=True, text=True, timeout=30)
        self.assertEqual(result.returncode, 4, result.stdout + result.stderr)
        self.assertIn("A guest queue job on box3 is required", result.stdout)
        self.enable_site("box3")
        result = subprocess.run(command, env=self.env, capture_output=True, text=True, timeout=30)
        self.assertEqual(result.returncode, 4, result.stdout + result.stderr)
        self.assertIn(f"Blocked: missing {cd}", result.stdout)
        cd.parent.mkdir()
        cd.touch()
        self.settings.update(placement="box2", queue_machine="box2-worker",
                             placement_overrides=["x98-98se-late"], qemu_storejet=str(qemu))
        self.enable_site("box2-worker")
        result = subprocess.run(command, env=self.env, capture_output=True, text=True, timeout=30)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        kept = self.stage / "results/gate-job"
        self.assertTrue((kept / "result.json").is_file())
        self.assertEqual((kept / "challenge.bin").read_bytes(), b"challenge")
        self.assertEqual((kept / "A1U.BIN.disk").read_bytes(), b"readback")
        self.assertFalse((kept / "other.disk").exists())
        log = (self.stage / "logs/gate-job.log").read_text(encoding="ascii")
        self.assertIn("synthetic runner finished", log)
        self.assertIn("exit 0;", log)
        self.assertFalse((self.work / "gate-job").exists())


class Runner(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.work = Path(self.tmp.name)
        self.legs = json.loads((rig.HERE / "legs.json").read_text())

    def reading(self, name, work=None):
        args = Namespace(work=self.work if work is None else work, port=47000, qemu="qemu-system-x86_64.exe",
                         leg=name, cd=None)
        r = rig.Reading(args, self.legs[name])
        r.watch_lifecycle = Mock(return_value=None)
        r.artifacts.update({'X98INST.LOG': b'exit 3\n', 'X98UNIN.LOG': b'exit 0\n'})
        r.media.mkdir()
        return r

    def test_writer_trace_modes(self):
        r = self.reading("xp-present")
        base_events = ["usb_uas_command"]
        writer_events = ["usb_xhci_oper_write", "usb_xhci_runtime_write", "usb_xhci_reset",
                         "usb_xhci_run", "usb_xhci_stop", "pci_cfg_write"]
        monitor = f"tcp:127.0.0.1:{r.qmp + 3},server=on,wait=off"
        for mode, tag, xhci, expected in (
            (None, "F1", True, []),
            ("0", "F1", True, []),
            ("1", "F1", True, writer_events),
            ("trb", "F1", True, writer_events + ["usb_xhci_fetch_trb", "usb_xhci_queue_event"]),
            ("1", "setup", True, []),
            ("trb", "F1", False, []),
        ):
            with self.subTest(mode=mode, tag=tag, xhci=xhci), patch.dict(os.environ):
                os.environ.pop("RDCU_X98_WRITER_TRACE", None)
                if mode is not None:
                    os.environ["RDCU_X98_WRITER_TRACE"] = mode
                args = r.qemu_args(tag, xhci, True)
                events = [value for option, value in zip(args, args[1:]) if option == "-trace"]
                self.assertEqual(events, (base_events if xhci else []) + expected)
                self.assertEqual(monitor in args, bool(expected))

    def test_writer_monitor_port_checked_before_start(self):
        r = self.reading("xp-present")
        port = r.qmp + 3
        with (patch.dict(os.environ, {"RDCU_X98_WRITER_TRACE": "trb"}),
              patch.object(rig.q, "port_free", side_effect=lambda candidate: candidate != port) as free,
              patch.object(rig.q, "start_qemu") as start,
              patch.object(rig.stalldump, "LowMemoryWatch") as watch):
            with self.assertRaisesRegex(RuntimeError, f"port {port} is in use"):
                r.boot_once("F1", [])
        self.assertEqual(free.call_args_list, [
            call(r.qmp), call(r.vnc + 5900), call(r.lifecycle_port), call(port)])
        start.assert_not_called()
        watch.assert_not_called()

    def test_stall_evidence_wrappers(self):
        r = self.reading("xp-present")
        proc = Mock()
        registers = "EIP=00012345 ESP=00026000"
        with (patch.object(rig.stalldump, "LowMemoryWatch") as watch,
              patch.object(rig.stalldump, "dump_code") as dump):
            r.low_memory_watch("F1", proc)
            r.dump_code("F1", registers, deadline=30)
        watch.assert_called_once_with(r.qmp + 3, proc, r.logs, "F1")
        dump.assert_called_once_with(r.qmp, r.logs, "F1", registers, deadline=30)

    def test_sampler_start_failure_still_stops_boot_and_joins(self):
        r = self.reading("xp-present")
        order = Mock()
        order.sampler.start.side_effect = RuntimeError("sampler startup failed")
        proc = Mock(**{"poll.return_value": None})
        with (patch.dict(os.environ, {"RDCU_X98_WRITER_TRACE": "trb"}),
              patch.object(rig.q, "port_free", return_value=True),
              patch.object(rig.q, "start_qemu", return_value=proc),
              patch.object(rig.q, "stop_qemu", order.stop_qemu),
              patch.object(rig.stalldump, "LowMemoryWatch", return_value=order.sampler),
              patch.object(r, "extract")):
            with self.assertRaisesRegex(RuntimeError, "sampler startup failed"):
                r.boot_once("F1", [])
        self.assertEqual(order.mock_calls, [
            call.sampler.start(), call.sampler.stop.set(), call.stop_qemu(proc, r.qmp),
            call.sampler.join(),
        ])

    def test_boot_teardown_joins_sampler_with_save_in_flight(self):
        r = self.reading("xp-present")
        proc = Mock(**{"poll.return_value": None})
        entered, release = Event(), Event()
        watches = []
        new_watch = r.low_memory_watch

        def watch(*args):
            sampler = new_watch(*args)
            watches.append(sampler)
            return sampler

        def execute(command, args, **kwargs):
            entered.set()
            if not release.wait(5):
                raise TimeoutError("test did not release save")
            Path(args["filename"]).write_bytes(b"M" * args["size"])
            return {}

        @contextlib.contextmanager
        def session(*args, **kwargs):
            yield execute

        def fail_boot(*args):
            self.assertTrue(entered.wait(5))
            proc.poll.return_value = 0
            raise RuntimeError("boot stopped")

        def stop(*args):
            try:
                self.assertTrue(watches[0].stop.is_set())
            finally:
                release.set()

        with (patch.dict(os.environ, {"RDCU_X98_WRITER_TRACE": "1"}),
              patch.object(rig.q, "port_free", return_value=True),
              patch.object(rig.q, "start_qemu", return_value=proc),
              patch.object(rig.q, "stop_qemu", side_effect=stop),
              patch.object(rig.q, "qmp_session", side_effect=session),
              patch.object(r, "low_memory_watch", side_effect=watch),
              patch.object(r, "watch_lifecycle", side_effect=fail_boot),
              patch.object(r, "extract")):
            with self.assertRaisesRegex(RuntimeError, "boot stopped"):
                r.boot_once("F1", [])
        sampler, = watches
        self.assertFalse(sampler.thread.is_alive())
        self.assertEqual(list(r.logs.glob("F1-low-*.bin")), [])

    def test_malformed_leg_writes_rig_receipt(self):
        source = self.work / 'spec'
        source.mkdir()
        name = '98se-present'
        args = [name, '--port', '47000', '--qemu', 'qemu.exe']
        for flag in ('base', 'package', 'x98', 'probe', 'tree', 'seed', 'fixtures', 'work'):
            args.extend(('--' + flag, str(self.work)))
        for missing in ('machine', 'uas_before', 'uas_after'):
            with self.subTest(missing=missing):
                leg = dict(self.legs[name])
                del leg[missing]
                (source / 'legs.json').write_text(json.dumps({name: leg}), encoding='ascii')
                with (patch.object(rig, 'HERE', source), patch.object(sys, 'argv', ['run_leg.py', *args]),
                      patch.dict(os.environ, GUESTQ_MACHINE='box3', GUESTQ_ID='fixture'),
                      patch.object(rig, 'Reading') as reading):
                    self.assertEqual(rig.main(), 1)
                reading.assert_not_called()
                receipt = json.loads((self.work / 'result.json').read_text(encoding='ascii'))
                self.assertEqual(receipt['verdict'], 'RIG')
                self.assertIn(missing, receipt['rig_error'])

    def test_front_and_manifests(self):
        self.assertTrue(rig.setup_front("me").endswith(r"\RDCUWIZ.EXE"))
        self.assertTrue(rig.setup_front("1064").endswith(r"\RDCUWZ64.EXE"))
        self.assertEqual(rig.setup_args("present", "xp"), "/unattended /upgrade")
        self.assertEqual(rig.setup_args("gone", "98se"), "/unattended")
        self.assertEqual(rig.setup_args("present", "1064"), "/unattended /upgrade /usb")
        for manifest in ("SHA256.TXT", "PACKAGE.TXT"):
            with self.subTest(manifest=manifest):
                path = self.work / manifest
                path.touch()
                self.assertEqual(rig.package_manifest(self.work), path)
                path.unlink()
        with self.assertRaises(FileNotFoundError):
            rig.package_manifest(self.work)

    def test_keyguard_finds_w2k_signing_caption_at_screen_corner(self):
        # Retained RC4 reading: the Driver Signing Options caption is 97 pixels wide
        # at the top left, with a wide title-colour run lower on the screen.
        import keyguard
        import base64
        shot = Path(__file__).with_name("fixtures") / "w2k-signing-corner.png.b64"
        screen = keyguard.q.decode_rig_png(base64.b64decode(shot.read_text(encoding="ascii")))
        self.assertEqual(keyguard.active_title(screen, True), "Driver Signing Options")

    def test_keyguard_requires_stable_and_current_confirmed_title(self):
        import keyguard

        for nt, title, key in (
            (False, "Add New Hardware Wizard", "ret"),
            (True, "Found New Hardware Wizard", "esc"),
        ):
            with self.subTest(title=title):
                layout = "dvorak" if nt else "qwerty"
                guard = keyguard.Keyguard(47000, self.work / "guard.ppm", nt, layout=layout)
                saved = []
                note = []

                def keep(screen, number):
                    saved.append((screen, number))
                    return "evidence.png"

                frame = rig.q.Screen(1, 1, b"\0\0\0")
                with (patch.object(rig.q, "grab", return_value=frame),
                      patch.object(rig.q, "send_chord") as send,
                      patch.object(keyguard.screens, "dialog98", return_value="wizard"),
                      patch.object(keyguard, "active_title",
                                   side_effect=[None, title, title, None, title, title, title])):
                    for step in range(4):
                        guard.next_poll = 0
                        guard.answer(keep, note.append)
                    send.assert_not_called()
                    guard.next_poll = 0
                    guard.answer(keep, note.append)
                    send.assert_called_once_with(47000, key, layout)
                self.assertEqual(saved, [(frame, 1), (frame, 1)])
                self.assertEqual(note, [f"keyguard: {title}; {key}; evidence.png"])

    def test_setup_keyguard_leaves_hardware_wizard_open(self):
        import keyguard

        guard = keyguard.Keyguard(47000, self.work / "guard.ppm")
        frame = rig.q.Screen(1, 1, b"\0\0\0")
        with (patch.object(rig.q, "grab", return_value=frame),
              patch.object(rig.q, "send_chord") as send,
              patch.object(keyguard, "active_title", return_value="Add New Hardware Wizard")):
            guard.answer(None, None, disk_only=True)
            guard.next_poll = 0
            guard.answer(None, None, disk_only=True)
        send.assert_not_called()

    def test_late_wizard_only_advances_named_fixture_and_expected_pages(self):
        import keyguard

        frame = rig.q.Screen(1, 1, b"\0\0\0")
        title = "Add New Hardware Wizard"
        with (patch.object(rig.q, "grab", return_value=frame),
              patch.object(rig.q, "send_chord") as send,
              patch.object(keyguard.screens, "dialog98", return_value="wizard"),
              patch.object(keyguard, "active_title", return_value=title),
              patch.object(keyguard, "dialog_body", return_value=frame),
              patch.object(keyguard, "ocr") as read):
            guard = keyguard.Keyguard(47000, self.work / "guard.ppm", late=True)
            saved, notes = [], []
            def keep(_screen, number):
                saved.append(number)
                return f"wizard-{number}.png"

            for index, text in enumerate(("This wizard searches for new drivers for: PCI Universal Serial Bus",
                         "This wizard searches for new drivers for: USB Attached Storage",
                         "Search for the best driver. Display a list of drivers",
                         "Search for new drivers: CD-ROM drive, Specify a location",
                         "Windows driver file search for the device",
                         "Windows has finished installing. Finish")):
                frame.rgb = bytes([index] * 3)
                read.return_value = text
                guard.ocr_digest = None
                for _ in range(2):
                    guard.next_poll = 0
                    guard.answer(keep, notes.append)
            self.assertEqual([c.args[1] for c in send.call_args_list],
                             ["ret", "alt-s", "ret", "ret", "ret"])
            self.assertEqual(saved, [1, 2, 3, 4, 5])
            self.assertTrue(all(f"wizard-{i}.png" in line for i, line in enumerate(notes, 1)))
            self.assertFalse(guard.in_wizard)
        self.assertEqual(keyguard.fixture_page(
            "Windows was unable to locate a driver for this device. Finish", True), ("ret", "finish"))
        self.assertEqual(keyguard.fixture_page(
            "Windows was unable to locate a driver for this device. Finish", False), (None, None))

    def test_late_and_setup_pages_with_same_digest_stop(self):
        import keyguard

        frame = rig.q.Screen(1, 1, b"\0\0\0")
        for disk_only in (False, True):
            with self.subTest(disk_only=disk_only):
                guard = keyguard.Keyguard(47000, self.work / "guard.ppm", late=not disk_only)
                guard.setup_cd = r"D:\WIN98"
                title, kind, text = (("Insert Disk", "insert-disk", "Windows 98 Second Edition CD-ROM")
                                     if disk_only else ("Add New Hardware Wizard", "wizard",
                                                         "Wizard searches for new drivers for USB Attached Storage"))
                with (patch.object(rig.q, "grab", return_value=frame),
                      patch.object(rig.q, "send_chord") as send,
                      patch.object(keyguard, "active_title", return_value=title),
                      patch.object(keyguard.screens, "dialog98", return_value=kind),
                      patch.object(keyguard, "dialog_body", return_value=frame),
                      patch.object(keyguard, "ocr", return_value=text) as read):
                    def answer():
                        guard.next_poll = 0
                        guard.answer(lambda *_: "proof.png", lambda _: None, disk_only=disk_only)

                    for _ in range(7):
                        answer()
                    with self.assertRaisesRegex(RuntimeError, "same page"):
                        answer()
                    read.assert_called_once_with(frame, guard.scratch)
                    self.assertEqual(send.call_count, 3)

    def test_wizard_ocr_excludes_text_behind_active_frame(self):
        import keyguard

        width, height = 130, 70
        left, right, y, bottom = 5, 115, 5, 50
        rgb = bytearray(bytes((0, 128, 128)) * width * height)

        def pixel(x, y, colour):
            offset = (y * width + x) * 3
            rgb[offset:offset + 3] = bytes(colour)

        for x in range(left, right + 1):
            pixel(x, y, (0, 0, 128))
            for row in range(y + 1, bottom):
                pixel(x, row, (192, 192, 192))
            pixel(x, bottom, (128, 128, 128))
        for row in range(y, bottom):
            pixel(left - 2, row, (255, 255, 255))
            pixel(right + 2, row, (128, 128, 128))
        pixel(right + 2, bottom + 1, (0, 0, 0))
        frame = rig.q.Screen(width, height, bytes(rgb))
        body = keyguard.dialog_body(frame)
        self.assertEqual((body.w, body.h), (right - left + 1, bottom - y - 18))
        self.assertEqual(set(body.rgb), {192})

    def test_setup_copy_uses_separate_sources_for_each_request(self):
        import keyguard

        guard = keyguard.Keyguard(47000, self.work / "guard.ppm")
        guard.setup_medium = r"E:\W98CD"
        guard.setup_cd = r"G:\WIN98"
        self.assertEqual(guard.setup_copy_path("usbd.sys"), r"E:\W98CD")
        self.assertEqual(guard.setup_copy_path("usbui.dll"), r"G:\WIN98")
        self.assertEqual(guard.setup_copy_path("usbd.sys"), r"E:\W98CD")
        self.assertEqual(guard.setup_copy_path("usbd.sys"), r"G:\WIN98")
        self.assertIsNone(guard.setup_copy_path("usbd.sys"))

    def test_xp_clock_slot_is_masked_only_on_the_ocr_copy(self):
        import keyguard

        # Bright glyph pixels of 12:01 PM from the SHAKE5 XP setup-done
        # screenshot. WinRT read the unmasked clock as "12:01'".
        clock = (
            ".......#....###.......###....#......####..##...##...............",
            "......##...#...#.....#...#..##......#...#.##...##...............",
            ".......#.......#..#..#...#...#......#...#.#.#.#.#...............",
            ".......#......#...#..#...#...#......#...#.#.#.#.#...............",
            ".......#.....#.......#...#...#......####..#..#..#...............",
            ".......#....#........#...#...#......#.....#..#..#...............",
            ".......#...#......#..#...#...#......#.....#.....#...............",
            "......###..#####..#...###...###.....#.....#.....#...............",
        )
        for w, h in ((800, 600), (1024, 768)):
            with self.subTest(size=(w, h)):
                blue = bytes((37, 97, 222))
                rgb = bytearray(blue * (w * h))
                for x, y, color in ((80, h - 24, (68, 155, 68)), (80, h - 10, (71, 171, 71)),
                                    (100, h - 29, (56, 136, 233)), (w - 60, h - 31, (255, 255, 255))):
                    i = (y * w + x) * 3
                    rgb[i:i + 3] = bytes(color)
                expected = bytes(rgb)
                for y, row in enumerate(clock, h - 19):
                    i = (y * w + w - 64) * 3
                    rgb[i:i + 64 * 3] = b"".join(b"\xff" * 3 if pixel == "#" else blue for pixel in row)
                frame = rig.q.Screen(w, h, bytes(rgb))
                result = Mock(stdout='[{"text":"Run","angle":null}]')
                with (patch.object(rig.q, "write_png") as write,
                      patch.object(keyguard.subprocess, "run", return_value=result)):
                    self.assertEqual(keyguard.ocr(frame, self.work / "xp.ppm"), "Run")
                image = write.call_args.args[1]
                self.assertEqual((image.w, image.h, image.rgb), (w, h, expected))
                self.assertEqual(frame.rgb, rgb)

                # The same position may belong to a full-screen dialog.
                i = ((h - 24) * w + 80) * 3
                rgb[i:i + 3] = blue
                dialog = rig.q.Screen(w, h, bytes(rgb))
                self.assertIs(keyguard.without_xp_clock(dialog), dialog)

    def test_stall_requires_modal_pair_or_sustained_ring_zero_samples(self):
        spin = ["EIP=c0100010 EFL=00000002 CPL=0 II=0 A20=1 SMM=0 HLT=0"] * 8
        state = "VM status: running"
        self.assertEqual(rig.stall_kind(state, spin, 2), "MODAL-ERROR")
        self.assertEqual(rig.stall_kind(state, spin, 0), "FREEZE")
        self.assertEqual(rig.stall_kind(state, spin[:2], 0), "UNKNOWN")
        self.assertEqual(rig.stall_kind(state, spin[:7] + [spin[0].replace("HLT=0", "HLT=1")], 0), "RIG")

    def test_xp_stall_keeps_visual_evidence_without_using_ocr_for_a_modal(self):
        r = self.reading("xp-present")
        r.logs.mkdir()
        with (patch.object(r, "shot") as shot,
              patch.object(rig, "ocr") as ocr, patch.object(rig, "blue_message") as modal,
              patch.object(rig.q, "hmp", return_value="VM status: running"),
              patch.object(rig.q, "qmp", return_value={}),
              patch.object(rig.time, "sleep")):
            self.assertEqual(r.diagnose_stall("xp"), {"kind": "UNKNOWN", "modal": []})
        self.assertEqual([call.args[0] for call in shot.call_args_list], ["xp-stall-1", "xp-stall-2"])
        ocr.assert_not_called()
        modal.assert_not_called()

    def test_stall_reserves_register_and_code_time_when_visual_reads_are_slow(self):
        r = self.reading("me-late")
        r.logs.mkdir()
        elapsed = 0
        spin = "EIP=c0100010 EFL=00000002 CPL=0 HLT=0"
        samples = []

        def sleep(seconds):
            nonlocal elapsed
            elapsed += seconds

        def shot(name, *, deadline):
            self.assertGreater(deadline, elapsed)
            self.assertLessEqual(deadline - elapsed, 2)
            sleep(deadline - elapsed)
            return object()

        def ocr(frame, path, *, timeout):
            self.assertGreater(timeout, 0)
            self.assertLessEqual(timeout, 1)
            sleep(timeout)
            return ""

        def hmp(port, command, *, timeout, transaction_timeout):
            self.assertGreater(transaction_timeout, 0)
            if command == "info registers":
                samples.append(elapsed)
            sleep(transaction_timeout)
            return "VM status: running" if command == "info status" else spin

        with (patch.object(rig.time, "monotonic", side_effect=lambda: elapsed),
              patch.object(rig.time, "sleep", side_effect=sleep),
              patch.object(r, "shot", side_effect=shot),
              patch.object(rig, "blue_message", side_effect=(True, False)),
              patch.object(rig, "ocr", side_effect=ocr),
              patch.object(rig.q, "hmp", side_effect=hmp),
              patch.object(r, "dump_code") as dump):
            self.assertEqual(r.diagnose_stall("stall")["kind"], "FREEZE")
        self.assertEqual(len(samples), 8)
        self.assertGreaterEqual(30 - elapsed, 7)
        dump.assert_called_once_with("stall", spin, deadline=30)

    def test_episode_excludes_unpublished_memory(self):
        r = self.reading("me-late")
        r.logs.mkdir()
        r.screens.mkdir(exist_ok=True)
        prefix = "source-episode-1"
        pending = r.logs / f".{prefix}-lowmem.bin.pending.part"
        legacy = r.logs / f"{prefix}-lowmem.bin.pending.part"
        complete = r.logs / f"{prefix}-code.txt"
        for file in (pending, legacy, complete):
            file.touch()
        proc = Mock(poll=Mock(return_value=0))
        stream = Mock()
        with patch.object(rig.time, "monotonic", return_value=65):
            episode = r.capture_stall("source", stream, proc, (0, 65), 0, r.logs / "timed")
        self.assertEqual(episode["forensics"], ["logs/timed", f"logs/{complete.name}"])

    def test_9x_shutdown_wait_captures_60_and_300_seconds(self):
        r = self.reading("me-late")
        r.boots.append("source")
        r.logs.mkdir()
        proc = Mock()
        elapsed = 0

        def wait(timeout):
            nonlocal elapsed
            elapsed += timeout
            raise rig.subprocess.TimeoutExpired("qemu", timeout)

        def hmp(*args, transaction_timeout, **kwargs):
            nonlocal elapsed
            self.assertGreater(transaction_timeout, 0)
            elapsed += 1
            return "sample"

        proc.wait.side_effect = wait
        with (patch.object(rig.time, "monotonic", side_effect=lambda: elapsed),
              patch.object(r, "shot") as shot, patch.object(rig.q, "hmp", side_effect=hmp)):
            self.assertFalse(r.wait_off(proc))
        self.assertEqual([c.kwargs["timeout"] for c in proc.wait.call_args_list], [60, 238, 13])
        self.assertEqual([c.args[0] for c in shot.call_args_list],
                         ["source-shutdown-60", "source-shutdown-300"])
        self.assertTrue((r.logs / "source-shutdown-300-irq.txt").is_file())

    def test_reader_stamps_e9_and_serial_during_host_block(self):
        def frame(line):
            data = (line + "\n").encode("ascii")
            return b"\xfe" + bytes(n | 0x80 for c in data for n in (c >> 4, c & 15)) + b"\xff"

        for use_e9 in (True, False):
            with self.subTest(e9=use_e9):
                serial, debug, archive = (self.work / f"{use_e9}-{name}"
                                          for name in ("com.log", "e9.log", "timed.tsv"))
                use, encode = (debug, frame) if use_e9 else (serial, lambda l: (l + "\n").encode())
                sampled = Event()
                now = 0
                reader = rig.UpgradeReader(serial, debug, archive, 0, lambda *_: sampled.set(),
                                           clock=lambda: now)
                first = encode("E0 BOOT nt")
                use.write_bytes(first[:-1])
                dispatch = rig.Dispatch(reader)
                rows = []
                handle = lambda at, line: rows.append((at, line))

                def append(data):
                    with use.open("ab") as out:
                        out.write(data)
                    for _ in range(2):
                        sampled.clear()
                        self.assertTrue(sampled.wait(5))

                reader.start()
                try:
                    self.assertTrue(sampled.wait(5))
                    self.assertIsNone(dispatch.advance(handle))
                    self.assertEqual(rows, [])
                    if use_e9:
                        append(b"driver diagnostic\n")
                    append(first[-1:])
                    self.assertIsNone(dispatch.advance(handle))
                    # The consumer stays busy for a modeled 35 seconds.
                    for now in range(1, 36):
                        append(encode(f"E0 HB {now * 1000} 01:00:00"))
                    self.assertIsNone(dispatch.advance(handle))
                    self.assertEqual([at for at, _ in rows], list(range(36)))
                    now = 70
                    append(encode("X98 done session") + encode("E0 POWEROFF"))
                    self.assertEqual(dispatch.advance(handle), (35, 70))
                    self.assertEqual(len(rows), 36)
                    dispatch.last_at = None
                    self.assertIsNone(dispatch.advance(handle))
                finally:
                    reader.close()
                self.assertFalse(reader.thread.is_alive())
                self.assertEqual(rows[-2:], [(70, "X98 done session"), (70, "E0 POWEROFF")])
                self.assertEqual(archive.read_text().splitlines(),
                                 [f"{at:.3f}\t{line}" for at, line in rows])

    def test_open_silence_waits_for_reader_scan(self):
        serial, debug, archive = (self.work / name for name in ("com.log", "e9.log", "timed.tsv"))
        serial.write_bytes(b"E0 BOOT nt\n")
        entered, release = Event(), Event()
        now = 0
        real_read = Records.read

        def read(records, max_bytes):
            if now == 35 and not release.is_set():
                entered.set()
                self.assertTrue(release.wait(5))
            yield from real_read(records, max_bytes)

        checked = Event()
        reader = rig.Reader(serial, debug, archive, 0, lambda *_: checked.set(), clock=lambda: now)
        dispatch = rig.Dispatch(reader)
        with patch.object(Records, "read", read):
            reader.start()
            try:
                self.assertTrue(checked.wait(5))
                self.assertIsNone(dispatch.advance(lambda *_: None))
                checked.clear()
                now = 35
                self.assertTrue(entered.wait(5))
                self.assertIsNone(dispatch.advance(lambda *_: None))
                release.set()
                self.assertTrue(checked.wait(5))
                self.assertEqual(dispatch.advance(lambda *_: None), (0, None))
            finally:
                release.set()
                reader.close()

    def test_cold_devices_and_ide_media(self):
        r = self.reading("98se-present")
        args = r.qemu_args("test", True, True)
        children = ("usb-kbd,", "usb-hub,", "usb-storage,", "usb-uas,", "scsi-hd,")
        self.assertTrue(any(arg.startswith("qemu-xhci,") for arg in args))
        self.assertFalse(any(arg.startswith((*children, "usb-uas-storejet,")) for arg in args))
        self.assertEqual(args[args.index("-smp") + 1], "1")
        late = r.qemu_args("test", True, False)
        self.assertFalse(any(arg.startswith(children) for arg in late))
        self.assertIn("ide-hd,drive=ev0,bus=ide.1,unit=0", late)
        control = r.qemu_args("control", False, False)
        self.assertFalse(any(arg.startswith(("qemu-xhci,", *children)) for arg in control))
        self.assertIn("isa-debugcon,iobase=0x402,chardev=bios", control)
        r.media.rmdir()
        nt = self.reading("xp-present").qemu_args("test", True, True)
        for prefix in children:
            self.assertTrue(any(arg.startswith(prefix) for arg in nt), prefix)

    def test_windows_2000_devices_keep_the_ps2_keyboard_available(self):
        r = self.reading("2000-present")
        args = r.qemu_args("w2k-drives", True, True)
        keyboard = next(arg for arg in args if arg.startswith("usb-kbd,"))
        self.assertIn(",display=rvga", keyboard)

    def test_win98_cd_file_is_pinned(self):
        self.assertRegex(rig.WIN98_USBD_SHA256, r"^[a-f0-9]{64}$")

    def test_leg_specific_media(self):
        for name in ("xp-present", "2000-present", "xp-single-nologon", "2000-single-nologon",
                     "2000-giveup"):
            with self.subTest(name=name):
                inputs = Path(self.tmp.name) / (name + "-inputs")
                self.work = Path(self.tmp.name) / name
                self.work.mkdir()
                r = self.reading(name)
                r.media.rmdir()
                a = r.a
                a.base, a.seed, a.probe, a.tree = (inputs / item for item in
                                                    ("base.qcow2", "seed.qcow2", "probe86.exe", "tree.exe"))
                a.package, a.x98, a.fixtures = (inputs / item for item in ("pkg", "x98", "fixtures"))
                console = a.x98 / "TOOLS/XHCIINST/XhciInst.exe"
                companion = inputs / "xpsign.exe"
                for path in (a.base, a.seed, a.probe, a.tree, companion, console,
                             *(inputs / name for name in ("x98hb.exe", "work86.exe", "x98tree.exe")),
                             a.package / "SHA256.TXT", a.package / "SETUP.EXE",
                             *(a.fixtures / (role + ".img") for role in ("uas", "bot", "evidence"))):
                    path.parent.mkdir(parents=True, exist_ok=True)
                    path.write_bytes(path.name.encode("ascii"))
                receipt = {key + "_sha256": rig.q.sha256_file(getattr(a, key))
                           for key in ("base", "seed", "probe")}
                a.seed.with_suffix(".json").write_text(json.dumps(dict(receipt, guest=r.guest)))
                with (patch.object(rig.subprocess, "run"),
                      patch.object(rig, "fat_root", return_value={"UAS.TAG", "BOT.TAG", "X98OUT.TAG"})):
                    r.prepare()
                self.assertEqual((r.media / "NOSHIFT.REG").read_bytes(),
                                 b"Windows Registry Editor Version 5.00\r\n\r\n"
                                 b"[HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows NT"
                                 b"\\CurrentVersion\\Winlogon]\r\n"
                                 b'"IgnoreShiftOverride"=-\r\n'
                                 + (b'"AutoAdminLogon"="0"\r\n' if r.guest == "xp" else b""))
                restore = r.media / "NOLGRST.CMD"
                if name == "xp-single-nologon":
                    self.assertEqual(
                        restore.read_bytes(),
                        f"@ping -n {rig.XP_AUTOLOGON_RESTORE_DELAY_SECONDS + 1} 127.0.0.1 >nul\r\n"
                        .encode("ascii")
                        + b'@reg add "HKLM\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Winlogon"'
                        b" /v AutoAdminLogon /t REG_SZ /d 1 /f\r\n")
                else:
                    self.assertFalse(restore.exists())
                staged = r.media / "XPSIGN.EXE"
                if r.guest == "xp":
                    self.assertEqual(staged.read_bytes(), companion.read_bytes())
                    self.assertEqual(r.result["x98_console_sha256"], rig.q.sha256_file(console))
                    self.assertEqual(r.result["xp_sign_companion_sha256"], rig.q.sha256_file(companion))
                else:
                    self.assertFalse(staged.exists())
                    self.assertNotIn("xp_sign_companion_sha256", r.result)
                fin = b"[HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\rdcufin]\r\n"
                clip = b"[HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\ClipSrv]\r\n"
                header = b"REGEDIT4\r\n\r\n"
                demand = clip + b'"Start"=dword:00000003\r\n'
                giveup_media = {
                    "FINBLOCK.REG": (
                        header + fin + b'"DependOnService"=hex(7):43,6c,69,70,53,72,76,00,00\r\n'
                        b'"ErrorControl"=dword:00000000\r\n\r\n' + clip + b'"Start"=dword:00000004\r\n'
                    ),
                    "CLIPDEM.REG": header + demand,
                    "FINREST.REG": (header + fin + b'"DependOnService"=-\r\n'
                                    b'"ErrorControl"=dword:00000001\r\n\r\n' + demand),
                    "CLIPMODE.VBS": rig.GIVEUP_MEDIA["CLIPMODE.VBS"].encode("ascii"),
                }
                rig_hashes = r.result["hashes"]["rig"]
                for filename, expected in giveup_media.items():
                    path = r.media / filename
                    if name == "2000-giveup":
                        self.assertEqual(path.read_bytes(), expected)
                        self.assertEqual(r.resume_inputs(receipt)["hashes"]["rig"][filename],
                                         rig.q.sha256_file(path))
                    else:
                        self.assertFalse(path.exists())
                        self.assertNotIn(filename, rig_hashes)

    def test_xp_companion_uses_the_same_source_arguments(self):
        companion = (rig.HERE / "xpsign.c").read_text(encoding="ascii")
        command = re.search(r'char cmd\[\] = (".*");', companion)[1]
        self.assertEqual(json.loads(command).lower(), rig.source_command("xp")[len("@:\\X98\\"):].lower())

    @patch.object(rig.Keyguard, "answer")
    def test_guest_signals_only_qmp_topology_operations(self, _answer):
        r = self.reading("98se-late")
        r.logs.mkdir()
        session = r.token + "-fake"
        lines = ["E0 BOOT 9x", f"X98 begin wrong-{session}", "X98 request attach"]
        lines2 = [f"X98 begin {session}", "X98 request attach", "X98 request replug",
                  f"X98 screen-end {session}",
                  f"X98 done {session}", "E0 POWEROFF"]
        lines2[:0] = ["E0 HB 0 01:00:00", "E0 HB 400 01:00:00"]
        pending = iter((lines, [], lines2))

        def serial_lines(*_):
            (r.logs / "fake-bios.log").write_bytes(rig.BIOS_HANDOFF + b"\r\n")
            return deque((5, line) for line in next(pending, [])), 5

        # The old session's request cannot act on a new boot.
        with (patch.object(rig.q, "start_qemu") as start, patch.object(rig.q, "stop_qemu"),
              patch.object(rig.q, "port_free", return_value=True),
              patch.object(rig.Reader, "drain", side_effect=serial_lines),
              patch.object(rig.Reader, "start"), patch.object(rig.Reader, "close"),
              patch.object(rig.time, "monotonic", side_effect=[0, 5, 700, 700, 700]),
              patch.object(rig.time, "sleep"),
              patch.object(r, "wait_off", return_value=True), patch.object(r, "extract"),
              patch.object(r, "shot") as shot,
              patch.object(rig.q, "hmp", return_value="Port 2, Speed 5000 Mb/s, Product StoreJet, ID: uas\r\n"),
              patch.object(rig.q, "qmp", side_effect=lambda _, command, *args, **kw:
                           command == "qom-get" if command != "qom-list" else []) as qmp):
            start.return_value.poll.return_value = None
            r.boot("fake", ["say request attach", "say request replug"], storage=False)
        self.assertEqual([c.args[1] for c in qmp.call_args_list],
                         ["device_add", "device_add", "device_add", "device_add", "qom-get", "qom-get",
                          "device_del", "qom-list", "device_add", "qom-get", "qom-get"])
        self.assertEqual([c.args[2]["id"] for c in qmp.call_args_list[:5] if c.args[1] == "device_add"],
                         ["hub", "kbd", "uas", "bot"])
        self.assertEqual(qmp.call_args_list[2].args[2], rig.STOREJET)
        self.assertEqual(qmp.call_args_list[1].args[2]["display"], "rvga")
        self.assertEqual(r.result["boots"]["fake"]["actions"],
                         ["attach", "firmware-attach", "replug", "screen-end"])
        self.assertEqual(shot.call_args_list, [call("fake-pre-exit"), call("fake-after")])
        self.assertEqual((r.media / "X98LEG.INI").read_text().splitlines(), rig.startup_recipe("98se"))
        self.assertEqual((r.media / "X98RUN.INI").read_text().splitlines()[-1], f"off done {session}")

    @patch.object(rig.Keyguard, "answer")
    def test_9x_boot_without_disk_handoff_cannot_attach(self, _answer):
        r = self.reading("98se-present")
        r.logs.mkdir()
        (r.logs / "fake-bios.log").write_bytes(b"Booting from Hard Disk...\r\n")
        session = r.token + "-fake"
        lines = ["E0 BOOT 9x", f"X98 begin {session}", f"X98 done {session}", "E0 POWEROFF"]
        pending = iter((lines,))
        with (patch.object(rig.q, "port_free", return_value=True),
              patch.object(rig.q, "start_qemu"), patch.object(rig.q, "stop_qemu"),
              patch.object(rig.Reader, "drain", side_effect=lambda: (deque((1, line) for line in next(pending, [])), 1)),
              patch.object(rig.Reader, "start"), patch.object(rig.Reader, "close"),
              patch.object(r, "shot"), patch.object(r, "extract"),
              patch.object(r, "hotplug") as plug):
            with self.assertRaisesRegex(RuntimeError, "no SeaBIOS disk handoff"):
                r.boot("fake", [])
        plug.assert_not_called()

    def test_me_uses_eight_high_speed_ports_and_starts_empty(self):
        r = self.reading("me-present")
        for tag in ("pnp9x", "source"):
            args = r.qemu_args(tag, True, False)
            self.assertIn("qemu-xhci,id=xh,p2=8,p3=0", args)
        self.assertIn("qemu-xhci,id=xh,p2=4,p3=4", r.qemu_args("setup", True, True))
        self.assertIn("qemu-xhci,id=xh,p2=8,p3=0", r.qemu_args("uninstalled", True, False))

    def test_me_probes_bot_alone_before_the_first_uas_disk(self):
        r = self.reading("me-present")
        with (patch.object(r, "boot") as boot, patch.object(r, "verify_bot_control") as verify,
              patch.object(r, "status", return_value=3),
              patch.object(rig, "gate_trigger", return_value=False)):
            r.read_leg()
        tags = [call.args[0] for call in boot.call_args_list]
        self.assertEqual(tags[tags.index("source") + 1:tags.index("setup")], ["me-bot"])
        recipe = next(call.args[1] for call in boot.call_args_list if call.args[0] == "me-bot")
        self.assertEqual(recipe[-2:], ["rw BOT M0", "flush-bot remove"])
        verify.assert_called_once_with()

    def test_me_bot_removal_requires_flush_and_matching_guest_confirmation(self):
        for unmounted in ("F", "G"):
            with self.subTest(unmounted=unmounted):
                self.work = Path(self.tmp.name) / unmounted
                self.work.mkdir()
                r = self.reading("me-late")
                r.logs.mkdir()
                (r.logs / "me-bot-bios.log").write_bytes(rig.BIOS_HANDOFF + b"\r\n")
                begin = "X98 begin " + r.token + "-me-bot"
                done = begin.replace("begin", "done")
                lines = ["E0 BOOT 9x", "X98 bot-flushed G", begin, "E0 HB 0 01:00:00",
                         "E0 HB 400 01:00:00", "X98 bot-flushed F",
                         f"X98 bot-unmounted {unmounted}", done, "E0 POWEROFF"]
                pending = deque((12, line) for line in lines)
                with (patch.object(rig.q, "port_free", return_value=True),
                      patch.object(rig.q, "start_qemu") as start, patch.object(rig.q, "stop_qemu"),
                      patch.object(rig.Reader, "drain", side_effect=[(pending, 12)] + [(deque(), 12)] * 3),
                      patch.object(rig.Reader, "start"), patch.object(rig.Reader, "close"),
                      patch.object(rig.time, "monotonic", side_effect=chain([0], repeat(12))),
                      patch.object(r, "hotplug") as attach, patch.object(r, "remove_bot") as remove,
                      patch.object(r, "wait_off", return_value=True), patch.object(r, "extract"),
                      patch.object(r, "shot"),
                      patch.object(rig.q, "hmp", return_value="registers"),
                      patch.object(rig.q, "qmp", return_value={}),
                      patch.object(rig.time, "sleep")):
                    start.return_value.poll.return_value = None
                    if unmounted == "F":
                        r.boot("me-bot", ["flush-bot remove"])
                    else:
                        with self.assertRaisesRegex(RuntimeError, "missing guest BOT unmount receipt"):
                            r.boot("me-bot", ["flush-bot remove"])
                attach.assert_called_once_with((*r.devices[:2], r.devices[-1]), "me-bot")
                remove.assert_called_once_with()
                boot = r.result["boots"]["me-bot"]
                self.assertEqual(boot["bot_control"],
                                 {"flushed": "F", "unmounted": "F" if unmounted == "F" else None})

    def test_shutdown_failure_keeps_tail_screen_and_uninstall_context(self):
        r = self.reading("98se-present")
        r.logs.mkdir()
        tag = "final"
        (r.work / "serial-final.log").write_bytes(b"X98 bootstrap\r\n")
        final = b"\xfeE9 pow marker\xff"
        (r.work / "debugcon-final.log").write_bytes(b"x" * rig.SHUTDOWN_TAIL_BYTES + final)
        begin = f"X98 begin {r.token}-{tag}"
        lines = ["E0 BOOT 9x", begin, "E0 HB 0 01:00:00", "E0 HB 400 01:00:00",
                 "X98 exit REMOVE.TXT 3", begin.replace("begin", "done"), "E0 POWEROFF"]
        pending = deque((1, line) for line in lines)
        with (patch.object(rig.q, "port_free", return_value=True),
              patch.object(rig.q, "start_qemu") as start, patch.object(rig.q, "stop_qemu"),
              patch.object(rig.Reader, "drain", side_effect=[(pending, 1)] + [(deque(), 1)] * 3),
              patch.object(rig.Reader, "start"), patch.object(rig.Reader, "close"),
              patch.object(r, "shot") as shot, patch.object(r, "extract"),
              patch.object(rig.time, "sleep"), patch.object(rig.q, "hmp", return_value="registers"),
              patch.object(r, "wait_off", return_value=False)):
            start.return_value.poll.return_value = None
            with self.assertRaisesRegex(RuntimeError, "Windows did not shut down cleanly"):
                r.boot(tag, [], xhci=False)
        shot.assert_any_call("final-shutdown-failed", deadline=ANY)
        boot = r.result["boots"][tag]
        self.assertEqual(boot["verdict"], "FAIL")
        evidence = boot["shutdown_failure"]
        self.assertIsNone(evidence["qemu_exit"])
        self.assertIsNone(evidence["qmp_shutdown"])
        self.assertIsNone(evidence["qmp_reset"])
        self.assertTrue(evidence["uninstall_restart_required"])
        self.assertEqual(evidence["screen"], "final-shutdown-failed.png")
        tail = (r.logs / evidence["tails"]["debugcon"]).read_bytes()
        self.assertEqual(len(tail), rig.SHUTDOWN_TAIL_BYTES)
        self.assertTrue(tail.endswith(final))
        self.assertEqual((r.logs / evidence["tails"]["serial"]).read_bytes(), b"X98 bootstrap\r\n")

    def test_stock_me_prime_power_off_stall_is_a_cold_stop_not_a_failure(self):
        self.prime_stall("me-present", "prime", True)

    def test_stock_98se_boot_before_rdc_power_off_stall_is_a_cold_stop(self):
        self.prime_stall("98se-present", "prime", True)

    def test_98se_source_boot_power_off_hang_is_a_cold_stop(self):
        self.prime_stall("98se-late", "source", True)

    def test_power_off_stall_after_the_rdc_setup_still_fails(self):
        self.prime_stall("me-present", "setup", False)

    def test_98se_late_pnp_power_off_stall_still_fails(self):
        self.prime_stall("98se-late", "late-pnp", False)

    def prime_stall(self, name, tag, cold):
        r = self.reading(name)
        r.logs.mkdir()
        (r.work / f"serial-{tag}.log").write_bytes(b"X98 bootstrap\r\n")
        (r.work / f"debugcon-{tag}.log").write_bytes(b"x")
        begin = f"X98 begin {r.token}-{tag}"
        lines = ["E0 BOOT 9x", begin, "E0 HB 0 01:00:00", "E0 HB 400 01:00:00",
                 begin.replace("begin", "done"), "E0 POWEROFF"]
        pending = deque((1, line) for line in lines)
        with (patch.object(rig.q, "port_free", return_value=True),
              patch.object(rig.q, "start_qemu") as start, patch.object(rig.q, "stop_qemu"),
              patch.object(rig.Reader, "drain", side_effect=[(pending, 1)] + [(deque(), 1)] * 3),
              patch.object(rig.Reader, "start"), patch.object(rig.Reader, "close"),
              patch.object(r, "shot"), patch.object(r, "extract"),
              patch.object(rig.time, "sleep"), patch.object(rig.q, "hmp", return_value="registers"),
              patch.object(r, "wait_off", return_value=False)):
            start.return_value.poll.return_value = None
            if cold:
                r.boot(tag, [], xhci=False)
            else:
                with self.assertRaisesRegex(RuntimeError, "Windows did not shut down cleanly"):
                    r.boot(tag, [], xhci=False)
        boot = r.result["boots"][tag]
        if cold:
            self.assertEqual(boot["cold_stop"]["issue"], "0074")
            self.assertEqual(boot["cold_stop"]["reason"], rig.cold_stop_reason(tag, r.guest))
            self.assertEqual(boot["cold_stop"]["guest"], r.guest)
            self.assertNotEqual(boot["verdict"], "FAIL")
        else:
            self.assertNotIn("cold_stop", boot)
            self.assertEqual(boot["verdict"], "FAIL")

    def test_source_shutdown_failure_records_qmp_events_and_exit_code(self):
        r = self.reading("98se-present")
        r.logs.mkdir()
        del r.watch_lifecycle
        begin = f"X98 begin {r.token}-source"
        lines = ["E0 BOOT 9x", begin, "E0 HB 0 01:00:00", "E0 HB 400 01:00:00",
                 begin.replace("begin", "done"), "E0 POWEROFF"]
        reset = {"event": "RESET", "data": {"reason": "guest-reset", "guest": True}}
        shutdown = {"event": "SHUTDOWN", "data": {"reason": "host-error", "guest": False}}
        socket = MagicMock()
        monitor = socket.__enter__.return_value.makefile.return_value.__enter__.return_value
        monitor.readline.side_effect = [b'{"QMP":{}}\n', b'{"return":{}}\n']
        monitor.__iter__.return_value = iter(json.dumps(event) for event in (reset, shutdown))
        proc = Mock()
        proc.poll.side_effect = lambda: proc.returncode
        proc.returncode = None

        def wait(timeout):
            self.assertGreater(timeout, 0)
            self.assertLessEqual(timeout, 60)
            proc.returncode = 7
            return proc.returncode

        proc.wait.side_effect = wait
        pending = deque((1, line) for line in lines)
        with (patch.object(rig.socket, "create_connection", return_value=socket) as connect,
              patch.object(rig.q, "port_free", return_value=True) as port_free,
              patch.object(rig.q, "start_qemu", return_value=proc) as start,
              patch.object(rig.q, "stop_qemu"), patch.object(rig.Reader, "start"),
              patch.object(rig.Reader, "close"), patch.object(rig.Reader, "drain",
                  side_effect=[(pending, 1)] + [(deque(), 1)] * 3),
              patch.object(r, "shot") as shot, patch.object(r, "extract")):
            with self.assertRaisesRegex(RuntimeError, "source: Windows did not shut down cleanly"):
                r.boot("source", [], storage=False, xhci=False)
        connect.assert_called_once_with(("127.0.0.1", r.lifecycle_port), timeout=5)
        self.assertIn(call(r.lifecycle_port), port_free.call_args_list)
        self.assertIn(f"tcp:127.0.0.1:{r.lifecycle_port},server=on,wait=off", start.call_args.args[1])
        shot.assert_called_once_with("source-pre-exit")
        evidence = r.result["boots"]["source"]["shutdown_failure"]
        self.assertEqual(evidence["qemu_exit"], 7)
        self.assertEqual(evidence["qmp_reset"], reset)
        self.assertEqual(evidence["qmp_shutdown"], shutdown)

    def test_f1_recipe_failure_classifies_exit_helper_and_timeout(self):
        reset = {"event": "RESET", "data": {"reason": "guest-reset"}}
        shutdown = {"event": "SHUTDOWN", "data": {"reason": "guest-shutdown"}}
        cases = (
            ("qemu-exit", 0, True, None, reset, shutdown,
             "QEMU process exit 0, QMP RESET (guest-reset), QMP SHUTDOWN (guest-shutdown)"),
            ("qemu-exit", 9, False, None, None, None, "QEMU process exit 9"),
            ("qmp-lifecycle", None, True, None, reset, None, "QMP lifecycle event, QMP RESET (guest-reset)"),
            ("helper-failure", None, True, "E0 NOTE upgrade-worker-failed", None, None, "helper failure"),
            ("helper-failure", None, True, "X98 recipe stopped", None, None, "helper failure"),
            ("recipe-timeout", None, False, None, None, None, "recipe timeout"),
        )
        for index, (cause, code, began, failure, reset_event, shutdown_event, detail) in enumerate(cases):
            with self.subTest(cause=cause, code=code, failure=failure):
                work = self.work / str(index)
                work.mkdir()
                r = self.reading("2000-present", work)
                r.logs.mkdir()
                session = r.token + "-F1"
                marker = "X98 exit F1TREE.TXT 0"
                lines = ["E0 BOOT nt"]
                tail = []
                if began:
                    lines.extend([f"X98 begin {session}", "E0 HB 400 01:00:00"])
                    # On process exit the reader's final scan can yield the last marker.
                    (tail if code is not None else lines).append(marker)
                if failure:
                    lines.append(failure)
                pending = deque((1, line) for line in lines)
                trailing = deque((2, line) for line in tail)
                proc = Mock(returncode=code if not began else None)
                proc.poll.side_effect = lambda: proc.returncode
                receipt = Future()
                receipt.set_result(shutdown_event)

                def watch(_stage, resets):
                    if reset_event:
                        resets.append(reset_event)
                    return receipt

                def sleep(_seconds):
                    proc.returncode = code

                with (patch.object(r, "watch_lifecycle", side_effect=watch),
                      patch.object(rig.q, "port_free", return_value=True),
                      patch.object(rig.q, "start_qemu", return_value=proc),
                      patch.object(rig.q, "stop_qemu", side_effect=lambda *_: setattr(proc, "returncode", 99)),
                      patch.object(rig.Reader, "start"), patch.object(rig.Reader, "close"),
                      patch.object(rig.Reader, "drain",
                                   side_effect=[(pending, 1), (deque(), 1), (trailing, 2)] + [(deque(), 2)] * 3),
                      patch.object(rig.time, "monotonic", side_effect=chain([0, 1], repeat(2000))),
                      patch.object(rig.time, "sleep", side_effect=sleep),
                      patch.object(rig.q, "hmp", return_value="registers"),
                      patch.object(r, "shot") as shot, patch.object(r, "extract")):
                    with self.assertRaises(RuntimeError) as raised:
                        r.boot("F1", [], xhci=False)
                progress = (f"begin seen, last completed marker {marker}" if began
                            else "begin missing, last completed marker none")
                self.assertEqual(str(raised.exception),
                                 f"F1: guest recipe did not reach {session} ({detail}, {progress})")
                self.assertEqual(shot.call_args_list,
                                 ([call("F1-pre-exit")] if began else []) +
                                 ([call("F1-stopped", deadline=2030)] if code is None else []))
                self.assertEqual(r.result["boots"]["F1"]["recipe_failure"],
                                 dict(cause=cause, qemu_exit=code, qmp_reset=reset_event,
                                      qmp_shutdown=shutdown_event, begin_seen=began,
                                      last_marker=marker if began else None,
                                      pre_exit_screen="F1-pre-exit.png" if began else None))
                with patch.object(rig, "gate_checks", return_value={}):
                    r.evaluate(raised.exception)
                self.assertEqual(r.result["verdict"], "RIG")

    def test_me_bot_control_reports_an_unreadable_fixture(self):
        r = self.reading("me-present")
        r.result["boots"]["me-bot"] = {"bot_control": {"unmounted": "F"}}
        r.challenge = self.work / "challenge.bin"
        r.challenge.write_bytes(b"x" * rig.CHALLENGE_BYTES)
        with self.assertRaisesRegex(RuntimeError, "me-bot: cannot read BOT control fixture:.*bot.img"):
            r.verify_bot_control()
        r.challenge.write_bytes(b"x")
        with self.assertRaisesRegex(RuntimeError, "expected a 65536-byte challenge"):
            r.verify_bot_control()

    def test_win2000_bootstrap_reports_native_launch_failure_before_worker(self):
        r = self.reading("2000-late")
        r.logs.mkdir()
        lines = [r"X98 bootstrap medium E:\X98HB.EXE", "X98 bootstrap launch failed 3",
                 "X98 exit BOOTSTRP.TXT 1"]
        pending = deque((1, line) for line in lines if rig.upgrade_record(line))
        with (patch.object(rig.q, "port_free", return_value=True),
              patch.object(rig.q, "start_qemu") as start, patch.object(rig.q, "stop_qemu"),
              patch.object(rig.Reader, "drain", side_effect=[(pending, 1)] + [(deque(), 1)] * 3),
              patch.object(rig.Reader, "start"), patch.object(rig.Reader, "close"),
              patch.object(r, "shot"), patch.object(r, "extract"),
              patch.object(rig.time, "sleep"), patch.object(rig.q, "hmp", return_value="registers"),
              patch.object(r, "wait_off") as wait):
            start.return_value.poll.return_value = None
            with self.assertRaisesRegex(RuntimeError, "pnp: X98 bootstrap launch failed 3"):
                r.boot("pnp", [], storage=False, xhci=False)
        wait.assert_not_called()
        self.assertEqual(r.result["boots"]["pnp"]["bootstrap"], lines)
        self.assertEqual((r.media / "X98LEG.INI").read_text().splitlines(), ["launch helper"])

    def test_9x_bootstrap_nonzero_exit_stops_before_worker(self):
        for guest in ("98se", "me"):
            with self.subTest(guest=guest):
                work = self.work / guest
                work.mkdir()
                r = self.reading(guest + "-present", work)
                r.logs.mkdir()
                line = "X98 exit BOOTSTRP.TXT 1"
                with (patch.object(rig.q, "port_free", return_value=True),
                      patch.object(rig.q, "start_qemu") as start, patch.object(rig.q, "stop_qemu"),
                      patch.object(rig.Reader, "drain", side_effect=[
                          (deque([(1, line)]), 1), *((deque(), 1) for _ in range(3))]),
                      patch.object(rig.Reader, "start"), patch.object(rig.Reader, "close"),
                      patch.object(rig.time, "sleep"), patch.object(rig.q, "hmp", return_value=""),
                      patch.object(r, "shot"), patch.object(r, "extract"),
                      patch.object(r, "wait_off") as wait):
                    start.return_value.poll.return_value = None
                    with self.assertRaisesRegex(RuntimeError, "source: " + line):
                        r.boot("source", [], xhci=False)
                wait.assert_not_called()
                self.assertEqual(r.result["boots"]["source"]["bootstrap"], [line])

    @patch.object(rig.Keyguard, "answer")
    def test_me_controller_only_timeout_keeps_screen_and_registers(self, _answer):
        r = self.reading("me-present")
        r.logs.mkdir()
        (r.logs / "source-bios.log").write_bytes(rig.BIOS_HANDOFF + b"\r\n")
        with (patch.object(rig.q, "port_free", return_value=True),
              patch.object(rig.q, "start_qemu") as start, patch.object(rig.q, "stop_qemu"),
              patch.object(rig.Reader, "drain", return_value=(deque(), None)), patch.object(rig.time, "sleep"),
              patch.object(rig.Reader, "start"), patch.object(rig.Reader, "close"),
              patch.object(rig.time, "monotonic", side_effect=chain([0], repeat(2000))),
              patch.object(rig.q, "hmp", side_effect=["one", "two"]), patch.object(r, "shot") as shot,
              patch.object(r, "dump_code") as dump, patch.object(r, "extract"),
              patch.object(r, "hotplug") as plug):
            start.return_value.poll.return_value = None
            with self.assertRaisesRegex(RuntimeError, "guest recipe did not reach"):
                r.boot("source", [])
        plug.assert_not_called()
        shot.assert_called_once_with("source-stopped", deadline=2030)
        dump.assert_called_once_with("source", "two", deadline=2030)
        self.assertEqual((r.logs / "source-regs-1.txt").read_bytes(), b"one")
        self.assertEqual((r.logs / "source-regs-2.txt").read_bytes(), b"two")

    def test_win2000_ignores_successful_bootstrap_exit(self):
        serial = self.work / "bootstrap.log"
        success = ["X98 exit BOOTSTRP.TXT 0", "X98  exit\tBOOTSTRP.TXT  0 \r",
                   "  X98 exit BOOTSTRP.TXT 0  "]
        failure = "X98 exit BOOTSTRP.TXT 999"
        serial.write_bytes(("\n".join([*success, failure]) + "\r\n").encode("ascii"))
        self.assertEqual(list(rig.UpgradeRecords(serial).read()), [(False, failure.encode("ascii"))])
        for line in success:
            self.assertFalse(rig.upgrade_record(line))

    def test_nt_uses_helper_shutdown(self):
        r = self.reading("2000-present")
        r.logs.mkdir()
        session = r.token + "-fake"
        lines = [r"X98 bootstrap medium E:\X98HB.EXE", "X98 bootstrap warning flushing COM1",
                 "X98 exit BOOTSTRP.TXT 0 \r", "E0 BOOT nt", f"X98 begin {session}", "E0 HB 0 01:00:00",
                 "E0 HB 400 01:00:00", f"X98 done {session}", "E0 POWEROFF"]
        pending = iter((lines,))
        with (patch.object(rig.q, "port_free", return_value=True),
              patch.object(rig.q, "start_qemu"), patch.object(rig.q, "stop_qemu"),
              patch.object(rig.Reader, "drain", side_effect=lambda: (deque((1, line) for line in next(pending, [])), 1)),
              patch.object(rig.Reader, "start"), patch.object(rig.Reader, "close"),
              patch.object(r, "wait_off", return_value=True), patch.object(r, "extract")):
            r.boot("fake", [], storage=False, xhci=False)
        self.assertEqual((r.media / "X98RUN.INI").read_text().splitlines()[-1], f"off done {session}")
        self.assertTrue(r.result["heartbeat_liveness_ok"])

    def test_short_heartbeat_evidence_and_recovered_stall(self):
        for samples, gap in ((0, 0), (1, 0), (2, 118)):
            with self.subTest(samples=samples, gap=gap), tempfile.TemporaryDirectory() as work:
                self.work = Path(work)
                r = self.reading("xp-present")
                r.logs.mkdir(exist_ok=True)
                session = r.token + "-pnp"
                rows = [(1, "E0 BOOT nt"), (1, f"X98 begin {session}")]
                rows.extend((1, f"E0 HB {400 * tick} 01:00:00") for tick in range(samples))
                rows.extend(((1 + gap, f"X98 done {session}"), (1 + gap, "E0 POWEROFF")))
                pending = deque(rows)

                def drain():
                    nonlocal pending
                    receipts, pending = pending, deque()
                    return receipts, 1 + gap

                with (patch.object(rig.q, "port_free", return_value=True),
                      patch.object(rig.q, "start_qemu") as start, patch.object(rig.q, "stop_qemu"),
                      patch.object(rig.Reader, "drain", side_effect=drain),
                      patch.object(rig.Reader, "start"), patch.object(rig.Reader, "close"),
                      patch.object(r, "shot"), patch.object(r, "extract"),
                      patch.object(r, "wait_off", return_value=True), patch.object(r, "diagnose_stall") as diagnose):
                    start.return_value.poll.return_value = 0
                    if samples < 2:
                        with self.assertRaisesRegex(RuntimeError, f"{samples} heartbeat samples at done"):
                            r.boot("pnp", [], storage=False, xhci=False)
                    else:
                        r.boot("pnp", [], storage=False, xhci=False)
                    diagnose.assert_not_called()

                self.assertFalse(r.result["heartbeat_liveness_ok"])
                boot = r.result["boots"]["pnp"]
                self.assertFalse(boot["heartbeat_liveness_ok"])
                self.assertEqual(boot["heartbeat"]["samples"], samples)
                self.assertEqual(boot["verdict"], "STALL-RECOVERED" if gap else "FAIL")
                if gap:
                    episode, = r.result["stall_forensics"]["episodes"]
                    self.assertEqual((episode["step"], episode["classification"], episode["duration_s"]),
                                     ("pnp", "UNKNOWN", 118))
                    self.assertTrue(episode["recovered"])
                    self.assertIn("logs/helper-pnp.timed.tsv", episode["forensics"])
                    with patch.object(rig, "gate_checks", return_value={"setup": {"status": "PASS",
                                                                                 "evidence": ""}}):
                        r.evaluate(None)
                    self.assertEqual(r.result["verdict"], "FAIL")

    def test_windows_2000_uses_standard_pc_poweroff_wait(self):
        r = self.reading("2000-present")
        proc = Mock()
        proc.poll.side_effect = (None, 0)
        with patch.object(rig.time, "sleep"):
            self.assertTrue(r.wait_off(proc))

    def test_present_late_and_uninstalled_phases(self):
        for name in ("98se-present", "98se-late", "98se-x98gone-late"):
            with self.subTest(name=name):
                r = self.reading(name)
                try:
                    with (patch.object(r, "boot") as boot,
                          patch.object(r, "status", return_value=3),
                          patch.object(rig, "gate_trigger", return_value=False)):
                        r.read_leg()
                    phases = {c.args[0]: c for c in boot.call_args_list}
                    self.assertIn("exec SOURCE.TXT " + rig.source_command("98se"),
                                  phases["source"].args[1])
                    self.assertFalse(phases["pnp9x"].kwargs["storage"])
                    self.assertFalse(phases["source"].kwargs["storage"])
                    self.assertIn("uninstalled", phases)
                    self.assertIn("say request replug", phases["final"].args[1])
                    late = self.legs[name]["mode"] != "present"
                    self.assertEqual(phases["setup"].kwargs.get("storage", True), not late)
                    self.assertNotIn("say request attach", phases["final"].args[1])
                    self.assertEqual("late-pnp" in phases, late)
                    if late:
                        self.assertIn("say request attach", phases["late-pnp"].args[1])
                        self.assertTrue(phases["final"].kwargs["storage"])
                    self.assertIn("treemenu disk", phases["final"].args[1])
                    self.assertEqual("/upgrade" in r.result["setup_command"], "gone" not in name)
                finally:
                    r.media.rmdir()

    def test_uninstalled_boot_collects_finish_diagnostics_for_legacy_nt_exit_3(self):
        diagnostics = ["sleep 480", r"regdump U0JRN.TXT Software\RdcUsb", "log U0RUN.LOG"]
        for name, code in (("2000-late", 3), ("xp-present", 3), ("xp-present", 0),
                           ("xp-present", 4), ("98se-present", 3), ("7x64-present", 3),
                           ("xp-single", 3)):
            with self.subTest(leg=name, exit_code=code):
                self.work = Path(tempfile.mkdtemp(dir=self.tmp.name))
                r = self.reading(name)
                with (patch.object(r, "boot") as boot, patch.object(r, "signing"),
                      patch.object(r, "single_run"),
                      patch.object(r, "status", side_effect=lambda _, out: code if out == "REMOVE.TXT" else 3),
                      patch.object(rig, "gate_trigger", return_value=False)):
                    r.read_leg()
                self.assertEqual(boot.call_args.args[0], "uninstalled")
                body = boot.call_args.args[1]
                self.assertEqual([step for step in body if step in diagnostics],
                                 diagnostics if name in ("2000-late", "xp-present") and code in (3, 4) else [])
                self.assertFalse(any(step in diagnostics for call in boot.call_args_list[:-1]
                                     for step in call.args[1]))

    def test_giveup_recipes_capture_u1_before_release_and_u0_after_restart(self):
        r = self.reading("2000-giveup")
        with (patch.object(r, "boot") as boot,
              patch.object(r, "status", side_effect=lambda _, out: 0 if out == "FINBLOCK.TXT" else 3),
              patch.object(rig, "gate_trigger", return_value=False)):
            r.read_leg()
        final, first, second = [c.args for c in boot.call_args_list[-3:]]
        remove = next(i for i, line in enumerate(final[1]) if line.startswith("exec REMOVE.TXT "))
        self.assertEqual(final[1][remove + 1], r"exec FINBLOCK.TXT regedit /s @:\FINBLOCK.REG")
        self.assertEqual(first[0], "uninstalled")
        self.assertEqual(second[0], "uninstalled2")
        hold = first[1]
        self.assertEqual(hold, [
            "sleep 240", f"say giveup-ready {r.token}-uninstalled",
            "sleep 10", r"exec CLIPDEM.TXT regedit /s @:\CLIPDEM.REG",
            r"exec CLIPMODE.TXT cscript.exe //nologo @:\CLIPMODE.VBS",
            "exec NETSTART.TXT net start rdcufin", "sleep 660",
            *r.snapshot("U1"), r"regdump U1JRN.TXT Software\RdcUsb\Uninstall",
            r"regdump U1NODE.TXT SYSTEM\CurrentControlSet\Enum\Root\LEGACY_RDCUFIN",
            "log U1RUN.LOG", r"exec FINREST.TXT regedit /s @:\FINREST.REG",
            f"say giveup-read {r.token}-uninstalled", "sleep 240",
        ])
        self.assertEqual(r.boot_budget(*first), 5180)
        self.assertEqual(r.boot_budget(*second), 1995)
        self.assertFalse(any("U0" in step for step in hold))
        self.assertIn("sleep 480", second[1])
        self.assertIn("log U0RUN.LOG", second[1])
        self.assertIn(r"regdump U0JRN.TXT Software\RdcUsb\Uninstall", second[1])
        self.assertTrue(all(step in second[1] for step in r.snapshot("U0")))
        r.media.rmdir()

    def test_giveup_keyguard_releases_only_after_current_boot_capture(self):
        r = self.reading("2000-giveup")
        r.logs.mkdir()
        session = r.token + "-uninstalled"
        rows = iter((["E0 BOOT nt", f"X98 begin {session}", "E0 HB 0 01:00:00",
                      "X98 giveup-read wrong-uninstalled"], [],
                     [f"X98 giveup-ready {session}"], [],
                     ["X98 exit CLIPDEM.TXT 0", "X98 exit CLIPMODE.TXT 0",
                      "X98 exit NETSTART.TXT 0", "E0 HB 400 01:00:00"], [],
                     ["X98 exit FINREST.TXT 0", f"X98 giveup-read {session}"], [],
                     [f"X98 done {session}", "E0 POWEROFF"], []))
        observed = Mock()

        def drain():
            batch = next(rows, [])
            observed.drain(batch)
            return deque((1, line) for line in batch), 1

        with (patch.object(rig.q, "port_free", return_value=True),
              patch.object(rig.q, "start_qemu") as start, patch.object(rig.q, "stop_qemu"),
              patch.object(rig.Reader, "drain", side_effect=drain),
              patch.object(rig.Reader, "start"), patch.object(rig.Reader, "close"),
              patch.object(rig.time, "sleep"), patch.object(r, "verify_uas"),
              patch.object(r, "wait_off", return_value=True), patch.object(r, "extract"),
              patch.object(r, "shot"),
              patch.object(rig.Keyguard, "wizard_screen", return_value=object()) as screen,
              patch.object(rig.Keyguard, "answer") as answer, patch.object(rig.q, "write_png") as png):
            start.return_value.poll.return_value = None
            observed.attach_mock(screen, "screen")
            observed.attach_mock(png, "png")
            observed.attach_mock(answer, "answer")
            r.read_giveup()
        self.assertEqual([c[0] for c in observed.mock_calls[:13]],
                         ["drain", "drain", "drain", "screen", "png", "drain", "drain", "drain",
                          "drain", "screen", "png", "drain", "answer"])
        answer.assert_called_once()
        self.assertEqual([Path(c.args[0]).name for c in png.call_args_list],
                         ["uninstalled-before-net-start.png", "uninstalled-unanswered-wizard.png"])
        self.assertIn("giveup-wizard", r.result["boots"]["uninstalled"]["actions"])

    def test_giveup_replay_uses_only_retry_boot_for_u0(self):
        import judge_x98

        logs = self.work / "logs"
        screens = self.work / "screens"
        logs.mkdir()
        screens.mkdir()
        (self.work / "host.log").write_text("uninstalled: unanswered wizard screenshot retained\n")
        (screens / "uninstalled-unanswered-wizard.png").write_bytes(
            judge_x98.PNG_SIGNATURE + judge_x98.PNG_END)
        (self.work / "serial-uninstalled.log").write_text(
            "X98 begin a1-uninstalled\nX98 exit U0TREE.TXT 0\nX98 giveup-read a1-uninstalled\n")
        evaluator = Mock()
        evaluator.gate_checks.return_value = {}
        spec = self.legs["2000-giveup"]

        judge_x98.reading(self.work, spec, evaluator)
        record = evaluator.gate_checks.call_args.args[0]
        self.assertTrue(record["giveup_wizard"])
        self.assertNotIn("U0TREE.TXT", record["tree_reads"])

        (self.work / "serial-uninstalled2.log").write_text("X98 exit U0TREE.TXT 0\n")
        (self.work / "serial-uninstalled.log").write_text(
            "X98 begin a1-uninstalled\nX98 giveup-read b2-uninstalled\n")
        judge_x98.reading(self.work, spec, evaluator)
        record = evaluator.gate_checks.call_args.args[0]
        self.assertFalse(record["giveup_wizard"])
        self.assertEqual(record["tree_reads"], ["U0TREE.TXT"])

    def test_2000_giveup_is_explicit_only_and_keeps_present_profile(self):
        from legs_x98 import expand

        ids = {leg["id"]: leg for leg in expand(rig.HERE / "legs.json", True)}
        self.assertEqual([name for name in ids if name.endswith("-giveup")], ["x98-2000-giveup"])
        self.assertEqual(self.legs["2000-giveup"],
                         dict(self.legs["2000-present"], giveup=True, max_minutes=577))
        leg = ids["x98-2000-giveup"]
        self.assertFalse(leg["required"])
        self.assertTrue(leg["explicit_only"])
        self.assertEqual(leg["machine"], "remote-tcg")
        self.assertEqual(leg["args"], ["2000-giveup", "candidate"])
        self.assertEqual(leg["max_minutes"], 577)
        self.assertTrue({"giveup-read", "node-removed-at-giveup", "retry-finishes", "uninstall"}
                        .issubset(leg["required_checks"]))

    def test_nt_uninstall_retries_once_after_restart_before_final_snapshot(self):
        for name in ("xp-present", "7x64-present", "98se-present"):
            with self.subTest(leg=name):
                r = self.reading(name)
                codes = {"REMOVE.TXT": 4, "REMOVE2.TXT": 3}
                with (patch.object(r, "boot") as boot, patch.object(r, "signing"),
                      patch.object(r, "status", side_effect=lambda _boot, name: codes.get(name, 3)),
                      patch.object(rig, "gate_trigger", return_value=False)):
                    r.read_leg()
                phases = [call.args[0] for call in boot.call_args_list]
                self.assertEqual(r.result["uninstall_exit"], 4)
                if r.nine:
                    self.assertEqual(phases[-2:], ["final", "uninstalled"])
                    self.assertNotIn("uninstall_retry_exit", r.result)
                else:
                    self.assertEqual(phases[-3:], ["final", "remove-retry", "uninstalled"])
                    self.assertEqual(r.result["uninstall_retry_exit"], 3)
                    self.assertNotIn("uninstall_retry2_exit", r.result)
                    first, retry, final = [call.args[1] for call in boot.call_args_list[-3:]]
                    command = rig.setup_front(r.guest) + " /unattended /uninstall /yes"
                    self.assertIn(f"exec REMOVE.TXT {command}", first)
                    self.assertIn(f"exec REMOVE2.TXT {command}", retry)
                    self.assertIn("log REMOVE2.LOG", retry)
                    self.assertFalse(any("U0" in line for line in first + retry))
                    self.assertTrue(all(line in final for line in r.snapshot("U0")))
                r.media.rmdir()

    def test_nt_uninstall_second_retry_when_the_first_asks_for_another_restart(self):
        r = self.reading("xp-present")
        codes = {"REMOVE.TXT": 4, "REMOVE2.TXT": 4, "REMOVE3.TXT": 3}
        with (patch.object(r, "boot") as boot, patch.object(r, "signing"),
              patch.object(r, "status", side_effect=lambda _boot, name: codes.get(name, 3)),
              patch.object(rig, "gate_trigger", return_value=False)):
            r.read_leg()
        phases = [call.args[0] for call in boot.call_args_list]
        self.assertEqual(phases[-4:], ["final", "remove-retry", "remove-retry2", "uninstalled"])
        self.assertEqual(r.result["uninstall_retry2_exit"], 3)
        self.assertIn("exec REMOVE3.TXT", " ".join(boot.call_args_list[-2].args[1]))
        self.assertIn("log REMOVE3.LOG", boot.call_args_list[-2].args[1])
        r.media.rmdir()

    def single_phases(self, name, first_exit=3, states=None):
        """The boots a single-run NT leg makes after the first uninstall, with the rig's reads faked."""
        self.work = Path(tempfile.mkdtemp(dir=self.tmp.name))
        r = self.reading(name)
        states = list(states or [None])
        codes = {"REMOVE.TXT": first_exit, "SETEARLY.TXT": 1, "REINST.TXT": 0,
                 "NOSHIFT.TXT": 0, "NOLGUSR.TXT": 0, "NOLGRST.TXT": 0, "NOLGDEL.TXT": 0,
                 "NOLGUSD.TXT": 0}
        r.result["boots"]["resume1"] = {"power_cut": 60}
        with (patch.object(r, "boot") as boot, patch.object(r, "signing"),
              patch.object(r, "idle_boot", return_value=(0, 0)) as idle,
              patch.object(r, "status", side_effect=lambda _boot, name: codes.get(name, 3)),
              patch.object(r, "journal_state", side_effect=lambda _name: states.pop(0) if states else None),
              patch.object(rig, "gate_trigger", return_value=False)):
            r.read_leg()
        return r, boot, idle

    def test_single_run_uninstall_makes_no_second_run(self):
        for name in ("2000-single", "xp-single"):
            with self.subTest(leg=name):
                r, boot, _ = self.single_phases(name)
                phases = [call.args[0] for call in boot.call_args_list]
                self.assertEqual(phases[-3:], ["final", "resume1", "uninstalled"])
                self.assertNotIn("remove-retry", phases)
                self.assertNotIn("uninstall_retry_exit", r.result)
                final = boot.call_args_list[-3].args[1]
                self.assertEqual(sum(1 for line in final if line.startswith("exec REMOVE")), 1)
                self.assertNotIn(r"exec NOSHIFT.TXT regedit /s @:\NOSHIFT.REG", final)
                resume = boot.call_args_list[-2].args[1]
                self.assertFalse(any(line.startswith("exec REMOVE") for line in resume))
                self.assertTrue(resume[0].startswith("regdump R1ERL.TXT"))
                self.assertIn("regdump R1JRN.TXT Software\\RdcUsb", resume)
                self.assertEqual(r.result["single"]["first_exit"], 3)
                self.assertTrue(r.result["single"]["closed"])

    def test_single_run_power_cut_and_no_logon_and_setup_variants(self):
        r, boot, _ = self.single_phases("xp-single-cut", states=["resuming", None, "resuming"])
        phases = [call.args[0] for call in boot.call_args_list]
        self.assertEqual(phases[-4:], ["final", "resume1", "resume2", "uninstalled"])
        self.assertEqual(boot.call_args_list[-3].kwargs["cut_after"], 60)
        self.assertIsNone(boot.call_args_list[-2].kwargs["cut_after"])
        cut = r.result["single"]["resume"][0]
        self.assertEqual((cut["state"], cut["qemu_alive"], cut["early_state"]), ("power cut", True, "resuming"))
        for name in ("2000-single-nologon", "xp-single-nologon"):
            with self.subTest(leg=name):
                r, boot, idle = self.single_phases(name, states=[None])
                phases = [call.args[0] for call in boot.call_args_list]
                self.assertEqual(phases[-3:], ["final", "resume2", "uninstalled"])
                final, resume = (c.args[1] for c in boot.call_args_list[-3:-1])
                noshift = r"exec NOSHIFT.TXT regedit /s @:\NOSHIFT.REG"
                create = (r'exec NOLGRST.TXT schtasks /create /tn RDCURST /sc ONSTART '
                          r'/ru SYSTEM /tr "cmd.exe /d /c @:\NOLGRST.CMD"')
                delete = "exec NOLGDEL.TXT schtasks /delete /tn RDCURST /f"
                add = "exec NOLGUSR.TXT net user rdcnolg /add"
                remove = "exec NOLGUSD.TXT net user rdcnolg /delete"
                if r.guest == "xp":
                    self.assertEqual(final[-3:], [noshift, add, create])
                    self.assertEqual(resume[:2], [delete, remove])
                    self.assertLess(rig.XP_AUTOLOGON_RESTORE_DELAY_SECONDS, idle.call_args.args[1])
                else:
                    self.assertEqual(final[-1], noshift)
                    self.assertEqual(resume[0], r"regdump R2ERL.TXT Software\RdcUsb")
                    for c in boot.call_args_list:
                        self.assertFalse(any("RDCURST" in line for line in c.args[1]))
                idle.assert_called_once_with("resume1", rig.NO_LOGON_IDLE_SECONDS)
                self.assertIn(r"regdump R2JRN.TXT Software\RdcUsb", resume)
                self.assertIn("log R2RUN.LOG", resume)
                self.assertTrue(r.result["single"]["resume"][0]["state"].startswith("idle"))
        r, boot, _ = self.single_phases("xp-single-setup")
        phases = [call.args[0] for call in boot.call_args_list]
        # The removal is read clean first; the reinstall comes after the "uninstalled" boot.
        self.assertEqual(phases[-4:], ["final", "resume1", "uninstalled", "reinstall"])
        self.assertIn(f"exec SETEARLY.TXT {rig.setup_front('xp')} /unattended", boot.call_args_list[-4].args[1])
        self.assertIn("exec REINST.TXT @:\\XPSIGN.EXE --setup @ --install", boot.call_args_list[-1].args[1])
        self.assertEqual(r.result["single"]["early_setup_exit"], 1)
        self.assertEqual(r.result["single"]["reinstall_exit"], 0)

    def test_xp_no_logon_cleans_up_the_task_even_if_uninstall_did_not_arm(self):
        for exit_code in (0, 4):
            with self.subTest(exit_code=exit_code):
                r, boot, idle = self.single_phases("xp-single-nologon", first_exit=exit_code)
                phases = {c.args[0]: c.args[1] for c in boot.call_args_list}
                idle.assert_called_once_with("resume1", rig.NO_LOGON_IDLE_SECONDS)
                self.assertEqual(phases["resume2"][:2],
                                 ["exec NOLGDEL.TXT schtasks /delete /tn RDCURST /f",
                                  "exec NOLGUSD.TXT net user rdcnolg /delete"])
                self.assertNotIn("resume3", phases)
                self.assertEqual(r.result["single"]["first_exit"], exit_code)

    def test_single_run_legs_are_nt5_only_and_carry_the_check(self):
        for name, leg in self.legs.items():
            self.assertEqual("single" in leg, name.split("-")[1:2] == ["single"])
            if "single" in leg:
                self.assertIn(leg["guest"], ("2000", "xp"))
        import legs_x98
        ids = {item["id"]: item for item in legs_x98.expand(rig.HERE / "legs.json", True)}
        for name in ("2000-single", "xp-single-setup"):
            self.assertIn("single-run", ids["x98-" + name]["required_checks"])
        self.assertNotIn("single-run", ids["x98-xp-present"]["required_checks"])

    def test_single_run_check_reads_each_variant_strictly(self):
        import single_run
        journal = "Software\\RdcUsb\\Uninstall"
        result = "Software\\RdcUsb\\UninstallResult"
        gone = "Software\\RdcUsb\\Uninstall\t\tabsent\t2\n"
        done = gone + f"{result}\tResult\tsz\tdone\n"
        files = {"R1JRN.TXT": done, "R1RUN.LOG": "rdcufin: closed\n"}
        base = {"first_exit": 3, "closed": True}

        def run(single, files=files, shots=(), original=None):
            return single_run.check(single, original or {}, lambda n: files.get(n, ""), lambda n: n in shots)[0]

        self.assertIs(run(dict(base, variant="plain", resume=[{"boot": "resume1", "state": None}])), True)
        # A dump that is missing never reads as a closed journal; a result is required; so is the log.
        plain = dict(base, variant="plain", resume=[{"boot": "resume1", "state": None}])
        self.assertIs(run(plain, {}), False)
        self.assertIs(run(plain, dict(files, **{"R1JRN.TXT": gone})), False)
        self.assertIs(run(plain, dict(files, **{"R1RUN.LOG": ""})), False)
        self.assertIs(run(plain, dict(files, **{"R1JRN.TXT": f"{journal}\tState\tsz\tpending\n" + done})), False)
        self.assertIs(run(dict(plain, first_exit=0)), False)
        self.assertIs(run(plain, original={"uninstall_retry_exit": 3}), False)
        self.assertIs(run(dict(plain, closed=False)), False)
        resuming = f"{journal}\tState\tsz\tresuming:1\n{journal}\tAttempts\tsz\t0\n"
        cut = dict(base, variant="powerloss", resume=[
            {"boot": "resume1", "state": "power cut", "qemu_alive": True, "early_state": "resuming"},
            {"boot": "resume2", "state": None, "early_state": "resuming"}])
        cutfiles = {"R2JRN.TXT": done, "R2RUN.LOG": "x\n", "R1ERL.TXT": resuming}
        self.assertIs(run(cut, cutfiles), True)
        self.assertIs(run(dict(cut, resume=[dict(cut["resume"][0], early_state="pending"), cut["resume"][1]]),
                          dict(cutfiles, **{"R1ERL.TXT": resuming.replace("resuming:1", "pending")})), False)
        self.assertIs(run(dict(cut, resume=[dict(cut["resume"][0], qemu_alive=False), cut["resume"][1]]),
                          cutfiles), False)
        idle = {"boot": "resume1", "state": "idle (no logon)", "shift_errors": 0, "helper_lines": 0}
        nologon = dict(base, variant="nologon", resume=[idle, {"boot": "resume2", "state": None,
                                                                "early_state": None}])
        nfiles = {"R2JRN.TXT": done, "R2RUN.LOG": "x\n", "R2ERL.TXT": done}
        shot = ("resume1-logon-screen.png",)
        self.assertIs(run(nologon, nfiles, shot), True)
        self.assertIs(run(nologon, nfiles, ()), False)
        # Shift did not stop the autologon: only a finish complete at the first logon-launched step counts.
        logged_on = dict(nologon, resume=[dict(idle, helper_lines=3), nologon["resume"][1]])
        self.assertIsNone(run(logged_on, nfiles, shot))
        self.assertIsNone(run(logged_on, dict(nfiles, **{"R1ERL.TXT": done}), shot))
        self.assertIsNone(run(logged_on, dict(nfiles, **{"R1ERL.TXT": resuming}), shot))
        self.assertIs(run(dict(nologon, resume=[dict(idle, shift_errors=2), nologon["resume"][1]]), nfiles, shot),
                      False)
        self.assertIs(run(nologon, dict(nfiles, **{"R2ERL.TXT": resuming}), shot), False)
        setup = dict(base, variant="setup", resume=[{"boot": "resume1", "state": None}],
                     early_setup_exit=1, reinstall_exit=3)
        sfiles = dict(files, **{"SETEARLY.LOG": "Restart Windows and wait for the removal to finish before\n",
                                "RIREG.TXT": "svc\trdcuxhci\n", "RIJRN.TXT": gone})
        self.assertIs(run(setup, sfiles), True)
        self.assertIs(run(dict(setup, early_setup_exit=0), sfiles), False)
        self.assertIs(run(setup, dict(sfiles, **{"SETEARLY.LOG": "installed\n"})), False)
        self.assertIs(run(setup, dict(sfiles, **{"RIREG.TXT": ""})), False)
        self.assertIs(run(setup, dict(sfiles, **{"RIJRN.TXT": ""})), False)
        self.assertIsNone(run(None))

    def test_single_run_judge_wires_the_check(self):
        import judge_x98
        root = self.work / "evidence"
        (root / "logs").mkdir(parents=True)
        self.assertIsNone(judge_x98.single_run_check({}, root))
        self.assertIs(judge_x98.single_run_check({"single": {"variant": "plain", "first_exit": 3}}, root), False)

    def test_recipe_budget_includes_all_finish_boots_and_shutdown(self):
        self.assertEqual(rig.boot_seconds("98se", ["sleep 35", "exec OUT.TXT installer", "rw BOT A1"]),
                         1500 + 120 + 35 + 420 + 45)
        cases = [(name, 3 if leg.get("single") else 4) for name, leg in self.legs.items()
                 if not leg.get("giveup")]
        cases.extend((name, 3) for name, leg in self.legs.items()
                     if leg["guest"] in rig.LEGACY_NT and not leg.get("single"))
        for name, uninstall_exit in cases:
            with self.subTest(leg=name, exit_code=uninstall_exit):
                leg = self.legs[name]
                self.work = Path(tempfile.mkdtemp(dir=self.tmp.name))
                r = self.reading(name)
                if r.guest in rig.X64:
                    for path in ("X98/nt-x64/xhci98-test.cer", "PKG/nt-x64/rdcutest.cer",
                                 "PKG/USBDRV/rdc-usb-function-drivers.cer"):
                        cert = r.media / path
                        cert.parent.mkdir(parents=True, exist_ok=True)
                        cert.touch()
                def status(_boot, name):
                    if name == "REMOVE.TXT" and not r.nine:
                        return uninstall_exit
                    return 0 if name in ("REMOVE2.TXT", "NOSHIFT.TXT", "NOLGUSR.TXT", "NOLGRST.TXT",
                                         "NOLGDEL.TXT", "NOLGUSD.TXT", "FINBLOCK.TXT") else 3

                # A single-run leg takes the most boots when the journal stays open twice.
                states = iter(["pending", "pending", "pending", "pending", None, None, None, None])
                with (patch.object(r, "boot") as boot, patch.object(r, "verify_bot_control"),
                      patch.object(r, "status", side_effect=status),
                      patch.object(r, "idle_boot", return_value=(0, 0)) as idle,
                      patch.object(r, "journal_state", side_effect=lambda _name: next(states)),
                      patch.object(rig, "gate_trigger", side_effect=[True] * 4 + [False])):
                    r.read_leg()
                self.assertIn("F5", [c.args[0] for c in boot.call_args_list])
                seconds = sum(r.boot_budget(*c.args) + (
                    rig.NINE_SHUTDOWN_ALLOWANCE if r.nine else rig.SHUTDOWN_ALLOWANCE)
                              for c in boot.call_args_list)
                seconds += sum(c.args[1] + rig.BOOT_ALLOWANCE[r.guest] + rig.SHUTDOWN_ALLOWANCE
                               for c in idle.call_args_list)
                self.assertGreaterEqual(leg["max_minutes"] * 60 - seconds, 600)

    def test_gone_recipe_keeps_console_logs_and_remembers_install_dir(self):
        r = self.reading("98se-x98gone-late")
        r.artifacts["X98SRC.TXT"] = b"x98-install\tpresent\tC:\\Custom Drivers\\XHCI\r\n"
        with (patch.object(r, "boot") as boot, patch.object(r, "status", return_value=0),
              patch.object(rig, "gate_trigger", return_value=False),
              patch.object(r, "require_success") as require):
            r.read_leg()
        phases = {c.args[0]: c.args[1] for c in boot.call_args_list}
        self.assertFalse(boot.call_args.kwargs["storage"])
        self.assertIn("say request attach", phases["uninstalled"])
        self.assertIn("x98log X98INST.LOG", phases["source"])
        self.assertIn("x98log X98UNIN.LOG", phases["prime"])
        self.assertTrue(any(line.endswith(r"/log C:\X98UNIN.LOG") for line in phases["prime"]))
        self.assertIn(r"state A1REG.TXT c:\custom drivers\xhci", phases["final"])
        self.assertEqual([call.args for call in require.call_args_list],
                         [("source", "SOURCE.TXT"), ("prime", "SOURCU.TXT")])

    def test_xp_setup_companion_keeps_timeout_evidence(self):
        r = self.reading("xp-present")
        r.artifacts["SETUP.TXT"] = (rig.HERE / "fixtures/xp-audio-present.txt").read_bytes()
        with (patch.object(r, "boot") as boot,
              patch.object(r, "status", side_effect=[0, 3, 124])):
            with self.assertRaisesRegex(RuntimeError, "XP companion exit 124"):
                r.read_leg()
        self.assertEqual([c.args[0] for c in boot.call_args_list], ["pnp", "source", "setup"])
        recipe = boot.call_args.args[1]
        self.assertIn(r"exec SETUP.TXT @:\XPSIGN.EXE --setup @", recipe)
        self.assertIn("log SETUP.LOG", recipe)
        self.assertLess(recipe.index(f"say setup-start {r.token}-setup"),
                        recipe.index(r"exec SETUP.TXT @:\XPSIGN.EXE --setup @"))
        self.assertIn(r"exec PNPSET.TXT !type %windir%\setupapi.log", recipe)
        self.assertIn(f"say screen-end {r.token}-setup", recipe)
        self.assertEqual(r.result["setup_command"], r"@:\XPSIGN.EXE --setup @")
        self.assertEqual(r.result["setup_companion_exit"], 124)
        self.assertNotIn("setup_exit", r.result)

    def test_console_log_rejects_masked_exit_or_missing_trailer(self):
        r = self.reading('98se-x98gone-late')
        for boot, receipt, log in (('source', 'SOURCE.TXT', 'X98INST.LOG'),
                                   ('prime', 'SOURCU.TXT', 'X98UNIN.LOG')):
            r.result['boots'][boot] = {'lines': [f'X98 exit {receipt} 0']}
            for trailer in (b'exit 4\n', b'no exit line'):
                with self.subTest(boot=boot, trailer=trailer):
                    r.artifacts[log] = trailer
                    with self.assertRaisesRegex(RuntimeError, f'{log} exit'):
                        r.require_success(boot, receipt)
            r.artifacts[log] = b'exit 3\n'
            r.require_success(boot, receipt)
            r.nine = False
            with self.assertRaisesRegex(RuntimeError, f'{log} exit 3'):
                r.require_success(boot, receipt)
            r.nine = True

    def test_legacy_nt_initial_pnp_recipe(self):
        for name in ("xp-present", "xp-late", "2000-present", "2000-late"):
            with self.subTest(name=name):
                work = self.work / name
                work.mkdir()
                r = self.reading(name, work)
                with (patch.object(r, "boot") as boot, patch.object(r, "install_x98"),
                      patch.object(r, "status", return_value=0),
                      patch.object(rig, "gate_trigger", return_value=False)):
                    r.read_leg()
                pnp = boot.call_args_list[0]
                tag, recipe = pnp.args
                self.assertEqual(tag, "pnp")
                self.assertEqual(pnp.kwargs, {"storage": False, "xhci": False})
                self.assertEqual(recipe[0], r"exec PNP.TXT regedit /s @:\QUIETPNP.REG")
                if r.guest == "2000":
                    self.assertEqual(recipe[1:], [
                        "sleep 30", f"say policy {r.token}-pnp",
                        "exec SIG.TXT rundll32.exe shell32.dll,Control_RunDLL sysdm.cpl",
                        "sleep 125", f"say screen-end {r.token}-pnp",
                    ])
                    pnp2000 = boot.call_args_list[1]
                    self.assertEqual(pnp2000.args, (
                        "pnp2000", ["sleep 90", f"say screen {r.token}-pnp2000"]))
                    self.assertEqual(pnp2000.kwargs, {"storage": False})
                else:
                    self.assertEqual(len(recipe), 2)
                    command, seconds = recipe[1].split()
                    self.assertEqual(command, "sleep")
                    self.assertGreaterEqual(int(seconds), 2)

    def test_legacy_nt_stops_at_real_source_failure(self):
        for name in ("xp-present", "2000-present"):
            with self.subTest(name=name):
                self.work = Path(self.tmp.name) / name
                self.work.mkdir()
                r = self.reading(name)
                with (patch.object(r, "boot") as boot,
                      patch.object(r, "status", side_effect=[0, 4])):
                    with self.assertRaisesRegex(RuntimeError, "source: prerequisite SOURCE.TXT exit 4"):
                        r.read_leg()
                expected = ["pnp", "pnp2000", "source"] if name == "2000-present" else ["pnp", "source"]
                self.assertEqual([call.args[0] for call in boot.call_args_list], expected)
                self.assertFalse(boot.call_args_list[0].kwargs["xhci"])
                pnp = boot.call_args_list[0].args[1]
                self.assertEqual(f"say policy {r.token}-pnp" in pnp, name == "2000-present")
                self.assertEqual("exec SIG.TXT rundll32.exe shell32.dll,Control_RunDLL sysdm.cpl" in pnp, name == "2000-present")
                command = (r"@:\XPSIGN.EXE" if name == "xp-present" else
                           r"@:\X98\TOOLS\XHCIINST\XHCIINST.EXE /dir nt-x86 /yes /nopause /log C:\X98INST.LOG")
                self.assertIn("exec SOURCE.TXT " + command, boot.call_args.args[1])
                self.assertIn("x98log X98INST.LOG", boot.call_args.args[1])

    def test_storejet_uses_its_internal_scsi_disk(self):
        r = self.reading("10x64-present")
        cmd = r.qemu_args("sign", True, True)
        self.assertIn("usb-uas-storejet,id=uas,bus=xh.0,port=2,drive=uasfile,serial=X98UAS01", cmd)
        self.assertFalse(any(arg.startswith(("usb-uas,", "scsi-hd,")) for arg in cmd))
        self.assertEqual(r.result["uas_fixture"], "storejet")

    def test_9x_storejet_hotplugs_on_a_superspeed_connector(self):
        for name, leg in self.legs.items():
            if leg["guest"] not in rig.NINE:
                continue
            with self.subTest(leg=name):
                r = self.reading(name)
                cmd = r.qemu_args("setup", True, leg["mode"] == "present")
                self.assertIn("qemu-xhci,id=xh,p2=4,p3=4", cmd)
                self.assertIn("-L", cmd)
                self.assertFalse(any(x.startswith(("usb-uas", "scsi-hd,")) for x in cmd))
                self.assertEqual(r.devices[2], rig.STOREJET)
                self.assertEqual(r.devices[2]["port"], "2")
                self.assertEqual(len(r.devices), 4)
                r.media.rmdir()

    def test_plain_uas_attach_waits_for_lun_and_checks_replug(self):
        r = self.reading("2000-late")
        r.logs.mkdir()
        prop = {"path": "/machine/peripheral/uas", "property": "attached"}
        usb = "Port 2, Speed 5000 Mb/s, Product QEMU USB UAS, ID: uas"
        with (patch.object(rig.q, "qmp", side_effect=[None, None, None, False, None, True,
                                                    None, True, True]) as qmp,
              patch.object(rig.q, "hmp", return_value=usb),
              patch.object(r, "remove_bot"), patch.object(rig.time, "sleep")):
            r.hotplug(r.devices[2:], "final-attach")
            r.replug("final-replug")
        self.assertEqual(qmp.call_args_list, [
            *(call(r.qmp, "device_add", dev, timeout=5) for dev in r.devices[2:]),
            call(r.qmp, "qom-get", prop, timeout=5),
            call(r.qmp, "qom-set", dict(prop, value=True), timeout=5),
            call(r.qmp, "qom-get", prop, timeout=5),
            call(r.qmp, "device_add", r.devices[-1], timeout=5),
            call(r.qmp, "qom-get", prop, timeout=5),
            call(r.qmp, "qom-get", prop, timeout=5),
        ])
        for name, initial in (("final-attach", False), ("final-replug", True)):
            self.assertEqual((r.logs / f"{name}-usb.txt").read_text(), usb)
            self.assertEqual(json.loads((r.logs / f"{name}-uas-attach.json").read_text()),
                             {"expected_mbps": 5000, "initial_attached": initial, "attached": True})

    def test_uas_verification_failure_keeps_readback_and_usb_topology(self):
        r = self.reading("98se-present")
        r.logs.mkdir()
        info = ("Port 2, Speed 12 Mb/s, Product StoreJet, ID: uas\r\n"
                "Port 3, Speed 5000 Mb/s, Product QEMU USB MSD, ID: bot\r\n")
        for attached, reason in ((False, "attached did not read back true"),
                                 (True, "info usb did not show UAS at 5000 Mb/s")):
            with (patch.object(rig.q, "hmp", return_value=info),
                  patch.object(rig.q, "qmp", side_effect=[False, None, attached])):
                with self.assertRaisesRegex(RuntimeError, reason):
                    r.verify_uas("setup")
            proof = json.loads((r.logs / "setup-uas-attach.json").read_text())
            self.assertIs(proof["attached"], attached)
            self.assertIn(reason, r.result["uas_fixture_error"])
            self.assertIn("Speed 12 Mb/s", (r.logs / "setup-usb.txt").read_text())

    def test_2000_late_captures_uninstall_and_handback_snapshots(self):
        r = self.reading("2000-late")
        r.logs.mkdir()
        registry = "rdc-key\tSYSTEM\\CurrentControlSet\\Services\\RdcuFin\n"
        tree = ("0 | status=8 | problem=0 | HTREE\\ROOT\\0 | Root\n"
                "1 | status=8 | problem=0 | ROOT\\*PNP030B\\0 | Standard PS/2 Keyboard\n"
                "X98 tree complete\n")

        def capture(tag, recipe, **_options):
            lines = []
            for step in recipe:
                action, _, rest = step.partition(" ")
                name = rest.split(" ", 1)[0]
                if action == "state":
                    r.artifacts[name] = registry.encode("ascii")
                elif action == "exec" and name.endswith("TREE.TXT"):
                    r.artifacts[name] = tree.encode("ascii")
                    lines.append(f"X98 exit {name} 0")
            r.result["boots"][tag] = {"lines": lines}
            with patch.object(rig, "fat_root", return_value=r.artifacts):
                r.extract()

        with (patch.object(r, "boot", side_effect=capture) as boot,
              patch.object(r, "status", side_effect=lambda _, name: 4 if name == "REMOVE.TXT" else 3),
              patch.object(rig, "gate_trigger", return_value=False)):
            r.read_leg()
        phases = {c.args[0]: c.args[1] for c in boot.call_args_list}
        recipe = phases["final"]
        self.assertLess(recipe.index(r.snapshot("UB")[1]), recipe.index("cwd PKG"))
        self.assertGreater(recipe.index(r.snapshot("UR")[0]), recipe.index("log REMOVE.LOG"))
        self.assertTrue(all(line in phases["remove-retry"] for line in r.snapshot("UR2")))
        self.assertTrue(all(line in phases["uninstalled"] for line in r.snapshot("U0")))
        r.result["uas_fixture_error"] = "final: UAS fixture missing"
        r.evaluate(None)
        self.assertEqual(r.result["verdict"], "RIG")
        self.assertEqual(r.result["rig_error"], r.result["uas_fixture_error"])
        evidence = r.result["checks"]["uninstall"]["evidence"]
        for tag in ("UB", "UR", "UR2", "U0"):
            self.assertEqual((r.logs / f"{tag}REG.TXT").read_text(), registry)
            self.assertEqual((r.logs / f"{tag}TREE.TXT").read_text(), tree)
            self.assertIn(f"{tag} registry residue:\n" + registry.split('\t')[1].strip(), evidence)
        self.assertEqual(evidence.count("Standard PS/2 Keyboard"), 4)

    def test_hashes_describe_the_guest_payload_and_summary(self):
        r = self.reading("xp-present")
        r.a.package = self.work / "package"
        r.a.x98 = self.work / "source"
        r.a.probe = self.work / "tool/probe86.exe"
        r.a.tree = self.work / "tool/RDCUDEV.EXE"
        r.a.fixtures = self.work / "fixtures"
        package = {"SHA256.TXT": b"manifest", "SETUP.EXE": b"setup",
                   "nt-x86/rdcuxhci.sys": b"driver", "nt-x86/rdcuxhci.inf": b"inf"}
        source = {"tools/xhciinst/XHCIINST.EXE": b"source setup", "nt-x86/xhci98.sys": b"source driver"}
        programs = {"X98BOOT.EXE": b"probe", "XPSIGN.EXE": b"companion", "DEVTREE.EXE": b"RDCUDEV",
                    "X98HB.EXE": b"relay", "X98WORK.EXE": b"worker", "X98TREE.EXE": b"menu"}
        for folder, files in ((r.a.package, package), (r.a.x98, source),
                              (r.a.probe.parent, {"probe86.exe": programs["X98BOOT.EXE"],
                                                  "xpsign.exe": programs["XPSIGN.EXE"],
                                                  "x98hb.exe": programs["X98HB.EXE"],
                                                  "work86.exe": programs["X98WORK.EXE"],
                                                  "x98tree.exe": programs["X98TREE.EXE"],
                                                  "RDCUDEV.EXE": programs["DEVTREE.EXE"]})):
            for name, data in files.items():
                path = folder / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)
        r.stage_payload()
        self.assertEqual(r.result["hashes"], {
            group: {name: sha256(blob).hexdigest() for name, blob in files.items()}
            for group, files in (("package", package), ("xHCI98", source), ("rig", programs))
        })
        r.result["checks"] = {"uninstall": {"status": "FAIL"}}
        expected = f"package: {sha256(package['SHA256.TXT']).hexdigest()} (4 files)"
        self.assertEqual(r.result["summary"], [expected])
        self.assertEqual(rig.gate_summary(r.result), [expected])
        self.assertEqual((r.work / "host.log").read_text().splitlines(), [expected])

    def test_windows_10_native_snapshot_and_drives(self):
        r = self.reading("10x64-present")
        for name in ("X98/nt-x64/xhci98-test.cer", "PKG/nt-x64/rdcutest.cer"):
            cert = r.media / name
            cert.parent.mkdir(parents=True, exist_ok=True)
            cert.touch()
        with (patch.object(r, "boot") as boot, patch.object(r, "status", return_value=0)):
            r.signing()
        self.assertEqual(boot.call_args.kwargs, {"storage": True, "xhci": True})
        self.assertIn(r"exec N0TREE.TXT @:\DEVTREE.EXE tree", boot.call_args.args[1])
        self.assertIn("rw UAS N0", boot.call_args.args[1])

    @unittest.skipUnless(os.name == "nt", "Windows PowerShell wrapper")
    def test_only_stale_owned_inactive_runs_are_swept(self):
        # Load the wrapper functions without invoking a job.
        script = r"""
$ErrorActionPreference = 'Stop'
$ast = [System.Management.Automation.Language.Parser]::ParseFile($env:X98_WRAPPER, [ref]$null, [ref]$null)
foreach ($name in 'Assert-OrdinaryPath', 'Assert-SafeRun', 'Sweep-StaleRuns') {
    $fn = $ast.Find({ param($node) $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and
                                  $node.Name -eq $name }, $false)
    . ([scriptblock]::Create($fn.Extent.Text))
}
function Say($Text) { Write-Output $Text }
$work = $env:X98_TEST_ROOT
$target = New-Item -ItemType Directory -Path "$work\target"
foreach ($name in 'stale', 'recent', 'unowned', 'wrong-owner', 'active', 'linked') {
    $folder = New-Item -ItemType Directory -Path "$work\$name"
    if ($name -ne 'unowned') {
        $owner = if ($name -eq 'wrong-owner') { 'another-run' } else { $name }
        $marker = Join-Path $folder.FullName 'x98upg.owner'
        [IO.File]::WriteAllText($marker, $owner)
        if ($name -ne 'recent') { (Get-Item -LiteralPath $marker).CreationTimeUtc = [DateTime]::UtcNow.AddHours(-3) }
    }
    if ($name -ne 'recent') { $folder.CreationTimeUtc = [DateTime]::UtcNow.AddHours(-3) }
}
New-Item -ItemType Junction -Path "$work\linked\link" -Target $target.FullName | Out-Null
$handle = [IO.File]::Open("$work\active\x98upg.owner", 'Open', 'Write', 'None')
try { Sweep-StaleRuns $work } finally { $handle.Dispose() }
"""
        env = dict(os.environ, X98_TEST_ROOT=str(self.work), X98_WRAPPER=str(rig.HERE / "x98leg.ps1"))
        proc = subprocess.run(["powershell", "-NoProfile", "-EncodedCommand",
                               b64encode(script.encode("utf-16-le")).decode("ascii")],
                              env=env, capture_output=True, text=True)
        self.assertEqual(proc.returncode, 0, proc.stdout + proc.stderr)
        self.assertEqual({p.name for p in self.work.iterdir()},
                         {"recent", "unowned", "wrong-owner", "active", "linked", "target"})


class OfflineSeed(unittest.TestCase):
    def test_add_winini_preserves_other_sections(self):
        base = b"[windows]\r\nrun=C:\\EXIST.EXE\r\n[other]\r\nrun=other\r\n"
        expected = base.replace(b"EXIST.EXE", b"EXIST.EXE C:\\X98BOOT.EXE")
        self.assertEqual(seed.add_winini(base), expected)
        self.assertEqual(seed.add_winini(b"[windows]\r\n[other]\r\n"),
                         b"[windows]\r\nrun=C:\\X98BOOT.EXE\r\n[other]\r\n")
        self.assertEqual(seed.add_winini(b"[windows]\r\nrun=\r\n"),
                         b"[windows]\r\nrun=C:\\X98BOOT.EXE\r\n")
        for bad in (b"", expected):
            with self.assertRaises(ValueError):
                seed.add_winini(bad)

    def test_read_and_reject_fat32_fixture(self):
        with tempfile.TemporaryDirectory() as tmp:
            p = Path(tmp) / "test.img"
            # Supply the FAT32 volume that the host's formatting tools would
            # create so the reader fixture can also run without a WSL disk.
            offset, sectors = 1048576, 131072
            fat_sectors = 1024
            mbr, boot, root = bytearray(512), bytearray(512), bytearray(512)
            mbr[450] = 0x0C
            struct.pack_into("<II", mbr, 454, offset // 512, sectors)
            mbr[510:] = b"\x55\xaa"
            struct.pack_into("<HBHBH", boot, 11, 512, 1, 32, 1, 0)
            struct.pack_into("<III", boot, 32, sectors, fat_sectors, 0)
            struct.pack_into("<I", boot, 44, 2)
            boot[510:] = b"\x55\xaa"
            marker = b"X98UAS\r\n"
            root[:11] = b"UAS     TAG"
            root[11] = 0x20
            struct.pack_into("<HI", root, 26, 3, len(marker))
            with p.open("wb") as disk:
                disk.write(mbr)
                disk.truncate(offset + sectors * 512)
                disk.seek(offset)
                disk.write(boot)
                disk.seek(offset + 32 * 512)
                disk.write(struct.pack("<IIII", 0x0FFFFFF8, 0x0FFFFFFF, 0x0FFFFFFF, 0x0FFFFFFF))
                disk.seek(offset + (32 + fat_sectors) * 512)
                disk.write(root)
                disk.write(marker)
            self.assertEqual(seed.partition(p), (1048576, 67108864))
            self.assertEqual(rig.fat_root(p), {"UAS.TAG": b"X98UAS\r\n"})
            with p.open("r+b") as f:
                f.seek(1048576 + 44)
                f.write(bytes(4))
            with self.assertRaises(ValueError):
                rig.fat_root(p)

    def test_delta_preserves_binary_and_explicit_zeroes(self):
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            raw, base, overlay = (work / ("proof" + ext) for ext in (".raw", ".qcow2", ".delta"))
            raw.write_bytes(b"A" * (2 << 20))
            seed.run("qemu-img", "convert", "-O", "qcow2", str(raw), str(base))
            before = [sha256(block).digest() for block in seed.blocks(raw)]
            with raw.open("r+b") as f:
                f.write(b"\0" * 65536)
                f.write(b"\r\n\x1a\x80\xff")
            seed.write_delta("qemu-img", "qemu-io", base, raw, before, overlay, work)
            self.assertIn(b"Images are identical",
                          seed.run("qemu-img", "compare", str(raw), str(overlay)))

    def test_ntfs_partition_round_trip_preserves_other_partitions(self):
        with tempfile.TemporaryDirectory() as tmp:
            raw, part = (Path(tmp) / name for name in ("disk.raw", "part.raw"))
            raw.write_bytes(b"MBR" + b"content" + b"other partition")
            part.touch()
            seed.transfer_partition(raw, part, 3, 7)
            self.assertEqual(part.read_bytes(), b"content")
            part.write_bytes(b"new NT!")
            seed.transfer_partition(raw, part, 3, 7, write_back=True)
            self.assertEqual(raw.read_bytes(), b"MBRnew NT!other partition")

    def test_active_ntfs_partition_can_differ_from_windows_partition(self):
        with tempfile.TemporaryDirectory() as tmp:
            raw = Path(tmp) / "disk.raw"
            mbr = bytearray(8 * 512)
            mbr[510:512] = b"\x55\xaa"
            mbr[446:463:16] = b"\x80\x00"
            mbr[450:467:16] = b"\x07\x07"
            struct.pack_into("<II", mbr, 454, 1, 2)
            struct.pack_into("<II", mbr, 470, 3, 5)
            raw.write_bytes(mbr)
            self.assertEqual(seed.partition(raw, ntfs=True, active=True), (512, 1024))
            self.assertEqual(seed.partition(raw, ntfs=True), (1536, 2560))

    def test_bcd_changes_only_default_loader_advanced_options(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            fs = Mock()
            fs.case_path.return_value = "/Boot/BCD"
            fs.tool.return_value = b"mock hive"
            guid = "{2095cf61-ad6f-11f1-b9ba-9d338ad35dd7}"
            fs.hive.side_effect = [f'"Element"="{guid}"', "16000040\n",
                                   '"Element"=hex(3):01', "", '"Element"=hex(3):00']
            seed.normal_boot(fs, folder)
            edit, = [entry for entry in fs.hive.call_args_list if entry.kwargs.get("write")]
            self.assertEqual(edit.args, (folder / "BCD", rf"\Objects\{guid}\Elements\16000040",
                                         "setval 1\nElement\nhex:3:00\ncommit"))
            fs.put.assert_called_once_with(folder / "BCD", "/Boot/BCD")


class SnapshotResume(unittest.TestCase):
    """Task 11.61: a clean boot keeps the working folder; a later run resumes after it."""

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.legs = json.loads((rig.HERE / "legs.json").read_text())
        self.fixtures = self.root / "fixtures"
        self.fixtures.mkdir()
        for role in ("uas", "bot", "evidence"):
            (self.fixtures / (role + ".img")).write_bytes(role.encode())
        self.snaps = self.root / "snaps"

    def reading(self, name, **extra):
        work = self.root / f"work{len(list(self.root.glob('work*')))}"
        work.mkdir()
        args = Namespace(work=work, port=47000, qemu="qemu-system-x86_64.exe", leg=name, cd=None,
                         fixtures=self.fixtures, base=self.root / "base.qcow2", **extra)
        r = rig.Reading(args, self.legs[name])
        r.watch_lifecycle = Mock(return_value=None)
        for folder in (r.logs, r.screens, r.media):
            folder.mkdir()
        r.result["hashes"] = {"package": {"SETUP.EXE": "aa"}, "xHCI98": {}, "rig": {"X98HB.EXE": "bb"}}
        r.store = rig.resume.Store(self.snaps, r.resume_inputs({"guest": r.guest, "base_sha256": "cc"}))
        return r

    def run_boot(self, r, tag, verdict="PASS"):
        def fake(_tag, _body, _storage, _xhci, _cut):
            r.result["boots"][tag] = {"verdict": verdict, "lines": [f"X98 exit {tag}.TXT 0"]}
            (r.work / "disk.qcow2").write_bytes(f"disk after {tag}".encode())
            (r.logs / f"{tag}.TXT").write_bytes(tag.encode())
        with patch.object(r, "boot_once", side_effect=fake):
            r.boot(tag, [])

    def test_clean_boots_are_kept_and_others_are_not(self):
        r = self.reading("xp-present")
        for tag, verdict in (("source", "PASS"), ("setup", "FAIL"), ("remove-retry", "PASS"),
                             ("final", "PASS")):
            self.run_boot(r, tag, verdict)
        self.assertEqual([tag for _seq, tag, _folder in r.store.snapshots()], ["source", "final"])
        self.assertEqual(r.done, ["source", "setup", "remove-retry", "final"])

    def test_resume_restores_the_disk_and_records_and_skips_the_kept_boots(self):
        first = self.reading("xp-present")
        first.token = "tokenfromfirstrun"
        for tag in ("pnp", "source", "setup"):
            self.run_boot(first, tag)
        first.x98_dir = ""
        second = self.reading("xp-present", resume_store=self.snaps, resume_from="setup")
        inputs = second.resume_inputs({"guest": second.guest, "base_sha256": "cc"})
        with patch.object(rig.subprocess, "run") as run, patch.object(second, "extract"):
            second.resume("setup", inputs)
        rebase = run.call_args.args[0]
        self.assertEqual(rebase[1:3], ["rebase", "-u"])
        self.assertEqual(rebase[-2], str((self.root / "base.qcow2").resolve()))
        self.assertEqual((second.work / "disk.qcow2").read_bytes(), b"disk after setup")
        self.assertEqual(second.token, "tokenfromfirstrun")
        self.assertEqual(second.done, ["pnp", "source", "setup"])
        self.assertEqual(set(second.result["boots"]), {"pnp", "source", "setup"})
        self.assertEqual(second.result["resumed_from"]["tag"], "setup")
        with patch.object(second, "boot_once") as boot_once:
            second.boot("source", [])
            second.boot("setup", [])
            boot_once.assert_not_called()
            second.boot("F1", ["sleep 1"])
            boot_once.assert_called_once()

    def test_a_cold_stopped_or_forced_boot_is_not_a_stage(self):
        r = self.reading("xp-present")
        for extra in ({"cold_stop": {}}, {"shutdown_failure": {}}, {"power_cut": 60}):
            self.run_boot(r, "source")
            self.assertEqual(len(r.store.snapshots()), 1)
            shutil.rmtree(self.snaps)
            def fake(_tag, _body, _storage, _xhci, _cut, extra=extra):
                r.result["boots"]["source"] = {"verdict": "PASS", **extra}
            with patch.object(r, "boot_once", side_effect=fake):
                r.boot("source", [])
            self.assertEqual(r.store.snapshots(), [], extra)

    def test_the_wrappers_owner_marker_is_never_copied(self):
        r = self.reading("xp-present")
        (r.work / "x98upg.owner").write_text("job", encoding="ascii")
        self.run_boot(r, "source")
        record = r.store.load("source")
        self.assertNotIn("x98upg.owner", record["files"])
        self.assertIn("disk.qcow2", record["files"])

    def test_a_snapshot_is_made_from_the_inputs_as_they_were_then(self):
        r = self.reading("xp-present")
        before = rig.resume.fingerprint(r.store.inputs)
        r.result["hashes"]["rig"]["installed/RDCUTR32.EXE"] = "dd"
        self.assertEqual(rig.resume.fingerprint(r.store.inputs), before)

    def test_the_idle_start_looks_at_the_screen_early_and_late(self):
        r = self.reading("xp-single-nologon")
        ticks = iter(range(0, 100000, 40))
        proc = Mock()
        proc.poll.return_value = None
        with (patch.object(rig.q, "start_qemu", return_value=proc), patch.object(rig.q, "qmp"),
              patch.object(rig.q, "stop_qemu"), patch.object(rig.time, "sleep"),
              patch.object(rig.time, "monotonic", side_effect=lambda: next(ticks)),
              patch.object(r, "shot", side_effect=lambda name: name) as shot,
              patch.object(r, "qemu_args", return_value=[])):
            r.idle_boot("resume1", 720)
        self.assertEqual([c.args[0] for c in shot.call_args_list],
                         ["resume1-logon-screen-early", "resume1-logon-screen"])
        self.assertEqual(r.result["boots"]["resume1"]["screens"],
                         ["resume1-logon-screen-early", "resume1-logon-screen"])

    def test_the_staged_rig_carries_the_snapshot_library(self):
        suite = json.loads((rig.HERE.parent / "suite.json").read_text(encoding="ascii"))
        for name in ("rigcore/__init__.py", "rigcore/resume.py"):
            self.assertIn(name, suite["shared"])
            self.assertTrue((rig.GUESTS / name).is_file())

    def test_a_changed_base_stops_a_resume_before_it_starts(self):
        first = self.reading("xp-present")
        self.run_boot(first, "source")
        work = self.root / "resumed"
        work.mkdir()
        base = self.root / "base.qcow2"
        base.write_bytes(b"base")
        seed_file = self.root / "seed.qcow2"
        seed_file.write_bytes(b"seed")
        probe = self.root / "probe86.exe"
        probe.write_bytes(b"probe")
        receipt = {"guest": "xp", "base_sha256": "0" * 64,
                   "seed_sha256": rig.q.sha256_file(seed_file), "probe_sha256": rig.q.sha256_file(probe)}
        seed_file.with_suffix(".json").write_text(json.dumps(receipt), encoding="ascii")
        args = Namespace(work=work, port=47000, qemu="q.exe", leg="xp-present", cd=None,
                         fixtures=self.fixtures, base=base, seed=seed_file, probe=probe,
                         resume_store=self.snaps, resume_from="source", snap_dir=None)
        r = rig.Reading(args, self.legs["xp-present"])
        with patch.object(r, "stage_payload"), patch.object(r, "resume") as resumed:
            r.result["hashes"] = {"package": {}, "xHCI98": {}, "rig": {}}
            with self.assertRaisesRegex(ValueError, "base differs from startup seed receipt"):
                r.prepare()
            resumed.assert_not_called()

    def test_resume_refuses_other_inputs(self):
        first = self.reading("xp-present")
        self.run_boot(first, "source")
        second = self.reading("xp-present", resume_store=self.snaps, resume_from="source")
        second.result["hashes"]["package"] = {"SETUP.EXE": "changed"}
        inputs = second.resume_inputs({"guest": second.guest, "base_sha256": "cc"})
        with patch.object(rig.subprocess, "run") as run:
            with self.assertRaisesRegex(rig.resume.ResumeError, "hashes"):
                second.resume("source", inputs)
            run.assert_not_called()
        other_leg = self.reading("xp-late", resume_store=self.snaps, resume_from="source")
        other_leg.result["hashes"] = first.result["hashes"]
        with self.assertRaisesRegex(rig.resume.ResumeError, "leg"):
            other_leg.resume("source", other_leg.resume_inputs({"guest": other_leg.guest,
                                                               "base_sha256": "cc"}))

    def test_resume_refuses_a_stage_that_was_not_kept(self):
        first = self.reading("xp-present")
        self.run_boot(first, "source")
        second = self.reading("xp-present")
        inputs = second.resume_inputs({"guest": second.guest, "base_sha256": "cc"})
        with self.assertRaisesRegex(rig.resume.ResumeError, "no snapshot of stage final"):
            rig.Reading.resume(second, "final", inputs) if False else self.resume_from(second, "final", inputs)

    def resume_from(self, r, tag, inputs):
        r.a.resume_store = self.snaps
        with patch.object(rig.subprocess, "run"), patch.object(r, "extract"):
            r.resume(tag, inputs)

    def test_a_full_disk_does_not_fail_the_leg(self):
        r = self.reading("xp-present")
        with patch.object(r.store, "save", side_effect=OSError("disk full")):
            self.run_boot(r, "source")
        self.assertEqual(r.done, ["source"])

    def test_without_a_store_nothing_is_kept(self):
        r = self.reading("xp-present")
        r.store = None
        self.run_boot(r, "source")
        self.assertFalse(self.snaps.exists())

    def test_command_line_pairs_and_keeps_the_store_outside_the_work_folder(self):
        base = ["run_leg.py", "xp-present", "--port", "47000", "--qemu", "q.exe"]
        for flag in ("base", "package", "x98", "probe", "tree", "seed", "fixtures"):
            base += ["--" + flag, str(self.root)]
        work = self.root / "w"
        cases = (([*base, "--work", str(work), "--resume-store", str(self.snaps)], "go together"),
                 ([*base, "--work", str(work), "--resume-from", "setup"], "go together"),
                 ([*base, "--work", str(work), "--snap-dir", str(work / "inside")], "outside the work"),
                 ([*base, "--work", str(work), "--snap-keep", "0"], "at least 1"))
        for argv, message in cases:
            with self.subTest(argv=argv[-2:]):
                err = io.StringIO()
                with patch.object(sys, "argv", argv), contextlib.redirect_stderr(err):
                    with self.assertRaises(SystemExit) as caught:
                        rig.main()
                self.assertEqual(caught.exception.code, 2)
                self.assertIn(message, err.getvalue())


if __name__ == "__main__":
    unittest.main()
