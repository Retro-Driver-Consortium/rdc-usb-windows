"""Host-only upgrade gate evidence and mutation tests."""
import base64
from functools import partial
import contextlib
import importlib.util
import io
from itertools import product
import json
from dataclasses import replace
import ntpath
import os
from pathlib import Path
import shutil
import socket
import subprocess
import sys
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import DEFAULT, Mock, call, patch
import zipfile

HERE = Path(__file__).resolve().parent
FIXTURES = HERE / "fixtures"
sys.path.insert(0, str(HERE))
import judge
import judge_x98
import run_leg
import x98_bridge
from inf_media import projected_matches
from legs_x98 import PREMISE
from make_newmodel_previous import make_previous
from package_input import Package, certificate_thumbprint, digest, file_sha, plan_warnings
from profiles import (NEW_MODEL, NEW_MODEL_FLAG, disks, drivers, new_model_enabled,
                      previous_bindings, previous_route, replacement_files, serial_port_image,
                      setup_options, HOSTED_SERIAL_PORT_IMAGE, SERIAL_PORT_IMAGE,
                      XP_SERIAL_CHILD, xp_serial_split)
from wizard import XPWatcher
from suite_load import load_suite

sys.path.append(str(HERE.parent / "stress"))
from pngread import read_png

CASES = json.loads((FIXTURES / "cases.json").read_text(encoding="ascii"))
PICO_MODELS = (b"[Models]\r\n%Pico%=RDCUSER,USB\\VID_2E8A&PID_000A\r\n"
               b'[Strings]\r\nPico="Raspberry Pi Pico SDK serial (RDC)"\r\n')


def patch_guest_input():
    return patch.multiple(run_leg.q, send_chord=DEFAULT, send_text=DEFAULT,
                          console_chord=DEFAULT, console_keys=DEFAULT, console_text=DEFAULT)


def write(path, text):
    path.write_bytes(text.replace("\r\n", "\n").replace("\n", "\r\n").encode("ascii"))


def make_archive(path, rows, version, include_cert, same_image=False, qemu_image=False,
                 mixed_image=False, *, inf_overrides=None):
    manifest = []
    files = {}
    if include_cert:
        files["usbdrv/rdc-usb-function-drivers.cer"] = b"synthetic public certificate"
    with zipfile.ZipFile(path, "w") as archive:
        for row in rows:
            if row.inf:
                files[row.inf] = f"[Version]\r\nDriverVer=01/01/2000,{version}\r\n".encode("ascii")
                if row == XP_SERIAL_CHILD:
                    files[row.inf] += b"Class=Ports\r\n"
                if row.role == "serial" and row.inf.endswith("/rdcuser2.inf"):
                    klass = b"MultiPortSerial" if XP_SERIAL_CHILD in rows else b"Ports"
                    files[row.inf] += b"Class=" + klass + b"\r\n"
                if row.role in ("uas", "uas-bridge") and "98-me/" in row.inf:
                    files[row.inf] = (FIXTURES / "9x-media.inf").read_bytes().replace(
                        b"VERSION", f"01/01/2000,{version}".encode("ascii"))
            if row.image:
                files[row.image] = f"synthetic image {row.image} {'1.0.0.0' if same_image else version}".encode("ascii")
        if inf_overrides:
            files.update(inf_overrides)
        if qemu_image or mixed_image:
            files[rows[0].image] += b"RDCUXHCI_FLAVOUR_QEMU\0"
        if mixed_image:
            files[rows[0].image] += b"RDCUXHCI_FLAVOUR_RELEASE\0"
        for name, data in sorted(files.items()):
            archive.writestr(name, data)
            manifest.append(f"{digest(data)}  {name}\r\n")
        archive.writestr("SHA256.TXT", "".join(manifest))
    return files


def legacy_uas(row):
    if row.role in ("uas", "uas-bridge") and row.inf:
        return replace(row, inf="usbdrv/uas/" + row.inf, image="usbdrv/uas/" + row.image)
    return row


def model(root, leg, mutation, *, legacy_previous=False, candidate_infs=None):
    mutation, _, paired_fault = mutation.partition("+")
    root.mkdir()
    logs = root / "logs"
    logs.mkdir()
    name = leg["id"]
    rows = drivers(name)
    prev, cand = root / "previous.zip", root / "candidate.zip"
    old_rows = [legacy_uas(row) for row in rows] if legacy_previous else rows
    previous_version = "0.1.9.0" if name == "xp-upg" and mutation == "same-files" else "1.0.0.0"
    files_a = make_archive(prev, old_rows, previous_version, name == "7x64-uas")
    xp_serial = name == "xp-upg" and mutation != "same-files"
    final_rows = rows + [XP_SERIAL_CHILD] if xp_serial and mutation != "xp-serial-missing-inf" else rows
    # The candidate carries no game pad driver (design record 0288).
    carried = [row for row in final_rows if row.role != "gamepad"]
    files_b = make_archive(cand, carried, previous_version if mutation == "same-files" else "2.0.0.0",
                           name == "7x64-uas", same_image=mutation == "same-image",
                           qemu_image=mutation.startswith("qemu-"), mixed_image=mutation == "mixed-flavours",
                           inf_overrides=candidate_infs)
    candidate, previous = file_sha(cand), file_sha(prev)
    for phase, label in (("previous", "PREV"), ("candidate", "CAND")):
        code = 2 if (mutation, phase) in (("previous-fails", "previous"), ("setup-fails", "candidate")) else 3
        write(root / f"serial-{phase}.log", f"UPG exit {label}.OUT {code}\nUPG done fixture-{phase}\n")
        folder = r"C:\RDC USB" if mutation == "projected-short" else r"C:\RDCUSB"
        write(logs / (label + ".LOG"), f"Install folder: {folder} (/to)\n" +
              (FIXTURES / "setup-exit.txt").read_text(encoding="ascii"))
        if mutation == "projected-short":
            write(logs / (label + ".DIR"), folder + "\n" + r"C:\RDCUSB~1" + "\n")
    if mutation.startswith("qemu-"):
        write(root / "serial-candidate.log", "UPG exit CAND.OUT 1\nUPG done fixture-candidate\n")
        if mutation == "qemu-rejected":
            shutil.copyfile(FIXTURES / "qemu-setup-refusal.txt", logs / "CAND.LOG")
    final = (FIXTURES / "serial-final.txt").read_text(encoding="ascii")
    if name == "7x64-uas":
        thumb = certificate_thumbprint(files_b["usbdrv/rdc-usb-function-drivers.cer"])
        if mutation == "fd-wrong":
            thumb = "0" * 40
        write(logs / "TESTMODE.TXT", "testsigning  Yes\n")
        for artifact in ("FDROOT.TXT", "FDPUB.TXT"):
            write(logs / artifact, f"Cert Hash(sha1): {thumb}\n")
        final += "".join(f"UPG exit {artifact} 0\n" for artifact in
                         ("TESTMODE.TXT", "FDROOT.TXT", "FDPUB.TXT"))
    if xp_serial:
        parent = next(row.instance for row in rows if row.role == "serial") + r"\fixture"
        child = XP_SERIAL_CHILD.instance + r"\fixture"
        final += (FIXTURES / "xp-serial-final.txt").read_text(encoding="ascii").format(parent=parent, child=child)
        write(root / "serial-uninstall.log", "UPG exit REMOVE.OUT 3\n")
        write(logs / "REMOVE.LOG",
              "The staged oem2.inf (rdcuserc.inf) is left: Windows did not uninstall it (error "
              "0xE000023D); a device may be installed from it.\nexit 3\n")
    write(root / "serial-final.log", final)
    write(root / "serial-baseline.log", "UPG done fixture-baseline\n")
    write(root / "keyboard.txt", "abcdefghijkl\n")
    challenge = b"x" * 65536
    (root / "challenge.bin").write_bytes(challenge)
    c_lines = []
    for role in disks(name):
        c_lines.append(f"{role}\t{'G' if role == 'uas' else 'F'}\t1\n")
        (logs / ("C" + role[0].upper() + ".BIN")).write_bytes(challenge)
    write(logs / "CDISK.TXT", "".join(c_lines))
    for tag, files, bound_rows in (("A", files_a, old_rows), ("B", files_b, final_rows)):
        records = []
        for index, row in enumerate(bound_rows):
            if tag == "A" and mutation == "previous-unbound":
                continue
            service = row.service
            if tag == "B" and mutation == "rdcuas" and row.role == "uas":
                service = "rdcuas"
            instance = row.instance + "\\fixture"
            inf, sysfile = f"{tag}{index:06X}.I", f"{tag}{index:06X}.S"
            if tag == "B" and row.role == "gamepad":
                files = {**files, row.inf: files_a[row.inf], row.image: files_a[row.image]}
            data = files.get(row.inf, b"synthetic in-box INF")
            if tag == "B" and mutation == "old-bridge-inf" and row.role == "uas-bridge":
                data = files_a[row.inf]
            if mutation.startswith("projected") and b"1=%Disk1%,,," in data:
                folder = (r"C:\RDCUSB~1" if mutation == "projected-short"
                          else r"C:\RDCUSB-OUT" if tag == "B" and mutation == "projected-outside"
                          else r"C:\RDCUSB")
                media = folder + "\\" + row.inf.rpartition("/")[0].replace("/", "\\")
                data = data.replace(b"1=%Disk1%,,,", f'1=%Disk1%,,,"{media}"'.encode("ascii"))
                if tag == "B" and mutation == "projected-edited":
                    data = data.replace(b"UAS disk", b"UAS risk")
            (logs / inf).write_bytes(data)
            image = r"C:\WINDOWS\SYSTEM32\DRIVERS\\" + service + ".sys"
            data = files.get(row.image, b"synthetic in-box image")
            if row.image.endswith(".pdr"):
                image = r"C:\WINDOWS\SYSTEM\IOSUBSYS\\" + service + ".pdr"
            if tag == "A" and mutation == "previous-image" and row.role == "controller":
                data = b"unexpected previous image"
            if tag == "B" and ((mutation == "old-image" and row.role == "controller") or
                               (mutation == "old-bridge" and row.role == "uas-bridge")):
                data = files_a[row.image]
            if tag == "B" and mutation == "pad-changed" and row.role == "gamepad":
                data = b"a game pad image the run changed"
            (logs / sysfile).write_bytes(data)
            inf_path = r"C:\WINDOWS\INF\OEM2.INF" if row == XP_SERIAL_CHILD else r"C:\WINDOWS\INF\OEM1.INF"
            records.append("\t".join(["node", instance, "1", "00000008", "0", service,
                                      inf_path, image, inf, sysfile]))
            if tag == "B" and mutation.startswith("projected") and row.role == "uas":
                stale_inf = "B000099.I"
                stale_data = (logs / inf).read_bytes()
                if mutation == "projected-stale":
                    stale_data = stale_data.replace(b"UAS disk", b"UAS risk")
                (logs / stale_inf).write_bytes(stale_data)
                records.append("\t".join(["node", instance + "-stale", "0", "0", "0", service,
                                          r"C:\WINDOWS\INF\OEM2.INF", image, stale_inf, sysfile]))
        if tag == "B" and mutation == "old-service":
            records.append("node\tUSB\\VID_1234&PID_5678\\stale\t0\t0\t0\txhciuas\t\t\t\t")
        write(logs / (tag + "NODE.TXT"), "\n".join([*records, "complete", ""]))
        disk_lines = []
        for role in disks(name):
            absent = tag == "B" and mutation == "no-letter" and role == "uas"
            changed = tag == "B" and mutation == "changed-letter" and role == "uas"
            letter = "-" if absent else "H" if changed else "G" if role == "uas" else "F"
            disk_lines.append(f"{role}\t{letter}\t{int(not absent)}\n")
            if not absent:
                guest = (logs / (tag + role[0].upper() + ".BIN"))
                bad_readback = tag == "B" and "bad-readback" in (mutation, paired_fault)
                guest.write_bytes(b"wrong" if bad_readback else challenge)
                (root / f"{tag}-{role}-disk.bin").write_bytes(challenge)
        write(logs / (tag + "DISK.TXT"), "".join(disk_lines))
    write(root / "final-uas.log", "usb_uas_command fixture read\n")
    write(logs / "CWIN.TXT", "")
    for tag in "CB":
        write(logs / (tag + "PFRO.REG"), nt_export([]))
    write(logs / "BWIN.TXT", "")
    write(logs / "BNOUS.TXT", "1 0\n" if mutation == "rdcuas-idle" else "0 0\n")
    if mutation == "pending":
        shutil.copyfile(FIXTURES / "wininit-pending.txt", logs / "BWIN.TXT")
    if mutation in ("missing", "previous-unread"):
        (logs / ("BNODE.TXT" if mutation == "missing" else "ANODE.TXT")).unlink()
    if mutation == "previous-archive":
        prev.write_bytes(b"wrong archive")
    result = dict(leg=name, schema=1, checks=dict.fromkeys(leg["required_checks"], True),
                  candidate_sha256=candidate, previous_sha256=previous, flakes=[], rig_error=None)
    if mutation in ("previous-hash", "candidate-hash"):
        result[mutation.removesuffix("-hash") + "_sha256"] = "0" * 64
    if mutation == "rig":
        result["rig_error"] = "fixture rig error"
    if mutation == "runner-false":
        result["checks"]["devices-work-after"] = False
    if mutation in ("flake", "flake-unproved", "flake-halted"):
        result["flakes"] = ["FLAKE-0031 final shutdown stall"]
    if mutation in ("flake", "flake-halted"):
        write(root / "final-shutdown.txt", "0010 c000a880 1 0 0\n0010 c000a881 1 0 0\n0010 c000a882 1 0 0\n")
        (root / "final-shutdown.png").write_bytes(b"\x89PNG\r\n\x1a\n")
        for index in range(3):
            hlt = int(mutation == "flake-halted" and index == 0)
            write(root / f"final-regs-{index}.txt", f"CS =0010 EIP=c000a88{index} CR0=1 CPL=0 HLT={hlt}\n")
    write(root / "result.json", json.dumps(result) + "\n")
    return candidate, previous


def nt_export(pairs):
    """A regedit export of the Session Manager key with these queued pairs."""
    text = ('Windows Registry Editor Version 5.00\n\n'
            '[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Control\\Session Manager]\n')
    if pairs:
        data = "".join(f"{source}\0{target}\0" for source, target in pairs) + "\0"
        codes = [f"{byte:02x}" for byte in data.encode("utf-16-le")]
        rows = [",".join(codes[at:at + 20]) for at in range(0, len(codes), 20)]
        text += '"PendingFileRenameOperations"=hex(7):' + ",\\\n  ".join(rows) + "\n"
    return text + "\n"


def altered(path, old, new):
    source = (HERE / "judge.py").read_text(encoding="ascii")
    if source.count(old) != 1:
        raise ValueError(f"mutation must match once: {old}")
    path.write_text(source.replace(old, new), encoding="ascii")
    spec = importlib.util.spec_from_file_location(path.stem, path)
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    try:
        spec.loader.exec_module(module)
    finally:
        sys.modules.pop(spec.name)
    return module


