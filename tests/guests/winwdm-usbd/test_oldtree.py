"""Host-only checks and media round trips; never starts a guest."""
import os
import shutil
import types
import unittest
import uuid
import json
from contextlib import contextmanager
from unittest.mock import patch

import oldtree as T
import run_oldtree as R


@contextmanager
def scratch():
    # Use inherited directory permissions for restricted host sessions.
    root = os.path.abspath(os.path.join(R.I.HERE, "..", "..", "..", "out", "oldtree-selftest"))
    work = os.path.join(root, uuid.uuid4().hex)
    os.makedirs(work)
    try:
        yield work
    finally:
        assert os.path.commonpath([root, os.path.abspath(work)]) == root
        shutil.rmtree(work)


def b(text):
    return R.W.crlf(text)


def fixture(system="nt40", leg="ich9", offered=False):
    report = "RDC USB Tree - report\n"
    for ctl in R.O.LEGS[leg]["ctl"]:
        report += ("USB host controller (rdcuehci)\n  Root hub: RDCURH%d\n"
                   "  Instance ID: %s\\WDMHOST&%d\n"
                   "  Driver key: not read on this version of Windows.\n" %
                   (len(report), R.O.CTL[ctl]["pci"], len(report)))
    reason = "can be stopped now" if offered else "not now: no disk on it"
    devices = (T.C.HEAD_USB + "\n  QEMU USB stick\n    id=USB\\" + T.STICK + "\\1\n    " + reason +
               "\n\n" + T.C.END_STOP + "\n")
    codes = "report 0\ndevices 0\nsettings 0\ngui1 0\n"
    if system == "nt351":
        codes += "gui2 0\n"
    if system in ("nt31", "nt35"):
        codes = "report 0\ngui1 1\n"
    return {"REPORT.TXT": b(report), "DEVICES.TXT": b(devices),
            "SETTINGS.TXT": b("Settings\n  Logging\n    RdcUsbLogDebugView: 0; default 0\n"),
            "EXITS.TXT": b(codes), "GUI1.TXT": b(T.REFUSAL), "DONE.TXT": b("DONE\n")}


class Checks(unittest.TestCase):
    def failed(self, files, system="nt40", leg="ich9"):
        return [w for w, v, _ in T.checks(system, leg, files, ("gui1", "gui2")) if v == T.FAIL]

    def test_expected_systems_and_legs(self):
        for system in ("nt40", "nt351", "nt35", "nt31", "osr2"):
            for leg in ("ich9", "ohci"):
                self.assertEqual([], self.failed(fixture(system, leg), system, leg))

    def test_missing_evidence_is_not_pass(self):
        checks = T.checks("nt40", "ich9", {})
        self.assertTrue(checks)
        self.assertTrue(all(v == T.NOT_READ for _, v, _ in checks))

    def test_each_controller_and_root_required(self):
        for ctl in R.O.LEGS["ich9"]["ctl"]:
            f = fixture()
            f["REPORT.TXT"] = f["REPORT.TXT"].replace(R.O.CTL[ctl]["pci"].encode(), b"PCI\\MISSING")
            self.assertTrue(self.failed(f))
        f = fixture()
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(b"Root hub:", b"No hub:")
        self.assertTrue(self.failed(f))

    def test_wrong_service_and_missing_keys_are_distinct(self):
        f = fixture()
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(b"(rdcuehci)", b"(driver not read)")
        self.assertTrue(self.failed(f))
        f = fixture()
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(b"Driver key: not read on this version of Windows.", b"no driver is installed")
        self.assertTrue(self.failed(f))

    def test_wrong_exit_and_broken_list(self):
        for step in (b"report", b"devices", b"settings", b"gui1"):
            f = fixture()
            f["EXITS.TXT"] = f["EXITS.TXT"].replace(step + b" 0", step + b" 9")
            self.assertTrue(self.failed(f))
        for old, new in ((b"    id=", b"    bad="), (b"not now: no disk on it", b"not now: "),
                         (T.STICK.encode(), b"VID_FFFF&PID_FFFF"), (b"\r\n", b"\n")):
            f = fixture()
            f["DEVICES.TXT"] = f["DEVICES.TXT"].replace(old, new)
            self.assertTrue(self.failed(f))

    def test_w95_eject_requires_the_list_id_and_later_list(self):
        f = fixture("osr2", offered=True)
        f.update({"EJECT.ID": b("USB\\" + T.STICK + "\\1"),
                  "AFTER.TXT": b(T.C.HEAD_USB + "\n" + T.C.END_NONE + "\n")})
        f["EXITS.TXT"] += b("eject 0\nafter 0\n")
        self.assertEqual([], self.failed(f, "osr2"))
        f["EJECT.ID"] = b("USB\\OTHER\\1")
        self.assertTrue(self.failed(f, "osr2"))
        del f["EJECT.ID"]
        self.assertIn(T.NOT_READ, [v for w, v, _ in T.checks("osr2", "ich9", f) if w == "eject uses list id"])

    def test_plain_refusal_requires_captured_text(self):
        f = fixture("nt35")
        f["GUI1.TXT"] = b("A different error")
        self.assertTrue(self.failed(f, "nt35"))
        del f["GUI1.TXT"]
        self.assertTrue(any(w == "old NT window refusal" and v == T.NOT_READ
                            for w, v, _ in T.checks("nt35", "ich9", f)))

    def test_incomplete_list_does_not_claim_missing_stick_read(self):
        f = fixture()
        f["DEVICES.TXT"] = b(T.C.HEAD_USB + "\n" + T.C.INCOMPLETE + "\n" + T.C.END_NONE + "\n")
        checks = T.checks("nt40", "ich9", f)
        self.assertTrue(any(w == "stick listed with removal reason" and v == T.NOT_READ for w, v, _ in checks))

    def test_duplicate_exit_is_refused(self):
        f = fixture()
        f["EXITS.TXT"] += b("report 0\n")
        self.assertTrue(self.failed(f))


