"""Host-only install gate fixtures."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch
import zipfile

HERE = Path(__file__).resolve().parent
GUESTS = HERE.parent
sys.path.insert(0, str(GUESTS))
sys.path.insert(0, str(HERE))
from judge import judge_leg, rig_directory, transcript
from run_install import command_for, prepare_package
import uas_copy

LEGS = {leg["id"]: leg for leg in json.loads((HERE / "suite.json").read_text())["legs"]}
HASH = "a" * 64
MARKER = "b" * 64
CTRL = r"PCI\VEN_1B36&DEV_000D\0"
ROOT = r"USB\RDCUXHCI_ROOT_HUB\0"


def put_json(path, data):
    path.write_text(json.dumps(data), encoding="ascii")


def listing(leg):
    """A files-install block that satisfies the leg's inventory spec, as the guest prints it."""
    spec = leg["inventory"]
    out = ["R LOG-BEGIN files-install"]
    for section, names in spec.get("sections", {}).items():
        out.append("--- " + section)
        out += [(section + "\\" + name) if ":" in section else name for name in names]
    for section in spec.get("absent", {}):
        out += ["--- " + section, "File Not Found"]
    out.append("R LOG-END files-install")
    return "\n".join(out) + "\n"


class InstallTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)

    def fixture(self, name="7-x64"):
        leg = LEGS[name]
        work = self.root / "evidence"
        raw = rig_directory(work, leg)
        raw.mkdir(parents=True)
        result = dict(leg=name, schema=1, archive="release.zip", archive_sha256=HASH,
                      guest_os=leg["guest_os"], guest_arch=leg["guest_arch"],
                      install_path=leg["note"], candidate_sha256=HASH, previous_sha256=None,
                      steps={"candidate": {"sha256": HASH}, "rig": {"exit": 0}},
                      checks={"stick-readback": False}, flakes=[], result="FAIL: stale verdict")
        put_json(work / "result.json", result)
        inbox = leg["binding"] == "usbxhci"
        service = leg["binding"]
        hub = r"USB\ROOT_HUB30\0" if inbox else ROOT
        record = dict(guest=leg["profile"], boots=["install", "boot"],
                      rand_sha256=MARKER,
                      kbd_tokens={"kbd": "K000001", "kbd-updated": "K000002", "kbd-restart": "K000003"},
                      stick_readback_sha256={f"RAND{i}.BIN": MARKER for i in (1, 2, 3)})
        put_json(raw / "result.json", record)
        show = f"device {CTRL}\n  service = {service}\n  status = 00000008, problem = 0\n"
        (raw / "serial-install.log").write_text(
            "R SETUP OK\nR LOG-BEGIN ctrl-before\n" + show + "R LOG-END ctrl-before\n"
            + f"R EXIT install {0 if inbox else 3}\n"
            + listing(leg), encoding="ascii")
        lines = [
            "R PHASE 2 read-update", "R LOG-BEGIN tree-boot",
            f"2 | status=00000008 | problem=0 | {CTRL} | xHCI",
            f"3 | status=00000008 | problem=0 | {hub} | Root Hub",
            "R LOG-END tree-boot", "R LOG-BEGIN ctrl-boot", *show.splitlines(),
            "R LOG-END ctrl-boot", "R LOG-BEGIN roothub-boot",
            f"device {hub}", f"  service = {service}", "  status = 00000008, problem = 0",
            "R LOG-END roothub-boot", *(f"R CHECK {name} PASS token {token} after 5 s" for name, token in
                                      (("kbd", "K000001"), ("kbd-updated", "K000002"),
                                       ("kbd-restart", "K000003"))),
        ]
        lines += [f"R CHECK stick{i}-{op} PASS" for i in (1, 2, 3) for op in ("write", "read")]
        lines.append("R END psw")
        (raw / "serial-boot.log").write_text("\n".join(lines) + "\n", encoding="ascii")
        return leg, work, raw, record

    def test_pass_rejudges_raw_evidence(self):
        leg, work, _, _ = self.fixture()
        result = judge_leg(leg, work, HASH, None)
        self.assertEqual("PASS", result["verdict"], result)
        self.assertEqual(set(leg["required_checks"]), set(result["checks"]))
        self.assertEqual([], result["flakes"])

    def test_stick_hash_mismatch_fails(self):
        leg, work, raw, record = self.fixture()
        record["stick_readback_sha256"]["RAND2.BIN"] = "c" * 64
        put_json(raw / "result.json", record)
        result = judge_leg(leg, work, HASH, None)
        self.assertEqual("FAIL", result["verdict"], result)
        self.assertIs(result["checks"]["stick-readback"], False)

    def test_wrong_or_missing_keyboard_token_is_not_a_pass(self):
        leg, work, raw, record = self.fixture()
        boot = raw / "serial-boot.log"
        text = boot.read_text()
        boot.write_text(text.replace("token K000002", "token K999999"), encoding="ascii")
        self.assertEqual("INCOMPLETE", judge_leg(leg, work, HASH, None)["verdict"])
        boot.write_text(text.replace(" token K000001 after 5 s", ""), encoding="ascii")
        self.assertEqual("INCOMPLETE", judge_leg(leg, work, HASH, None)["verdict"])

    def test_inventory_is_required_on_every_leg(self):
        for name in ("7-x64", "10-x64"):
            leg, work, raw, _ = self.fixture(name)
            install = raw / "serial-install.log"
            text = install.read_text()
            install.write_text(text.replace("R LOG-BEGIN files-install", "R LOG-BEGIN other")
                               .replace("R LOG-END files-install", "R LOG-END other"), encoding="ascii")
            self.assertEqual("INCOMPLETE", judge_leg(leg, work, HASH, None)["verdict"], name)
            install.write_text(text.replace("c:\\rdcusb\\rdcuin64.exe\n", ""), encoding="ascii")
            self.assertEqual("FAIL", judge_leg(leg, work, HASH, None)["verdict"], name)
        shutil.rmtree(work.parent / "evidence")
        leg, work, raw, _ = self.fixture("7-x64")
        install = raw / "serial-install.log"
        install.write_text(install.read_text().replace("rdcuxhci.sys\n", ""), encoding="ascii")
        self.assertEqual("FAIL", judge_leg(leg, work, HASH, None)["verdict"])
        self.assertTrue(all("inventory" in leg["required_checks"] for leg in LEGS.values()
                            if leg["rig"] != "treefreeze"))

    def test_nine_x_keyboard_receipt_and_masked_bad_token(self):
        from judge import check_tokens
        tokens = {"kbd": "K1"}
        good = ["E0 KBD K1", "E0 CHECK kbd PASS seen"]
        self.assertIs(check_tokens(good, "E0", ("kbd",), tokens), True)
        self.assertIsNone(check_tokens(["E0 KBD K2", "E0 CHECK kbd PASS seen"], "E0", ("kbd",), tokens))
        self.assertIsNone(check_tokens(good + ["E0 CHECK kbd PASS token K9 after 5 s"], "E0", ("kbd",), tokens))

    def test_end_already_is_not_an_end(self):
        leg, work, raw, _ = self.fixture()
        boot = raw / "serial-boot.log"
        boot.write_text(boot.read_text().replace("R END psw", "R END already"), encoding="ascii")
        self.assertEqual("INCOMPLETE", judge_leg(leg, work, HASH, None)["verdict"])

    def test_inventory_path_must_sit_under_the_folder(self):
        leg, work, raw, _ = self.fixture("7-x64")
        install = raw / "serial-install.log"
        install.write_text(install.read_text().replace("c:\\rdcusb\\rdcuin64.exe", "c:\\else\\rdcuin64.exe"),
                           encoding="ascii")
        self.assertEqual("FAIL", judge_leg(leg, work, HASH, None)["verdict"])

    def test_qemu_preflight_checks_the_binary_the_rig_uses(self):
        import run_install
        from unittest import mock
        qemu = self.root / "qemu-system-x86_64.exe"
        qemu.write_bytes(b"x")
        with mock.patch("shutil.which", return_value=None):
            self.assertFalse(run_install.qemu_tools_ready(qemu))  # a site qemu_img elsewhere does not count
            (self.root / "qemu-img.exe").write_bytes(b"x")
            self.assertTrue(run_install.qemu_tools_ready(qemu))
            (self.root / "qemu-img.exe").unlink()
            with mock.patch("shutil.which", return_value="C:/tools/qemu-img.exe"):
                self.assertTrue(run_install.qemu_tools_ready(qemu))
        self.assertFalse(run_install.qemu_tools_ready(self.root / "missing.exe"))
        # A folder named qemu-img.exe is what the rig picks, so it is not a qemu-img.
        (self.root / "qemu-img.exe").mkdir()
        with mock.patch("shutil.which", return_value="C:/tools/qemu-img.exe"):
            self.assertFalse(run_install.qemu_tools_ready(qemu))

    def test_removed_end_line_is_incomplete(self):
        leg, work, raw, _ = self.fixture()
        boot = raw / "serial-boot.log"
        boot.write_text(boot.read_text().replace("R END psw", ""), encoding="ascii")
        self.assertEqual("INCOMPLETE", judge_leg(leg, work, HASH, None)["verdict"])

    def test_missing_boot_transcript_is_incomplete(self):
        leg, work, raw, _ = self.fixture()
        (raw / "serial-boot.log").unlink()
        self.assertEqual("INCOMPLETE", judge_leg(leg, work, HASH, None)["verdict"])

    def test_missing_record_is_incomplete(self):
        leg, work, raw, _ = self.fixture()
        (raw / "result.json").unlink()
        self.assertEqual("INCOMPLETE", judge_leg(leg, work, HASH, None)["verdict"])

    def test_wrong_archive_hash_is_incomplete(self):
        leg, work, _, _ = self.fixture()
        self.assertEqual("INCOMPLETE", judge_leg(leg, work, MARKER, None)["verdict"])

    def test_matrix_requires_cold_keyboard_and_rand7(self):
        leg = LEGS["vista-x86"]
        _, work, _, _ = self.fixture()
        metadata = json.loads((work / "result.json").read_text())
        metadata.update(leg=leg["id"], guest_os=leg["guest_os"], guest_arch=leg["guest_arch"],
                        install_path=leg["note"])
        put_json(work / "result.json", metadata)
        folder = rig_directory(work, leg)
        folder.mkdir(parents=True)
        put_json(folder / "result.json", dict(
            profile=leg["profile"], boots=["setup", "install", "cold"], rand_sha256=MARKER,
            kbd_tokens={"kbd": "K111111", "ckbd": "K222222"},
            stick_readback_sha256={"RAND1.BIN": MARKER, "RAND7.BIN": MARKER}))
        (folder / "serial-setup.log").write_text("E0 SETUP OK nt\n", encoding="ascii")
        (folder / "serial-install.log").write_text(
            "E0 EXIT install 3\nE0 CHECK driver-file PASS\nE0 CHECK kbd PASS token K111111 after 5 s\n",
            encoding="ascii")
        cold = folder / "serial-cold.log"
        lines = [
            "E0 PHASE 4 cold", "E0 LOG-BEGIN tree-cold",
            f"2 | status=00000008 | problem=0 | {CTRL} | xHCI",
            f"3 | status=00000008 | problem=0 | {ROOT} | Root Hub",
            "E0 LOG-END tree-cold", "E0 LOG-BEGIN pnp-cold",
            f"code=0 | service=rdcuxhci | xHCI | {CTRL}",
            f"code=0 | service=rdcuxhci | Root Hub | {ROOT}",
            "E0 LOG-END pnp-cold", "E0 CHECK ckbd PASS token K222222 after 5 s", "E0 END",
        ]
        cold.write_text("\n".join(lines) + "\n", encoding="ascii")
        result = judge_leg(leg, work, HASH, None)
        self.assertEqual("PASS", result["verdict"], result)
        cold.write_text(cold.read_text().replace("ckbd PASS token K222222", "ckbd FAIL token K222222"), encoding="ascii")
        failed = judge_leg(leg, work, HASH, None)
        self.assertEqual("FAIL", failed["verdict"], failed)
        self.assertIs(failed["checks"]["kbd"], False)

    def test_windows10_default_only_requires_healthy_inbox_binding(self):
        leg, work, raw, _ = self.fixture("10-x64")
        self.assertEqual("PASS", judge_leg(leg, work, HASH, None)["verdict"])
        serial = raw / "serial-boot.log"
        serial.write_text(serial.read_text().replace("service = usbxhci", "service = rdcuxhci"),
                          encoding="ascii")
        result = judge_leg(leg, work, HASH, None)
        self.assertEqual("FAIL", result["verdict"], result)
        self.assertIs(result["checks"]["bound-after-cold-boot"], False)

    def candidate(self):
        candidate = self.root / "signed release.zip"
        with zipfile.ZipFile(candidate, "w") as archive:
            archive.writestr("nt-x64/rdcutest.cer", b"fixture certificate")
        return candidate

    def test_package_copies_certificate_and_inventories_it(self):
        package = self.root / "package"
        prepare_package(self.candidate(), package)
        self.assertEqual((package / "nt-x64/rdcutest.cer").read_bytes(),
                         (package / "rdcutest.cer").read_bytes())
        inventory = (package / "PACKAGE.TXT").read_bytes()
        self.assertIn(b"  rdcutest.cer\r\n", inventory)
        self.assertIn(b"  nt-x64/rdcutest.cer\r\n", inventory)

    def test_plan_uses_shared_gate_engine(self):
        out = self.root / "plan"
        proc = subprocess.run(
            [sys.executable, "-B", "-I", str(HERE / "gate.py"), "plan",
             "--candidate", str(self.candidate()), "--out", str(out), "--place", "7-x64=box2,xp-x64=box2"],
            capture_output=True, text=True)
        self.assertEqual(0, proc.returncode, proc.stderr)
        plan = json.loads((out / "plan.json").read_text())
        self.assertEqual("install", plan["suite"])
        self.assertEqual(
            {"me", "me-uas", "2000sp4", "2000sp4-uas", "xp-x64", "xp-x64-uas",
             "vista-x86", "7-x64", "81-x64", "10-x64"},
            {leg["id"] for leg in plan["legs"] if leg["required"]})
        self.assertEqual({"7-x86", "10-x86", "98se-uas"},
                         {leg["id"] for leg in plan["legs"] if not leg["required"]})
        placements = {leg["id"]: leg["machine"] for leg in plan["legs"]}
        self.assertEqual("box2", placements["7-x64"])
        self.assertEqual("box2", placements["xp-x64-uas"])
        for base in ("me", "2000sp4", "xp-x64"):
            self.assertEqual(placements[base], placements[base + "-uas"])

    def test_uas_host_hash_reads_the_fat32_copy(self):
        data = bytes(range(256)) * (uas_copy.COPY_BYTES // 256)
        target = self.root / "private.qcow2"

        def check_raw_conversion(command, **kwargs):
            raw = Path(command[-2])
            self.assertEqual(hashlib.sha256(data).hexdigest(), uas_copy.fat32_copy_hash(raw))
            self.assertFalse(target.exists())

        with patch.object(uas_copy.subprocess, "run", side_effect=check_raw_conversion):
            uas_copy.load_disk.create("unused-qemu-img", target, {"UAS64.BIN": data})

    def test_uas_install_variants_use_the_base_rigs(self):
        site = {"bases": str(self.root), "qemu": str(self.root / "qemu"),
                "tools": {"install-e0cm": "E0CM.EXE", "install-rdcudev": "dev"}}
        for base in ("me", "2000sp4", "xp-x64"):
            with self.subTest(base=base):
                args = self.root, self.root, site, 5900, self.root / "candidate.zip"
                variant = command_for(LEGS[base + "-uas"], *args)
                original = command_for(LEGS[base], *args)
                self.assertEqual((original[0] + ["--uas-copy"], *original[1:]), variant)

    def test_transcript_reads_ascii_and_utf16_receipts(self):
        serial = self.root / "serial.log"
        check = "R CHECK uas-copy PASS 67108864"
        for encoding, bom in (("utf-16-le", b""), ("utf-16-le", b"\xff\xfe"),
                              ("utf-16-be", b"\xfe\xff")):
            with self.subTest(encoding=encoding, bom=bom):
                serial.write_bytes(b"R SETUP OK\r\n" + bom + (check + "\r\n").encode(encoding)
                                   + b"R END psw\r\nR partial")
                self.assertEqual(["R SETUP OK", check, "R END psw"], transcript(serial))

    def test_uas_copy_probes_only_ready_drives(self):
        script = (HERE / "UASCOPY.VBS").read_text(encoding="ascii")
        self.assertRegex(script, r'If drive\.IsReady Then\n'
                                 r'\s+If fso\.FileExists\(drive\.DriveLetter & ":\\UASGATE\.ID"\) Then [^\n]+\n'
                                 r'\s+End If')

    def test_uas_copy_needs_cold_boot_superspeed_and_host_hash(self):
        for name, encoding in (("2000sp4-uas", "ascii"), ("xp-x64-uas", "ascii"),
                               ("xp-x64-uas", "utf-16-le")):
            with self.subTest(name=name, encoding=encoding):
                leg, work, raw, record = self.fixture(name)
                serial = raw / "serial-boot.log"
                with serial.open("ab") as log:
                    log.write("R CHECK uas-copy PASS 67108864\r\n".encode(encoding))
                (raw / "uas-boot.txt").write_text("boot", encoding="ascii")
                usb = raw / "uas-usb.txt"
                usb.write_text("Device 0.0, Port 2, Speed 5000 Mb/s, ID: installuas\n", encoding="ascii")
                receipt = record["uas_copy"] = dict(bytes=64 << 20, rand_sha256=MARKER,
                                                    stick_readback_sha256={"UAS64.BIN": MARKER})
                put_json(raw / "result.json", record)
                outcome = judge_leg(leg, work, HASH, None)
                self.assertEqual("PASS", outcome["verdict"], outcome)
                self.assertIs(outcome["checks"]["uas-copy"], True)
                usb.write_text(usb.read_text().replace("5000", "480"), encoding="ascii")
                self.assertEqual("FAIL", judge_leg(leg, work, HASH, None)["verdict"])
                usb.write_text(usb.read_text().replace("480", "5000"), encoding="ascii")
                receipt["stick_readback_sha256"]["UAS64.BIN"] = HASH
                put_json(raw / "result.json", record)
                self.assertEqual("FAIL", judge_leg(leg, work, HASH, None)["verdict"])
                shutil.rmtree(work)

    def test_uas_guest_pass_requires_readable_copy(self):
        leg, work, raw, record = self.fixture("2000sp4-uas")
        serial = raw / "serial-boot.log"
        without_pass = serial.read_text()
        (raw / "uas-boot.txt").write_text("boot", encoding="ascii")
        (raw / "uas-usb.txt").write_text("Device 0.0, Port 2, Speed 5000 Mb/s, ID: installuas\n",
                                         encoding="ascii")

        disk = uas_copy.load_disk
        rig = SimpleNamespace(qimg="unused-qemu-img", uas_disk=self.root / "readback.qcow2",
                              uas_source=self.root / "source.bin")
        with rig.uas_source.open("wb") as source:
            source.truncate(uas_copy.COPY_BYTES)
        for fault in ("missing file", "wrong size", "truncated chain", "invalid partition", "invalid chain"):
            with self.subTest(fault=fault):
                name = "UASGATE.ID" if fault == "missing file" else "UAS64.BIN"
                small_disk = disk.DATA_START + 2 * disk.SPC

                def stage_raw(command, **kwargs):
                    shutil.copyfile(command[-2], rig.uas_disk.with_suffix(".raw"))

                with (patch.object(disk, "DISK_SECTORS", small_disk),
                      patch.object(uas_copy.subprocess, "run", side_effect=stage_raw)):
                    disk.create(rig.qimg, self.root / "fixture.qcow2", {name: b"copy"})

                with rig.uas_disk.with_suffix(".raw").open("r+b") as image:
                    if fault in ("truncated chain", "invalid chain"):
                        image.seek(disk.DATA_START * disk.SECTOR + 28)
                        image.write(struct.pack("<I", uas_copy.COPY_BYTES))
                    if fault == "invalid partition":
                        image.seek(450)
                        image.write(b"\x00")
                    if fault == "invalid chain":
                        image.seek((disk.START + disk.RESERVED) * disk.SECTOR + 3 * 4)
                        image.write(struct.pack("<I", 3))

                with patch.object(uas_copy.subprocess, "run"):
                    record["uas_copy"] = uas_copy.readback(rig)
                put_json(raw / "result.json", record)
                serial.write_text(without_pass + "R CHECK uas-copy PASS 67108864\n", encoding="ascii")
                outcome = judge_leg(leg, work, HASH, None)
                self.assertEqual("FAIL", outcome["verdict"], outcome)
                self.assertIs(outcome["checks"]["uas-copy"], False)

                serial.write_text(without_pass, encoding="ascii")
                outcome = judge_leg(leg, work, HASH, None)
                self.assertEqual("INCOMPLETE", outcome["verdict"], outcome)
                self.assertIsNone(outcome["checks"]["uas-copy"])

        del record["uas_copy"]
        put_json(raw / "result.json", record)
        serial.write_text(without_pass + "R CHECK uas-copy PASS 67108864\n", encoding="ascii")
        self.assertIs(judge_leg(leg, work, HASH, None)["checks"]["uas-copy"], False)

    def test_wrapper_dry_run_uses_staged_paths(self):
        powershell = shutil.which("powershell") or shutil.which("pwsh")
        if not powershell:
            self.skipTest("PowerShell unavailable")
        sys.path.insert(0, str(GUESTS / "gate"))
        self.addCleanup(sys.path.remove, str(GUESTS / "gate"))
        from gate import make_plan, parser, stage_machine
        # Stage through the real engine, with transfers and QEMU unused.
        candidate = self.candidate()
        args = parser().parse_args(
            ["submit", "--candidate", str(candidate), "--candidate-commit", "1" * 40,
             "--unsigned-payload", str(candidate), "--out", str(self.root / "plan"),
             "--site", str(self.root / "site.json"), "--queue", str(self.root / "queue"),
             "--round", "install-test", "--legs", "vista-x86,10-x64,98se-uas",
             "--place", "98se-uas=local"])
        suite = json.loads((HERE / "suite.json").read_text())
        plan = make_plan(suite, args)
        config = dict(queue_machine="fixture", stage_root=str(self.root / "stage"),
                      python=sys.executable, bases=str(self.root / "fixture bases"),
                      qemu=str(self.root / "fixture qemu"),
                      tools={"install-e0cm": str(self.root / "tools/E0CM.EXE"),
                             "install-rdcudev": str(self.root / "tools"),
                             "install-uas-assets": str(self.root / "tree assets")})
        stage = Path(stage_machine(HERE, suite, args, plan, "local", config)["local_path"])
        env = dict(os.environ, GUESTQ_MACHINE="fixture", GUESTQ_ID="install-test.fixture.job",
                   GUESTQ_PORTBASE="48900")
        cases = {
            "vista-x86": (stage / "guests/matrix/run_matrix.py", "--flavour release",
                          self.root / "fixture bases/vista-base.qcow2"),
            "10-x64": (stage / "guests/installer/inst_run.py", "--name default --short",
                       self.root / "fixture bases/win10-x64-base.qcow2"),
            "98se-uas": (stage / "guests/treefreeze", stage / "inputs/candidate.zip",
                         self.root / "tree assets"),
        }
        for leg, needles in cases.items():
            with self.subTest(leg=leg):
                proc = subprocess.run(
                    [powershell, "-NoProfile", "-File",
                     str(stage / "suite/leg.ps1"), leg, "-DryRun"],
                    env=env, capture_output=True, text=True)
                self.assertEqual(0, proc.returncode, proc.stdout + proc.stderr)
                self.assertRegex(proc.stdout, r"exit 0; end \d{2}:\d{2}:\d{2}; seconds \d+")
                for needle in (*needles, self.root / "fixture qemu/qemu-system-x86_64.exe"):
                    self.assertIn(str(needle), proc.stdout)
        self.assertEqual([], list((stage / "runs").iterdir()))
        for rig, options in (("matrix/run_matrix.py", ["one"]), ("installer/inst_run.py", [])):
            proc = subprocess.run(
                [sys.executable, "-B", "-I", str(stage / "guests" / rig), *options, "--help"],
                capture_output=True, text=True)
            self.assertEqual(0, proc.returncode, proc.stderr)


if __name__ == "__main__":
    unittest.main()