class UpgradeTest(unittest.TestCase):
    def test_native_serial_port_evidence(self):
        logs = self.root / "logs"
        logs.mkdir(exist_ok=True)
        image = b"candidate serial port image"
        package = SimpleNamespace(inventory={path: digest(image) for path in
                                             (SERIAL_PORT_IMAGE, HOSTED_SERIAL_PORT_IMAGE)})
        for leg in ("98se-upg", "me-upg", "98fe-upg", "95rtm-upg", "95osr2-upg"):
            with self.subTest(leg=leg):
                self.assertNotIn(SERIAL_PORT_IMAGE, replacement_files(leg))
                expected = HOSTED_SERIAL_PORT_IMAGE if leg.startswith("95") else SERIAL_PORT_IMAGE
                self.assertEqual(serial_port_image(leg, package), expected)
        self.assertIsNone(serial_port_image("98se-upg", SimpleNamespace(inventory={})))
        self.assertIsNone(judge.serial_port_bound(self.root, digest(image)))
        write(logs / "SERPORT.REG",
              'REGEDIT4\n\n[HKEY_LOCAL_MACHINE\\Enum\\RDCUSER\\PORT\\0000]\n"Driver"="Ports\\\\0001"\n')
        write(logs / "SERCLASS.REG",
              'REGEDIT4\n\n[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\Ports\\0001]\n'
              '"DevLoader"="*vcomm"\n"PortDriver"="rdcusrpd.vxd"\n')
        (logs / "RDCUSRPD.VXD").write_bytes(image)
        self.assertIs(judge.serial_port_bound(self.root, digest(image)), True)
        self.assertIs(judge.serial_port_bound(self.root, digest(b"foreign image")), False)
        self.assertIsNone(judge.serial_port_removed(self.root))
        write(self.root / "serial-uninstall.log", "UPG exit REMOVE.OUT 3\n")
        write(logs / "REMOVE.LOG", "exit 3\n")
        write(self.root / "serial-uninstalled.log", "UPG exit SERGONE.TXT 1\n")
        self.assertIs(judge.serial_port_removed(self.root), False)
        write(self.root / "serial-uninstalled.log", "UPG exit SERGONE.TXT 0\n")
        self.assertIs(judge.serial_port_removed(self.root), True)

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        suite = load_suite(HERE)
        self.legs = {leg["id"]: leg for leg in suite["legs"]}

    def case(self, index, module=judge):
        label, leg, fault, _ = CASES[index]
        spec = self.legs[leg]
        root = self.root / f"fixture-{index}"
        candidate, previous = model(root, spec, fault)
        return module.judge_leg(spec, root, candidate, previous)

    def test_retained_game_pad(self):
        for leg in ("98se-upg", "xp-upg"):
            for mutation, expected in (("pass", True), ("pad-changed", False)):
                with self.subTest(leg=leg, mutation=mutation):
                    root = self.root / f"pad-{leg}-{mutation}"
                    candidate, previous = model(root, self.legs[leg], mutation)
                    with Package(root / "previous.zip") as old, Package(root / "candidate.zip") as new:
                        checks = judge.assess(self.legs[leg], root, old, new, notes=[])
                    self.assertIs(checks["old-drivers-replaced"], expected)

    def test_retained_game_pad_is_no_change_and_may_not_be_queued(self):
        from package_input import unchanged_files
        rows = drivers("98se-upg")
        carried = [row for row in rows if row.role != "gamepad"]
        one, two = self.root / "one.zip", self.root / "two.zip"
        make_archive(one, rows, "1.0.0.0", False)
        make_archive(two, carried, "1.0.0.0", False)
        with Package(one) as old, Package(two) as new:
            self.assertTrue(unchanged_files(replacement_files("98se-upg", old), old.inventory, new.inventory))
        root = self.root / "queued"
        model(root, self.legs["98se-upg"], "pass")
        write(root / "logs" / "BWIN.TXT", "[rename]\nC:\\WINDOWS\\SYSTEM32\\DRIVERS\\rdcupad.sys=X\n")
        with Package(root / "previous.zip") as old, Package(root / "candidate.zip") as new:
            checks = judge.assess(self.legs["98se-upg"], root, old, new, notes=[])
        self.assertIs(checks["old-drivers-replaced"], False)
        write(root / "logs" / "BWIN.TXT", "")
        write(root / "logs" / "CWIN.TXT", "[rename]\nNUL=C:\\WINDOWS\\SYSTEM32\\DRIVERS\\RDCUPAD.SYS\n")
        with Package(root / "previous.zip") as old, Package(root / "candidate.zip") as new:
            checks = judge.assess(self.legs["98se-upg"], root, old, new, notes=[])
        self.assertIs(checks["old-drivers-replaced"], False)
        # Another file whose name only begins as the driver's does.
        write(root / "logs" / "CWIN.TXT", "[rename]\nNUL=C:\\WINDOWS\\SYSTEM32\\DRIVERS\\RDCUPAD.SYS.BAK\n")
        with Package(root / "previous.zip") as old, Package(root / "candidate.zip") as new:
            checks = judge.assess(self.legs["98se-upg"], root, old, new, notes=[])
        self.assertIs(checks["old-drivers-replaced"], True)
        # A part of the pad set is not a package without the driver.
        part = self.root / "part"
        model(part, self.legs["xp-upg"], "pass")
        make_archive(part / "candidate.zip",
                     [row for row in drivers("xp-upg") if row.role != "gamepad"] + [XP_SERIAL_CHILD], "2.0.0.0",
                     False, inf_overrides={"usbdrv/gamepad/nt-x86/rdcupad2.inf": b"[Version]\r\n"})
        with Package(part / "previous.zip") as old, Package(part / "candidate.zip") as new:
            checks = judge.assess(self.legs["xp-upg"], part, old, new, notes=[])
        self.assertIs(checks["old-drivers-replaced"], False)

    def test_nt_queued_driver_removal_or_replacement_is_red(self):
        drivers_dir = "\\??\\C:\\WINDOWS\\system32\\drivers\\"
        temporary = "\\??\\C:\\WINDOWS\\system32\\drivers\\SET1.tmp"
        for label, log, pairs, expected in (
                ("nothing queued", "BPFRO.REG", [], True),
                ("another file", "BPFRO.REG", [("\\??\\C:\\TEMP\\a.dll", "")], True),
                ("pad removal after Setup", "CPFRO.REG", [(drivers_dir + "rdcupad.sys", "")], False),
                ("pad removal after the restart", "BPFRO.REG", [(drivers_dir + "rdcupad.sys", "")], False),
                ("pad replacement after Setup", "CPFRO.REG", [(temporary, "!" + drivers_dir + "rdcupad.sys")], False),
                ("serial replacement pending a restart", "CPFRO.REG",
                 [(temporary, "!" + drivers_dir + "rdcuser.sys")], True),
                ("serial replacement still queued", "BPFRO.REG",
                 [(temporary, "!" + drivers_dir + "rdcuser.sys")], False),
                ("serial removal after Setup", "CPFRO.REG", [(drivers_dir + "rdcuser.sys", "")], False),
                ("serial renamed away after Setup", "CPFRO.REG",
                 [(drivers_dir + "rdcuser.sys", drivers_dir + "rdcuser.old")], False),
                ("replaced from a staged file of the same name", "CPFRO.REG",
                 [("\\??\\C:\\Drivers\\rdcuser.sys", "!" + drivers_dir + "rdcuser.sys")], True),
                ("not read", "BPFRO.REG", None, None)):
            with self.subTest(label):
                root = self.root / label.replace(" ", "-")
                candidate, previous = model(root, self.legs["xp-upg"], "pass")
                if pairs is None:
                    (root / "logs" / log).unlink()
                else:
                    write(root / "logs" / log, nt_export(pairs))
                with Package(root / "previous.zip") as old, Package(root / "candidate.zip") as new:
                    checks = judge.assess(self.legs["xp-upg"], root, old, new, notes=[])
                self.assertIs(checks["old-drivers-replaced"], expected)
        empty = self.root / "empty.reg"
        write(empty, nt_export([]).rstrip("\n") + '\n"PendingFileRenameOperations"=hex(7):00,00\n\n')
        self.assertEqual(judge.nt_pending(empty), [])
        whole = nt_export([(drivers_dir + "rdcupad.sys", "")])
        for label, text in (("cut off in the value", whole[:-20]),
                            ("cut off after a whole line", whole[:whole.rindex(",\\\n") + 1]),
                            ("cut off before the value", nt_export([]).rstrip("\n") + "\n"),
                            ("odd bytes", nt_export([]).rstrip("\n") +
                             '\n"PendingFileRenameOperations"=hex(7):41,00,00\n\n')):
            with self.subTest(label):
                path = self.root / "export.reg"
                write(path, text)
                self.assertIsNone(judge.nt_pending(path))

    def test_write_preserves_existing_crlf(self):
        path = self.root / "serial.log"
        write(path, "UPG probe 2\r\nUPG done marker\n")
        self.assertEqual(path.read_bytes(), b"UPG probe 2\r\nUPG done marker\r\n")

    def test_make_newmodel_previous(self):
        source = self.root / "source.zip"
        output = self.root / "previous.zip"
        name = "USBDRV/serial/98-me/rdcuser9.inf"
        unrelated = b"\x00\xff\r\n"
        manifest_name = name.replace("/", "\\")
        inf = (b"; Pico model\r\n[Models]\r\n%Uno%=RDCUSER,USB\\VID_2341&PID_0043\r\n"
               b"%Pico%=RDCUSER,USB\\VID_2E8A&PID_000A\r\n"
               b"%Alias%=RDCUSER,usb\\vid_2e8a&pid_000a\r\n"
               b'[Strings]\r\nPico="Raspberry Pi Pico SDK serial (RDC)"\r\nUno="Uno"\r\n')
        expected = b'[Models]\r\n%Uno%=RDCUSER,USB\\VID_2341&PID_0043\r\n[Strings]\r\nUno="Uno"\r\n'
        first = f"{digest(inf)}  {manifest_name}\r\n"
        rest = f"{digest(unrelated).upper()}  Other.bin"
        with zipfile.ZipFile(source, "w", compression=zipfile.ZIP_DEFLATED) as archive:
            archive.comment = b"fixture"
            archive.writestr("Release/", b"")
            archive.writestr("Release/" + name, inf)
            archive.writestr("Release/Other.bin", unrelated)
            archive.writestr("Release/SHA256.TXT", ("\ufeff" + first + rest).encode("utf-8"))
        source_hash = file_sha(source)
        make_previous(source, output)
        self.assertEqual(file_sha(source), source_hash)
        with Package(output) as package, zipfile.ZipFile(source) as original:
            self.assertEqual(package.zip.namelist(), original.namelist())
            self.assertEqual(package.zip.comment, original.comment)
            self.assertEqual(package.read(name), expected)
            self.assertEqual(package.read("Other.bin"), unrelated)
            want = f"\ufeff{digest(expected)}  {manifest_name}\r\n{rest}".encode("utf-8")
            self.assertEqual(package.manifest, want)

    def test_new_model_enabled_when_only_candidate_lists_pico(self):
        make_archive(self.root / "previous.zip", drivers("98se-upg"), "1.0.0.0", False)
        make_archive(self.root / "candidate.zip", (), "2.0.0.0", False,
                     inf_overrides={NEW_MODEL.inf: PICO_MODELS})
        self.assertTrue(new_model_enabled("98se-upg", self.root))
        self.assertFalse(new_model_enabled("98se-uas", self.root))

    def test_new_model_disabled_when_both_packages_list_pico(self):
        for name in ("previous.zip", "candidate.zip"):
            make_archive(self.root / name, (), "1.0.0.0", False,
                         inf_overrides={NEW_MODEL.inf: PICO_MODELS})
        self.assertFalse(new_model_enabled("98se-upg", self.root))
        (self.root / NEW_MODEL_FLAG).touch()
        self.assertTrue(new_model_enabled("98se-upg", self.root))
        self.assertFalse(new_model_enabled("98se-uas", self.root))

    def test_new_model_disabled_when_archive_is_unreadable(self):
        make_archive(self.root / "candidate.zip", (), "2.0.0.0", False,
                     inf_overrides={NEW_MODEL.inf: PICO_MODELS})
        (self.root / "previous.zip").write_bytes(b"invalid ZIP")
        self.assertFalse(new_model_enabled("98se-upg", self.root))

    def test_setupx_source_path_is_the_only_difference_accepted(self):
        original = b"[SourceDisksNames]\r\n1=%Disk%,,,\r\n\r\n[Strings]\r\nDisk=\"x,,,\"\r\n"
        installed = original.replace(b"1=%Disk%,,,", b'1=%Disk%,,,"C:\\RDCUSB\\USBDRV\\98-ME"')
        self.assertEqual(judge.setupx_source_path_removed(installed), original)
        self.assertEqual(judge.setupx_source_path_removed(original), original)
        changed = installed.replace(b"[Strings]", b"[Strings2]")
        self.assertNotEqual(judge.setupx_source_path_removed(changed), original)

    def test_new_model_judge_requires_the_final_binding_without_flag(self):
        leg = self.legs["98se-upg"]
        root = self.root / "evidence"
        candidate, previous = model(
            root, leg, "none",
            candidate_infs={NEW_MODEL.inf: b"[Version]\r\nDriverVer=01/01/2000,2.0.0.0\r\n" + PICO_MODELS})
        def outcome():
            return judge.judge_leg(leg, root, candidate, previous)

        self.assertIs(outcome()["checks"]["new-model-binds"], False)

        logs = root / "logs"
        instance = r"USB\VID_2E8A&PID_000A&MI_00\PicoFixture"
        final = logs / "BNODE.TXT"
        nodes = final.read_text(encoding="ascii")
        other = r"C:\WINDOWS\INF\OTHER"
        long_name = "Retro Driver Consortiumrdcuser9.inf"
        short_name = "RETROD~5.INF"
        main = r"C:\WINDOWS\INF"
        main_listing = (" Volume in drive C is W98\n"
                        f" Directory of {main}\n\n"
                        "MSPORTS  INF         8,192  04-23-99 10:22p\n"
                        "         1 file(s)        8,192 bytes\n")
        write(logs / "MAINDIR.TXT", main_listing)
        write(logs / "SERDIR.TXT", f" Directory of {other}\n\n"
              "RETROD~4 INF         2,012  04-23-99 10:22p Retro Driver Consortiumrdcuacm9.inf\n"
              f"RETROD~5 INF         1,024  04-23-99 10:22p {long_name}\n"
              "         2 file(s)        3,036 bytes\n")
        pico_inf = logs / "SERINF.INF"
        for binding, cls_driver, state, problem, inf_path, inf_bytes, expected in (
                (r"Ports\\0007", "rdcuser.sys", "8", 0, short_name, candidate, True),
                (r"Ports\\0007", "rdcuser.sys", "8", 0, long_name, candidate, True),
                (r"Ports\\0007", "rdcuser.sys", "8", 0, rf"C:\\WINDOWS\\INF\\OTHER\\{short_name}", candidate, True),
                (r"Ports\\0007", "rdcuser.sys", "8", 0, rf"C:\\WINDOWS\\INF\\{short_name}", candidate, False),
                (r"Ports\\0007", "rdcuser.sys", "8", 0, "RETROD~4.INF", candidate, False),
                (r"Ports\\0007", "rdcuser.sys", "8", 0, "other.inf", candidate, False),
                (r"Ports\\0007", "rdcuser.sys", "8", 0, r"C:\\CAND\\rdcuser9.inf", candidate, False),
                (r"Ports\\0007", "rdcuser.sys", "8", 0, short_name, previous, False),
                ("", "rdcuser.sys", "8", 0, short_name, candidate, False),
                (r"Ports\\0008", "rdcuser.sys", "8", 0, short_name, candidate, False),
                (r"Ports\\0007", "other.sys", "8", 0, short_name, candidate, False),
                (r"Ports\\0007", "rdcuser.sys", "0", 0, short_name, candidate, False),
                (r"Ports\\0007", "rdcuser.sys", "8", 28, short_name, candidate, False)):
            with self.subTest(binding=binding, driver=cls_driver, state=state, problem=problem,
                              inf_path=inf_path, current=inf_bytes is candidate):
                row = "\t".join(["node", instance, "1", state, str(problem), "rdcuser", "", "", "", ""])
                write(final, nodes.removesuffix("complete\n") + row + "\ncomplete\n")
                archive = "candidate.zip" if inf_bytes == candidate else "previous.zip"
                with Package(root / archive) as package:
                    pico_inf.write_bytes(package.read(NEW_MODEL.inf))
                write(logs / "PICOENUM.REG",
                      f'REGEDIT4\n\n[HKEY_LOCAL_MACHINE\\Enum\\{instance}]\n"Driver"="{binding}"\n')
                write(logs / "PICOCLAS.REG", 'REGEDIT4\n\n'
                      '[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\Class\\Ports\\0007]\n'
                      f'"NTMPDriver"="{cls_driver}"\n"InfPath"="{inf_path}"\n')
                result = outcome()
                self.assertIs(result["checks"]["new-model-binds"], expected)
                self.assertEqual(result["verdict"], "PASS" if expected else "FAIL")
        write(final, final.read_text(encoding="ascii").replace("\t28\t", "\t0\t"))
        self.assertIs(outcome()["checks"]["new-model-binds"], True)
        # A bare alias also present in the main INF directory resolves there first.
        write(logs / "MAINDIR.TXT", main_listing.replace("MSPORTS ", "RETROD~5"))
        self.assertIs(outcome()["checks"]["new-model-binds"], False)
        write(logs / "MAINDIR.TXT", main_listing)
        for name in ("PICOCLAS.REG", "MAINDIR.TXT", "SERDIR.TXT", "SERINF.INF"):
            with self.subTest(missing=name):
                path = logs / name
                data = path.read_bytes()
                path.unlink()
                result = outcome()
                self.assertIsNone(result["checks"]["new-model-binds"])
                self.assertEqual(result["verdict"], "INCOMPLETE")
                path.write_bytes(data)

    def test_evidence(self):
        for index, (label, _, fault, want) in enumerate(CASES):
            with self.subTest(label):
                outcome = self.case(index)
                self.assertEqual(outcome["verdict"], want)
                if fault.endswith("+bad-readback"):
                    self.assertIs(outcome["checks"]["devices-work-after"], False)

    def test_reported_driver_hashes_match_retained_images(self):
        leg = self.legs["98se-uas"]
        root = self.root / "driver-hashes"
        candidate, previous = model(root, leg, "none")
        path = root / "result.json"
        result = json.loads(path.read_text(encoding="ascii"))
        reported = judge.driver_hashes(root)
        self.assertEqual(set(reported), {"A", "B"})
        instance, measurement = next(iter(reported["B"].items()))
        node = judge.snapshot(root, "B")[instance]
        self.assertEqual(measurement["sha256"], file_sha(root / "logs" / node.image_blob.upper()))
        result["driver_sha256"] = reported
        write(path, json.dumps(result))
        self.assertEqual(judge.judge_leg(leg, root, candidate, previous)["verdict"], "PASS")
        measurement["sha256"] = "0" * 64
        write(path, json.dumps(result))
        outcome = judge.judge_leg(leg, root, candidate, previous)
        self.assertEqual(outcome["verdict"], "INCOMPLETE")
        self.assertIn("driver hashes differ", outcome["reason"])

    def test_projected_inf_evidence(self):
        leg = self.legs["98se-uas"]
        for fault, verdict in (("projected", "PASS"), ("projected-short", "PASS"),
                               ("projected-edited", "FAIL"), ("projected-outside", "FAIL"),
                               ("projected-stale", "FAIL")):
            with self.subTest(fault):
                root = self.root / fault
                candidate, previous = model(root, leg, fault)
                result = judge.judge_leg(leg, root, candidate, previous)
                self.assertIs(result["checks"]["previous-installed"], True)
                self.assertEqual(result["verdict"], verdict)
                if fault == "projected-stale":
                    self.assertIs(result["checks"]["old-drivers-replaced"], True)
                    self.assertIs(result["checks"]["no-leftover-bindings"], False)

    def test_flat_9x_controller_inf_keeps_package_identity_checks(self):
        root = self.root / "flat-controller"
        leg = self.legs["98se-uas"]
        model(root, leg, "none")
        controller, uas = drivers(leg["id"])[:2]
        path = root / "controller.zip"
        # Shake6 has a blank fourth field in the package under 98-me and
        # the flat install root in the cached INF. Keep just that shape.
        original = (b"[Version]\r\nDriverVer=09/24/2025,0.1.1.0\r\n"
                    b"[SourceDisksNames]\r\n1=%Disk%,,,\r\n"
                    b"[SourceDisksFiles]\r\nrdcuxhci.sys=1\r\n")
        image = b"synthetic controller image"
        files = {controller.inf: original, controller.image: image, uas.inf: original}
        with zipfile.ZipFile(path, "w") as archive:
            for name, data in files.items():
                archive.writestr(name, data)
            archive.writestr("SHA256.TXT", "".join(f"{digest(data)}  {name}\r\n"
                                                  for name, data in files.items()))
        logs = root / "logs"
        inf = logs / "A000000.I"
        sysfile = logs / "A000000.S"
        sysfile.write_bytes(image)
        node, = judge.role_nodes(judge.snapshot(root, "A"), controller)
        with judge.Package(path) as package:
            for folder in (r"C:\RDCUSB", r"C:\RDC USB"):
                write(logs / "PREV.LOG", f"Install folder: {folder} (/to)\n")
                alias = r"C:\RDCUSB~1" if " " in folder else folder
                write(logs / "PREV.DIR", f"{folder}\n{alias}\n")
                folders = judge.install_folders(root, "PREV", [])
                flat = original.replace(b"1=%Disk%,,,", f'1=%Disk%,,,"{alias}"'.encode("ascii"))
                for data, expected in (
                        (flat, True), (original, True),
                        (flat.replace(alias.encode('ascii'), (alias + r'\98-me').encode('ascii')), True),
                        (flat.replace(b"0.1.1.0", b"0.1.2.0"), False),
                        (flat.replace(b"rdcuxhci.sys=1", b"rdcuxhci.sys=2"), False)):
                    inf.write_bytes(data)
                    self.assertIs(judge.identity(root, package, controller, node, folders), expected)
                inf.write_bytes(flat)
                self.assertFalse(judge.identity(root, package, controller, node, ()))
                self.assertFalse(judge.inf_matches(package, uas.inf, flat, folders))
                sysfile.write_bytes(image + b" different")
                self.assertFalse(judge.identity(root, package, controller, node, folders))
                sysfile.write_bytes(image)

    def test_projection_preserves_inf_syntax(self):
        original = (b'; [SourceDisksNames]\r\n[SourceDisksNames.x86]\r\n1=%Disk%,,,\r\n'
                    b'[ SourceDisksNames ] ; comment\r\n'
                    b'1="Disk, 1; media",,,  "\\sub",42 ; flags\r\n2=%Disk%; comment\r\n')
        projected = (b'; [SourceDisksNames]\r\n[SourceDisksNames.x86]\r\n1=%Disk%,,,\r\n'
                     b'[ SourceDisksNames ] ; comment\r\n'
                     b'1="Disk, 1; media",,,"C:\\RDCUSB\\sub",42 ; flags\r\n'
                     b'2=%Disk%,,,"C:\\RDCUSB"; comment\r\n')
        self.assertTrue(projected_matches(original, projected, b"C:\\RDCUSB"))
        self.assertFalse(projected_matches(original, projected.replace(b",42", b",43"), b"C:\\RDCUSB"))

    def test_flat_9x_function_inf_keeps_package_identity_checks(self):
        root = self.root / "flat-function"
        leg = self.legs["98se-uas"]
        model(root, leg, "projected-short")
        controller, uas, _ = drivers(leg["id"])
        logs = root / "logs"
        node, = judge.role_nodes(judge.snapshot(root, "A"), uas)
        inf = logs / node.inf_blob.upper()
        folders = judge.install_folders(root, "PREV", [])
        with judge.Package(root / "previous.zip") as package:
            original = package.read(uas.inf)
            family = inf.read_bytes()
            per_class = family.replace(b"\\98-me", b"\\USBDRV\\uas\\98-me")
            flat = family.replace(b"\\98-me", b"\\USBDRV\\98-ME")
            self.assertNotEqual(flat, family)
            for label, data, expected in (
                    ("package", original, True),
                    ("family", family, True),
                    ("per-class", per_class, True),
                    ("flat", flat, True),
                    ("wrong folder", flat.replace(b"RDCUSB~1", b"OUTSIDE"), False),
                    ("wrong version", flat.replace(b"1.0.0.0", b"2.0.0.0"), False),
                    ("wrong file list", flat.replace(b"RDCUASIO.PDR=1", b"OTHER.PDR=1"), False),
                    ("edited line", flat.replace(b"UAS disk", b"UAS risk"), False)):
                with self.subTest(label):
                    inf.write_bytes(data)
                    self.assertIs(judge.identity(root, package, uas, node, folders), expected)
            inf.write_bytes(flat)
            self.assertFalse(judge.identity(root, package, uas, node, ()))
            (logs / node.image_blob.upper()).write_bytes(package.read(controller.image))
            self.assertFalse(judge.identity(root, package, uas, node, folders))

    def test_late_9x_uas_bridge_inf_keeps_package_identity_checks(self):
        root = self.root / "late-bridge"
        leg = self.legs["98se-uas"]
        model(root, leg, "none")
        _, uas, bridge = drivers(leg["id"])
        logs = root / "logs"
        node, = judge.role_nodes(judge.snapshot(root, "A"), bridge)
        inf = logs / node.inf_blob.upper()
        folders = judge.install_folders(root, "PREV", [])
        copy = b"CopyFiles=Child.Copy\r\n"
        addreg = b"AddReg=Child.AddReg\r\n"
        child = b"[Child]\r\n"
        other = b"[Other]\r\n"
        with judge.Package(root / "previous.zip") as package:
            original = package.read(bridge.inf) + child + copy + addreg + other + copy
            image = package.read(bridge.image)
        late = original.replace(child + copy, child)
        path = root / "bridge.zip"
        files = {bridge.inf: original, bridge.image: image, uas.inf: original}
        with zipfile.ZipFile(path, "w") as archive:
            for name, data in files.items():
                archive.writestr(name, data)
            archive.writestr("SHA256.TXT", "".join(f"{digest(data)}  {name}\r\n"
                                                  for name, data in files.items()))
        with judge.Package(path) as package:
            for label, data, expected in (
                    ("package", original, True),
                    ("late", late, True),
                    ("wrong version", late.replace(b"1.0.0.0", b"2.0.0.0"), False),
                    ("edited line", late.replace(b"UAS disk", b"UAS risk"), False),
                    ("wrong section", original.replace(other + copy, other), False),
                    ("second deletion", late.replace(addreg, b""), False),
                    ("both copy lines deleted", late.replace(other + copy, other), False),
                    ("also projected", late.replace(b"1=%Disk1%,,,",
                                                   b'1=%Disk1%,,,"C:\\RDCUSB\\USBDRV\\98-ME"'), False)):
                with self.subTest(label):
                    inf.write_bytes(data)
                    self.assertIs(judge.identity(root, package, bridge, node, folders), expected)
            self.assertFalse(judge.inf_matches(package, uas.inf, late, folders))
            inf.write_bytes(late)
            (logs / node.image_blob.upper()).write_bytes(image + b" different")
            self.assertFalse(judge.identity(root, package, bridge, node, folders))

    def test_late_9x_uas_bridge_requires_one_copy_directive_in_first_child_section(self):
        path = drivers("98se-uas")[2].inf
        version = b"[Version]\r\nDriverVer=01/01/2000,1.0.0.0\r\n"
        child = b"[ Child ] ; comment\r\n\r\n"
        copy = b"  CopyFiles = Child.Copy ; comment\r\n"
        for label, original, cached, expected in (
                ("formatted directive", child + copy, child, True),
                ("duplicates", child + copy + copy, child + copy, False),
                ("second list", child + copy + b"CopyFiles=Other.Copy\r\n",
                 child + b"CopyFiles=Other.Copy\r\n", False),
                ("second Child section", child + child + copy, child + child, False)):
            with self.subTest(label):
                package = SimpleNamespace(inventory={path}, read=lambda _: version + original)
                self.assertIs(judge.inf_matches(package, path, version + cached, ()), expected)

    def test_late_9x_uas_inf_keeps_package_identity_checks(self):
        root = self.root / "late-uas"
        leg = self.legs["98se-uas"]
        model(root, leg, "none")
        rows = drivers(leg["id"])
        uas = next(row for row in rows if row.role == "uas")
        logs = root / "logs"
        node, = judge.role_nodes(judge.snapshot(root, "A"), uas)
        inf = logs / node.inf_blob.upper()
        folders = judge.install_folders(root, "PREV", [])
        section = inf.read_bytes() + b"[ UAS.Dev ] ; comment\r\n"
        copy = b"  CopyFiles = UAS.CopyFiles ; comment\r\n"
        addreg = b"AddReg=UAS.AddReg\r\n"
        original = section + copy + addreg
        late = section + addreg
        path = root / "uas.zip"
        for label, shipped, cached, expected in (
                ("package", original, original, True),
                ("no copy", original, late, True),
                ("wrong deletion", original, section + copy, False),
                ("wrong version", original, late.replace(b"1.0.0.0", b"2.0.0.0"), False),
                ("second directive", original + copy, late + copy, False)):
            with self.subTest(label):
                make_archive(path, rows, "1.0.0.0", False, inf_overrides={uas.inf: shipped})
                inf.write_bytes(cached)
                with judge.Package(path) as package:
                    self.assertIs(judge.identity(root, package, uas, node, folders), expected)

    def test_xp_ftdi_fixture_uses_its_own_port(self):
        reading = run_leg.Reading.__new__(run_leg.Reading)
        reading.guest, reading.volumes = "xp", {}
        specs = reading.usb_devices(["serial", "cdc", "midi", "gamepad"])
        usb = {spec["id"]: spec for spec in specs}
        self.assertEqual(usb["serialdev"]["driver"], "usb-serial")
        self.assertEqual(usb["serialdev"]["bus"], "xh.0")
        self.assertEqual(len({spec["port"] for spec in specs}), len(specs))
        with patch.object(run_leg, "Redirect") as redirect:
            reading.start_fixtures(None, "final", ["serial"], None)
            redirect.assert_not_called()

    def test_xp_split_serial_upgrade_evidence(self):
        leg = self.legs["xp-upg"]
        parent_role = next(row for row in drivers("xp-upg") if row.role == "serial")
        for case, check, expected in (
                ("complete", "old-drivers-replaced", True),
                ("in-use-inf", "no-leftover-bindings", True),
                ("missing-inf", "old-drivers-replaced", False),
                ("unbound-previous", "previous-installed", None),
                ("old-parent", "old-drivers-replaced", False),
                ("wrong-child-inf", "old-drivers-replaced", False),
                ("wrong-child-service", "old-drivers-replaced", False),
                ("nonpresent-child", "old-drivers-replaced", False),
                ("stopped-child", "old-drivers-replaced", False),
                ("child-problem", "old-drivers-replaced", False),
                ("wrong-instance", "old-drivers-replaced", False),
                ("parent-port", "old-drivers-replaced", False),
                ("unread-parent-port", "old-drivers-replaced", None),
                ("invalid-port", "old-drivers-replaced", False),
                ("open-failed", "devices-work-after", False),
                ("uninstall-failed", "no-leftover-bindings", False),
                ("uninstall-kept-in-use", "no-leftover-bindings", True),
                ("uninstall-parent-kept", "no-leftover-bindings", True),
                ("uninstall-wrong-oem", "no-leftover-bindings", False),
                ("uninstall-wrong-role", "no-leftover-bindings", False),
                ("uninstall-rdcuas-kept", "no-leftover-bindings", False),
                ("uninstall-rdcuhdu-kept", "no-leftover-bindings", False),
                ("uninstall-still-there", "no-leftover-bindings", False),
                ("uninstall-stop-marker", "no-leftover-bindings", False),
                ("uninstall-could-not-be", "no-leftover-bindings", False),
                ("uninstall-failed-line", "no-leftover-bindings", False),
                ("uninstall-cannot-be-read", "no-leftover-bindings", False),
                ("uninstall-stopped", "no-leftover-bindings", False),
                ("wizard-candidate-before-setup-exit", "old-drivers-replaced", True),
                ("wizard-candidate-after-setup", "old-drivers-replaced", True),
                ("wizard-final-before-setup-exit", "old-drivers-replaced", True),
                ("wizard-candidate-no-port", "old-drivers-replaced", False),
                ("wizard-final-no-port", "devices-work-after", False),
                ("wizard-final-no-driver", "old-drivers-replaced", False),
                ("earlier-release", "old-drivers-replaced", True)):
            with self.subTest(case):
                root = self.root / case
                mutation = {"missing-inf": "xp-serial-missing-inf",
                            "earlier-release": "same-files"}.get(case, "none")
                model(root, leg, mutation)
                logs = root / "logs"
                a, b = judge.snapshot(root, "A"), judge.snapshot(root, "B")
                old_parent, = judge.role_nodes(a, parent_role)
                parent, = judge.role_nodes(b, parent_role)
                transcript = root / "serial-final.log"
                final = transcript.read_text(encoding="ascii")
                if case == "unbound-previous":
                    path = logs / "ANODE.TXT"
                    write(path, "".join(line for line in path.read_text(encoding="ascii").splitlines(True)
                                        if not line.startswith("node\t" + old_parent.instance + "\t")))
                elif case == "old-parent":
                    shutil.copyfile(logs / old_parent.inf_blob.upper(), logs / parent.inf_blob.upper())
                elif case == "wrong-child-inf":
                    child, = judge.role_nodes(b, XP_SERIAL_CHILD)
                    shutil.copyfile(logs / parent.inf_blob.upper(), logs / child.inf_blob.upper())
                elif case in ("wrong-child-service", "nonpresent-child", "stopped-child", "child-problem"):
                    path = logs / "BNODE.TXT"
                    lines = path.read_text(encoding="ascii").splitlines()
                    for index, line in enumerate(lines):
                        if line.startswith("node\t" + XP_SERIAL_CHILD.instance + "\\"):
                            fields = line.split("\t")
                            field, value = {"wrong-child-service": (5, "usbser"),
                                            "nonpresent-child": (2, "0"), "stopped-child": (3, "0"),
                                            "child-problem": (4, "10")}[case]
                            fields[field] = value
                            lines[index] = "\t".join(fields)
                    write(path, "\n".join(lines) + "\n")
                elif case == "wrong-instance":
                    write(transcript, final.replace(XP_SERIAL_CHILD.instance + r"\fixture",
                                                    XP_SERIAL_CHILD.instance + r"\other"))
                elif case == "parent-port":
                    write(transcript, final.replace(" absent", " present"))
                elif case == "unread-parent-port":
                    write(transcript, "".join(line for line in final.splitlines(True)
                                              if not line.startswith("UPG serial parent")))
                elif case == "invalid-port":
                    write(transcript, final.replace(" COM3", " LPT3"))
                elif case == "open-failed":
                    write(transcript, final.replace("SEROPEN.TXT 0", "SEROPEN.TXT 1"))
                elif case == "uninstall-failed":
                    write(root / "serial-uninstall.log", "UPG exit REMOVE.OUT 2\n")
                    write(logs / "REMOVE.LOG", "exit 2\n")
                elif case.startswith("uninstall-"):
                    child, = judge.role_nodes(b, XP_SERIAL_CHILD)
                    oem, inf = ntpath.basename(child.inf_path), "rdcuserc.inf"
                    if case == "uninstall-parent-kept":
                        oem, inf = ntpath.basename(parent.inf_path), "rdcuser2.inf"
                    elif case == "uninstall-wrong-oem":
                        oem = "oem999.inf"
                    elif case == "uninstall-wrong-role":
                        oem = ntpath.basename(parent.inf_path)
                    code = 2 if case == "uninstall-kept-in-use" else 4
                    write(root / "serial-uninstall.log", f"UPG exit REMOVE.OUT {code}\n")
                    failure = {
                        "uninstall-could-not-be": "[12:00:00.000] Image could not\n[12:00:00.000] be removed.",
                        "uninstall-failed-line": "FAILED to delete the file.",
                        "uninstall-cannot-be-read": "The driver key cannot be read.",
                        "uninstall-stopped": "The uninstall stopped.",
                        "uninstall-stop-marker": "[12:00:00] STOPPED: cancelled.",
                        "uninstall-rdcuas-kept": "rdcuas is kept; recovery remains.",
                        "uninstall-rdcuhdu-kept": "rdcuhdu: the installed package\n[12:00:00.000] is kept.",
                        "uninstall-still-there": "[12:00:00] Still there: USB\\fixture (rdcuxhci)",
                    }.get(case, "")
                    write(logs / "REMOVE.LOG",
                          "Stopping the service rdcumark ... stopped.\n"
                          "Remove rdcumidi: would withdraw.\n"
                          "  oem9.inf is used by a device: it is kept in the driver store, "
                          "with rdcumidi.inf's folder.\n"
                          "rdcumidi: kept; recovery remains.\n"
                          "Remove rdcupad: would withdraw.\n"
                          "  oem8.inf is used by a device: it is kept in the driver store, "
                          "with rdcupadx.inf's folder.\n"
                          "rdcupad: kept; recovery remains.\n"
                          f"[12:00:00.000]   {oem} is used by a device: it is kept in the driver store,\n"
                          f"[12:00:00.000]   with {inf}'s folder.\n{failure}\nexit {code}\n")
                elif case.startswith("wizard-"):
                    _, phase, timing = case.split("-", 2)
                    write(root / "xp-wizard.log",
                          f"{phase}\t{timing}\tXP Found New Hardware wizard: ret (fnh.png)\n")
                    path = logs / "BNODE.TXT"
                    lines = path.read_text(encoding="ascii").splitlines()
                    port = "node\t" + XP_SERIAL_CHILD.instance + "\\"
                    if timing == "no-port":
                        # No child came up: no node, no COM name.
                        write(path, "\n".join(line for line in lines if not line.startswith(port)) + "\n")
                        write(transcript, "".join(
                            line for line in final.replace("SEROPEN.TXT 0", "SEROPEN.TXT 1").splitlines(True)
                            if not line.startswith("UPG serial opened")))
                    elif timing == "no-driver":
                        # The wizard was cut off: the child is there without its service, with problem 28.
                        fields = next(line for line in lines if line.startswith(port)).split("\t")
                        fields[3], fields[4], fields[5] = "0", "28", ""
                        write(path, "\n".join("\t".join(fields) if line.startswith(port) else line
                                              for line in lines) + "\n")
                with (judge.Package(root / "previous.zip") as previous,
                      judge.Package(root / "candidate.zip") as candidate):
                    self.assertEqual(xp_serial_split("xp-upg", candidate), case != "earlier-release")
                    notes = []
                    checks = judge.assess(leg, root, previous, candidate, notes=notes)
                self.assertIs(checks[check], expected)
                if case.startswith("wizard-"):
                    self.assertTrue(any("wizard answered" in note for note in notes), notes)
                if case == "complete":
                    self.assertTrue(all(checks.values()), checks)

    def test_in_place_inf_matching_is_limited_to_nt5_replacement(self):
        for label, leg_id, os_name, replaced, stale_free in (
                ("xp", "xp-upg", "xp", True, True),
                ("2000", "xp-upg", "2000", True, True),
                ("edited candidate", "xp-upg", "xp", False, True),
                ("changed DriverVer comment", "xp-upg", "xp", False, True),
                ("changed DriverVer spelling", "xp-upg", "xp", False, True),
                ("deleted DriverVer", "xp-upg", "xp", False, True),
                ("duplicated DriverVer", "xp-upg", "xp", False, True),
                ("DriverVer outside Version", "xp-upg", "xp", False, True),
                ("unmatched bound INF", "xp-upg", "xp", False, True),
                ("wrong image hash", "xp-upg", "xp", False, True),
                ("stale INF", "xp-upg", "xp", True, False),
                ("Windows 98 SE", "98se-upg", "98se", False, True)):
            with self.subTest(label):
                leg = dict(self.legs[leg_id], os=os_name)
                root = self.root / label
                model(root, leg, "none")
                rows = drivers(leg_id)
                midi = next(row for row in rows if row.role == "midi")
                logs = root / "logs"
                before, = judge.role_nodes(judge.snapshot(root, "A"), midi)
                after, = judge.role_nodes(judge.snapshot(root, "B"), midi)
                bound = (logs / before.inf_blob.upper()).read_bytes()
                candidate_path = root / "candidate.zip"
                candidate_inf = (logs / after.inf_blob.upper()).read_bytes()
                header, directive = candidate_inf.split(b"\r\n", 1)
                header += b"\r\n"
                if label == "edited candidate":
                    candidate_inf += b"[Manufacturer]\r\n"
                elif label == "changed DriverVer comment":
                    candidate_inf = candidate_inf.rstrip(b"\r\n") + b" ; changed\r\n"
                elif label == "changed DriverVer spelling":
                    candidate_inf = header + directive.replace(b"DriverVer=", b" \tdriverVER\t=")
                elif label == "deleted DriverVer":
                    candidate_inf = header
                elif label == "duplicated DriverVer":
                    candidate_inf += directive
                elif label == "DriverVer outside Version":
                    section = b"[Manufacturer]\r\n"
                    bound += section
                    make_archive(root / "previous.zip", rows, "1.0.0.0", False,
                                 inf_overrides={midi.inf: bound})
                    (logs / before.inf_blob.upper()).write_bytes(bound)
                    candidate_inf = header + section + directive
                final_rows = rows + [XP_SERIAL_CHILD] if leg_id == "xp-upg" else rows
                make_archive(candidate_path, [row for row in final_rows if row.role != "gamepad"], "2.0.0.0",
                             False, inf_overrides={midi.inf: candidate_inf})
                if label == "unmatched bound INF":
                    bound = bound.replace(b"1.0.0.0", b"3.0.0.0")
                (logs / after.inf_blob.upper()).write_bytes(bound)
                if label == "wrong image hash":
                    image = logs / after.image_blob.upper()
                    image.write_bytes(image.read_bytes() + b" different")
                if label == "stale INF":
                    snapshot = logs / "BNODE.TXT"
                    lines = snapshot.read_text(encoding="ascii").splitlines()
                    fields = next(line.split("\t") for line in lines
                                  if line.startswith(f"node\t{after.instance}\t"))
                    fields[1:5] = [after.instance + "-stale", "0", "0", "0"]
                    lines.insert(-1, "\t".join(fields))
                    write(snapshot, "\n".join(lines) + "\n")
                with (judge.Package(root / "previous.zip") as previous,
                      judge.Package(candidate_path) as candidate):
                    checks = judge.assess(leg, root, previous, candidate)
                self.assertIs(checks["previous-installed"], True)
                self.assertIs(checks["old-drivers-replaced"], replaced)
                self.assertIs(checks["no-leftover-bindings"], stale_free)

    def test_install_folder_log_evidence(self):
        leg = self.legs["98se-uas"]
        for fault, want in (("none", "PASS"), ("projected", "FAIL")):
            with self.subTest(fault):
                root = self.root / fault
                candidate, previous = model(root, leg, fault)
                log = root / "logs" / "CAND.LOG"
                exit_log = (FIXTURES / "setup-exit.txt").read_text(encoding="ascii")
                for suffix in ("", " (/to)", " (current)", " (the default)",
                               " (chosen on the Components page)"):
                    write(log, f"Install folder: C:\\RDCUSB{suffix}\n" + exit_log)
                    self.assertEqual(judge.judge_leg(leg, root, candidate, previous)["verdict"], "PASS")
                write(log, exit_log)
                result = judge.judge_leg(leg, root, candidate, previous)
                self.assertEqual(result["verdict"], want)
                self.assertIn("CAND.LOG names no install folder", result["reason"])
                self.assertIn("INF comparison uses exact package bytes", result["reason"])

    def test_identical_role_files_are_incomplete_and_warn_in_plan(self):
        for name, fault in (("98se-uas", "same-files"), ("10x64-restage", "same-image")):
            with self.subTest(name):
                leg = self.legs[name]
                root = self.root / fault
                candidate, previous = model(root, leg, fault)
                result = judge.judge_leg(leg, root, candidate, previous)
                self.assertEqual(result["verdict"], "INCOMPLETE")
                self.assertIsNone(result["checks"]["old-drivers-replaced"])
                if name == "98se-uas":
                    self.assertIsNone(result["checks"]["uas-driver-replaced"])
                    self.assertIsNone(result["checks"]["uas-bridge-replaced"])
                else:
                    self.assertIs(result["checks"]["inbox-uas-retained"], True)
                self.assertIs(result["checks"]["no-leftover-bindings"], True)
                self.assertIn("candidate does not differ from previous for ", result["reason"])
                plan = dict(legs=[leg], previous={"path": str(root / "previous.zip")},
                            candidate={"path": str(root / "candidate.zip")})
                self.assertEqual(list(plan_warnings(plan)), [name + ": " + result["reason"]])

    def test_runner_failure_contradicts_passing_evidence(self):
        leg = self.legs["xp-upg"]
        root = self.root / "runner-false"
        candidate, previous = model(root, leg, "runner-false")
        result = judge.judge_leg(leg, root, candidate, previous)
        self.assertEqual(result["verdict"], "INCOMPLETE")
        self.assertIsNone(result["checks"]["devices-work-after"])
        self.assertIn("runner recorded false but raw evidence reads true for devices-work-after", result["reason"])

    def test_contradiction_preserves_other_failure(self):
        leg = self.legs["98se-uas"]
        root = self.root / "conflicting-evidence"
        candidate, previous = model(root, leg, "bad-readback")
        receipt = root / "result.json"
        result = json.loads(receipt.read_text(encoding="ascii"))
        result["checks"]["uas-bridge-replaced"] = False
        write(receipt, json.dumps(result))
        outcome = judge.judge_leg(leg, root, candidate, previous)
        self.assertEqual(outcome["verdict"], "FAIL")
        self.assertIs(outcome["checks"]["devices-work-after"], False)
        self.assertIsNone(outcome["checks"]["uas-bridge-replaced"])

    def test_shake2_keyboard_rig_failures_and_actual_device_failure(self):
        for name in ("7x64-uas", "10x64-restage"):
            with self.subTest(leg=name):
                leg = self.legs[name]
                root = self.root / name
                candidate, previous = model(root, leg, "runner-false")
                phase = root / "serial-final.log"
                shutil.copyfile(FIXTURES / ("shake2-" + name + "-keyboard.txt"), phase)
                outcome = judge.judge_leg(leg, root, candidate, previous)
                self.assertEqual(outcome["verdict"], "INCOMPLETE")
                self.assertIsNone(outcome["checks"]["devices-work-after"])
                write(phase, "UPG begin abc-final\nUPG keyboard-probe-read\n"
                      "UPG keyboard \nUPG done abc-final\n")
                outcome = judge.judge_leg(leg, root, candidate, previous)
                self.assertEqual(outcome["verdict"], "FAIL")
                self.assertIs(outcome["checks"]["devices-work-after"], False)

    def test_shake2_idle_shutdown_is_not_a_vmm_flake(self):
        root = self.root
        write(root / "serial-previous.log", "UPG done abc-previous\n")
        (root / "previous-shutdown.png").write_bytes(b"\x89PNG\r\n\x1a\n")
        shutil.copyfile(FIXTURES / "shake2-idle-shutdown.txt", root / "previous-shutdown.txt")
        for i in range(3):
            shutil.copyfile(FIXTURES / f"shake2-shutdown-regs-{i}.txt", root / f"previous-regs-{i}.txt")
        flake = "FLAKE-0031 previous shutdown stall"
        self.assertFalse(judge.flake_proved(root, flake))
        samples = ("c005340e", "ff0270ed", "ff0270ed")
        for previous in (samples, ("c000365e", "c000a881", "c000a7bf")):
            for i, ip in enumerate(previous):
                write(root / f"previous-regs-{i}.txt", "CS =0028 CR0=00000001 CPL=0 HLT=0 EIP=" + ip)
            write(root / "previous-shutdown.txt", "".join(f"0028 {ip} 1 0 0\n" for ip in previous))
            self.assertEqual(judge.flake_proved(root, flake), previous != samples)
        modern = "UPG probe 2\nUPG done abc-previous\n"
        request = "UPG shutdown request ExitWindowsEx 5\n"
        write(root / "serial-previous.log", modern)
        self.assertFalse(judge.flake_proved(root, flake))
        write(root / "serial-previous.log", modern + request)
        self.assertTrue(judge.flake_proved(root, flake))
        write(root / "serial-previous.log", modern + request + "UPG shutdown failed 5\n")
        self.assertFalse(judge.flake_proved(root, flake))
        shell = "UPG shutdown request SHExitWindowsEx 5\n"
        for receipt, expected in (("", False), ("UPG shutdown failed 2\n", False),
                                  ("UPG shutdown shell launched\n", True)):
            with self.subTest(receipt=receipt):
                write(root / "serial-previous.log", modern + shell + receipt)
                self.assertEqual(judge.flake_proved(root, flake), expected)
        # Issue 0074: past the usual range only with its EBX in every sample.
        samples = ("c000b662", "c000b682", "c005255a")
        write(root / "previous-shutdown.txt", "".join(f"0028 {ip} 1 0 0\n" for ip in samples))
        for third, expected in (("c2920074", True), ("c2920075", False)):
            for ip, ebx, i in zip(samples, ("c2920074", "c2920074", third), range(3)):
                write(root / f"previous-regs-{i}.txt",
                      f"EBX={ebx} CS =0028 CR0=00000001 CPL=0 HLT=0 EIP={ip}")
            self.assertEqual(judge.flake_proved(root, flake), expected)

    def test_issue_0074_baseline_stall_with_two_marks(self):
        # A real ME upgrade leg's evidence: the baseline power-off stalled
        # with issue 0074's register in two of three samples.
        def stage(phase, regs, serial="me-0074-serial-baseline.txt"):
            root = Path(tempfile.mkdtemp(prefix=phase + "-", dir=self.root))
            shutil.copyfile(FIXTURES / serial, root / f"serial-{phase}.log")
            shutil.copyfile(FIXTURES / "me-0074-baseline-shutdown.txt", root / f"{phase}-shutdown.txt")
            (root / f"{phase}-shutdown.png").write_bytes(b"\x89PNG\r\n\x1a\n")
            for i, text in enumerate(regs):
                write(root / f"{phase}-regs-{i}.txt", text)
            return root

        regs = [(FIXTURES / f"me-0074-baseline-regs-{i}.txt").read_text(encoding="ascii") for i in range(3)]
        self.assertTrue(judge.flake_proved(stage("baseline", regs), "FLAKE-0031 baseline shutdown stall"))
        # The mark in one sample only stays outside the flake.
        one = [regs[0], regs[1], regs[2].replace("EBX=c2920074", "EBX=00000000")]
        self.assertFalse(judge.flake_proved(stage("baseline", one), "FLAKE-0031 baseline shutdown stall"))
        # Two marks in any other phase stay outside it too.
        for phase in ("candidate", "previous", "final"):
            with self.subTest(phase=phase):
                root = stage(phase, regs)
                self.assertFalse(judge.flake_proved(root, f"FLAKE-0031 {phase} shutdown stall"))

    def test_first_edition_controller_inf_from_the_install_folder(self):
        class Pkg:
            inventory = {"98-me/fe/rdcuxhci.inf": "x"}
            def read(self, path):
                return b"[Version]\r\nDriverVer=12/16/2026,0.1.8.0\r\n[SourceDisksNames]\r\n1=%D%,rdcuxhci.sys,,\r\n"
        got = Pkg().read("").replace(b"rdcuxhci.sys,,", b'rdcuxhci.sys,,"C:\\RDCUSB"')
        self.assertTrue(judge.inf_matches(Pkg(), "98-me/fe/rdcuxhci.inf", got, (b"C:\\RDCUSB",)))
        self.assertFalse(judge.inf_matches(Pkg(), "98-me/fe/rdcuxhci.inf", got, (b"C:\\OTHER",)))

    def test_me_upgrade_keeps_the_in_box_disk_driver(self):
        rows = {row.role: row for row in drivers("me-upg")}
        self.assertEqual((rows["bot"].service, rows["bot"].inf), ("usbstor", ""))
        self.assertNotIn("bot-bridge", rows)
        self.assertLessEqual({"serial", "midi", "gamepad"}, set(rows))

    def test_shake2_xp_midi_requires_the_manual_single_inf_route(self):
        root = self.root
        shutil.copyfile(FIXTURES / "shake2-xp-midi-bind.txt", root / "serial-bind.log")
        rows = previous_bindings("xp-upg")
        self.assertIn("UPG previous bind " + rows[0].instance + " 0", judge.serial(root, "bind"))
        self.assertIn("UPG previous bind " + rows[1].instance + " 1", judge.serial(root, "bind"))
        self.assertTrue(run_leg.previous_bind_command("xp-upg", rows[0]).startswith("manual-bind "))
        self.assertTrue(run_leg.previous_bind_command("xp-upg", rows[1]).startswith("bind "))
        self.assertTrue(run_leg.previous_bind_command("98se-upg", rows[0]).startswith("bind "))

    def test_stale_probe_cannot_start_setup_or_xp_manual_bind(self):
        marker = "abc-bind"
        self.assertFalse(run_leg.check_probe(["UPG probe 2"], marker))
        self.assertTrue(run_leg.check_probe(["UPG probe 2", "UPG begin " + marker], marker))
        for log in (["UPG recipe stopped"], ["UPG begin " + marker],
                    ["UPG probe 1"], ["UPG begin " + marker, "UPG probe 2"],
                    ["UPG probe 2", "UPG begin other-bind"]):
            with self.subTest(log=log), self.assertRaisesRegex(RuntimeError, "recipe protocol"):
                run_leg.check_probe(log, marker)

    def test_keyboard_requires_live_window_pixels_before_each_character(self):
        args = type("Args", (), dict(work=self.root, port=47000))
        reading = run_leg.Reading(args, self.legs["7x64-uas"], dict(qemu="unused"), {})
        screen = run_leg.q.Screen(120, 60, bytearray(b"\x80" * (120 * 60 * 3)))
        log = ["UPG keyboard-window RDC upgrade keyboard", "UPG key-ready 0 20 10"]
        with patch.object(reading, "screenshot", return_value=screen), patch.object(run_leg.q, "console_text") as send:
            self.assertFalse(reading.send_keyboard_char(log, 0))
            send.assert_not_called()
            for y in (22, 30, 38):
                for band in range(5):
                    offset = (screen.w * y + 36 + 16 * band) * 3
                    screen.rgb[offset:offset + 3] = bytes([255 if band % 2 else 0]) * 3
            self.assertFalse(reading.send_keyboard_char(log + ["UPG keyboard-focus-lost"], 0))
            self.assertFalse(reading.send_keyboard_char(log, 1))
            self.assertFalse(reading.send_keyboard_char(log + [log[-1]], 0))
            send.assert_not_called()
            self.assertTrue(reading.send_keyboard_char(log, 0))
            send.assert_called_once_with(reading.port, "rvga", reading.token[0], reading.profile["layout"])
            self.assertEqual((self.root / "keyboard-input.txt").read_text(), "0\n")
            screen.rgb[:] = bytes([128]) * len(screen.rgb)
            self.assertFalse(reading.send_keyboard_char(log + ["UPG key-ready 1 20 10"], 1))
            send.assert_called_once()

    def test_missing_keyboard_token_or_unknown_protocol_is_unread(self):
        log = self.root / "serial-final.log"
        write(self.root / "keyboard.txt", "")
        write(log, "UPG keyboard \n")
        self.assertIsNone(judge.keyboard_proof(self.root))
        write(self.root / "keyboard.txt", "abcdefghijkl")
        write(log, "UPG probe 2 extra\nUPG keyboard abcdefghijkl\n")
        self.assertIsNone(judge.keyboard_proof(self.root))

    def test_disk_evidence_distinguishes_missing_rows_from_failed_io(self):
        leg = self.legs["98se-uas"]
        for tag, failed, expected in (("A", True, "FAIL"), ("C", True, "FAIL"),
                                        ("A", False, "INCOMPLETE"), ("C", False, "INCOMPLETE")):
            with self.subTest(tag=tag, failed=failed):
                root = self.root / f"{tag}-{failed}"
                candidate, previous = model(root, leg, "none")
                path = root / "logs" / (tag + "DISK.TXT")
                if failed:
                    write(path, "uas\t-\t0\n")
                else:
                    path.unlink()
                self.assertEqual(expected, judge.judge_leg(leg, root, candidate, previous)["verdict"])

    def test_missing_binding_copy_is_unread(self):
        leg = self.legs["98se-uas"]
        root = self.root / "binding"
        candidate, previous = model(root, leg, "none")
        (root / "logs" / "B000000.I").unlink()
        result = judge.judge_leg(leg, root, candidate, previous)
        self.assertIsNone(result["checks"]["old-drivers-replaced"])
        self.assertEqual("INCOMPLETE", result["verdict"])
        root = self.root / "stale"
        candidate, previous = model(root, leg, "projected-stale")
        (root / "logs" / "B000099.I").unlink()
        result = judge.judge_leg(leg, root, candidate, previous)
        self.assertIsNone(result["checks"]["no-leftover-bindings"])
        self.assertEqual("INCOMPLETE", result["verdict"])

    def test_duplicate_qemu_marker_is_detected(self):
        from package_input import qemu_controller
        self.assertTrue(qemu_controller(b"RDCUXHCI_FLAVOUR_QEMU\0RDCUXHCI_FLAVOUR_QEMU"))

    def test_mixed_qemu_flavours_are_rejected(self):
        from package_input import package_problem, qemu_controller
        for other in (b"RELEASE", b"VIA"):
            image = b"RDCUXHCI_FLAVOUR_QEMU\0RDCUXHCI_FLAVOUR_" + other
            package = SimpleNamespace(inventory={"driver.sys"}, read=lambda _: image)
            with self.subTest(other=other):
                with self.assertRaisesRegex(ValueError, "mixed controller build flavours"):
                    qemu_controller(image)
                self.assertIn("mixed controller build flavours", package_problem(package, "driver.sys", "candidate"))

        leg = self.legs["98se-uas"]
        root = self.root / "mixed"
        candidate, previous = model(root, leg, "mixed-flavours")
        outcome = judge.judge_leg(leg, root, candidate, previous)
        self.assertEqual("INCOMPLETE", outcome["verdict"], outcome)
        self.assertIn("mixed controller build flavours", outcome["reason"])
        plan = dict(legs=[leg], previous={"path": str(root / "previous.zip")},
                    candidate={"path": str(root / "candidate.zip")})
        expected = [leg["id"] + ": candidate: mixed controller build flavours"]
        self.assertEqual(expected, list(plan_warnings(plan)))
        folder = root / "folder"
        with zipfile.ZipFile(root / "candidate.zip") as archive:
            archive.extractall(folder)
        plan["candidate"]["path"] = str(folder)
        self.assertEqual(expected, list(plan_warnings(plan)))

    def test_midi_umtab_descriptor_capture_path(self):
        self.assertEqual(HERE.parent.parent / "host" / "captured",
                         Path(run_leg.mididev.CAPTURED).resolve())

    def test_cdc_fixture_rejects_invalid_control_requests(self):
        import io
        import struct
        model = run_leg.acmemu.Model(None, io.StringIO())
        for request, reqtype, index, status in (
                (0, 0x00, 0, 4), (8, 0x00, 0, 4), (10, 0x01, 0, 4),
                (10, 0x81, 10, 4), (10, 0x81, 0, 0), (1, 0x02, 0xff, 4),
                (1, 0x02, model.fns[0].inp, 0)):
            with self.subTest(request=request, reqtype=reqtype, index=index), patch.object(model, 'send') as send:
                model.control(9, struct.pack('<BBBBHHH', 0, request, reqtype, 0, 0, index, 0))
                self.assertEqual(status, send.call_args.args[2][3])

    def test_native_probe_recipe_respects_fixed_buffers(self):
        self.assertEqual(b"cwd CAND\r\n", run_leg.probe_recipe(["cwd CAND"]))
        gamepad = next(row for row in previous_bindings("xp-upg") if row.role == "gamepad")
        command = run_leg.previous_bind_command("xp-upg", gamepad)
        self.assertEqual(run_leg.probe_recipe([command]),
                         rb"bind usb\vid_045e&pid_02d1 @:\PREV\usbdrv\gamepad\nt-x86\rdcupadx.inf" + b"\r\n")
        for start, size, end in (
                ("manual-bind ", 74, " PREV.INF"),
                ("bind ", 74, " PREV.INF"),
                ("exec ", 83, " setup.exe"),
                ("exec SETUP.TXT ", 2030, ""),
                ("cwd ", 256, ""),
                ("save ", 256, " SOURCE"),
                ("media-path ", 256, " SOURCE"),
                ("disk ", 19, " A"),
                ("say ", 248, ""),
                ("off ", 248, "")):
            with self.subTest(verb=start):
                line = start + "x" * size + end
                self.assertEqual((line + "\r\n").encode("ascii"), run_leg.probe_recipe([line]))
                with self.assertRaisesRegex(ValueError, "input bounds"):
                    run_leg.probe_recipe([start + "x" * (size + 1) + end])
        for char in ("\r", "\n", "\0", "\u00e9"):
            with self.subTest(char=char), self.assertRaisesRegex(ValueError, "input bounds"):
                run_leg.probe_recipe(["say bad" + char + "line"])

    def test_fixture_error_is_a_rig_error(self):
        helper = type("Fixture", (), dict(close=lambda self: None, error=OSError("fixture failed")))()
        with self.assertRaisesRegex(RuntimeError, "final: gamepad fixture failed"):
            run_leg.Reading.close_fixture(helper, "final", "gamepad")

    def test_redirect_distinguishes_eof_from_connection_failure(self):
        for failure in (EOFError, ConnectionError):
            with self.subTest(failure=failure):
                class Model:
                    def __init__(self, *_):
                        pass

                    def run(self):
                        raise failure("fixture disconnected")
                helper = run_leg.Redirect(0, self.root / "redirect.log", Model)
                try:
                    with socket.create_connection(helper.listener.getsockname(), timeout=2):
                        helper.thread.join(timeout=2)
                        self.assertFalse(helper.thread.is_alive())
                    if failure is EOFError:
                        run_leg.Reading.close_fixture(helper, "final", "midi")
                    else:
                        with self.assertRaisesRegex(RuntimeError, "final: midi fixture failed"):
                            run_leg.Reading.close_fixture(helper, "final", "midi")
                finally:
                    helper.close()

    def test_fixture_reset_after_the_guest_switched_itself_off(self):
        # A real ME upgrade leg's final phase: the probe ended, the guest switched
        # itself off, and QEMU's exit reset the serial fixture's connection.
        from types import SimpleNamespace
        root = self.root
        shutil.copyfile(FIXTURES / "me-teardown-serial-final.txt", root / "serial-final.log")
        receipt = (FIXTURES / "me-teardown-final-qmp-shutdown.json").read_text(encoding="ascii")
        reading = SimpleNamespace(result={"steps": {"final": "complete"}}, work=root)
        guest_off = partial(run_leg.Reading.guest_switched_off, reading, "final")

        stamp = json.loads(receipt)["event"]["timestamp"]
        after = stamp["seconds"] + stamp["microseconds"] / 1e6 + 0.5

        def close(error, error_at=after):
            helper = type("Fixture", (), dict(close=lambda self: None, error=error, error_at=error_at))()
            run_leg.Reading.close_fixture(helper, "final", "serial", guest_off)

        write(root / "final-qmp-shutdown.json", receipt)
        close(ConnectionResetError(10054, "reset"))
        # A reset before the guest's switch-off event, or with no time, still fails.
        for early in (after - 1.0, None):
            with self.subTest(error_at=early), self.assertRaisesRegex(RuntimeError, "final: serial fixture failed"):
                close(ConnectionResetError(10054, "reset"), early)
        # Any other error, or the same reset without the guest's own switch-off, still fails.
        with self.assertRaisesRegex(RuntimeError, "final: serial fixture failed"):
            close(OSError("fixture failed"))
        for altered in (receipt.replace('"guest": true', '"guest": false'),
                        receipt.replace("guest-shutdown", "host-qmp-quit"),
                        receipt.replace('"exit": 0', '"exit": 1')):
            with self.subTest(receipt=altered):
                self.assertNotEqual(altered, receipt)
                write(root / "final-qmp-shutdown.json", altered)
                with self.assertRaisesRegex(RuntimeError, "final: serial fixture failed"):
                    close(ConnectionResetError(10054, "reset"))
        write(root / "final-qmp-shutdown.json", receipt)
        reading.result["steps"] = {}
        with self.assertRaisesRegex(RuntimeError, "final: serial fixture failed"):
            close(ConnectionResetError(10054, "reset"))
        reading.result["steps"] = {"final": "complete"}
        write(root / "serial-final.log", "UPG probe 2\nUPG done c736bfe629593c0b-final\n")
        with self.assertRaisesRegex(RuntimeError, "final: serial fixture failed"):
            close(ConnectionResetError(10054, "reset"))

    def test_redirect_idle_reset_needs_phase_end_evidence(self):
        import struct
        import threading

        path = self.root / "serial-previous.log"
        marker = "session-previous"
        cases = (("live", True), ("done", False), ("shutdown", False),
                 ("stale", True), ("truncated", True), ("partial", True), ("queued", True))
        for model in (run_leg.acmemu.Model, run_leg.mididev.Model):
            for state, expected_error in cases:
                with self.subTest(model=model.__module__, state=state):
                    done = f"UPG done {marker}\n"
                    prefix = f"UPG probe 2\nUPG begin {marker}\n"
                    terminal = {"shutdown": "UPG shutdown request SHExitWindowsEx 5\n",
                                "stale": "UPG done stale-previous\n", "truncated": done.rstrip(),
                                "live": ""}
                    write(path, prefix + terminal.get(state, done))
                    waiting_for_body = threading.Event()

                    class Model(model):
                        def log(self, event, **fields):
                            if event == "connected" and state == "queued":
                                queue = self.echo if model is run_leg.acmemu.Model else self.frames
                                queue.append(b"x")
                            super().log(event, **fields)

                        def exact(self, length, **kwargs):
                            if length == 1:
                                waiting_for_body.set()
                            return super().exact(length, **kwargs)

                    helper = run_leg.Redirect(0, self.root / "redirect-reset.log", Model)
                    helper.orderly_end = lambda: run_leg.fixture_phase_ended(self.root, "previous", marker)
                    try:
                        with socket.create_connection(helper.listener.getsockname(), timeout=2) as peer:
                            with peer.makefile("rb") as stream:
                                peer.sendall(struct.pack("<III", 0, 68, 0) + bytes(68))
                                for expected_kind in (0, 5, 4, 1):
                                    kind, length, _ = struct.unpack("<III", stream.read(12))
                                    self.assertEqual(expected_kind, kind)
                                    self.assertEqual(length, len(stream.read(length)))
                            if state == "partial":
                                peer.sendall(struct.pack("<III", 100, 1, 1))
                                self.assertTrue(waiting_for_body.wait(2))
                            self.reset_on_close(peer)
                        helper.thread.join(timeout=2)
                        self.assertFalse(helper.thread.is_alive())
                        if state == "live":
                            # A later done marker cannot reclassify an earlier reset.
                            write(path, prefix + done)
                        if expected_error:
                            self.assertIsInstance(helper.error, ConnectionResetError)
                            with self.assertRaisesRegex(RuntimeError, "previous: serial fixture failed"):
                                run_leg.Reading.close_fixture(helper, "previous", "serial")
                        else:
                            run_leg.Reading.close_fixture(helper, "previous", "serial")
                    finally:
                        helper.close()

    def test_qemu_exit_does_not_establish_fixture_phase_end(self):
        for code in (0, 7):
            with self.subTest(exit_code=code):
                self.check_exit_without_fixture_phase_end(code)

    def check_exit_without_fixture_phase_end(self, code):
        work = self.root / str(code)
        work.mkdir()
        reading = run_leg.Reading(SimpleNamespace(work=work, port=47000),
                                  self.legs["xp-upg"], dict(qemu="unused"), {})
        phase = "previous"
        marker = reading.session + "-" + phase
        write(work / f"serial-{phase}.log", f"UPG probe 2\nUPG begin {marker}\n")
        proc = SimpleNamespace(poll=lambda: code)
        with patch.object(reading, "start_fixtures") as start, patch.object(
                reading, "qemu_args", return_value=[]), patch.object(reading, "watcher"), patch.object(
                run_leg.q, "port_free", return_value=True), patch.object(
                run_leg.q, "start_qemu", return_value=proc), patch.object(
                run_leg.q, "accelerator") as accelerator:

            def check_fixture_end(_):
                orderly_end = start.call_args.args[-1]
                self.assertFalse(orderly_end())
                raise RuntimeError("phase end checked")

            accelerator.side_effect = check_fixture_end
            with patch.object(run_leg.q, "stop_qemu"), patch.object(
                    run_leg, "fat_files", return_value=[]):
                reading.result["steps"] = {}
                reading.volumes = {"evidence": work / "evidence.img"}
                with self.assertRaisesRegex(RuntimeError, "phase end checked"):
                    reading.boot(phase, ["sleep 1"])

    @staticmethod
    def reset_on_close(peer):
        import struct

        # Abortive close produces Windows WSAECONNRESET (10054).
        linger = struct.pack("HH" if os.name == "nt" else "ii", 1, 0)
        peer.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, linger)

    def test_gamepad_idle_reset_needs_phase_end_evidence(self):
        import struct

        for model in (run_leg.pad_xusb.Pad, run_leg.pad_gip.Pad):
            for done in (False, True):
                with self.subTest(model=model.__module__, done=done):
                    helper = model(0, self.root / "pad-reset.log")
                    helper.orderly_end = lambda: done
                    helper.attach.set()
                    try:
                        with socket.create_connection(helper.listener.getsockname(), timeout=2) as peer:
                            peer.sendall(struct.pack("<III", 0, 68, 0) + bytes(68))
                            self.assertTrue(helper.attached.wait(2))
                            self.reset_on_close(peer)
                        helper.thread.join(timeout=2)
                        self.assertFalse(helper.thread.is_alive())
                        if done:
                            run_leg.Reading.close_fixture(helper, "previous", "gamepad")
                        else:
                            self.assertIsInstance(helper.error, ConnectionResetError)
                            with self.assertRaisesRegex(RuntimeError, "previous: gamepad fixture failed"):
                                run_leg.Reading.close_fixture(helper, "previous", "gamepad")
                    finally:
                        helper.close()

    def test_gamepad_reset_while_host_stops_an_idle_receive(self):
        import struct

        hello = struct.pack("<III", 0, 68, 0) + bytes(68)
        truncated = struct.pack("<III", 100, 8, 1) + b"x"
        for model in (run_leg.pad_xusb.Pad, run_leg.pad_gip.Pad):
            for attached, partial in ((False, False), (True, False), (True, True)):
                with self.subTest(model=model.__module__, attached=attached, partial=partial):
                    helper = model(0, self.root / "pad-reset.log")
                    helper.attach.set()

                    def recv():
                        if attached:
                            yield hello
                        if partial:
                            yield truncated
                        helper.stop.set()
                        raise ConnectionResetError("reset during close")

                    conn = unittest.mock.MagicMock()
                    conn.recv.side_effect = recv()
                    try:
                        if partial or not attached:
                            with self.assertRaises(ConnectionResetError):
                                helper.session(conn, io.StringIO())
                        else:
                            helper.session(conn, io.StringIO())
                    finally:
                        helper.close()

    def test_qmp_shutdown_future_timeout_records_unread_event(self):
        class LegacyTimeout(Exception):
            pass

        reading = SimpleNamespace(nine=True, work=self.root)
        proc = SimpleNamespace(wait=lambda timeout: 0)
        future = run_leg.Future()
        future.set_exception(LegacyTimeout())
        with patch.object(run_leg, "FutureTimeoutError", LegacyTimeout, create=True):
            with self.assertRaisesRegex(RuntimeError, "missing guest-shutdown receipt"):
                run_leg.Reading.shutdown(reading, "previous", proc, future)
        path = self.root / "previous-qmp-shutdown.json"
        self.assertEqual(json.loads(path.read_text(encoding="ascii")), {"exit": 0, "event": None})

    def test_qmp_shutdown_is_read_while_connected_and_reset_cannot_supply_event(self):
        event = dict(event="SHUTDOWN", data=dict(guest=True, reason="guest-shutdown"))
        for receive_event in (False, True):
            with self.subTest(receive_event=receive_event), contextlib.ExitStack() as stage:
                listener = stage.enter_context(socket.create_server(("127.0.0.1", 0)))
                peer = stage.enter_context(socket.create_connection(listener.getsockname(), timeout=2))
                sock = stage.enter_context(listener.accept()[0])
                stream = stage.enter_context(sock.makefile("rb"))
                resets = []
                seen = run_leg.watch_shutdown(sock, stream, stage, resets)
                reset = b'{"event":"RESET","data":{"guest":true}}\n'
                peer.sendall(b'{"event":"STOP"}\n')
                if receive_event:
                    peer.sendall(reset + (json.dumps(event) + "\n").encode("ascii"))
                    self.assertEqual(seen.result(timeout=2), event)
                else:
                    self.reset_on_close(peer)
                    peer.close()
                    self.assertIsNone(seen.result(timeout=2))
                self.assertEqual(resets, [json.loads(reset)] if receive_event else [])

    def test_keyboard_receipt_distinguishes_no_input_from_wrong_token(self):
        root = self.root
        token = "abcdefghijkl"
        write(root / "keyboard.txt", token)
        log = root / "serial-final.log"
        prefix = "UPG probe 2\nUPG keyboard-probe-read\nUPG keyboard "
        write(log, prefix + "\n")
        self.assertIsNone(judge.keyboard_proof(root))
        write(root / "keyboard-input.txt", "0\n")
        self.assertIs(judge.keyboard_proof(root), False)
        next_key = "UPG key-ready 1 20 10\n"
        write(log, next_key + prefix + "a\n")
        self.assertIsNone(judge.keyboard_proof(root))
        write(log, next_key + prefix + "z\n")
        self.assertIs(judge.keyboard_proof(root), False)
        write(log, prefix + token + "\n")
        self.assertIsNone(judge.keyboard_proof(root))
        write(root / "keyboard-input.txt", "".join(f"{i}\n" for i in range(12)))
        self.assertIs(judge.keyboard_proof(root), True)

    def test_9x_requires_qmp_guest_shutdown_and_native_request(self):
        root = self.root
        phase = "previous"
        serial = root / "serial-previous.log"
        path = root / "previous-qmp-shutdown.json"
        event = dict(event="SHUTDOWN", data=dict(guest=True, reason="guest-shutdown"))
        write(path, json.dumps(dict(exit=0, event=event)))
        write(serial, "UPG done abc-previous\n")
        self.assertFalse(judge.guest_shutdown(root, phase))
        request = "UPG shutdown request ExitWindowsEx 5\n"
        write(serial, request + "UPG shutdown failed 5\n")
        self.assertFalse(judge.guest_shutdown(root, phase))
        write(serial, request + "UPG shutdown accepted\n")
        self.assertTrue(judge.guest_shutdown(root, phase))
        shell = "UPG shutdown request SHExitWindowsEx 5\n"
        launched = "UPG shutdown shell launched\n"
        for receipt in (shell, launched, launched + shell, shell + "UPG shutdown failed 2\n"):
            with self.subTest(receipt=receipt):
                write(serial, receipt)
                self.assertFalse(judge.guest_shutdown(root, phase))
        write(serial, shell + launched)
        path.unlink()
        self.assertFalse(judge.guest_shutdown(root, phase))
        write(path, json.dumps(dict(exit=0, event=None)))
        self.assertFalse(judge.guest_shutdown(root, phase))
        write(path, json.dumps(dict(exit=0, event=event)))
        self.assertTrue(judge.guest_shutdown(root, phase))
        self.assertEqual(run_leg.shutdown_event([b'{"event":"STOP"}', json.dumps(event)]), event)
        for exit_code, reason in ((1, "guest-shutdown"), (0, "guest-reset"), (0, "host-qmp-quit")):
            event["data"]["reason"] = reason
            write(path, json.dumps(dict(exit=exit_code, event=event)))
            self.assertFalse(judge.guest_shutdown(root, phase))

    def test_shell_launch_cannot_pass_without_qmp_even_if_phase_status_is_missing(self):
        leg = self.legs["98se-uas"]
        root = self.root / "shell-receipt"
        candidate, previous = model(root, leg, "pass")
        log = root / "serial-previous.log"
        write(log, "UPG probe 2\n" + log.read_text(encoding="ascii") +
              "UPG shutdown request SHExitWindowsEx 5\nUPG shutdown shell launched\n")
        outcome = judge.judge_leg(leg, root, candidate, previous)
        self.assertEqual("INCOMPLETE", outcome["verdict"], outcome)
        self.assertIn("previous: missing guest-shutdown receipt", outcome["reason"])
        event = dict(event="SHUTDOWN", data=dict(guest=True, reason="guest-reset"))
        receipt = root / "previous-qmp-shutdown.json"
        write(receipt, json.dumps(dict(exit=0, event=event)))
        outcome = judge.judge_leg(leg, root, candidate, previous)
        self.assertEqual("INCOMPLETE", outcome["verdict"], outcome)
        self.assertIn("previous: missing guest-shutdown receipt", outcome["reason"])
        event["data"]["reason"] = "guest-shutdown"
        write(receipt, json.dumps(dict(exit=0, event=event)))
        self.assertEqual("PASS", judge.judge_leg(leg, root, candidate, previous)["verdict"])

    def test_98se_judge_ignores_serial_logs_from_other_legs(self):
        leg = self.legs["98se-uas"]
        root = self.root / "unrelated-serial"
        candidate, previous = model(root, leg, "pass")
        for phase in ("stress", "sign", "bind"):
            write(root / f"serial-{phase}.log", f"UPG probe 2\nUPG begin stale-{phase}\n")
        outcome = judge.judge_leg(leg, root, candidate, previous)
        self.assertEqual("PASS", outcome["verdict"], outcome)

    def test_extra_98se_phase_requires_guest_shutdown_receipt(self):
        leg = self.legs["98se-uas"]
        root = self.root / "extra-phase"
        candidate, previous = model(root, leg, "pass")
        result_path = root / "result.json"
        result = json.loads(result_path.read_text(encoding="ascii"))
        result["steps"] = {"verify": "complete"}
        write(result_path, json.dumps(result))
        write(root / "serial-verify.log", "UPG probe 2\nUPG shutdown request ExitWindowsEx 5\n"
              "UPG shutdown accepted\n")
        outcome = judge.judge_leg(leg, root, candidate, previous)
        self.assertEqual("INCOMPLETE", outcome["verdict"], outcome)
        self.assertIn("verify: missing guest-shutdown receipt", outcome["reason"])
        event = dict(event="SHUTDOWN", data=dict(guest=True, reason="guest-shutdown"))
        write(root / "verify-qmp-shutdown.json", json.dumps(dict(exit=0, event=event)))
        self.assertEqual("PASS", judge.judge_leg(leg, root, candidate, previous)["verdict"])

    def test_98se_requires_site_iso(self):
        leg = self.legs["98se-uas"]
        (self.root / leg["bases"][0]).touch()
        args = type("Args", (), dict(work=self.root, port=47000))
        reading = run_leg.Reading(args, leg, dict(bases=str(self.root), qemu="unused"), {})
        with self.assertRaisesRegex(ValueError, r"site\.json requires isos\.98se"):
            reading.prepare()

    def test_98se_new_model_fixture_is_final_only(self):
        args = SimpleNamespace(work=self.root, port=47000)
        reading = run_leg.Reading(args, self.legs["98se-upg"], dict(qemu="unused"), {})
        self.assertNotIn(NEW_MODEL.role, reading.fixtures("final", True))
        make_archive(self.root / "previous.zip", drivers("98se-upg"), "1.0.0.0", False)
        make_archive(self.root / "candidate.zip", (), "2.0.0.0", False,
                     inf_overrides={NEW_MODEL.inf: PICO_MODELS})
        for phase in ("previous", "bind", "baseline", "candidate"):
            self.assertNotIn(NEW_MODEL.role, reading.fixtures(phase, True))
        self.assertNotIn(NEW_MODEL.role, reading.fixtures("final", False))
        self.assertEqual(reading.fixtures("final", True), ["serial", "midi", "gamepad", NEW_MODEL.role])
        spec = reading.usb_devices([NEW_MODEL.role])[-1]
        self.assertEqual((spec["driver"], spec["chardev"], spec["port"]), ("usb-redir", NEW_MODEL.role, "7"))
        with contextlib.ExitStack() as stage, patch.object(run_leg, "Redirect") as redirect:
            reading.start_fixtures(stage, "final", [NEW_MODEL.role], lambda: True)
            port, _, model_factory = redirect.call_args.args
            self.assertEqual(port, 47007)
            self.assertIs(model_factory.func, run_leg.acmemu.Model)
            self.assertEqual(model_factory.keywords, {"profile": "pico"})
            redirect.return_value.error = None
        with patch.object(run_leg.q, "port_free", side_effect=lambda port: port != 47007):
            with self.assertRaisesRegex(RuntimeError, "port 47007 is occupied"):
                reading.boot("final", [])

    def test_98se_snapshots_pico_status_after_the_wizard_wait(self):
        args = SimpleNamespace(work=self.root, port=47000)
        reading = run_leg.Reading(args, self.legs["98se-upg"], dict(qemu="unused"), {})
        (self.root / NEW_MODEL_FLAG).touch()
        with patch.object(reading, "boot") as boot:
            reading.collect("baseline", "A")
            reading.collect("final", "B")
        baseline, final = [record.args[1] for record in boot.call_args_list]
        self.assertNotIn("sleep 300", baseline)
        self.assertEqual(final.count("snapshot B"), 1)
        self.assertLess(final.index("sleep 300"), final.index("snapshot B"))
        evidence = [
            r"save SERINF.INF C:\WINDOWS\INF\OTHER\Retro Driver Consortiumrdcuser9.inf",
            r"exec SERLIST.TXT command.com /c dir /a /-b /-p /-w C:\WINDOWS\INF\OTHER > C:\SERDIR.TXT",
            r"save SERDIR.TXT C:\SERDIR.TXT",
            r"exec MAINLIST.TXT command.com /c dir /a /-b /-p /-w C:\WINDOWS\INF > C:\MAINDIR.TXT",
            r"save MAINDIR.TXT C:\MAINDIR.TXT",
            r"exec PICOENUM.TXT regedit /e C:\PICOENUM.REG HKEY_LOCAL_MACHINE\Enum\usb\vid_2e8a&pid_000a&MI_00",
            r"save PICOENUM.REG C:\PICOENUM.REG",
            r"exec PICOCLAS.TXT regedit /e C:\PICOCLAS.REG HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\Class\Ports",
            r"save PICOCLAS.REG C:\PICOCLAS.REG",
        ]
        start = final.index("snapshot B") + 2
        self.assertEqual(final[start:start + len(evidence)], evidence)
        self.assertEqual(run_leg.probe_recipe(final).decode("ascii").splitlines(), final)
        self.assertTrue(set(baseline).isdisjoint(evidence))

    def test_98se_attaches_usb_only_after_disk_handoff(self):
        for name in ("98se-upg", "98se-uas"):
            with self.subTest(name):
                work = self.root / name
                work.mkdir()
                args = type("Args", (), dict(work=work, port=47000))
                reading = run_leg.Reading(args, self.legs[name], dict(qemu="unused"), {})
                reading.cd = None
                reading.overlay = work / "system.qcow2"
                reading.volumes = {role: work / (role + ".img") for role in ("evidence", *disks(name))}
                fixtures = [row.role for row in previous_bindings(name)]
                cmdline = reading.qemu_args("previous", True, fixtures)
                self.assertIn("isa-debugcon,iobase=0x402,chardev=bios", cmdline)
                self.assertFalse(any(arg.startswith(("usb-", "scsi-hd")) for arg in cmdline))
                bios = reading.bios_log("previous")
                bios.write_bytes(b"Booting from Hard Disk...\r\n")
                def qmp_return(_port, command, _arguments, **_):
                    return False if command == "qom-get" else {}

                with patch.object(run_leg.q, "qmp", side_effect=qmp_return) as qmp, patch.object(
                        run_leg.q, "hmp", return_value="USB topology") as hmp, patch.object(
                        run_leg.time, "monotonic", return_value=11):
                    self.assertFalse(reading.attach_after_handoff("previous", 0, fixtures))
                    qmp.assert_not_called()
                    bios.write_bytes((FIXTURES / "seabios-handoff.txt").read_bytes())
                    self.assertFalse(reading.attach_after_handoff("previous", 2, fixtures))
                    qmp.assert_not_called()
                    qmp.side_effect = run_leg.q.QmpError("device_add refused")
                    with self.assertRaisesRegex(run_leg.q.QmpError, "device_add refused"):
                        reading.attach_after_handoff("previous", 0, fixtures)
                    hmp.assert_not_called()
                    qmp.reset_mock()
                    qmp.side_effect = qmp_return
                    self.assertTrue(reading.attach_after_handoff("previous", 0, fixtures))
                    devices = [call.args[2]["driver"] for call in qmp.call_args_list if call.args[1] == "device_add"]
                    expected = (["usb-kbd", "usb-storage", *["usb-redir"] * 3] if name == "98se-upg"
                                else ["usb-kbd", "usb-uas", "scsi-hd"])
                    self.assertEqual(devices, expected)
                    if name == "98se-uas":
                        self.assertEqual(hmp.call_args_list, [
                            call(47000, "info usb", timeout=5), call(47000, "info qtree", timeout=5)])
                        receipt = work / "previous-uas-qmp.jsonl"
                        self.assertEqual(json.loads(receipt.read_text(encoding="ascii"))["event"], "after-attach")
                        self.assertIn("usb_xhci_slot_address",
                                      (work / "uas-trace-events.txt").read_text(encoding="ascii"))
                    else:
                        hmp.assert_not_called()
                options = setup_options(name, previous=True)
                self.assertNotIn("/drv:", options)
                self.assertIn("/nouas" if name == "98se-upg" else "/uas", options.split())

    def test_98se_uas_rejects_comma_in_trace_path(self):
        work = self.root / "uas,trace"
        work.mkdir()
        args = SimpleNamespace(work=work, port=47000)
        reading = run_leg.Reading(args, self.legs["98se-uas"], dict(qemu="unused"), {})
        reading.cd = None
        reading.overlay = work / "system.qcow2"
        reading.volumes = {role: work / (role + ".img") for role in ("evidence", "uas")}
        with self.assertRaisesRegex(ValueError, "comma"):
            reading.qemu_args("previous", True, [])
        self.assertFalse((work / "uas-trace-events.txt").exists())

    def bind_frame(self, name):
        data = base64.b64decode((FIXTURES / (name + ".png.b64")).read_bytes())
        return read_png(data, run_leg.q.Screen)

    def test_98se_upgrade_waits_on_two_saved_unready_wizard_frames(self):
        reading = run_leg.Reading(SimpleNamespace(work=self.root, port=47000),
                                  self.legs["98se-upg"], dict(qemu="unused"), {})
        watcher = reading.watcher("bind")
        self.assertIs(watcher.require_ready_wizard, True)
        name = "shake7-bind-w012-w013-wizard"
        # Shake7 w012 and w013 are byte-identical.
        frames = [self.bind_frame(name), self.bind_frame(name)]
        with patch_guest_input() as inputs, patch.object(run_leg.time, "sleep"):
            for frame in frames:
                self.assertEqual(run_leg.run_e0.screens.dialog98(frame, True, True), "wizard")
                reading.watch_dialog(watcher, frame)
            for send in inputs.values():
                send.assert_not_called()
            self.assertEqual((watcher.last, watcher.same), (None, 0))
            self.assertTrue((self.root / "bind-wizard-wait.png").is_file())

            legacy = run_leg.run_e0.screens.Watcher(47000, watcher.layout, "9x", self.root, print)
            legacy.look9x(frames[0])
            for send in inputs.values():
                send.assert_not_called()
            legacy.look9x(frames[1])
            inputs["send_chord"].assert_called_once_with(47000, "ret")

    def test_98se_unready_wizard_frame_write_failure_stops_phase(self):
        reading = run_leg.Reading(SimpleNamespace(work=self.root, port=47000),
                                  self.legs["98se-upg"], dict(qemu="unused"), {})
        watcher = reading.watcher("bind")
        frame = self.bind_frame("shake7-bind-w012-w013-wizard")
        with patch_guest_input() as inputs, patch.object(
                run_leg.q, "write_png", side_effect=OSError("cannot retain frame")):
            with self.assertRaisesRegex(OSError, "cannot retain frame"):
                reading.watch_dialog(watcher, frame)
            for send in inputs.values():
                send.assert_not_called()
        self.assertEqual((watcher.last, watcher.same), (None, 0))

    def test_98se_upgrade_advances_ready_wizards_and_insert_disk(self):
        reading = run_leg.Reading(SimpleNamespace(work=self.root, port=47000),
                                  self.legs["98se-upg"], dict(qemu="unused"), {})
        with patch_guest_input() as inputs, patch.object(run_leg.time, "sleep"):
            for kind in ("next", "finish", "insert-disk"):
                with self.subTest(kind=kind):
                    watcher = reading.watcher("bind")
                    frame = self.bind_frame("shake7-bind-" + kind)
                    for send in inputs.values():
                        send.reset_mock()
                    reading.watch_dialog(watcher, frame)
                    for send in inputs.values():
                        send.assert_not_called()
                    reading.watch_dialog(watcher, frame)
                    inputs["send_chord"].assert_called_once_with(47000, "ret")

    def test_98se_upgrade_waits_for_repaint_even_with_enabled_buttons(self):
        reading = run_leg.Reading(SimpleNamespace(work=self.root, port=47000),
                                  self.legs["98se-upg"], dict(qemu="unused"), {})
        frame = self.bind_frame("shake7-bind-next")
        # Remove part of the illustration while preserving every button.
        illustration = bytearray(frame.rgb)
        start = (200 * frame.w + 80) * 3
        illustration[start:start + 90] = bytes(frame.px(200, 200)) * 30
        # Leave the illustration and buttons intact but erase the text,
        # with one black pixel left after the repaint.
        panel = bytearray(frame.rgb)
        x, y = run_leg.run_e0.screens.window_match(frame, "9x-wizard")
        for row in range(y + 27, y + 67):
            start = (row * frame.w + x + 149) * 3
            panel[start:start + 272 * 3] = bytes(frame.px(x + 148, row)) * 272
        panel[start:start + 3] = bytes(3)
        for region, rgb in (("illustration", illustration), ("text", panel)):
            with self.subTest(region=region):
                watcher = reading.watcher("bind")
                partial = run_leg.q.Screen(frame.w, frame.h, bytes(rgb))
                with patch_guest_input() as inputs, patch.object(run_leg.time, "sleep"):
                    reading.watch_dialog(watcher, frame)
                    reading.watch_dialog(watcher, partial)
                    reading.watch_dialog(watcher, partial)
                    self.assertEqual((watcher.last, watcher.same), (None, 0))
                    reading.watch_dialog(watcher, frame)
                    for send in inputs.values():
                        send.assert_not_called()
                    reading.watch_dialog(watcher, frame)
                    inputs["send_chord"].assert_called_once_with(47000, "ret")

    def test_98se_upgrade_still_answers_file_copy(self):
        reading = run_leg.Reading(SimpleNamespace(work=self.root, port=47000),
                                  self.legs["98se-upg"], dict(qemu="unused"), {})
        watcher = reading.watcher("bind")
        frame = self.bind_frame("shake7-bind-copy-files")
        with patch.object(run_leg.q, "send_chord") as send, patch.object(
                run_leg.q, "send_text") as send_text, patch.object(run_leg.time, "sleep"):
            reading.watch_dialog(watcher, frame)
            reading.watch_dialog(watcher, frame)
        self.assertEqual(send.call_args_list, [call(47000, key) for key in ("home", "shift-end", "ret")])
        send_text.assert_called_once_with(47000, r"F:\WIN98", watcher.layout)
        self.assertEqual(watcher.copy_typed, 1)

    def test_98se_upgrade_requires_an_observed_copy_prompt(self):
        reading = run_leg.Reading(SimpleNamespace(work=self.root, port=47000),
                                  self.legs["98se-upg"], dict(qemu="unused"), {})
        watcher = reading.watcher("bind")
        frame = self.bind_frame("shake7-bind-copy-files")
        with patch.object(watcher, "observe_copy_prompt"), patch.object(watcher, "copy_paths") as paths, \
                patch.object(watcher, "look9x") as look, patch.object(watcher, "clear_9x_history") as clear:
            reading.watch_dialog(watcher, frame)
        paths.assert_not_called()
        look.assert_not_called()
        clear.assert_called_once_with()

    def test_98se_upgrade_uses_the_current_prompt_folder_limit(self):
        reading = run_leg.Reading(SimpleNamespace(work=self.root, port=47000),
                                  self.legs["98se-upg"], dict(qemu="unused"), {})
        watcher = reading.watcher("bind")
        watcher.setup_media_dir = r"E:\WIN98"
        watcher.copy_dirs = [r"C:\CABS"]
        corpus = HERE.parent / "rigcore" / "corpus"
        ks = run_leg.q.read_rig_png(corpus / "smokerig-r2-ks-source.png")
        package = run_leg.q.read_rig_png(corpus / "smokerig-r2-package-source.png")
        with patch_guest_input() as inputs, patch.object(run_leg.time, "sleep"):
            for screen in (ks,) * 8 + (package,) * 6:
                reading.watch_dialog(watcher, screen)
        self.assertEqual(inputs["send_text"].call_args_list, [
            call(47000, folder, watcher.layout)
            for folder in (r"E:\WIN98", r"C:\CABS", r"C:\CABS")
        ])
        self.assertNotIn(call(47000, "alt-s", watcher.layout), inputs["send_chord"].call_args_list)

    def boot_bind_frames(self, fixture, stops_after_input, send_error=None):
        reading = run_leg.Reading(SimpleNamespace(work=self.root, port=47000),
                                  self.legs["98se-upg"], dict(qemu="unused"), {})
        reading.media = self.root
        reading.result["steps"] = {}
        reading.volumes = {"evidence": self.root / "evidence.img"}
        reader = run_leg.Future()
        event = dict(event="SHUTDOWN", data=dict(guest=True, reason="guest-reset"))
        reset = dict(event="RESET", data=dict(guest=True))
        reader.set_result(event if stops_after_input else None)
        frame = self.bind_frame(fixture)
        if stops_after_input:
            write(self.root / "serial-bind.log", f"UPG probe 2\nUPG begin {reading.session}-bind\n")

        def poll():
            if stops_after_input and any(send.called for send in inputs.values()):
                return 7
            return 0 if stop_qemu.called else None

        proc = SimpleNamespace(poll=poll)

        def watch_shutdown(sock, monitor, stage, resets):
            if stops_after_input:
                resets.append(reset)
            return reader

        with contextlib.ExitStack() as stack:
            for obj, name, value in (
                    (reading, "start_fixtures", None), (reading, "qemu_args", []),
                    (reading, "attach_after_handoff", True), (run_leg, "fat_files", []),
                    (run_leg.q, "port_free", True), (run_leg.q, "start_qemu", proc),
                    (run_leg.q, "accelerator", reading.acceleration),
                    (run_leg.q, "_answer", None), (run_leg.q, "grab", frame),
                    (run_leg.q, "hmp", "registers"),
                    (run_leg.time, "sleep", None), (run_leg, "boot_budget", 9)):
                stack.enter_context(patch.object(obj, name, return_value=value))
            stack.enter_context(patch.object(run_leg.socket, "create_connection"))
            stack.enter_context(patch.object(run_leg, "watch_shutdown", side_effect=watch_shutdown))
            inputs = stack.enter_context(patch_guest_input())
            inputs["send_chord"].side_effect = send_error
            stop_qemu = stack.enter_context(patch.object(run_leg.q, "stop_qemu"))
            stack.enter_context(patch.object(run_leg.time, "monotonic", side_effect=range(40)))
            if send_error:
                error = "QMP disconnected"
            elif stops_after_input:
                error = "guest recipe ended before shutdown"
            else:
                error = "startup probe sent no serial evidence"
            with self.assertRaisesRegex(RuntimeError, error):
                reading.boot("bind", [])
        self.assertFalse((self.root / "bind-qmp-shutdown.json").exists())
        self.assertNotIn("bind", reading.result["steps"])
        path = self.root / "bind-premature-exit.json"
        return inputs, json.loads(path.read_text(encoding="ascii")), event, reset

    def test_98se_premature_exit_retains_diagnostics_and_stays_incomplete(self):
        inputs, receipt, event, reset = self.boot_bind_frames("shake7-bind-insert-disk", True)
        inputs["send_chord"].assert_called_once_with(47000, "ret")
        self.assertEqual(receipt["exit_before_cleanup"], 7)
        self.assertEqual(receipt["exit_after_cleanup"], 7)
        self.assertEqual(receipt["shutdown"], event)
        self.assertEqual(receipt["reset"], reset)
        self.assertEqual(receipt["last_input"]["value"], "ret")
        self.assertEqual(receipt["last_input"]["frame"], "bind-w001-insert-disk.png")
        self.assertTrue(receipt["last_input"]["acknowledged"])

        # Supply the other evidence for a pass. The failed bind has a
        # protocol transcript and a diagnostic receipt with no result step.
        leg = self.legs["98se-upg"]
        modeled = self.root / "modeled"
        candidate, previous = model(modeled, leg, "pass")
        self.assertEqual("PASS", judge.judge_leg(leg, modeled, candidate, previous)["verdict"])
        shutil.copytree(modeled, self.root, dirs_exist_ok=True)
        outcome = judge.judge_leg(leg, self.root, candidate, previous)
        self.assertEqual("INCOMPLETE", outcome["verdict"], outcome)
        self.assertIn("bind: missing guest-shutdown receipt", outcome["reason"])

    def test_premature_exit_diagnostic_error_preserves_phase_error(self):
        reading = run_leg.Reading(SimpleNamespace(work=self.root, port=47000),
                                  self.legs["98se-upg"], dict(qemu="unused"), {})
        proc = SimpleNamespace(poll=Mock(side_effect=OSError("cannot poll QEMU")))
        with patch("builtins.print") as log:
            with self.assertRaisesRegex(RuntimeError, "original phase error"):
                try:
                    raise RuntimeError("original phase error")
                finally:
                    reading.record_premature_exit("bind", proc, None, None, [])
        log.assert_called_once_with(
            "bind: could not retain premature-exit diagnostics: cannot poll QEMU", flush=True)
        self.assertFalse((self.root / "bind-premature-exit.json").exists())

    def test_98se_premature_exit_retains_unacknowledged_input(self):
        _, receipt, event, _ = self.boot_bind_frames(
            "shake7-bind-insert-disk", True, RuntimeError("QMP disconnected"))
        self.assertEqual(receipt["shutdown"], event)
        self.assertEqual(receipt["last_input"]["value"], "ret")
        self.assertFalse(receipt["last_input"]["acknowledged"])

    def test_98se_stuck_wizard_times_out_with_screenshot_and_no_key(self):
        inputs, receipt, _, _ = self.boot_bind_frames("shake7-bind-w012-w013-wizard", False)
        for send in inputs.values():
            send.assert_not_called()
        self.assertIsNone(receipt["last_input"])
        self.assertIsNone(receipt["exit_before_cleanup"])
        self.assertEqual(receipt["exit_after_cleanup"], 0)
        self.assertIsNone(receipt["shutdown"])
        self.assertIsNone(receipt["reset"])
        self.assertTrue((self.root / "bind-wizard-wait.png").is_file())
        self.assertTrue((self.root / "bind-stopped.png").is_file())

    def test_98se_upgrade_declines_saved_bind_restart(self):
        args = type("Args", (), dict(work=self.root, port=47000))
        reading = run_leg.Reading(args, self.legs["98se-upg"], dict(qemu="unused"), {})
        watcher = reading.watcher("bind")
        frame = read_png(base64.b64decode((FIXTURES / "bind-w013-restart.png.b64").read_bytes()),
                         run_leg.q.Screen)
        self.assertEqual(run_leg.run_e0.screens.dialog98(frame, recognize_restart=True), "restart")
        self.assertEqual(watcher.restart_key, "alt-n")
        watcher.copy_typed = len(watcher.copy_dirs)
        with patch_guest_input() as inputs, patch.object(
                watcher, "keep", return_value="bind-w013-restart.png"), patch.object(
                run_leg.time, "sleep"):
            reading.watch_dialog(watcher, frame)
            for send in inputs.values():
                send.assert_not_called()
            reading.watch_dialog(watcher, frame)
            inputs["send_chord"].assert_called_once_with(47000, "alt-n", watcher.layout)
            self.assertFalse(watcher.restart_requested)

    def test_98se_uas_readback_and_single_retry_require_live_node_status(self):
        args = type("Args", (), dict(work=self.root, port=47000))
        reading = run_leg.Reading(args, self.legs["98se-uas"], dict(qemu="unused"), {})
        reading.volumes = {"uas": self.root / "uas.img"}
        with self.assertRaisesRegex(ValueError, "empty UAS recipe"):
            reading.uas_recipe("baseline", [])
        recipe = ["sleep 75", "disk uas A", "snapshot A"]
        self.assertEqual(reading.uas_recipe("baseline", recipe),
                         ["sleep 75", "uas-state wait", "disk uas A", "snapshot A"])
        receipt = self.root / "baseline-uas-qmp.jsonl"
        prop = {"path": "/machine/peripheral/uas", "property": "attached"}
        get_attached = call(47000, "qom-get", prop, timeout=5)
        with patch.object(run_leg.q, "hmp", return_value="USB port 3") as hmp, patch.object(
                run_leg.q, "qmp") as qmp:
            self.assertFalse(reading.observe_uas("baseline", []))
            for state in ("controller-unread", "controller-not-started"):
                self.assertTrue(reading.observe_uas("baseline", ["UPG uas-state " + state]))
            self.assertTrue(reading.observe_uas(
                "baseline", ["UPG uas-state parent-absent", "UPG uas-state parent-present"]))
            hmp.assert_not_called()
            qmp.assert_not_called()
            qmp.return_value = True
            self.assertTrue(reading.observe_uas("baseline", ["UPG uas-state parent-present"]))
            self.assertEqual(qmp.call_args_list, [get_attached])
            qmp.reset_mock()
            qmp.side_effect = [False, {}, [], {}, [], {}, {}, False, {}, True, True]
            self.assertTrue(reading.observe_uas("baseline", ["UPG uas-state parent-absent"]))
            self.assertEqual(qmp.call_args_list, [
                get_attached,
                call(47000, "device_del", {"id": "uas-lun"}, timeout=5),
                call(47000, "qom-list", {"path": "/machine/peripheral"}, timeout=5),
                call(47000, "device_del", {"id": "uas"}, timeout=5),
                call(47000, "qom-list", {"path": "/machine/peripheral"}, timeout=5),
                *(call(47000, "device_add", spec, timeout=5) for spec in reading.uas_devices()),
                get_attached,
                call(47000, "qom-set", dict(prop, value=True), timeout=5),
                get_attached, get_attached,
            ])
            self.assertEqual(hmp.call_count, 6)
        rows = [json.loads(line) for line in receipt.read_text(encoding="ascii").splitlines()]
        self.assertEqual([row["event"] for row in rows],
                         ["state-unread", "state-unread", "state-unread", "controller-started", "controller-started",
                          "reattach-requested", "reattach-complete", "after-reattach"])
        self.assertIs(rows[-4]["attached"], False)
        self.assertIs(rows[-1]["attached"], True)
        self.assertEqual(rows[-1]["info usb"], "USB port 3")

    def test_98se_uas_replug_timeout_is_receipted_without_adding_devices(self):
        args = type("Args", (), dict(work=self.root, port=47000))
        reading = run_leg.Reading(args, self.legs["98se-uas"], dict(qemu="unused"), {})
        with patch.object(run_leg.q, "hmp", side_effect=run_leg.q.QmpError("no topology")), patch.object(
                run_leg.q, "qmp", side_effect=[False, {}, [{"name": "uas-lun"}], False]) as qmp, patch.object(
                run_leg.time, "monotonic", side_effect=[0, 6]):
            self.assertTrue(reading.observe_uas("baseline", ["UPG uas-state parent-absent"]))
            self.assertEqual([cmd.args[1] for cmd in qmp.call_args_list],
                             ["qom-get", "device_del", "qom-list", "qom-get"])
        rows = [json.loads(line) for line in (self.root / "baseline-uas-qmp.jsonl").read_text(
            encoding="ascii").splitlines()]
        self.assertEqual([row["event"] for row in rows],
                         ["controller-started", "reattach-requested", "reattach-failed", "after-reattach"])
        self.assertIn("uas-lun still present", rows[2]["error"])
        self.assertEqual(rows[-1]["info usb"], {"error": "no topology"})

    def test_98se_uas_observation_receipts_cannot_supply_baseline_proof(self):
        leg = self.legs["98se-uas"]
        receipts = {
            "state-unread": {"probe": ["controller-not-started"]},
            "reattach-failed": {"error": "uas-lun still present after device_del"},
            "reattach-complete": {},
            "after-reattach": {"attached": True, "info usb": "USB port 3", "info qtree": "usb-uas"},
        }
        for receipt, missing in product(receipts, ("uas", "uas-bridge", "disk")):
            with self.subTest(receipt=receipt, missing=missing):
                root = self.root / f"{receipt}-{missing}"
                candidate, previous = model(root, leg, "pass")
                write(root / "baseline-uas-qmp.jsonl", json.dumps(dict(event=receipt, **receipts[receipt])) + "\n")
                if missing == "disk":
                    (root / "logs" / "ADISK.TXT").unlink()
                else:
                    path = root / "logs" / "ANODE.TXT"
                    service = next(role.service for role in drivers(leg["id"]) if role.role == missing)
                    lines = path.read_text(encoding="ascii").splitlines()
                    remaining = [line for line in lines if service not in line.split("\t")]
                    self.assertLess(len(remaining), len(lines))
                    write(path, "\n".join(remaining) + "\n")
                outcome = judge.judge_leg(leg, root, candidate, previous)
                self.assertEqual("INCOMPLETE", outcome["verdict"], outcome)
                self.assertIsNone(outcome["checks"]["previous-installed"])

    def test_windows10_uses_the_storejet_fixture_and_its_hardware_id(self):
        args = type("Args", (), dict(work=self.root, port=47000))
        leg = self.legs["10x64-restage"]
        with self.assertRaisesRegex(ValueError, "requires qemu_storejet"):
            run_leg.Reading(args, leg, dict(qemu="unused"), {})
        qemu = self.root / "qemu-system-x86_64.exe"
        qemu.touch()
        (self.root / "pc-bios").mkdir()
        work = self.root / "run"
        work.mkdir()
        args.work = work
        reading = run_leg.Reading(args, leg, dict(qemu="unused", qemu_storejet=str(qemu)), {})
        self.assertEqual(reading.qemu, str(qemu))
        reading.cd = None
        reading.overlay = work / "system.qcow2"
        reading.volumes = {role: work / (role + ".img") for role in ("evidence", "uas")}
        cmdline = reading.qemu_args("baseline", True, [])
        self.assertIn("-L", cmdline)
        self.assertIn("usb-uas-storejet,id=uas,bus=xh.0,port=3,drive=uasdisk,serial=RDCUPGUAS", cmdline)
        self.assertFalse(any(arg.startswith("scsi-hd") for arg in cmdline))
        uas = next(row for row in drivers(leg["id"]) if row.role == "uas")
        self.assertEqual((uas.instance, uas.service), (r"usb\vid_174c&pid_5106", "uaspstor"))
        evidence = self.root / "generic-usb-uas"
        candidate, previous = model(evidence, leg, "")
        node = evidence / "logs" / "ANODE.TXT"
        node.write_bytes(node.read_bytes().replace(b"usb\\vid_174c&pid_5106", b"usb\\vid_46f4&pid_0003"))
        outcome = judge.judge_leg(leg, evidence, candidate, previous)
        self.assertEqual(outcome["verdict"], "INCOMPLETE")
        self.assertIsNone(outcome["checks"]["previous-installed"])

    def test_qemu_setup_refusal_is_a_package_premise(self):
        leg = self.legs["7x64-uas"]
        for fault, expected in (("qemu-rejected", "INCOMPLETE"), ("qemu-other-error", "FAIL")):
            with self.subTest(fault):
                root = self.root / fault
                candidate, previous = model(root, leg, fault)
                outcome = judge.judge_leg(leg, root, candidate, previous)
                self.assertEqual(outcome["verdict"], expected)
                self.assertIs(outcome["checks"]["previous-installed"], True)
                self.assertIs(outcome["checks"]["candidate-setup-exit"],
                              None if expected == "INCOMPLETE" else False)
                plan = dict(legs=[leg], previous={"path": str(root / "previous.zip")},
                            candidate={"path": str(root / "candidate.zip")})
                reason = "candidate uses the QEMU build; normal Setup requires RELEASE drivers"
                self.assertEqual(list(plan_warnings(plan)), [leg["id"] + ": " + reason])
                if expected == "INCOMPLETE":
                    self.assertEqual(outcome["reason"], reason)

    def test_qemu_package_stops_native_runner_before_boot(self):
        root = self.root / "evidence"
        leg = self.legs["7x64-uas"]
        candidate, previous = model(root, leg, "qemu-rejected")
        inputs = self.root / "inputs"
        inputs.mkdir()
        for name in ("previous.zip", "candidate.zip"):
            shutil.copyfile(root / name, inputs / name)
        write(inputs / "inputs.json", json.dumps({
            "candidate": dict(sha256=candidate, zip_sha256=candidate),
            "previous": dict(sha256=previous, zip_sha256=previous)}))
        work = self.root / "queued-run"
        work.mkdir()
        site = self.root / "site.json"
        write(site, json.dumps(dict(placement="local", queue_machine="local")))
        args = ["run_leg.py", leg["id"], "--site", str(site), "--inputs", str(inputs),
                "--work", str(work), "--port", "47000"]
        with patch.object(sys, "argv", args), patch.dict(
                os.environ, GUESTQ_ID=work.name, GUESTQ_PORTBASE="47000", GUESTQ_MACHINE="local"), patch.object(
                run_leg, "Reading") as reading:
            self.assertEqual(run_leg.main(), 4)
            reading.assert_not_called()
        result = json.loads((work / "result.json").read_text(encoding="ascii"))
        self.assertIn("QEMU build", result["rig_error"])
        self.assertEqual(result["checks"], dict.fromkeys(leg["required_checks"]))

    def test_native_override_selects_box2_accelerator(self):
        for name, expected in (("xp-upg", "whpx"), ("98se-upg", "tcg")):
            with self.subTest(name=name):
                self.check_native_box2_override(self.legs[name], expected)

    def check_native_box2_override(self, leg, expected):
        inputs = self.root / (leg["id"] + "-inputs")
        candidate, previous = model(inputs, leg, "pass")
        write(inputs / "inputs.json", json.dumps({
            "candidate": dict(sha256=candidate, zip_sha256=candidate),
            "previous": dict(sha256=previous, zip_sha256=previous)}))
        work = self.root / leg["id"]
        work.mkdir()
        site = self.root / "site.json"
        write(site, json.dumps(dict(placement="box2", queue_machine="whpx-worker",
                                    placement_overrides=[leg["id"]])))
        args = ["run_leg.py", leg["id"], "--site", str(site), "--inputs", str(inputs),
                "--work", str(work), "--port", "47000"]

        def check_reading(*reading_args):
            self.assertEqual(reading_args[-1], expected)
            self.assertEqual(os.environ[run_leg.q.ACCEL_VAR], expected)
            raise ValueError("fixture stops before boot")

        with patch.object(sys, "argv", args), patch.dict(
                os.environ, GUESTQ_ID=work.name, GUESTQ_PORTBASE="47000", GUESTQ_MACHINE="whpx-worker"), patch.object(
                run_leg, "Reading", side_effect=check_reading) as reading:
            self.assertEqual(run_leg.main(), 4)
            reading.assert_called_once()
        result = json.loads((work / "result.json").read_text(encoding="ascii"))
        self.assertIn("fixture stops before boot", result["rig_error"])

    def test_native_runner_refuses_tcg_only_leg_in_whpx_site(self):
        leg = self.legs["98se-upg"]
        site = self.root / "site.json"
        for placement, settings, diagnostic in (
            ("local", {"accel": "whpx"}, "local requires tcg for 98se; site accel is 'whpx'"),
            ("box2", {"accel": "whpx"}, "box2 requires tcg for 98se; site accel is 'whpx'"),
        ):
            with self.subTest(placement=placement):
                work = self.root / placement
                work.mkdir()
                write(site, json.dumps(dict(placement=placement, queue_machine="whpx-worker",
                                            placement_overrides=[leg["id"]], **settings)))
                args = ["run_leg.py", leg["id"], "--site", str(site),
                        "--inputs", str(self.root / "inputs"), "--work", str(work), "--port", "47000"]
                with (patch.object(sys, "argv", args),
                      patch.dict(os.environ, GUESTQ_ID=work.name, GUESTQ_PORTBASE="47000",
                                 GUESTQ_MACHINE="whpx-worker"),
                      patch.object(run_leg, "Reading") as reading):
                    self.assertEqual(run_leg.main(), 4)
                    reading.assert_not_called()
                result = json.loads((work / "result.json").read_text(encoding="ascii"))
                self.assertIn(f"{leg['id']}: {diagnostic}", result["rig_error"])

    def test_xp_published_only_infs_are_bound_on_the_previous_boot(self):
        rows = previous_bindings("xp-upg")
        self.assertEqual([row.role for row in rows], ["midi", "cdc", "gamepad", "serial"])
        self.assertEqual([row.inf for row in rows],
                         ["usbdrv/midi/nt-x86/rdcumidi.inf", "usbdrv/cdc/nt-x86/rdcucdc.inf",
                          "usbdrv/gamepad/nt-x86/rdcupadx.inf", "usbdrv/serial/nt-x86/rdcuser2.inf"])
        self.assertEqual(run_leg.previous_bind_command("xp-upg", rows[-1]),
                         r"manual-bind usb\vid_0403&pid_6001 @:\PREV\usbdrv\serial\nt-x86\rdcuser2.inf")
        self.assertNotIn("/drv:rdcuser", setup_options("xp-upg", previous=True))
        self.assertIn("/drv:rdcuser", setup_options("xp-upg", previous=False))
        self.assertEqual(previous_bindings("7x64-uas"), [])

    def test_expected_binds_come_from_the_previous_releases_own_manifest(self):
        from package_input import Package
        rows = drivers("98se-upg")
        everything = [row.role for row in previous_bindings("98se-upg")]
        self.assertEqual(everything, ["serial", "midi", "gamepad"])
        with tempfile.TemporaryDirectory() as tmp:
            full, short = Path(tmp) / "full.zip", Path(tmp) / "short.zip"
            make_archive(full, rows, "1.0.0.0", False)
            make_archive(short, [row for row in rows if row.role not in ("serial", "gamepad")], "1.0.0.0", False)
            with Package(full) as release:
                self.assertEqual([row.role for row in previous_bindings("98se-upg", release)], everything)
            with Package(short) as release:
                # A release that ships no serial or gamepad INF is not expected to bind them.
                self.assertEqual([row.role for row in previous_bindings("98se-upg", release)], ["midi"])
                roles = [row.role for row in drivers("98se-upg", release)]
                self.assertNotIn("serial", roles)
                self.assertIn("bot", roles)
                self.assertIn("controller", roles)

    def test_uas_upgrade_across_both_package_layouts(self):
        for name, family in (("98se-uas", "98-me"), ("xp-upg", "nt-x86"), ("7x64-uas", "nt-x64")):
            for legacy in (False, True):
                with self.subTest(name=name, legacy=legacy):
                    leg = self.legs[name]
                    root = self.root / f"{name}-{legacy}"
                    candidate, previous = model(root, leg, "projected-short", legacy_previous=legacy)
                    folder = ("usbdrv/uas/" if legacy else "") + family
                    with judge.Package(root / "previous.zip") as release:
                        by_role = {row.role: row for row in drivers(name, release)}
                        self.assertEqual(by_role["uas"].inf, f"{folder}/rdcuas.inf")
                        self.assertEqual(by_role["uas"].image, f"{folder}/rdcuas.sys")
                        if name == "98se-uas":
                            self.assertEqual(by_role["uas-bridge"].inf, f"{folder}/rdcuasio.inf")
                            self.assertEqual(by_role["uas-bridge"].image, f"{folder}/rdcuasio.pdr")
                    outcome = judge.judge_leg(leg, root, candidate, previous)
                    self.assertEqual(outcome["verdict"], "PASS", outcome)

    def test_uas_layout_is_resolved_per_file(self):
        rows = drivers("98se-uas")
        controller, uas, bridge = rows
        old_uas, old_bridge = legacy_uas(uas), legacy_uas(bridge)
        path = self.root / "mixed-layout.zip"
        make_archive(path, [controller, replace(uas, image=old_uas.image),
                            replace(bridge, inf=old_bridge.inf)], "1.0.0.0", False,
                     inf_overrides={old_uas.inf: b"duplicate legacy INF"})
        with judge.Package(path) as release:
            _, resolved_uas, resolved_bridge = drivers("98se-uas", release)
            self.assertEqual((resolved_uas.inf, resolved_uas.image), ("98-me/rdcuas.inf", old_uas.image))
            self.assertEqual((resolved_bridge.inf, resolved_bridge.image), (old_bridge.inf, "98-me/rdcuasio.pdr"))
            for row in (resolved_uas, resolved_bridge):
                self.assertTrue(release.read(row.inf))
                self.assertTrue(release.read(row.image))
            from package_input import unchanged_files
            hashes = release.inventory
            paths = (resolved_uas.inf, resolved_uas.image, resolved_bridge.inf, resolved_bridge.image)
            moved = {uas.inf: hashes[resolved_uas.inf], uas.image: hashes[resolved_uas.image],
                     bridge.inf: hashes[resolved_bridge.inf], bridge.image: hashes[resolved_bridge.image]}
            self.assertEqual(unchanged_files(paths, hashes, moved), paths)
            del moved[bridge.image]
            self.assertEqual(unchanged_files(paths, hashes, moved), ())

    def test_98se_previous_route_selects_only_listed_drivers(self):
        leg = self.legs["98se-upg"]
        rows = [row for row in drivers(leg["id"]) if row.role != "midi"]
        controller = rows[0].inf
        self.assertEqual(previous_route(leg["id"], None), "probe-bind")
        for version, override, route in (
            ("0.1.1.0", None, "control"),
            ("0.1.0.0", None, "setup-binds"),
            ("0.1.7.0", None, "setup-binds"),
            ("missing", b"[Version]\r\n", "probe-bind"),
            ("unparsable", b"[Version]\r\nDriverVer=01/01/2000,invalid\r\n", "probe-bind"),
        ):
            with self.subTest(version=version, route=route):
                work = self.root / version
                work.mkdir()
                previous = work / "previous.zip"
                make_archive(previous, rows, version, False,
                             inf_overrides={controller: override} if override is not None else None)
                with judge.Package(previous) as package:
                    self.assertEqual(previous_route(leg["id"], package), route)
                shutil.copyfile(previous, work / "candidate.zip")
                write(work / "serial-previous.log", "UPG exit PREV.OUT 3\n")
                args = SimpleNamespace(work=work, inputs=work, port=47000)
                reading = run_leg.Reading(args, leg, {"qemu": "unused"}, {}, accel="tcg")
                reading.cd = None
                with (patch.object(reading, "prepare"), patch.object(reading, "boot") as boot,
                      patch.object(reading, "collect") as collect,
                      patch.object(run_leg, "assess", return_value={"previous-installed": None})):
                    reading.run()
                setup_binds = route == "setup-binds"
                self.assertEqual(reading.result["previous_route"], route)
                phases = [entry.args[0] for entry in boot.call_args_list]
                self.assertEqual(phases, ["previous"] if setup_binds else ["previous", "bind"])
                recipe = boot.call_args_list[0].args[1]
                setup = next(command.split() for command in recipe if command.startswith("exec PREV.OUT"))
                self.assertIn("/storage", setup)
                self.assertIn("/nouas", setup)
                self.assertEqual([arg for arg in setup if arg.startswith("/drv:")],
                                 ["/drv:rdcuser", "/drv:rdcupad"] if setup_binds else [])
                collect.assert_called_once_with("baseline", "A")

    def test_candidate_only_roles_are_still_checked_in_the_final_snapshot(self):
        leg = self.legs["98se-upg"]
        root = self.root / "candidate-only"
        candidate, _ = model(root, leg, "none")
        # The previous release ships no MIDI INF: the leg is judged against that package.
        make_archive(root / "previous.zip", [row for row in drivers("98se-upg") if row.role != "midi"],
                     "1.0.0.0", False)
        short = file_sha(root / "previous.zip")
        result = json.loads((root / "result.json").read_text(encoding="ascii"))
        result["previous_sha256"] = short
        write(root / "result.json", json.dumps(result))
        ok = judge.judge_leg(leg, root, candidate, short)
        self.assertEqual(ok["verdict"], "PASS", ok)
        real = judge.identity

        def refuse_midi(root_, package, row, node, folders, *, previous=None):
            return False if row.role == "midi" else real(root_, package, row, node, folders,
                                                        previous=previous)
        with patch.object(judge, "identity", side_effect=refuse_midi):
            bad = judge.judge_leg(leg, root, candidate, short)
        self.assertEqual(bad["verdict"], "FAIL", bad)
        self.assertIs(bad["checks"]["old-drivers-replaced"], False)

    def test_unchanged_package_guard_uses_the_rows_the_release_ships(self):
        from package_input import Package, unchanged_files
        from profiles import replacement_files
        rows = [row for row in drivers("98se-upg") if row.role not in ("serial", "gamepad")]
        with tempfile.TemporaryDirectory() as tmp:
            one, two = Path(tmp) / "one.zip", Path(tmp) / "two.zip"
            make_archive(one, rows, "1.0.0.0", False)
            make_archive(two, rows, "1.0.0.0", False)  # identical, and serial/gamepad are in neither
            with Package(one) as previous, Package(two) as candidate:
                full = unchanged_files(replacement_files("98se-upg"), previous.inventory, candidate.inventory)
                filtered = unchanged_files(replacement_files("98se-upg", previous), previous.inventory,
                                           candidate.inventory)
                self.assertEqual(full, ())  # the old list hid the identical files behind the missing rows
                self.assertTrue(filtered)  # the filtered one reports them unchanged

    def test_a_damaged_previous_row_keeps_its_bind(self):
        from package_input import Package
        rows = drivers("98se-upg")
        with tempfile.TemporaryDirectory() as tmp:
            damaged = Path(tmp) / "damaged.zip"
            # serial: the INF is listed, its image is not (a partial package).
            make_archive(damaged, [replace(row, image="") if row.role == "serial" else row for row in rows],
                         "1.0.0.0", False)
            with Package(damaged) as release:
                self.assertEqual([row.role for row in previous_bindings("98se-upg", release)],
                                 ["serial", "midi", "gamepad"])

    def test_xp_waits_for_install_dialogs_before_shutdown_and_final_read(self):
        wait = run_leg.XP_INSTALL_IDLE
        for guest, leg_id in (("xp", "xp-upg"), ("764", "7x64-uas")):
            with self.subTest(guest):
                reading = run_leg.Reading.__new__(run_leg.Reading)
                reading.nine = reading.hosted = reading.wide = False
                reading.guest, reading.leg, reading.family = guest, self.legs[leg_id], "nt-x86"
                recipes = {}
                reading.boot = lambda phase, recipe: recipes.update({phase: recipe})
                for phase in ("previous", "candidate"):
                    reading.setup(phase)
                with patch.object(run_leg, "new_model_enabled", return_value=False), patch.object(
                        run_leg, "certificate_thumbprint", return_value="00"):
                    reading.media = self.root
                    (self.root / "CAND/USBDRV").mkdir(parents=True, exist_ok=True)
                    (self.root / "CAND/USBDRV/rdc-usb-function-drivers.cer").write_bytes(b"cer")
                    reading.work = self.root
                    reading.collect("baseline", "A")
                    reading.collect("final", "B", serial_port=guest == "xp")
                self.assertNotIn(wait, recipes["previous"] + recipes["baseline"])
                if guest != "xp":
                    self.assertNotIn(wait, recipes["candidate"] + recipes["final"])
                    continue
                candidate, final = recipes["candidate"], recipes["final"]
                self.assertGreater(candidate.index(wait), next(
                    i for i, line in enumerate(candidate) if line.startswith("exec CAND.OUT ")))
                self.assertLess(final.index(wait), final.index("snapshot B"))
                self.assertLess(final.index(wait), final.index("serial-port open"))
                run_leg.probe_recipe(candidate + final)
                self.assertGreaterEqual(run_leg.boot_budget("xp", [wait]) - run_leg.boot_budget("xp", []), 300)

    def test_probe_opens_the_serial_port_on_nt(self):
        source = (Path(run_leg.__file__).parent / "guest/probe.c").read_text(encoding="ascii")
        branch = source.partition('!strcmp(line, "serial-port")')[2].partition("break;")[0]
        self.assertIn('if (strcmp(arg, "open") && (!nine || strcmp(arg, "removed")))', branch)

    def test_xp_watcher_records_answers_with_boot_phase_and_setup_exit(self):
        reading = run_leg.Reading.__new__(run_leg.Reading)
        reading.nine, reading.guest, reading.port = False, "xp", 47000
        reading.work, reading.profile = self.root, {"layout": "dvorak"}
        candidate = reading.watcher("candidate")
        answer = "XP Found New Hardware wizard: ret (candidate-fnh.png)"
        candidate.log(answer)
        write(self.root / "serial-candidate.log", "UPG exit CAND.OUT 0\n")
        candidate.log("XP signing prompt: Continue Anyway (candidate-logo.png)")
        candidate.log(answer)
        final = reading.watcher("final")
        cancel = "Found New Hardware offers an Internet search: Escape sent (final-fnh-no-driver.png)"
        final.log(cancel)
        self.assertEqual((self.root / "xp-wizard.log").read_text(encoding="ascii").splitlines(), [
            f"candidate\tbefore-setup-exit\t{answer}",
            f"candidate\tafter-setup\t{answer}",
            f"final\tbefore-setup-exit\t{cancel}",
        ])

    def test_xp_wizard_requires_recognized_layout_and_active_title(self):
        size = (640, 480)
        width, height = size
        rgb = bytearray(width * height * 3)
        x, y = 53, 62
        start = (y * width + x) * 3
        panel = bytes.fromhex((FIXTURES / "xp-fnh-panel.txt").read_text(encoding="ascii").strip())
        watcher = XPWatcher(47000, "dvorak", "xp", self.root, lambda message: None, any_size_logo=True)
        with patch.object(run_leg.q, "send_chord") as send, patch.object(run_leg.time, "sleep"), patch.object(
                watcher, "keep", return_value="wizard.png"), patch.object(
                run_leg.q, "grab", side_effect=lambda *_: run_leg.q.Screen(width, height, bytes(rgb))):
            watcher.lookxp(run_leg.q.Screen(width, height, bytes(rgb)))
            send.assert_not_called()
            rgb[start:start + len(panel)] = panel
            rgb[start - width * 3 + 5 * 3:start - width * 3 + 5 * 3 + 3] = b"\xff" * 3
            watcher.lookxp(run_leg.q.Screen(width, height, bytes(rgb)))
            send.assert_called_once_with(47000, "alt-tab", "dvorak")
            send.reset_mock()
            title = ((y - 20) * width + x + 240) * 3
            rgb[title:title + 3] = bytes((0, 84, 227))
            for dy in (197, 217, 236):
                pixel = ((y + dy) * width + x + 188) * 3
                rgb[pixel:pixel + 3] = bytes((0, 40, 180))
            watcher.lookxp(run_leg.q.Screen(width, height, bytes(rgb)))
            send.assert_called_once()
            send.assert_called_once_with(47000, "alt-t", "dvorak")
            send.reset_mock()
            pixel = ((y + 236) * width + x + 194) * 3
            rgb[pixel:pixel + 3] = bytes((0, 160, 0))
            live_page = run_leg.q.Screen(width, height, bytes(rgb))
            with patch.object(run_leg.q, "grab", return_value=run_leg.q.Screen(width, height, bytes(len(rgb)))):
                watcher.lookxp(live_page)
            send.assert_not_called()
            watcher.lookxp(live_page)
            send.assert_called_once_with(47000, "ret", "dvorak")

    def test_xp_wizard_content_ignores_the_resting_pointer(self):
        from wizard import xp_fnh_content
        width, height, x, y = 1024, 768, 113, 174
        rgb = bytearray(range(256)) * (width * height * 3 // 256)
        base = xp_fnh_content(run_leg.q.Screen(width, height, bytes(rgb)), x, y)
        pointer = bytearray(rgb)
        for row in range(384, 404):
            for col in range(512, 528):
                pointer[(row * width + col) * 3:(row * width + col) * 3 + 3] = b"\x00\x00\x00"
        self.assertEqual(base, xp_fnh_content(run_leg.q.Screen(width, height, bytes(pointer)), x, y))
        moved = bytearray(rgb)
        moved[(300 * width + 400) * 3] ^= 0xFF
        self.assertNotEqual(base, xp_fnh_content(run_leg.q.Screen(width, height, bytes(moved)), x, y))

    def test_xp_wizard_searches_past_unaligned_panel(self):
        from wizard import XP_FNH_PANEL_ROWS, xp_fnh_panel
        width, height, y = 800, 480, 50
        pattern = XP_FNH_PANEL_ROWS[0]
        rgb = bytearray(width * height * 3)
        row = y * width * 3
        rgb[row + 1:row + 1 + len(pattern)] = pattern
        x = 200
        rgb[row + x * 3:row + x * 3 + len(pattern)] = pattern
        pixel = row - width * 3 + (x + 5) * 3
        rgb[pixel:pixel + 3] = b"\xff" * 3
        self.assertEqual((x, y), xp_fnh_panel(run_leg.q.Screen(width, height, bytes(rgb))))

    def test_fail_before(self):
        changes = [
            ("setup-fails", 'if failed:', 'if False and failed:'),
            ("flake", 'if any(f.split()[0] not in leg["allowed_flakes"] for f in flakes):',
             'if False:'),
            ("candidate-hash", 'result.get("candidate_sha256") != candidate_sha256 or ',
             ''),
            ("rig+bad-readback", "if failed:", "if failed and rig_error != 'fixture rig error':"),
            ("same-files+bad-readback", "if failed:",
             "if failed and not (rig_error or '').startswith('candidate does not differ'):"),
            ("flake-unproved+bad-readback", "if failed:",
             "if failed and rig_error != 'unverified shutdown evidence':"),
        ]
        for number, (fault, old, new) in enumerate(changes):
            with self.subTest(fault):
                index = next(i for i, (_, leg, tag, _) in enumerate(CASES)
                             if tag == fault and (fault != "flake" or leg == "xp-upg"))
                mutant = altered(self.root / f"mutant_{number}.py", old, new)
                self.assertNotEqual(self.case(index, mutant)["verdict"], CASES[index][3])

    def test_x98_absent(self):
        shutil.copyfile(HERE / "suite.json", self.root / "suite.json")
        suite = load_suite(self.root)
        missing = next(l for l in suite["legs"] if l["id"] == "x98")
        self.assertTrue(missing["placeholder"] and missing["required"])
        self.assertEqual(missing["reason"], "x98 legs not present in this tree")
        gate = HERE.parent / "gate" / "gate.py"
        if gate.is_file():
            spec = importlib.util.spec_from_file_location("_upgrade_test_gate", gate)
            module = importlib.util.module_from_spec(spec)
            spec.loader.exec_module(module)
            status = module.judge_leg(self.root, missing, self.root, {}, None, {})
            self.assertEqual(module.selected_legs(suite, None), [missing])
            self.assertEqual(module.suite_verdict([dict(status, required=True)]), "INCOMPLETE")

    def test_x98_present(self):
        shutil.copyfile(HERE / "suite.json", self.root / "suite.json")
        (self.root / "x98").mkdir()
        source = dict(guest="1064", machine="local", base="w10.qcow2", max_minutes=180, mode="present")
        write(self.root / "x98" / "legs.json", json.dumps({"10x64-present": source,
              "98se-present": dict(source, guest="98se", machine="box3")}))
        legs = {l["id"]: l for l in load_suite(self.root)["legs"]}
        self.assertTrue(legs["x98-10x64-present"]["required"])
        self.assertIn("tree-eject", legs["x98-10x64-present"]["required_checks"])
        self.assertTrue(legs["x98-98se-present"]["required"])
        self.assertEqual(legs["x98-98se-present"]["machine"], "remote-tcg")
        self.assertEqual(legs["x98-10x64-present"]["machine"], "local")
        self.assertEqual(legs["x98-98se-present"]["args"], ["98se-present", "candidate"])
        self.assertEqual(legs["x98-98se-present"]["wrapper"], "x98_bridge.ps1")

    def test_upgrade_selection_and_previous_input(self):
        gate = HERE.parent / "gate" / "gate.py"
        if not gate.is_file():
            self.skipTest("shared gate engine is absent")
        spec = importlib.util.spec_from_file_location("_upgrade_test_gate", gate)
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        suite = module.load_suite(HERE)
        native = [leg for leg in suite["legs"] if "previous" in leg["needs"]]
        bridge = [leg for leg in suite["legs"] if leg["required"] and leg not in native]
        self.assertTrue(bridge)
        self.assertTrue(all(leg.get("placeholder") or leg["id"].startswith("x98-") for leg in bridge))
        self.assertEqual(module.selected_legs(suite, None), bridge)
        for leg in suite["legs"]:
            self.assertEqual(module.selected_legs(suite, leg["id"]), [leg])

        candidate = self.root / "candidate.zip"
        previous = self.root / "previous.zip"
        routes = {"98se-upg": "setup-binds", "98se-uas": "none",
                  "xp-upg": "probe-bind", "7x64-uas": "none"}
        rows = [row for leg in routes for row in drivers(leg)]
        make_archive(candidate, rows, "0.1.8.0", True)
        make_archive(previous, rows, "0.1.7.0", True)
        args = ["--candidate", str(candidate), "--out", str(self.root)]
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()) as err:
            self.assertEqual(module.main(HERE, ["plan", *args]), 0)
            default_plan = module.read_json(self.root / "plan.json")
            self.assertEqual(default_plan["legs"], bridge)
            self.assertIsNone(default_plan["previous"])
            self.assertEqual(module.main(HERE, ["plan", *args, "--legs", native[0]["id"]]), 3)
            self.assertIn("--previous is required for the selected legs", err.getvalue())
            self.assertEqual(module.main(HERE, ["plan", *args, "--legs", native[0]["id"],
                                                "--previous", str(candidate)]), 0)
        explicit_plan = module.read_json(self.root / "plan.json")
        self.assertEqual(explicit_plan["legs"], [native[0]])
        self.assertEqual(explicit_plan["previous"]["sha256"], file_sha(candidate))

        process = subprocess.run([sys.executable, "-B", "-I", str(HERE / "gate.py"), "plan", *args,
                                  "--previous", str(previous)], capture_output=True, text=True)
        self.assertEqual(process.returncode, 0, process.stderr)
        plan = module.read_json(self.root / "plan.json")
        planned_native = [leg for leg in plan["legs"] if "previous" in leg["needs"]]
        self.assertEqual({leg["id"]: leg["previous_route"] for leg in planned_native}, routes)
        self.assertTrue(all(leg["required"] for leg in planned_native))
        self.assertEqual([leg for leg in plan["legs"] if leg not in planned_native], bridge)
        self.assertEqual({line for line in process.stdout.splitlines() if "previous_route:" in line},
                         {f"{leg} previous_route: {route}" for leg, route in routes.items()})

    def test_upgrade_verdict_requires_native_evidence_with_previous_input(self):
        gate = HERE.parent / "gate" / "gate.py"
        if not gate.is_file():
            self.skipTest("shared gate engine is absent")
        spec = importlib.util.spec_from_file_location("_upgrade_test_gate", gate)
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        shutil.copyfile(HERE / "suite.json", self.root / "suite.json")
        (self.root / "x98").mkdir()
        source = dict(guest="xp", machine="local", base="xp.qcow2", max_minutes=180, mode="present")
        write(self.root / "x98" / "legs.json",
              json.dumps({"xp-present": source, "xp-late": dict(source, mode="late")}))
        suite = load_suite(self.root)
        metadata = dict(schema=1, suite="upgrade", round=None, previous=None,
                        candidate=dict(path="candidate.zip", sha256="a" * 64))
        bridge = ["x98-xp-present", "x98-xp-late"]
        native = ["98se-upg", "98se-uas", "xp-upg", "7x64-uas"]
        for has_previous, ids, expected, failure in (
            (False, bridge, 0, None),
            (False, bridge, 1, "x98-xp-late"),
            (False, bridge[:1], 2, None),
            (True, bridge, 2, None),
            (True, bridge + ["xp-upg"], 1, "xp-upg"),
            (True, bridge + native, 0, None),
        ):
            with self.subTest(has_previous=has_previous, ids=ids, failure=failure):
                metadata["previous"] = dict(path="previous.zip", sha256="b" * 64) if has_previous else None
                metadata["legs"] = [dict(id=lid, required=True) for lid in ids]

                def judge_fixture(suite_dir, leg, directory, metadata, queued, judges):
                    return dict(verdict="FAIL" if leg["id"] == failure else "PASS",
                                checks={}, flakes=[], reason="fixture")

                with patch.object(module, "judge_leg", side_effect=judge_fixture), \
                        contextlib.redirect_stdout(io.StringIO()):
                    self.assertEqual(module.write_verdict(self.root, suite, self.root, self.root,
                                                          metadata), expected)
                report = module.read_json(self.root / "verdict.json")
                legs = {leg["id"]: leg for leg in report["legs"]}
                self.assertEqual(legs["xp-upg"]["required"], has_previous)
                self.assertFalse(legs["10x64-restage"]["required"])
                self.assertEqual(legs["x98-xp-late"]["required"], True)
                if failure:
                    self.assertEqual(legs[failure]["verdict"], "FAIL")
                if "x98-xp-late" not in ids:
                    self.assertEqual(legs["x98-xp-late"]["reason"], "leg was not selected")

    def x98_stage(self):
        suite = self.root / "suite"
        suite.mkdir()
        for name in ("suite.json", "x98_bridge.ps1", "x98_bridge.py", "package_input.py",
                     "legs_x98.py", "x98_checks.json", "judge.py"):
            shutil.copyfile(HERE / name, suite / name)
        (suite / "x98").mkdir()
        shutil.copyfile(FIXTURES / "fake_x98leg.ps1", suite / "x98" / "x98leg.ps1")
        spec = dict(guest="98se", mode="gone", machine="box3", base="fixture.qcow2", max_minutes=180,
                    uas_before="xhciuas", uas_after="rdcuas")
        name = "98se-x98gone-late"
        write(suite / "x98" / "legs.json", json.dumps({name: spec}))
        files = {"guests": [], "source": ["INSTALL.BAT"],
                 "tools": ["E0CM.EXE", "probe86.exe"], "seeds": ["98se.json", "98se.qcow2"],
                 "fixtures": ["uas.img"], "inputs": [], "runs": []}
        for folder, entries in files.items():
            path = self.root / folder
            path.mkdir()
            for entry in entries:
                write(path / entry, "fixture\n")
        for shared in ("placement.json", "qemuguest.py"):
            shutil.copyfile(HERE.parent / shared, self.root / "guests" / shared)
        write(self.root / "site.json", json.dumps(dict(python=sys.executable, placement="remote-tcg",
                                                    queue_machine="remote-worker", run_root="work", x98={
            k: k for k in ("source", "tools", "seeds", "fixtures")})))
        archive = self.root / "inputs" / "candidate.zip"
        with zipfile.ZipFile(archive, "w") as z:
            z.writestr("bundle/SETUP.EXE", b"fixture")
            z.writestr("bundle/SHA256.TXT", digest(b"fixture") + "  SETUP.EXE\r\n")
        sha = file_sha(archive)
        with zipfile.ZipFile(archive) as z:
            listing = "".join(f"{name}\0{digest(z.read(name))}\n" for name in sorted(z.namelist()))
        write(archive.with_name("inputs.json"),
              json.dumps(dict(candidate=dict(sha256=digest(listing.encode("ascii")), zip_sha256=sha))))
        leg = next(leg for leg in load_suite(suite)["legs"] if leg["id"] == f"x98-{name}")
        write(self.root / "runs" / "gate-inputs.json", json.dumps(dict(
            candidate=dict(path=str(self.root / "candidate-folder")),
            jobs={leg["id"]: dict(stage=dict(local_path=str(self.root)))})))
        (self.root / "candidate-folder").mkdir()
        return suite, leg, sha

    def test_x98_bridge_reports_unread_checks_without_a_usable_site(self):
        suite, leg, _ = self.x98_stage()
        site = self.root / "site.json"
        site.unlink()
        for kind in ("missing", "broken"):
            with self.subTest(kind):
                if kind == "broken":
                    write(site, "{")
                run = self.root / "runs" / kind
                run.mkdir()
                with patch.object(x98_bridge, "HERE", suite):
                    self.assertEqual(x98_bridge.run_bridge("98se-x98gone-late", run, "unused"), 4)
                result = json.loads((run / "result.json").read_text(encoding="ascii"))
                self.assertEqual(result["checks"], dict.fromkeys(leg["required_checks"]))
                self.assertTrue(result["rig_error"])
                shell = shutil.which("powershell") or shutil.which("pwsh")
                if shell:
                    env = dict(os.environ, GUESTQ_ID="wrapper-" + kind,
                               GUESTQ_MACHINE="remote-worker", GUESTQ_PORTBASE="47000")
                    process = subprocess.run([shell, "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
                                              str(suite / leg["wrapper"]), *leg["args"]],
                                             env=env, capture_output=True, text=True, timeout=45)
                    self.assertEqual(process.returncode, 4, process.stdout + process.stderr)
                    receipt = self.root / "runs" / env["GUESTQ_ID"] / "result.json"
                    wrapped = json.loads(receipt.read_text(encoding="ascii"))
                    self.assertEqual(wrapped["checks"], result["checks"])
                    self.assertIn("Cannot read site.json", wrapped["rig_error"])

    def test_x98_bridge_records_placement_preflight_errors(self):
        shell = shutil.which("powershell") or shutil.which("pwsh")
        if not shell:
            self.skipTest("PowerShell unavailable")
        suite, leg, _ = self.x98_stage()
        shutil.copyfile(HERE / "x98/x98leg.ps1", suite / "x98/x98leg.ps1")
        site = self.root / "site.json"
        settings = json.loads(site.read_text(encoding="ascii"))
        for job, placement, diagnostic in (("unknown", "does-not-exist", "unknown placement 'does-not-exist'"),
                                           ("forced", "box2", "box2 requires tcg for 98se; site accel is 'whpx'"),
                                           ("missing", "remote-tcg", "placement.json")):
            with self.subTest(job=job):
                config = dict(settings, placement=placement, placement_overrides=[leg["id"]])
                if job == "forced":
                    config["accel"] = "whpx"
                write(site, json.dumps(config))
                if job == "missing":
                    (self.root / "guests" / "placement.json").unlink()
                env = dict(os.environ, GUESTQ_ID=job, GUESTQ_MACHINE="remote-worker", GUESTQ_PORTBASE="47000")
                process = subprocess.run([shell, "-NoProfile", "-ExecutionPolicy", "Bypass",
                                          "-File", str(suite / leg["wrapper"]), *leg["args"]],
                                         env=env, capture_output=True, text=True, timeout=45)
                self.assertEqual(process.returncode, 4, process.stdout + process.stderr)
                run = self.root / "runs" / job
                result = json.loads((run / "result.json").read_text(encoding="ascii"))
                self.assertIn(diagnostic, result["rig_error"])
                self.assertEqual(result["checks"], dict.fromkeys(leg["required_checks"]))

    def test_xp_companion_timeout_is_not_a_setup_exit_on_replay(self):
        root = self.root
        (root / "logs").mkdir()
        logs = root / "logs"
        setup = "[05:26:14.765] SetupCopyOEMInf(rdcuaud.inf)\n"
        frame = (HERE / "x98/fixtures/xp-audio-present.txt").read_text(encoding="ascii")
        definition = dict(guest="xp", mode="present", uas_before="xhciuas", uas_after="rdcuas")
        engine = judge_x98.evaluator()
        for code in (124, 125, 999):
            write(root / "serial-setup.log", f"X98 exit SETUP.TXT {code}\n")
            for companion, installer, expected in (
                    (frame, setup, None), (frame, "", None), ("", setup, False), ("", "", False),
                    (frame + "XP signing click sent\n", setup, False),
                    (frame.replace("installer PID 160", "installer PID 161"), setup, False),
                    (frame, setup + "exit 4\n", False)):
                with self.subTest(code=code, companion=companion, installer=installer):
                    write(logs / "SETUP.TXT", companion)
                    write(logs / "SETUP.LOG", installer)
                    self.assertIs(judge_x98.reading(root, definition, engine)["setup-exit"], expected)

    def test_x98_bridge_disk_check_requires_retained_bytes(self):
        root = self.root
        logs = root / "logs"
        logs.mkdir()
        challenge = b"x" * 65536
        names = "P0U.BIN", "P0B.BIN", "A1U.BIN", "A1B.BIN"
        write(root / "x98-result.json", json.dumps(
            dict(random_sha256=digest(challenge), disk_sha256=dict.fromkeys(names, digest(challenge)))))
        definition = dict(guest="xp", mode="present", uas_before="xhciuas", uas_after="rdcuas")
        engine = judge_x98.evaluator()
        for tag in ("P0", "A1"):
            write(logs / (tag + "RW.TXT"), "rw\tuas\tG\t1\nrw\tbot\tF\t1\n")
        for name in names:
            (logs / name).write_bytes(challenge)

        def checked():
            return judge_x98.reading(root, definition, engine)["letters-rw"]

        self.assertIsNone(checked())
        (root / "challenge.bin").write_bytes(challenge)
        self.assertIsNone(checked())
        for name in names:
            (root / (name + ".disk")).write_bytes(challenge)
        self.assertIs(checked(), True)
        (root / "challenge.bin").write_bytes(b"")
        self.assertIsNone(checked())
        (root / "challenge.bin").write_bytes(challenge)
        (root / "A1B.BIN.disk").write_bytes(b"wrong")
        self.assertIs(checked(), False)

    def test_x98_rebound_requires_native_disk_to_be_child_of_rdc_ios(self):
        import runpy

        fixture = runpy.run_path(str(HERE.parent / "installer" / "test_upg_eval.py"))["ReleaseGate"]
        case = fixture()
        case.setUp()
        engine = judge_x98.evaluator()
        disk = r"esdi\storejet\rdcuuas&iosdisk&0usb&vid_46f4&pid_0003&x98uas01"
        foreign = r"usb\foreign\1"
        bridge_row = case.tree([(4, case.ios, "IOS Disk")])
        disk_row = case.tree([(5, disk, "StoreJet")])
        for tag in ("A0", "A1"):
            key = tag + "TREE.TXT"
            case.logs[key] = case.logs[key].replace(bridge_row, bridge_row + disk_row)
            case.logs[tag + "REG.TXT"] += f"dev\t{disk}\tDiskDrive\\0006\tGenDisk\t\t\t\tDISKDRV.INF\n"

        def checked():
            return engine.gate_checks(case.rec, lambda name: case.logs.get(name, ""))["rebound"]

        self.assertEqual(checked()["status"], "PASS")
        case.logs["A1REG.TXT"] += case.dev(foreign, "kbdhid")
        case.logs["A1TREE.TXT"] = case.logs["A1TREE.TXT"].replace(
            disk_row, case.tree([(5, foreign, "Foreign parent"), (6, disk, "StoreJet")]))
        rebound = checked()
        self.assertEqual(rebound["status"], "FAIL")
        self.assertIn(disk, rebound["evidence"])

    def test_x98_replay_reads_uninstall_retry_from_the_restarted_guest(self):
        import runpy

        fixture = runpy.run_path(str(HERE.parent / "installer" / "test_upg_eval.py"))["ReleaseGate"]
        case = fixture()
        case.setUp()
        case.use_nt_services()
        engine = judge_x98.evaluator()
        definition = dict(guest="xp", mode="present", uas_before="xhciuas", uas_after="rdcuas")
        root = self.root / "uninstall-retry"
        (root / "logs").mkdir(parents=True)
        write(root / "serial-final.log", "X98 exit REMOVE.TXT 4\n")
        write(root / "serial-uninstalled.log", "X98 exit U0TREE.TXT 0\n")
        for name in ("U0REG.TXT", "U0TREE.TXT"):
            write(root / "logs" / name, case.logs[name])
        write(root / "logs/REMOVE.LOG", "exit 4\n")
        write(root / "logs/REMOVE2.LOG", "exit 4\nexit 0\n")

        def uninstall():
            return judge_x98.reading(root, definition, engine)["uninstall"]

        self.assertIs(uninstall(), False)
        retry = root / "logs/helper-remove-retry.timed.tsv"
        write(retry, "1\tX98 begin abcd-remove-retry\n2\tX98 exit REMOVE2.TXT 0\n")
        self.assertIs(uninstall(), True)
        write(root / "serial-uninstalled.log", "")
        write(root / "serial-final.log", "X98 exit REMOVE.TXT 4\nX98 exit U0TREE.TXT 0\n")
        self.assertIsNone(uninstall())
        write(retry, "1\tX98 begin abcd-remove-retry\n2\tX98 exit REMOVE2.TXT 3\n")
        self.assertIs(uninstall(), False)

    def test_x98_replay_reads_giveup_after_delayed_service_start(self):
        import runpy

        fixture = runpy.run_path(str(HERE.parent / "installer" / "test_upg_eval.py"))["ReleaseGate"]
        case = fixture()
        case.setUp()
        case.giveup_fixture()
        root = self.root / "giveup"
        (root / "logs").mkdir(parents=True)
        (root / "screens").mkdir()
        (root / "screens/uninstalled-unanswered-wizard.png").write_bytes(
            judge_x98.PNG_SIGNATURE + judge_x98.PNG_END)
        write(root / "host.log", "uninstalled: unanswered wizard screenshot retained\n")
        write(root / "serial-final.log", "X98 exit REMOVE.TXT 3\nX98 exit FINBLOCK.TXT 0\n")
        write(root / "serial-uninstalled.log",
              "X98 begin abcd-uninstalled\nX98 giveup-ready abcd-uninstalled\n"
              "X98 exit CLIPDEM.TXT 0\nX98 exit CLIPMODE.TXT 0\n"
              "X98 exit NETSTART.TXT 0\nX98 exit U1TREE.TXT 0\n"
              "X98 exit FINREST.TXT 0\nX98 giveup-read abcd-uninstalled\n")
        write(root / "serial-uninstalled2.log", "X98 exit U0TREE.TXT 0\n")
        for name, log in case.logs.items():
            write(root / "logs" / name, log)
        checks = judge_x98.reading(root, case.rec, judge_x98.evaluator())
        for name in ("giveup-read", "node-removed-at-giveup", "retry-finishes", "uninstall"):
            self.assertIs(checks[name], True, name)
        write(root / "logs/U1RUN.LOG", case.logs["U1RUN.LOG"] +
              "finish: uninstall journal: the finisher's identity changed\n")
        checks = judge_x98.reading(root, case.rec, judge_x98.evaluator())
        self.assertIs(checks["giveup-read"], False)

    def test_cold_stop_before_rdc_is_not_a_shutdown_failure(self):
        root = self.root / "cold-stop"
        root.mkdir()
        failure = dict(tails={}, qemu_exit=None)

        def error(tag, os_name="me", **changes):
            cold = dict(reason=judge_x98.cold_stop_reason(tag, os_name), issue="0074", guest=os_name,
                        screen=None, registers=[])
            cold.update(changes)
            receipt = dict(boots={tag: dict(shutdown_failure=failure, cold_stop=cold)})
            return judge_x98.shutdown_evidence_error(root, receipt)

        for tag, os_name in (("prime", "me"), ("me-bot", "me"), ("prime", "98se")):
            self.assertIsNone(error(tag, os_name))
        self.assertIsNone(error("source", "98se"))
        cold = dict(reason=judge_x98.cold_stop_reason("me-bot", "me"), issue="0074", guest="me")
        health = dict(boots=dict(**{"me-bot": dict(shutdown_failure=failure, cold_stop=cold)}))
        self.assertIsNone(judge_x98.rig_health_error(health))
        health["boots"]["me-bot"] = dict(shutdown_failure=failure)
        self.assertIn("did not shut down cleanly", judge_x98.rig_health_error(health))
        self.assertIn("did not shut down cleanly", error("setup", "me"))
        self.assertIn("did not shut down cleanly", error("late-pnp", "98se"))
        self.assertIn("did not shut down cleanly", error("prime", "me", issue="0075"))
        self.assertIn("did not shut down cleanly", error("prime", "me", guest="xp"))
        receipt = dict(boots=dict(prime=dict(shutdown_failure=failure)))
        self.assertIn("did not shut down cleanly", judge_x98.shutdown_evidence_error(root, receipt))

    def test_x98_uninstall_second_retry_for_windows_2000(self):
        import runpy

        fixture = runpy.run_path(str(HERE.parent / "installer" / "test_upg_eval.py"))["ReleaseGate"]
        case = fixture()
        case.setUp()
        case.use_nt_services()
        engine = judge_x98.evaluator()
        definition = dict(guest="xp", mode="present", uas_before="xhciuas", uas_after="rdcuas")
        root = self.root / "uninstall-retry2"
        (root / "logs").mkdir(parents=True)
        write(root / "serial-final.log", "X98 exit REMOVE.TXT 4\n")
        write(root / "serial-uninstalled.log", "X98 exit U0TREE.TXT 0\n")
        for name in ("U0REG.TXT", "U0TREE.TXT"):
            write(root / "logs" / name, case.logs[name])
        write(root / "logs/REMOVE.LOG", "exit 4\n")
        write(root / "logs/REMOVE2.LOG", "exit 4\n")
        write(root / "logs/REMOVE3.LOG", "exit 3\n")
        write(root / "logs/helper-remove-retry.timed.tsv",
              "1\tX98 begin abcd-remove-retry\n2\tX98 exit REMOVE2.TXT 4\n")

        def uninstall():
            return judge_x98.reading(root, definition, engine)["uninstall"]

        self.assertIs(uninstall(), False)
        write(root / "logs/helper-remove-retry2.timed.tsv",
              "1\tX98 begin abcd-remove-retry2\n2\tX98 exit REMOVE3.TXT 3\n")
        self.assertIs(uninstall(), True)
        write(root / "logs/REMOVE3.LOG", "exit 4\n")
        write(root / "logs/helper-remove-retry2.timed.tsv",
              "1\tX98 begin abcd-remove-retry2\n2\tX98 exit REMOVE3.TXT 4\n")
        self.assertIs(uninstall(), False)

    def test_x98_bridge_replays_fixture_for_each_os(self):
        import runpy

        suite, _, sha = self.x98_stage()
        definitions = json.loads((HERE / "x98" / "legs.json").read_text(encoding="ascii"))
        write(suite / "x98" / "legs.json", json.dumps(definitions))
        shutil.copyfile(HERE / "x98" / "x98leg.ps1", suite / "x98" / "x98leg.ps1")
        runner_path = HERE / "x98" / "run_leg.py"
        spec = importlib.util.spec_from_file_location("_standalone_x98_runner", runner_path)
        runner = importlib.util.module_from_spec(spec)
        # Reproduce the standalone imports without reusing the other rigs' modules.
        with patch.object(sys, "path", [str(runner_path.parent), *sys.path]), patch.dict(sys.modules):
            for module in ("keyguard", "screens", "run_e0", "run_rdcu"):
                sys.modules.pop(module, None)
            spec.loader.exec_module(runner)
        legs = {leg["id"]: leg for leg in load_suite(suite)["legs"]}
        self.assertTrue(legs["x98-10x64-present"]["required"])
        self.assertTrue(legs["x98-10x64-late"]["required"])
        cases = ("98se-present", "me-late", "2000-late", "xp-present", "7x64-late",
                 "10x64-present", "10x64-late")
        fixture = runpy.run_path(str(HERE.parent / "installer" / "test_upg_eval.py"))["ReleaseGate"]
        gate = runpy.run_path(str(HERE.parent / "gate" / "gate.py"))
        candidate = self.root / "inputs" / "candidate.zip"
        metadata = {"candidate": {"path": str(self.root / "candidate-folder"),
                                  "sha256": sha, "zip_sha256": sha},
                    "jobs": {"x98-" + name: {"stage": {"local_path": str(self.root)}} for name in cases}}
        write(self.root / "runs" / "gate-inputs.json", json.dumps(metadata))

        for name in cases:
            definition = definitions[name]
            leg = legs["x98-" + name]
            guest, mode = definition["guest"], definition["mode"]
            nine = guest in ("98se", "me")
            site_file = self.root / "site.json"
            site = json.loads(site_file.read_text(encoding="ascii"))
            site["placement"] = leg["machine"]
            site.pop("placement_overrides", None)
            if name in ("xp-present", "7x64-late", "10x64-present"):
                site.update(placement="box2", placement_overrides=[leg["id"]])
            write(site_file, json.dumps(site))
            case = fixture()
            case.setUp()
            device, disk = case.uas, case.ios
            case.rec.update({key: definition[key] for key in ("guest", "mode", "uas_before", "uas_after")})
            if not nine:
                case.use_nt_services()
                disk = r"scsi\disk&ven_qemu&prod_harddisk\1"
            if definition.get("uas_fixture"):
                case.rec["uas_fixture"] = definition["uas_fixture"]
                device = device.replace("vid_46f4&pid_0003", "vid_174c&pid_5106")
                case.logs = {key: value.replace(case.uas, device) for key, value in case.logs.items()}
            if guest == "2000":
                case.logs["P0REG.TXT"] += "version\t5.0.2195\tService Pack 4\n"
            if guest == "1064":
                self.assertEqual((definition["uas_before"], definition["uas_after"]), ("UASPStor", "UASPStor"))
                for tag, old in (("P0", "xhciuas"), ("A0", "rdcuas"), ("A1", "rdcuas")):
                    key = tag + "REG.TXT"
                    case.logs[key] = case.logs[key].replace(f"\t{old}\t", "\tUASPStor\t")
                    self.assertIn(f"dev\t{device}\tUASPStor\t{case.uas_id}\t", case.logs[key])
            attach = "late-pnp" if nine else "final"
            if mode == "late":
                case.logs["P1REG.TXT"] = case.logs["P0REG.TXT"]
                case.logs["P1TREE.TXT"] = "".join(line for line in case.logs["P0TREE.TXT"].splitlines(True)
                                                if device not in line and case.bot not in line)
                case.rec["tree_reads"].append("P1TREE.TXT")
                case.rec["boots"].setdefault(attach, {"actions": []})["actions"].append("attach")
            case.logs["F1REG.TXT"] = case.markers
            case.logs["final-uas.log"] = case.rec["uas_trace"]
            challenge = b"x" * 65536
            case.rec["random_sha256"] = digest(challenge)
            case.logs["TEDISK.TXT"] = f"X98 TREE disk menu 0000 {disk}\n"
            case.logs["TEDEVICE.TXT"] = f"X98 TREE device menu 0000 {device}\n"
            with zipfile.ZipFile(candidate) as package:
                manifest_sha = digest(package.read("bundle/SHA256.TXT"))
                setup_sha = digest(package.read("bundle/SETUP.EXE"))

            variants = (("pass", 0, 0, "PASS"), ("disabled-menu", 2, 1, "FAIL"),
                        ("old-owner", 2, 1, "FAIL"), ("unread-menu", 4, 4, "INCOMPLETE"),
                        ("missing-image", 0, 0, "INCOMPLETE"))
            if guest == "me":
                variants += (("bot-content-mismatch", 0, 4, "INCOMPLETE"),)
            if guest == "98se":
                variants += (("final-shutdown-failed", 0, 4, "INCOMPLETE"),)
            if name == "10x64-late":
                variants += (("unexplained-exit", 2, 1, "FAIL"),
                             ("unexpected-exit", 3, 1, "FAIL"),
                             ("unexplained-incomplete", 4, 1, "FAIL"),
                             ("rig-exit", 1, 4, "INCOMPLETE"),
                             ("heartbeat-loss", 2, 4, "INCOMPLETE"))
            for variant, wrapper_exit, gate_exit, want in variants:
                with self.subTest(leg=name, evidence=variant):
                    job = f"x98upg-rc-{name}-a" if variant == "pass" else f"{name}-{variant}"
                    current = dict(case.logs)
                    rec = dict(case.rec)
                    if variant == "disabled-menu":
                        current["TEDISK.TXT"] = current["TEDISK.TXT"].replace("menu 0000", "menu 0003")
                    if variant == "old-owner":
                        binding = "rdcuas.sys" if nine else definition["uas_after"]
                        old = "xhciuas.sys" if nine else "xhciuas"
                        current["A1REG.TXT"] = current["A1REG.TXT"].replace(f"\t{binding}\t", f"\t{old}\t")
                        self.assertNotEqual(current["A1REG.TXT"], case.logs["A1REG.TXT"])

                    def standalone(argv, env):
                        work = Path(env["RDCU_X98_WORK"])
                        self.assertEqual(env["RDCU_X98_SITE"], str(site_file))
                        self.assertEqual(env["GUESTQ_ID"], job)
                        self.assertEqual(env["GUESTQ_MACHINE"], site["queue_machine"])
                        self.assertNotIn("RDCU_X98_RESUME_STORE", env)
                        self.assertNotIn("RDCU_X98_RESUME_TAG", env)
                        keep = work.parent / "results" / job
                        (work.parent / "logs").mkdir()
                        write(work.parent / "logs" / (job + ".log"), "fixture\n")
                        markers = "X98 tree-disk\nX98 tree-device\n"
                        setup = "X98 exit SETUP.TXT 3\n"
                        final = "X98 exit REMOVE.TXT 3\n" + markers + "".join(
                            f"X98 exit {key} 0\n" for key in rec["tree_reads"])

                        def read_fixture(reader):
                            reader.result.update(package_manifest_sha256=manifest_sha, setup_exe_sha256=setup_sha,
                                                 finish=rec["finish"], random_sha256=rec["random_sha256"],
                                                 heartbeat_liveness_ok=variant != "heartbeat-loss")
                            boots = {tag: {"actions": list(boot["actions"]), "lines": []}
                                     for tag, boot in rec["boots"].items()}
                            boots["setup"] = {"lines": setup.splitlines()}
                            boots["final"]["lines"] = final.splitlines()
                            if variant == "final-shutdown-failed":
                                boots["final"]["shutdown_failure"] = {
                                    "tails": {"serial": "final-shutdown-serial-tail.log",
                                              "debugcon": "final-shutdown-debugcon-tail.log"},
                                    "screen": "final-shutdown-failed.png", "qemu_exit": None,
                                }
                            reader.result["boots"] = boots
                            reader.result["setup_exit"] = reader.status("setup", "SETUP.TXT")
                            reader.result["uninstall_exit"] = reader.status("final", "REMOVE.TXT")
                            reader.artifacts = {key: value.encode("ascii") for key, value in current.items()}
                            reader.artifacts.update(dict.fromkeys(rec["disk_sha256"], challenge))
                            reader.logs.mkdir()
                            for key, value in reader.artifacts.items():
                                (reader.logs / key).write_bytes(value)
                            (reader.work / "challenge.bin").write_bytes(challenge)
                            (reader.work / "uas.img").touch()
                            (reader.work / "bot.img").touch()
                            write(reader.work / "serial-setup.log", setup)
                            if nine:
                                write(reader.logs / "helper-final.timed.tsv", "1.000\tX98 begin abcd-final\n" +
                                      "".join(f"2.000\t{line}\n" for line in final.splitlines()))
                            else:
                                write(reader.work / "serial-final.log", final)
                            write(reader.work / "serial-F1.log", "X98 done abcd-F1\n")
                            if variant == "final-shutdown-failed":
                                evidence = boots["final"]["shutdown_failure"]
                                for tail in evidence["tails"].values():
                                    write(reader.logs / tail, "shutdown tail\n")
                                reader.screens.mkdir(exist_ok=True)
                                runner.q.write_png(str(reader.screens / evidence["screen"]),
                                                   runner.q.Screen(1, 1, b"\0" * 3))
                            if guest == "me":
                                reader.note("me-bot: QMP removed flushed BOT fixture from F:")
                                reader.note("me-bot: guest confirmed BOT volume F: absent")
                                write(reader.logs / "helper-me-bot.timed.tsv",
                                      "1.000\tX98 begin abcd-me-bot\n"
                                      "2.000\tX98 bot-flushed F\n3.000\tX98 bot-unmounted F\n"
                                      "4.000\tX98 done abcd-me-bot\n5.000\tE0 POWEROFF\n"
                                      "6.000\tE0 NOTE exitwindows ok\n")
                                write(reader.logs / "M0RW.TXT", "rw\tBOT\tF\t1\n")
                                (reader.logs / "M0B.BIN").write_bytes(challenge)
                                disk = b"y" * len(challenge) if variant == "bot-content-mismatch" else challenge
                                (reader.work / "M0B.BIN.disk").write_bytes(disk)
                            reader.note("final: QMP replug completed")
                            if mode == "late":
                                reader.note(f"{attach}: QMP attach completed")
                            for role in ("disk", "device"):
                                if variant != "unread-menu" or role != "device":
                                    boots["final"]["actions"].append(f"tree-{role}")
                                reader.note(f"final: tree-{role} screenshot retained")
                                if variant != "missing-image" or role != "device":
                                    reader.screens.mkdir(exist_ok=True)
                                    runner.q.write_png(str(reader.screens / f"final-tree-{role}.png"),
                                                       runner.q.Screen(1, 1, b"\0" * 3))

                        args = [str(runner_path), name, "--work", str(keep), "--qemu", "unused", "--port", "47000"]
                        for flag in ("base", "package", "x98", "probe", "tree", "seed", "fixtures"):
                            args += ["--" + flag, "unused"]
                        with patch.object(sys, "argv", args), patch.dict(os.environ, env), \
                                patch.object(runner.Reading, "prepare"), \
                                patch.object(runner.Reading, "read_leg", autospec=True, side_effect=read_fixture), \
                                patch.object(runner, "fat_root", return_value=dict.fromkeys(rec["disk_sha256"], challenge)), \
                                contextlib.redirect_stdout(io.StringIO()):
                            runner_exit = runner.main()
                        expected = 0 if variant in ("unexplained-exit", "unexpected-exit",
                                                    "unexplained-incomplete", "rig-exit") else wrapper_exit
                        original = json.loads((keep / "result.json").read_text(encoding="ascii"))
                        self.assertEqual(runner_exit, expected, original["checks"])
                        if variant != "old-owner":
                            self.assertEqual({check["status"] for key, check in original["checks"].items()
                                              if key != "tree-eject"}, {"PASS"})
                        tree = original["checks"]["tree-eject"]
                        self.assertTrue(tree["evidence"])
                        self.assertEqual(tree["status"], {"disabled-menu": "FAIL",
                                                         "unread-menu": "NOT-READ"}.get(variant, "PASS"))
                        self.assertEqual(original["checks"]["uas-bound"]["status"],
                                         "FAIL" if variant == "old-owner" else "PASS")
                        return SimpleNamespace(returncode=wrapper_exit)

                    run = self.root / "runs" / job
                    run.mkdir()
                    with patch.object(x98_bridge, "HERE", suite), \
                            patch.object(x98_bridge, "stage_assets"), \
                            patch.dict(os.environ, {"GUESTQ_ID": job, "GUESTQ_MACHINE": "remote-worker",
                                                    "RDCU_X98_RESUME_STORE": "old", "RDCU_X98_RESUME_TAG": "final"}), \
                            patch.object(x98_bridge.subprocess, "run", side_effect=standalone):
                        self.assertEqual(x98_bridge.run_bridge(name, run, "unused"), gate_exit)
                    self.assertTrue((run / "x98-result.json").is_file())
                    self.assertTrue((run / "x98-wrapper.log").is_file())
                    queues = [{"queue_state": "done" if gate_exit == 0 else "failed", "exit": gate_exit}]
                    if want == "INCOMPLETE":
                        queues.append({"queue_state": "done", "exit": 0})
                    for queued in queues:
                        judged = gate["judge_leg"](HERE, leg, run, metadata, queued, {})
                        self.assertEqual(judged["verdict"], want, judged)
                        if variant == "old-owner":
                            self.assertIs(judged["checks"]["uas-bound"], False)
                        if variant == "disabled-menu":
                            self.assertIs(judged["checks"]["tree-eject"], False)
                        if variant in ("unread-menu", "missing-image"):
                            self.assertIsNone(judged["checks"]["tree-eject"])
                        if variant in ("unexplained-exit", "unexpected-exit", "unexplained-incomplete"):
                            self.assertIs(judged["checks"]["standalone-exit"], False)
                    if guest == "me" and variant == "pass":
                        removal = b"me-bot: QMP removed flushed BOT fixture from F:"
                        absent = b"me-bot: guest confirmed BOT volume F: absent"
                        nl = b"\r\n"
                        mutations = (
                            ("host.log", None),
                            ("host.log", (b"from F:", b"from G:")),
                            ("host.log", (b"volume F:", b"volume G:")),
                            ("host.log", (nl.join((removal, absent)), nl.join((absent, removal)))),
                            ("logs/M0RW.TXT", (b"BOT\tF", b"BOT\tG")),
                            ("logs/helper-me-bot.timed.tsv", (b"unmounted F", b"unmounted G")),
                            ("logs/helper-me-bot.timed.tsv", (b"E0 POWEROFF", b"E0 NOTE")),
                            ("logs/helper-me-bot.timed.tsv",
                             (b"E0 POWEROFF", b"E0 POWEROFF\n5.500\tX98 bot-unmounted F")),
                            ("logs/M0B.BIN", (challenge, b"y" * len(challenge))),
                            ("M0B.BIN.disk", None),
                            ("M0B.BIN.disk", (challenge, challenge[:-1])),
                        )
                        for filename, replacement in mutations:
                            with self.subTest(missing_or_changed=filename, replacement=replacement is not None):
                                path = run / filename
                                saved = path.read_bytes()
                                try:
                                    if replacement is None:
                                        path.unlink()
                                    else:
                                        self.assertIn(replacement[0], saved)
                                        path.write_bytes(saved.replace(*replacement))
                                    judged = judge_x98.judge_leg(leg, run, sha, None)
                                    self.assertEqual(judged["verdict"], "INCOMPLETE", judged)
                                    self.assertIn("BOT flush", judged["reason"])
                                finally:
                                    path.write_bytes(saved)
                        paths = [run / filename for filename in
                                 ("challenge.bin", "M0B.BIN.disk", "logs/M0B.BIN")]
                        try:
                            for path in paths:
                                path.write_bytes(challenge[:-1])
                            judged = judge_x98.judge_leg(leg, run, sha, None)
                            self.assertEqual(judged["verdict"], "INCOMPLETE", judged)
                            self.assertIn("BOT flush", judged["reason"])
                        finally:
                            for path in paths:
                                path.write_bytes(challenge)
                    if variant == "final-shutdown-failed":
                        judged = judge_x98.judge_leg(leg, run, sha, None)
                        reason = "final: Windows did not shut down cleanly"
                        self.assertEqual(judged["verdict"], "INCOMPLETE", judged)
                        self.assertEqual(judged["reason"], reason)
                        for filename in ("logs/final-shutdown-serial-tail.log",
                                         "logs/final-shutdown-debugcon-tail.log",
                                         "screens/final-shutdown-failed.png"):
                            evidence = run / filename
                            saved = evidence.read_bytes()
                            try:
                                for empty in (False, True):
                                    with self.subTest(artifact=filename, empty=empty):
                                        if empty:
                                            evidence.write_bytes(b"")
                                        else:
                                            evidence.unlink()
                                        judged = judge_x98.judge_leg(leg, run, sha, None)
                                        self.assertEqual(judged["verdict"], "INCOMPLETE", judged)
                                        self.assertEqual(judged["reason"], reason +
                                                         f" (missing or invalid shutdown artifact {filename})")
                            finally:
                                evidence.write_bytes(saved)
                    if variant == "unexplained-exit":
                        # Retained bridge receipts from before the exit fix had no failing check.
                        path = run / "result.json"
                        old = json.loads(path.read_text(encoding="ascii"))
                        del old["checks"]["standalone-exit"]
                        old["rig_error"] = "x98leg.ps1 exit 2"
                        write(path, json.dumps(old))
                        judged = gate["judge_leg"](HERE, leg, run, metadata, {"queue_state": "failed", "exit": 4}, {})
                        self.assertEqual(judged["verdict"], "FAIL", judged)
                        self.assertIs(judged["checks"]["standalone-exit"], False)

    def test_x98_bridge_and_premise(self):
        import runpy

        shell = shutil.which("powershell") or shutil.which("pwsh")
        if not shell:
            self.skipTest("PowerShell unavailable")
        suite, leg, sha = self.x98_stage()
        wrapper = suite / leg["wrapper"]
        for job, expected in (("fixture", 0), ("source-fail", 4),
                              ("rig-and-product-fail", 1), ("uas-attach-fail", 4), ("legacy", 4)):
            with self.subTest(job):
                if job == "legacy":
                    write(suite / "x98" / "x98leg.ps1", "throw 'legacy wrapper was invoked'\n")
                    site = json.loads((self.root / "site.json").read_text(encoding="ascii"))
                    del site["x98"]["source"]
                    write(self.root / "site.json", json.dumps(site))
                env = dict(os.environ, GUESTQ_ID=job, GUESTQ_MACHINE="remote-worker", GUESTQ_PORTBASE="47000")
                process = subprocess.run([shell, "-NoProfile", "-ExecutionPolicy", "Bypass",
                                          "-File", str(wrapper), *leg["args"]],
                                         env=env, capture_output=True, text=True, timeout=45)
                self.assertEqual(process.returncode, expected, process.stdout + process.stderr)
                root = suite.parent / "runs" / job
                result = json.loads((root / "result.json").read_text(encoding="ascii"))
                self.assertEqual((result["candidate_sha256"], result["leg"], result["flakes"]),
                                 (sha, leg["id"], []))
                self.assertEqual(list((self.root / "work").iterdir()), [])
                evidence = {"x98-result.json", "serial-setup.log", "logs", "x98-wrapper.log", "result.json"}
                self.assertEqual({path.name for path in root.iterdir()},
                                 {"result.json"} if job == "legacy" else evidence)
                self.assertIn(f"exit {expected}; end ", root.with_suffix(".log").read_text(encoding="ascii"))
                if job == "legacy":
                    self.assertEqual(result["rig_error"], x98_bridge.BLOCKED)
                    self.assertIn("x98.source", result["steps"]["asset_error"])
                    judged = judge_x98.judge_leg(leg, root, sha, None)
                    self.assertEqual((judged["verdict"], judged["reason"]), ("INCOMPLETE", x98_bridge.BLOCKED))
                    continue
                if job == "source-fail":
                    self.assertIsNone(result["checks"]["x98-before"])
                    self.assertEqual(result["steps"]["standalone_exit"], 2)
                    original = json.loads((root / "x98-result.json").read_text(encoding="ascii"))
                    self.assertEqual(original["checks"]["x98-before"]["status"], "FAIL")
                    continue
                if job == "uas-attach-fail":
                    self.assertEqual(result["steps"]["standalone_exit"], 1)
                    original = json.loads((root / "x98-result.json").read_text(encoding="ascii"))
                    self.assertIsNone(original["rig_error"])
                    self.assertEqual(result["rig_error"], original["uas_fixture_error"])
                    self.assertIs(result["checks"]["uas-bound"], False)
                    self.assertIs(result["checks"]["uninstall"], False)
                    engine = judge_x98.evaluator()
                    gate = runpy.run_path(str(HERE.parent / "gate" / "gate.py"))
                    metadata = {"candidate": {"path": str(self.root / "inputs/candidate.zip"), "sha256": sha}}
                    with (patch.object(judge_x98, "HERE", suite),
                          patch.object(judge_x98, "evaluator", return_value=engine)):
                        judged = gate["judge_leg"](suite, leg, root, metadata, {},
                                                   {suite / "judge_x98.py": judge_x98.judge_leg})
                    self.assertEqual(judged["verdict"], "INCOMPLETE")
                    for name in ("uas-bound", "uninstall"):
                        self.assertIsNone(judged["checks"][name])
                        self.assertIs(judged["observed_checks"][name], False)
                    self.assertIn(result["rig_error"], judged["reason"])
                    self.assertIn("registry residue:\nRdcuFin", judged["reason"])
                    continue
                if job == "rig-and-product-fail":
                    self.assertEqual(result["rig_error"], "fixture rig error")
                    with patch.object(judge_x98, "HERE", suite), \
                            patch.object(judge_x98, "evaluator", return_value=type("Engine", (), {"gate_checks": None})), \
                            patch.object(judge_x98, "reading", return_value=result["checks"]):
                        judged = judge_x98.judge_leg(leg, root, sha, None)
                    self.assertEqual(judged["verdict"], "FAIL")
                    self.assertIs(judged["checks"]["rebound"], False)
                    continue
                self.assertIsNone(result["rig_error"])
                self.assertEqual(result["checks"], dict.fromkeys(leg["required_checks"], True))
                for evidence in ("x98-result.json", "serial-setup.log", "logs/P0REG.TXT", "x98-wrapper.log"):
                    self.assertTrue((root / evidence).is_file(), evidence)
                with patch.object(judge_x98, "HERE", suite), \
                        patch.object(judge_x98, "evaluator", return_value=type("Engine", (), {"gate_checks": None})):
                    for check in (None, *PREMISE, "rebound"):
                        readings = dict(result["checks"])
                        if check:
                            readings[check] = False
                        with patch.object(judge_x98, "reading", return_value=readings):
                            judged = judge_x98.judge_leg(leg, root, sha, None)
                        want = ("INCOMPLETE" if check in PREMISE else "FAIL" if check else "PASS")
                        self.assertEqual(judged["verdict"], want, check)
                        if check in PREMISE:
                            self.assertEqual(judged["reason"], "xHCI98 premise not established")
                            self.assertIsNone(judged["checks"][check])
                    readings = dict(result["checks"], rebound=False)
                    readings["x98-before"] = readings["letters-rw"] = False
                    with patch.object(judge_x98, "reading", return_value=readings):
                        judged = judge_x98.judge_leg(leg, root, sha, None)
                    self.assertEqual(judged["verdict"], "FAIL")
                    self.assertIsNone(judged["checks"]["letters-rw"])
                    self.assertIs(judged["checks"]["rebound"], False)

    def test_runner_requires_queue(self):
        with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit) as exc:
            with patch.object(sys, "argv", ["run_leg.py", "xp-upg", "--site", "unused", "--inputs",
                                           "unused", "--work", str(self.root), "--port", "47000"]):
                run_leg.main()
        self.assertEqual(exc.exception.code, 2)