class Media(unittest.TestCase):
    def test_nt_media_roundtrip(self):
        root = os.path.normpath(os.path.join(R.I.HERE, "..", "..", ".."))
        with scratch() as work:
            pkg = os.path.join(work, "pkg")
            os.mkdir(pkg)
            for name in R.I.HOST_FILES + ["rdcuehci.sys", "RDCUTR32.EXE", "RDCUTRUN.EXE"]:
                with open(os.path.join(pkg, name), "wb") as f:
                    f.write(b"synthetic payload " + name.encode())
            a = types.SimpleNamespace(tree=os.path.join(pkg, "RDCUTR32.EXE"),
                                      runner=os.path.join(pkg, "RDCUTRUN.EXE"), leg="ich9")
            media = R.Media(a)
            source = os.path.join(root, "src", "wdm", "ehci", "rdcuehcw.inf")
            with open(source, "rb") as f:
                inf = f.read()
            with open(os.path.join(pkg, "rdcuehcw.inf"), "wb") as f:
                f.write(inf)
            for system in R.W.NT_SCALE:
                for leg in ("ich9", "ohci"):
                    run = os.path.join(work, system + leg)
                    os.mkdir(run)
                    image = os.path.join(run, "floppy.img")
                    media.nt(pkg, system, leg, "rdcuehcw.inf", "rdcuehci", "rdcuehci.sys", image, run)
                    self.assertEqual(inf, R.I.floppy.get(image, "RDCUEHCW.INF"))
                    self.assertEqual(open(a.tree, "rb").read(), R.I.floppy.get(image, "RDCUTR32.EXE"))
                    cmd = R.I.floppy.get(image, "RUN.CMD").decode()
                    self.assertIn("hostctl start", cmd)
                    self.assertNotIn("hostctl restart", cmd)
                    self.assertNotIn("hostctl eject", cmd)
                    self.assertIn("rdcutrun.exe " + R.guest_system(system), cmd)
                    self.assertNotIn("\n", cmd.replace("\r\n", ""))

    def test_w95_media_and_recollection(self):
        # Use a synthetic FAT12 boot image: no boot code is executed.
        with scratch() as work:
            pkg = os.path.join(work, "pkg")
            os.mkdir(pkg)
            for name in ("WINWDM.386", "rdcuehci.sys", "rdcupg.dll", "RDCUTR32.EXE", "RDCUTRUN.EXE"):
                with open(os.path.join(pkg, name), "wb") as f:
                    f.write(name.encode())
            source = os.path.join(R.I.HERE, "..", "..", "..", "src", "wdm", "ehci", "rdcuehcw.inf")
            with open(source, "rb") as src, open(os.path.join(pkg, "rdcuehcw.inf"), "wb") as dst:
                dst.write(src.read())
            boot = os.path.join(work, "boot.img")
            R.I.floppy.make(boot, [])
            a = types.SimpleNamespace(tree=os.path.join(pkg, "RDCUTR32.EXE"),
                                      runner=os.path.join(pkg, "RDCUTRUN.EXE"), leg="ohci")
            m = R.Media(a)
            fa, fb, fc = m.w95(pkg, boot, "rdcuehcw.inf", "rdcuehci.sys", work)
            self.assertEqual(R.I.floppy.get(fc, "RDCUPG.DLL"), b"rdcupg.dll")
            cmd = R.I.floppy.get(fc, "COLLECT.BAT")
            self.assertIn(b"IF EXIST A:\\TREEGO.TXT A:\\RDCUTRUN.EXE osr2", cmd)
            self.assertNotIn("TREEGO.TXT", R.W.Fat12(open(fc, "rb").read()).names())
            R.update(fc, {"DONE.TXT": b"old", "DEVICES.TXT": b"old", "CLS.REG": b"old"})
            self.assertTrue(m.recollect(fc))
            names = R.W.Fat12(open(fc, "rb").read()).names()
            self.assertIn("TREEGO.TXT", names)
            for n in ("DONE.TXT", "DEVICES.TXT", "CLS.REG"):
                self.assertNotIn(n, names)
            self.assertIn("RDCUTR32.EXE", names)

    def test_monitor_waits_and_closes_once(self):
        with scratch() as work:
            a = types.SimpleNamespace(run=work, system="nt351", op="nt")
            m = R.Monitor(a)
            calls = []
            g = types.SimpleNamespace(shot=lambda p: calls.append(os.path.basename(p)),
                                      q=types.SimpleNamespace(key=lambda k: calls.append(k)))
            with patch.object(R.I.floppy, "get", return_value=b"gui2"), patch.object(R.time, "monotonic", side_effect=[0, 0, 39, 40, 80]):
                for _ in range(4):
                    m.poll(g, "unused")
            self.assertEqual(1, calls.count("alt-f4"))
            self.assertIn("tree-gui2-40s.png", calls)
            self.assertEqual(["gui2"], m.screens)

    def test_monitor_old_nt_answers_refusal(self):
        with scratch() as work:
            a = types.SimpleNamespace(run=work, system="nt35", op="nt")
            m = R.Monitor(a)
            keys = []
            g = types.SimpleNamespace(shot=lambda p: None, q=types.SimpleNamespace(key=keys.append))
            with patch.object(R.I.floppy, "get", return_value=b"gui1"), patch.object(R.time, "monotonic", side_effect=[0, 0, 41]):
                m.poll(g, "unused")
                m.poll(g, "unused")
            self.assertEqual(["ret"], keys)

    def test_monitor_confirms_eject_once(self):
        with scratch() as work:
            a = types.SimpleNamespace(run=work, system="osr2", op="nt")
            m = R.Monitor(a)
            keys, shots = [], []
            g = types.SimpleNamespace(shot=shots.append, q=types.SimpleNamespace(key=keys.append))
            with patch.object(R.I.floppy, "get", return_value=b"eject"), patch.object(R.time, "monotonic", side_effect=[0, 0, 41]):
                for _ in range(3):
                    m.poll(g, "unused")
            self.assertEqual(["ret"], keys)
            self.assertTrue(any(p.endswith("tree-eject-confirm.png") for p in shots))

    def test_result_exit_contract(self):
        for initial, broken, done, want in ((0, False, True, 0), (0, True, True, 1),
                                            (0, False, False, 2), (2, True, True, 2), (3, True, True, 3)):
            with scratch() as work:
                a = types.SimpleNamespace(run=work, system="nt40", op="nt", leg="ich9", name="rdcuehci",
                                          monitor=types.SimpleNamespace(screens=[]), inf_text="unused")
                files = fixture()
                if broken:
                    files["EXITS.TXT"] = b("report 9\n")
                if not done:
                    del files["DONE.TXT"]
                with patch.object(R, "get_files", return_value=files), patch.object(R.I, "nt_texts", return_value={"tree": ""}), \
                        patch.object(R.O, "model_checks", return_value=[]), patch.object(R.W, "say"):
                    self.assertEqual(want, R.finish(a, initial, {}))
                with open(os.path.join(work, "result.json")) as f:
                    self.assertEqual(want, json.load(f)["exit"])


if __name__ == "__main__":
    unittest.main()