class Issue0089Legs(unittest.TestCase):
    """Issue 0089's legs carry their flags and their own checks through the runner's
    verdict, the gate's leg list and the offline replay."""

    def test_required_checks(self):
        import legs_x98
        legs = {leg["id"]: leg for leg in legs_x98.expand(HERE / "x98" / "legs.json", True)}
        self.assertEqual(legs["x98-7x64-present-rbfail"]["required_checks"],
                         list(legs_x98.FORCE_RB_CHECKS))
        nostreams = legs["x98-7x64-present-nostreams"]["required_checks"]
        self.assertNotIn("tree-eject", nostreams)
        self.assertIn("uas-bound", nostreams)
        self.assertIn("tree-eject", legs["x98-7x64-present"]["required_checks"])
        self.assertEqual(legs["x98-7x64-present-uasredo"]["required_checks"],
                         legs["x98-7x64-present"]["required_checks"] + ["uas-reinstalled"])

    def test_replay_carries_flags(self):
        definitions = json.loads((HERE / "x98" / "legs.json").read_text(encoding="ascii"))
        for name, key in (("7x64-present-nostreams", "streams_off"),
                          ("7x64-present-rbfail", "force_rollback_fail"),
                          ("7x64-present-uasredo", "force_uas_fail"),
                          ("7x64-present", None)):
            seen = {}

            def gate_checks(rec, log, seen=seen):
                seen.update(rec)
                return {}

            engine = SimpleNamespace(gate_checks=gate_checks, gate_trigger=lambda text: None,
                                     gate_xp_signing_wait=lambda *a: False)
            with tempfile.TemporaryDirectory() as tmp:
                judge_x98.reading(Path(tmp), definitions[name], engine)
            for flag in ("streams_off", "force_rollback_fail", "force_uas_fail"):
                self.assertIs(seen.get(flag, False), flag == key, (name, flag))


if __name__ == "__main__":
    unittest.main(verbosity=2)
