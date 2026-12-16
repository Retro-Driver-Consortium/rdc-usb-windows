"""Host-only checks and media round trips; never starts a guest."""
import os
import shutil
import types
import unittest
import uuid
import json
import re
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


def port_block(ctl, port, device=None, key="(not reported)", label=None):
    """One port's row and details as the Tree writes them: '(empty)' with
    its 'no device connected' line, or a device with VID:PID and driver key."""
    pci = R.O.CTL[ctl]["pci"]
    if device is None:
        return ("        [Port %d] %s\n"
                "            | USB port %d on %s\n"
                "            |   Connection:    no device connected\n\n" % (port, label or "(empty)", port, pci))
    return ("        [Port %d] %s\n"
            "            | USB port %d on %s\n"
            "            |   Connection:    device connected\n"
            "            |   VID:PID:       %s\n"
            "            |   Driver key:    %s\n\n" % (port, label or "USB device %s  Full Speed" % device, port, pci, device, key))


def report_text(leg, hub=True, key="(not reported)", extra=None, drop=()):
    """A report shaped like the Tree's: a section per controller with its root
    hub, a subtree and a row with details for each root port, the rig's devices
    on the ports EXPECT names. EXTRA maps (controller, port) to (VID:PID, key)
    or (None, None) for an empty port; DROP names (controller, port) pairs whose
    device is left out."""
    out = "RDC USB Tree 0.1.4.0 - report\n\nUSB\n\n"
    ctls = R.O.LEGS[leg]["ctl"]
    extra = extra or {}
    for i, ctl in enumerate(ctls):
        out += ("    %s&SUBSYS_11001AF4&REV_00  (rdcuehci) - vendor\n"
                "        | USB host controller (rdcuehci)\n"
                "        |   Opened as:     RDCUEHC%d\n"
                "        |   Root ports:    2\n"
                "        |   Root hub:      RDCUEHRH%d\n\n"
                "      Driver log (rdcuehci)\n"
                "          | %s\n"
                "          | \n"
                "          | rdcuehci driver log\n"
                "          | \n"
                "          |   The driver's lines, oldest first:\n"
                "          | usbnt: rdcuehci.sys loaded\n\n" % (R.O.CTL[ctl]["pci"], i, i + 1, R.O.CTL[ctls[0]]["pci"]))
        if hub:
            out += "      Root hub - 2 ports\n          | Root hub of RDCUEHC%d\n\n" % i
            for port in (1, 2):
                dev = dict(T.EXPECT.get(leg, {}).get(ctl, [])).get(port)
                if (ctl, port) in drop:
                    dev = None
                if (ctl, port) in extra:
                    out += port_block(ctl, port, extra[(ctl, port)][0], extra[(ctl, port)][1] or key)
                elif dev:
                    out += port_block(ctl, port, dev, key)
                else:
                    out += port_block(ctl, port)
    return out + "  PCI and bridge diagnostics\n    OS   x\nend of device report\n\n"


def unified_report(legacy, leg):
    title, _, tree = legacy.partition("\n\n")
    tree = re.sub(r"(?m)^(      Driver log \(rdcuehci\)\n)(?: +\|[^\n]*\n)+",
                  r"\1          | The driver log is in the USB host controllers part above.\n", tree)
    ctls = R.O.LEGS[leg]["ctl"]
    controllers = []
    for i, ctl in enumerate(ctls, 1):
        lines = ("  The driver's lines, oldest first:\nusbnt: rdcuehci.sys loaded\n" if i == 1 else
                 "  Text ring:   16384 bytes\n  The driver's lines are one log for all its controllers.\n")
        controllers.append("Controller %d of %d: QEMU EHCI\n\nDevice Manager entry\n"
                           "  Instance ID:   %s&SUBSYS_11001AF4&REV_00\n  Driver:        rdcuehci\n\n"
                           "rdcuehci driver log\n%s" % (i, len(ctls), R.O.CTL[ctl]["pci"], lines))
    return (title + "\nMade by: /report\n\n"
            "USB host controllers (%d)\n========================\n\n" % len(ctls) +
            "\n".join(controllers) + "\nSetup's log\n===========\n\n"
            "The device tree\n===============\n\n" + tree.replace("end of device report\n\n", "End of the report.\n"))


def host_tree(stick=True):
    text = "0 started rdcuehci PCI\\VEN_8086&DEV_2934 [0] \\Device\\WdmPdo0\n"
    text += "  1 no-driver - USB\\VID_0627&PID_0001 [1-2] \\Device\\RDCUEHD1 caps:00000094\n"
    if stick:
        text += "  2 no-driver - USB\\" + T.STICK + " [1-3] \\Device\\RDCUEHD2 caps:00000094\n"
    return text


def started_tree(leg, name="rdcuehci"):
    """HOSTCTL's tree with each of the leg's controllers started under NAME and
    its root hub below it."""
    out = ""
    for i, ctl in enumerate(R.O.LEGS[leg]["ctl"]):
        out += "0 started %s %s&SUBSYS_11001AF4&REV_00 [0] \\Device\\WdmPdo%d\n" % (name, R.O.CTL[ctl]["pci"], i)
        out += "  1 started %s %s [0] \\Device\\RDCUEHRH%d\n" % (name, R.O.CTL[ctl]["hub"], i)
    return out


def captions(*lines):
    """Caption records as the guest runner writes them: 'K|text' becomes
    'K|dddd|text' (dddd the text's length) and CR LF, in UTF-16LE after a
    byte order mark."""
    return b"\xff\xfe" + "".join("%s|%04d|%s\r\n" % (x[0], len(x) - 2, x[2:]) for x in lines).encode("utf-16-le")


# /set /show on Windows 95 with rdcuehci's controllers (design record 0255),
# its rows as the Tree fits them to 79 columns: a row whose value column is
# past half the width goes on at its own indent, another at the value's.
EHCI_ROWS_TEXT = (
    "  USB 2.0 and 1.1 (rdcuehci)\n"
    "    RdcUsbForceBulkOnly: {fbo}; default 1 (Bulk-Only)\n"
    "    RdcUsbBulkOnlyOwnId (advanced): 1 (on); default 1 (on)\n"
    "    RdcUsbVendorConfig (advanced): {vc};\n"
    "    default 1 (choose the vendor-specific one)\n"
    "    RdcUsbUsb3Hubs (advanced): 1 (its SuperSpeed part too); default 1 (its\n"
    "                               SuperSpeed part too)\n"
    "    RdcUsbHubMultiTt (advanced): 0 (one translator for all its ports);\n"
    "                                 default 0 (one translator for all its ports)\n"
    "    RdcUsbDisableControllers (advanced): 0; default 0\n"
    "    RdcUsbOhciOutPackets (advanced): 0; default 0\n"
    "    RdcUsbInterruptMode (advanced): 0 - automatic; default 0 - automatic\n")
EHCI_SET1 = "Settings\n\n" + EHCI_ROWS_TEXT.format(fbo="0 (UAS where supported)", vc="1 (choose the vendor-specific one)")
EHCI_SET2 = "Settings\n\n" + EHCI_ROWS_TEXT.format(fbo="1 (Bulk-Only)", vc="0 (keep the first configuration)")
EHCI_SET4 = "Settings\n\n" + EHCI_ROWS_TEXT.format(fbo="0 (UAS where supported)", vc="0 (keep the first configuration)")


def ehci_reg(vc, fbo, t=3, n=1, mwvc=1):
    """The runner's reg_dump file for n controllers of rdcuehci and a root
    hub; vc None: VendorConfig absent from the controller keys."""
    v = "-" if vc is None else "%d:%d" % (t, vc)
    return ("".join("key %04d desc=USB Open Host Controller (RDC); RdcUsbVendorConfig=%s RdcUsbForceBulkOnly=%d:%d\r\n"
                    % (10 + i, v, t, fbo) for i in range(n)) +
            "key 0001 desc=USB Root Hub (RDC); RdcUsbVendorConfig=- RdcUsbForceBulkOnly=-\r\n"
            "machine; RdcUsbVendorConfig=4:%d RdcUsbForceBulkOnly=4:0\r\nend\r\n" % mwvc)


def fixture(system="nt40", leg="ich9", offered=False):
    report = report_text(leg)
    reason = "can be stopped now" if offered else "not now: no disk on it"
    devices = (T.C.HEAD_USB + "\n  QEMU USB stick\n    id=USB\\" + T.STICK + "\\1\n    " + reason +
               "\n\n" + T.C.END_STOP + "\n")
    codes = "report 0\ndevices 0\nsettings 0\ngui1 0\n"
    if not system.startswith("nt"):
        codes = codes.replace("gui1 0", "setehci 3\nsettings2 0\nsetback 3\nsettings3 0\nsettings4 0\nsetfb 3\nseton 3\ngui1 0")
    if system == "nt351":
        codes += "gui2 0\n"
    if system in ("nt31", "nt35"):
        codes = "report 0\ngui1 0\n"
    done = "DONE %d\r\n" % len(codes.splitlines())
    files = {"RUNOK.TXT": b"RUNOK \r\n", "REPORT.TXT": b(report), "DEVICES.TXT": b(devices),
             "SETTINGS.TXT": b("Settings\n\n" if system.startswith("nt") else EHCI_SET1),
             "EXITS.TXT": b(codes), "GUI1.TXT": captions("T|RDC USB Tree 0.1.4.0", "C|ok"), "DONE.TXT": done.encode()}
    if system in ("nt31", "nt35"):
        del files["DEVICES.TXT"], files["SETTINGS.TXT"]
    if system == "nt351":
        files["GUI2.TXT"] = captions("T|RDC USB Tree 0.1.4.0", "C|ok")
    if not system.startswith("nt"):
        files["TSET2.TXT"] = b(EHCI_SET2)
        files["TSET3.TXT"] = b(EHCI_SET1)
        files["REG0.TXT"] = b"SEED 0\r\n"
        nc = len(R.O.LEGS[leg]["ctl"])
        files["REG1.TXT"] = ehci_reg(1, 0, 3, nc).encode("ascii")
        files["REG2.TXT"] = ehci_reg(0, 1, 4, nc).encode("ascii")
        files["REG3.TXT"] = ehci_reg(1, 0, 4, nc).encode("ascii")
        files["REGF.TXT"] = b"FALLBACK 0\r\n"
        files["REG4.TXT"] = ehci_reg(None, 0, 4, nc, 0).encode("ascii")
        files["TSET4.TXT"] = b(EHCI_SET4)
        files["SETFB.TXT"] = b("Windows must restart.\n")
        files["REG5.TXT"] = ehci_reg(0, 0, 4, nc, 0).encode("ascii")
        files["SETEHCI.TXT"] = files["SETBACK.TXT"] = b("Windows must restart.\n")
        # the scoped write: key 0010 by its instance id, the first of the leg's
        files["ON.TXT"] = (b"".join(b"map %04d PCI\\VEN_8086&DEV_293A&SUBSYS_11001AF4&REV_03\\BUS_00&DEV_1D&FUNC_%02d\r\n"
                                    % (10 + i, i) for i in range(nc)) +
                           b"on 0010 PCI\\VEN_8086&DEV_293A&SUBSYS_11001AF4&REV_03\\BUS_00&DEV_1D&FUNC_00\r\n")
        files["SETON.TXT"] = b("ehci:RdcUsbForceBulkOnly set to 1 (Bulk-Only) for USB Open Host Controller (RDC).\n"
                               "Restart Windows for this to take effect: ehci:RdcUsbForceBulkOnly.\n")
        files["REG6.TXT"] = files["REG5.TXT"].replace(
            b"key 0010 desc=USB Open Host Controller (RDC); RdcUsbVendorConfig=4:0 RdcUsbForceBulkOnly=4:0",
            b"key 0010 desc=USB Open Host Controller (RDC); RdcUsbVendorConfig=4:0 RdcUsbForceBulkOnly=4:1")
    return files


class Checks(unittest.TestCase):
    def failed(self, files, system="nt40", leg="ich9"):
        return [w for w, v, _ in T.checks(system, leg, files, ("gui1", "gui2", "eject")) if v == T.FAIL]

    def window(self, f):
        return [v for w, v, _ in T.checks("nt35", "ich9", f, ("gui1",)) if w == "old NT window not refused"]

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
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(b"Driver key:    (not reported)", b"Driver key:    C:\\somewhere")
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
        f.update({"EJECT.TXT": b"Windows has stopped QEMU USB stick.\r\n", "EJECT.ID": b("USB\\" + T.STICK + "\\1"),
                  "AFTER.TXT": b(T.C.HEAD_USB + "\n" + T.C.END_NONE + "\n")})
        f["EXITS.TXT"] = f["EXITS.TXT"].replace(b"gui1 0", b"eject 0\r\nafter 0\r\ngui1 0")
        f["DONE.TXT"] = b"DONE 13\r\n"
        self.assertEqual([], self.failed(f, "osr2"))
        f["EJECT.ID"] = b("USB\\OTHER\\1")
        self.assertTrue(self.failed(f, "osr2"))
        del f["EJECT.ID"]
        # the runner said it was done, so a missing id is a failure; before that it is not read
        self.assertIn(T.FAIL, [v for w, v, _ in T.checks("osr2", "ich9", f) if w == "eject uses list id"])
        del f["DONE.TXT"]
        self.assertIn(T.NOT_READ, [v for w, v, _ in T.checks("osr2", "ich9", f) if w == "eject uses list id"])

    # Adversarial fixtures: each of these passed on the earlier checker.
    def test_exit_steps_are_in_the_runners_order_and_no_more(self):
        f = fixture()
        f["EXITS.TXT"] = b("gui1 0\nsettings 0\ndevices 0\nreport 0\n")
        self.assertIn("exit log format", self.failed(f))
        f = fixture()
        f["EXITS.TXT"] += b("gui2 -1\n")
        f["DONE.TXT"] = b("DONE 5\n")
        self.assertIn("exit log format", self.failed(f))
        f = fixture()
        f["EXITS.TXT"] += b("gui1 0\n")
        f["DONE.TXT"] = b("DONE 5\n")
        self.assertIn("exit log format", self.failed(f))
        g = fixture("osr2", offered=True)
        g["EXITS.TXT"] = g["EXITS.TXT"].replace(b"gui1 0", b("after 0\neject 0\ngui1 0"))
        self.assertIn("exit log format", self.failed(g, "osr2"))
        g = fixture("nt351")
        g["EXITS.TXT"] = b("report 0\ndevices 0\nsettings 0\ngui2 0\ngui1 0\n")
        self.assertIn("exit log format", self.failed(g, "nt351"))

    def test_report_header_and_single_end_marker(self):
        f = fixture()
        head, rest = f["REPORT.TXT"].split(b"\r\n", 1)
        f["REPORT.TXT"] = b"garbage mentioning RDC USB Tree report\r\n" + rest
        self.assertIn("report written", self.failed(f))
        f = fixture()
        f["REPORT.TXT"] = f["REPORT.TXT"] + b("junk\nend of device report\n\n")
        self.assertIn("report complete", self.failed(f))
        f = fixture()
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(b"  PCI and bridge", b("end of device report\n  PCI and bridge"))
        self.assertIn("report complete", self.failed(f))

    def test_list_footer_agrees_with_entries(self):
        f = fixture(offered=True)
        f["DEVICES.TXT"] = f["DEVICES.TXT"].replace(T.C.END_STOP.encode(), T.C.END_NONE.encode())
        self.assertIn("devices format", self.failed(f))
        f = fixture()
        f["DEVICES.TXT"] = b(T.C.HEAD_USB + "\n" + T.C.END_STOP + "\n")
        self.assertIn("devices format", self.failed(f))
        g = fixture("osr2", offered=True)
        sid = "USB\\" + T.STICK + "\\1"
        g.update({"EJECT.TXT": b"Windows has stopped QEMU USB stick.\r\n", "EJECT.ID": b(sid),
                  "AFTER.TXT": b(T.C.HEAD_USB + "\n  QEMU USB stick\n    id=" + sid + "\n    can be stopped now\n\n" + T.C.END_NONE + "\n")})
        g["EXITS.TXT"] = g["EXITS.TXT"].replace(b"gui1 0", b("eject 0\nafter 0\ngui1 0"))
        g["DONE.TXT"] = b("DONE 13\n")
        self.assertIn("stick after eject", self.failed(g, "osr2"))

    def test_eject_text_that_says_cancelled_fails(self):
        g = fixture("osr2", offered=True)
        g.update({"EJECT.ID": b("USB\\" + T.STICK + "\\1"), "AFTER.TXT": b(T.C.HEAD_USB + "\n" + T.C.END_NONE + "\n")})
        g["EXITS.TXT"] = g["EXITS.TXT"].replace(b"gui1 0", b("eject 0\nafter 0\ngui1 0"))
        g["DONE.TXT"] = b("DONE 13\n")
        for text in (b"Cancelled; nothing was stopped.", b"Nothing was stopped.", b"Stopped, then cancelled"):
            g["EJECT.TXT"] = text
            self.assertIn("eject output written", self.failed(g, "osr2"), text)

    def test_records_with_tabs_doubled_returns_and_cancel_text(self):
        # eject steps in a run whose list did not offer the stick
        g = fixture("osr2")
        g["EXITS.TXT"] = g["EXITS.TXT"].replace(b"gui1 0", b("eject 9\nafter 9\ngui1 0"))
        g["DONE.TXT"] = b("DONE 13\n")
        self.assertIn("exit log format", self.failed(g, "osr2"))
        # a tab after an exit code, and a doubled CR in the report header
        f = fixture()
        f["EXITS.TXT"] = f["EXITS.TXT"].replace(b"report 0", b"report 0\t")
        self.assertIn("exit log format", self.failed(f))
        f = fixture()
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(b"- report\r\n", b"- report\r\r\n", 1)
        self.assertIn("report written", self.failed(f))
        # a cancelled eject text is wrong as soon as it is supplied
        g = fixture("osr2", offered=True)
        g.update({"EJECT.TXT": b"Cancelled; nothing was stopped."})
        del g["DONE.TXT"]
        self.assertIn(T.FAIL, [v for w, v, _ in T.checks("osr2", "ich9", g) if w == "eject output written"])
        # a second id line cannot hide a stick that is still offered
        sid = "USB\\" + T.STICK + "\\1"
        lst = T.C.devices_list(b(T.C.HEAD_USB + "\n  QEMU USB stick\n    id=USB\\OTHER\\1\n    id=" + sid +
                                 "\n    can be stopped now\n\n" + T.C.END_STOP + "\n"))
        self.assertTrue(T.C.list_faults(lst, ("stop", "none")))

    def test_eject_needs_the_stop_text_and_every_entry_is_judged(self):
        sid = "USB\\" + T.STICK + "\\1"
        g = fixture("osr2", offered=True)
        g.update({"EJECT.ID": b(sid), "EJECT.TXT": b"Windows has stopped QEMU USB stick.\r\n",
                  "AFTER.TXT": b(T.C.HEAD_USB + "\n" + T.C.END_NONE + "\n")})
        g["EXITS.TXT"] = g["EXITS.TXT"].replace(b"gui1 0", b("eject 0\nafter 0\ngui1 0"))
        g["DONE.TXT"] = b("DONE 13\n")
        self.assertEqual([], self.failed(g, "osr2"))
        # the Tree's own failure text is not a stop
        h = dict(g, **{"EJECT.TXT": b"The stop could not be started."})
        self.assertIn("eject output written", self.failed(h, "osr2"))
        # a later entry for the same id that still offers removal
        entry = "\n  QEMU USB stick\n    id=" + sid + "\n    "
        after = T.C.HEAD_USB + entry + "not now: busy" + entry + "can be stopped now\n\n" + T.C.END_STOP + "\n"
        h = dict(g, **{"AFTER.TXT": b(after)})
        self.assertIn("stick after eject", self.failed(h, "osr2"))
        # a status before its id
        lst = T.C.devices_list(b(T.C.HEAD_USB + "\n  QEMU USB stick\n    can be stopped now\n    id=" + sid + "\n\n" + T.C.END_STOP + "\n"))
        self.assertTrue(T.C.list_faults(lst, ("stop", "none")))
        # a NUL in the report body
        f = fixture()
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(b"Root ports:", b"Root p\0rts:", 1)
        self.assertIn("report complete", self.failed(f))

    def test_first_stoppable_entry_whole_stop_line_and_nul(self):
        sid = "USB\\" + T.STICK + "\\1"
        entry = "\n  QEMU USB stick\n    id=" + sid + "\n    "
        # the first entry says not now, a later one offers it: the runner
        # ejects, so the run needs its eject evidence
        f = fixture("osr2")
        f["DEVICES.TXT"] = b(T.C.HEAD_USB + entry + "not now: busy" + entry + "can be stopped now\n\n" + T.C.END_STOP + "\n")
        self.assertIn("exit log format", self.failed(f, "osr2"))
        # a success line cut after "stopped "
        g = fixture("osr2", offered=True)
        g.update({"EJECT.ID": b(sid), "EJECT.TXT": b"Windows has stopped ",
                  "AFTER.TXT": b(T.C.HEAD_USB + "\n" + T.C.END_NONE + "\n")})
        g["EXITS.TXT"] = g["EXITS.TXT"].replace(b"gui1 0", b("eject 0\nafter 0\ngui1 0"))
        g["DONE.TXT"] = b("DONE 13\n")
        self.assertIn("eject output written", self.failed(g, "osr2"))
        # a NUL in a label
        lst = T.C.devices_list(b(T.C.HEAD_USB + "\n  QEMU US\0B stick\n    id=" + sid + "\n    can be stopped now\n\n" + T.C.END_STOP + "\n"))
        self.assertTrue(T.C.list_faults(lst, ("stop", "none")))

    def test_stop_text_anchored_unoffered_eject_and_blank_ids(self):
        sid = "USB\\" + T.STICK + "\\1"
        g = fixture("osr2", offered=True)
        g.update({"EJECT.ID": b(sid), "EJECT.TXT": b("Windows has stopped QEMU USB stick.\n"),
                  "AFTER.TXT": b(T.C.HEAD_USB + "\n" + T.C.END_NONE + "\n")})
        g["EXITS.TXT"] = g["EXITS.TXT"].replace(b"gui1 0", b("eject 0\nafter 0\ngui1 0"))
        g["DONE.TXT"] = b("DONE 13\n")
        self.assertEqual([], self.failed(g, "osr2"))
        h = dict(g, **{"EJECT.TXT": b("garbage Windows has stopped junk.\ntruncated")})
        self.assertIn("eject output written", self.failed(h, "osr2"))
        # a supplied eject text when the list never offered the stick
        f = fixture("osr2")
        f["EJECT.TXT"] = b("Cancelled; nothing was stopped.\n")
        self.assertIn("eject output only for an offered stick", self.failed(f, "osr2"))
        # an id of spaces
        lst = T.C.devices_list(b(T.C.HEAD_USB + "\n  QEMU USB stick\n    id=   \n    can be stopped now\n\n" + T.C.END_STOP + "\n"))
        self.assertTrue(T.C.list_faults(lst, ("stop", "none")))

    def test_w95_marker_without_runok_is_not_complete(self):
        f = fixture("osr2")
        del f["RUNOK.TXT"]
        self.assertIn("runner complete", self.failed(f, "osr2"))

    def test_old_nt_window_is_shown_not_refused(self):
        f = fixture("nt35")
        self.assertEqual([], self.failed(f, "nt35"))
        self.assertEqual([T.PASS], self.window(f))
        f["GUI1.TXT"] = captions("T|" + T.REFUSAL)
        self.assertTrue(self.failed(f, "nt35"))
        # a message box's bare title is not the main window: no PASS
        f["GUI1.TXT"] = captions("T|RDC USB Tree", "C|RDC USB Tree 0.1.4.0", "C|OK")
        self.assertEqual([T.FAIL], self.window(f))
        f["GUI1.TXT"] = captions("T|A different error")
        self.assertEqual([T.FAIL], self.window(f))
        del f["GUI1.TXT"]
        self.assertEqual([T.FAIL], self.window(f))

    def test_captions_are_decoded_with_a_stated_encoding_and_bounded(self):
        self.assertEqual("T|0016|RDC USB Tree 1.0\r\n", T.decode_captions(captions("T|RDC USB Tree 1.0")))
        self.assertEqual(([("T", "RDC USB Tree 1.0")], True), T.caption_records(captions("T|RDC USB Tree 1.0")))
        # no byte order mark: Windows-1252, never guessed as wide text
        self.assertEqual("R\xe9", T.decode_captions(b"R\xe9"))
        self.assertLessEqual(len(T.decode_captions(captions("x" * 100000))), T.CAPTION_BYTES // 2)
        # one-character captions (UTF-16 read as ANSI) are no evidence
        f = fixture("nt35")
        f["GUI1.TXT"] = b"R\r\nR\r\n2vdh\r\n"
        self.assertEqual([T.FAIL], self.window(f))

    def test_missing_stick_fails_unless_the_host_tree_shows_its_own_node(self):
        f = fixture()
        f["DEVICES.TXT"] = b("No device to stop.\n")

        def stick(tree):
            checks = T.checks("nt40", "ich9", f, (), tree)
            return dict((w, v) for w, v, _ in checks)["stick listed with removal reason"]
        # the keyboard's node alone, no host tree, an empty one: the stick is missing
        self.assertEqual(T.FAIL, stick(host_tree(False)))
        self.assertEqual(T.FAIL, stick(None))
        self.assertEqual(T.FAIL, stick(""))
        # the stick's own node with no driver: the known limit
        self.assertEqual(T.NOT_READ, stick(host_tree(True)))
        # its node in a started state is not that limit
        self.assertEqual(T.FAIL, stick(host_tree(True).replace("no-driver", "started")))

    def test_runner_must_be_complete(self):
        f = fixture()
        for done in (b"DONE\r\n", b"DONE 3\r\n", b"DONE 5\r\n", b"FAILED io 2\r\n", b"FAILED copy \r\n", b""):
            f["DONE.TXT"] = done
            self.assertIn("runner complete", self.failed(f), done)
        # a lost gui1 record with a DONE that counts the rest is a failure
        f = fixture()
        f["EXITS.TXT"] = b("report 0\ndevices 0\nsettings 0\n")
        f["DONE.TXT"] = b"DONE 3\r\n"
        self.assertIn("runner complete", self.failed(f))
        self.assertIn("gui1 exit", self.failed(f))
        f = fixture()
        del f["DONE.TXT"]
        self.assertEqual(T.NOT_READ, dict((w, v) for w, v, _ in T.checks("nt40", "ich9", f))["runner complete"])

    def test_root_hub_needs_subtree_and_port_rows(self):
        self.assertEqual([], self.failed(fixture()))
        f = fixture()
        f["REPORT.TXT"] = b(report_text("ich9", hub=False))
        self.assertTrue(self.failed(f))
        for old, new in ((b"[Port 2] (empty)", b"[Port 3] (empty)"),
                         (b"Root hub - 2 ports", b"Root hub - 4 ports"),
                         (b"Root hub:      RDCUEHRH1", b"Root hub:      (not reported)")):
            f = fixture()
            f["REPORT.TXT"] = f["REPORT.TXT"].replace(old, new)
            self.assertTrue(self.failed(f), old)

    def test_driver_key_limit_is_held_for_each_device_block(self):
        report = b(report_text("ich9"))
        # a second device block with a real key: the other block's limit line must not cover it
        f = fixture()
        f["REPORT.TXT"] = b(report_text("ich9", extra={("ehci", 1): ("0627:0001", "{abc}\\0001")}))
        self.assertIn("device blocks hold the NT driver-key limit", self.failed(f))
        f["REPORT.TXT"] = report.replace(b"|   Driver key:    (not reported)", b"|   Product: x")
        self.assertIn("device blocks hold the NT driver-key limit", self.failed(f))
        self.assertNotIn("device blocks hold the NT driver-key limit", self.failed(fixture()))

    def test_settings_heading_and_body_are_validated(self):
        base = "Settings\n\n  USB (rdcuxhci)\n    RdcUsbLogDebugView: 0; default 0\n"
        for good, nt in ((base, False), ("Settings\n\n", True)):
            self.assertEqual("", T.settings_faults(good.replace("\n", "\r\n"), nt))
        for bad, nt in (("Settings corrupt\n", False), ("Settings\n\n  USB (rdcuxhci)\n    RdcUsbLog", False),
                        ("Settings\n\n", False), ("Setting\n", True),
                        ("Settings\n  USB (rdcuxhci)\n    garbage here\n", False),
                        (base, True), (base + "      RDCUEHC0: 1\n", True)):
            self.assertNotEqual("", T.settings_faults(bad.replace("\n", "\r\n"), nt), bad)
        f = fixture()
        f["SETTINGS.TXT"] = b("Settings\n\n  USB (rdcuxhci)\n    RdcUsbLog")
        self.assertIn("settings list", self.failed(f))

    def test_unreadable_or_nested_port_rows_do_not_pass(self):
        f = fixture()
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(b"[Port 2] (empty)", b"[Port 2] (not read)", 1)
        self.assertTrue(self.failed(f))
        # a hub's own ports sit deeper and are not root ports
        f = fixture()
        empty = port_block("ehci", 1).replace("\n", "\r\n").encode()
        nested = (port_block("ehci", 1, "0627:0001").replace("\n", "\r\n") +
                  "            [Port 1] (empty)\r\n            [Port 2] (empty)\r\n\r\n").encode()
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(empty, nested, 1)
        self.assertEqual([], self.failed(f))

    def test_driver_key_text_elsewhere_in_the_block_does_not_cover_a_real_key(self):
        f = fixture()
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(
            b"            |   Driver key:    (not reported)",
            b"            |   Product:       Driver key:    (not reported)\r\n            |   Driver key:    {abc}\\0001", 1)
        self.assertIn("device blocks hold the NT driver-key limit", self.failed(f))

    def test_a_control_text_is_not_the_main_window(self):
        f = fixture("nt35")
        f["GUI1.TXT"] = captions("T|A different error", "C|RDC USB Tree 0.1.4.0")
        self.assertEqual([T.FAIL], self.window(f))
        # nor is a matching title without a confirmed capture of the screen
        f["GUI1.TXT"] = captions("T|RDC USB Tree 0.1.4.0")
        checks = T.checks("nt35", "ich9", f, ())
        self.assertEqual([T.FAIL], [v for w, v, _ in checks if w == "old NT window not refused"])

    def test_settings_headings_are_the_trees_and_defaults_are_not_empty(self):
        row = "    RdcUsbLogDebugView: 0; default 0\n"
        self.assertNotEqual("", T.settings_faults("Settings\r\n  garbage\r\n" + row.replace("\n", "\r\n"), False))
        self.assertNotEqual("", T.settings_faults("Settings\r\n  USB (rdcuxhci)\r\n    RdcUsbLogDebugView: 0; default \r\n", False))
        self.assertEqual("", T.settings_faults("Settings\r\n  Thunderbolt / USB4 (rdcucm)\r\n" + row.replace("\n", "\r\n"), False))

    def test_ehci_tab_on_windows_95(self):
        # design record 0255: every row, the INF's values, two set and read back
        name = "rdcuehci settings tab"
        f = fixture("osr2")
        self.assertEqual("", T.settings_faults(f["SETTINGS.TXT"].decode("ascii"), False))
        self.assertEqual([], self.failed(f, "osr2"))
        self.assertIn(T.PASS, [v for w, v, _ in T.checks("osr2", "ich9", f) if w == name])
        bad = [("TSET2.TXT", f["SETTINGS.TXT"]),
               ("SETTINGS.TXT", f["TSET2.TXT"]),
               ("SETTINGS.TXT", f["SETTINGS.TXT"].replace(b"    RdcUsbOhciOutPackets (advanced): 0; default 0\r\n", b"")),
               ("SETTINGS.TXT", f["SETTINGS.TXT"].replace(b"USB 2.0 and 1.1 (rdcuehci)", b"USB (rdcuxhci)")),
               ("EXITS.TXT", f["EXITS.TXT"].replace(b"setehci 3", b"setehci 1")),
               ("EXITS.TXT", f["EXITS.TXT"].replace(b"setback 3", b"setback 1")),
               ("SETTINGS.TXT", f["SETTINGS.TXT"] + b"    RdcUsbLogVerbosity: 1 (the log); default 1 (the log)\r\n"),
               ("TSET3.TXT", f["TSET2.TXT"]),
               ("TSET2.TXT", f["TSET2.TXT"].replace(b"    RdcUsbUsb3Hubs (advanced)", b"    RdcUsbUsb3HubsX (advanced)")),
               ("SETTINGS.TXT", f["SETTINGS.TXT"].replace(b"0 (UAS where supported)", b"absent (UAS where supported)")),
               ("TSET4.TXT", f["TSET3.TXT"]),
               ("EXITS.TXT", f["EXITS.TXT"].replace(b"setfb 3", b"setfb 1")),
               ("TSET2.TXT", f["TSET2.TXT"].replace(b"  USB 2.0 and 1.1 (rdcuehci)\r\n",
                                                     b"  USB 2.0 and 1.1 (rdcuehci)\r\n    RdcUsbForceBulkOnly: 0 (UAS where supported); default 1 (Bulk-Only)\r\n"))]
        for key, data in bad:
            g = dict(f)
            g[key] = data
            self.assertIn(name, self.failed(g, "osr2"), key)
        for gone in ("TSET2.TXT", "TSET3.TXT"):
            g = dict(f)
            del g[gone]
            self.assertIn(name, self.failed(g, "osr2"), gone)
        # NT runs and the hosted-disk run carry no such steps
        self.assertNotIn(name, [w for w, _, _ in T.checks("nt40", "ich9", fixture())])

    def test_ehci_driver_keys_on_windows_95(self):
        # design record 0255: the registry read apart from the Tree
        name = "rdcuehci settings in the driver keys"
        f = fixture("osr2")
        self.assertIn(T.PASS, [v for w, v, _ in T.checks("osr2", "ich9", f) if w == name])
        bad = [("REG2.TXT", f["REG1.TXT"]),
               ("REG3.TXT", f["REG2.TXT"]),
               ("REG1.TXT", ehci_reg(1, 1, 3, len(R.O.LEGS["ich9"]["ctl"])).encode("ascii")),
               ("REG1.TXT", ehci_reg(1, 0, 3, len(R.O.LEGS["ich9"]["ctl"]) - 1).encode("ascii")),
               ("REG2.TXT", f["REG2.TXT"].replace(b"end\r\n", b"")),
               ("REG2.TXT", f["REG2.TXT"].replace(b"RdcUsbVendorConfig=4:1 RdcUsbForceBulkOnly=4:0\r\nend",
                                                   b"RdcUsbVendorConfig=4:0 RdcUsbForceBulkOnly=4:1\r\nend")),
               ("REG0.TXT", b"SEED failed\r\n"),
               ("REGF.TXT", b"FALLBACK failed 5\r\n"),
               ("REG2.TXT", f["REG2.TXT"].replace(b"=4:", b"=3:").replace(b"machine; RdcUsbVendorConfig=3:1 RdcUsbForceBulkOnly=3:0",
                                                                              b"machine; RdcUsbVendorConfig=4:1 RdcUsbForceBulkOnly=4:0")),
               ("REG4.TXT", f["REG3.TXT"]),
               ("REG5.TXT", f["REG4.TXT"]),
               ("REG4.TXT", f["REG4.TXT"].replace(b"RdcUsbVendorConfig=- RdcUsbForceBulkOnly=4:0", b"RdcUsbVendorConfig=3:big RdcUsbForceBulkOnly=4:0")),
               ("REG4.TXT", f["REG4.TXT"].replace(b"RdcUsbVendorConfig=- RdcUsbForceBulkOnly=4:0", b"RdcUsbVendorConfig=err5 RdcUsbForceBulkOnly=4:0")),
               ("REG5.TXT", f["REG5.TXT"].replace(b"RdcUsbVendorConfig=4:0 RdcUsbForceBulkOnly=4:0\r\nkey 0001",
                                                   b"RdcUsbVendorConfig=3:0 RdcUsbForceBulkOnly=4:0\r\nkey 0001")),
               ("REG2.TXT", f["REG2.TXT"].replace(b"machine;", b"error open 0002 5\r\nmachine;")),
               ("REG1.TXT", f["REG1.TXT"].replace(b"machine;", b"error enum 2 1018\r\nmachine;")),
               ("REG2.TXT", f["REG2.TXT"].replace(b"RdcUsbVendorConfig=4:0", b"RdcUsbVendorConfig=-", 1)),
               ("REG1.TXT", f["REG1.TXT"].replace(b"key 0010", b"key 0002"))]
        g = dict(f)
        for n in ("REG1.TXT", "REG2.TXT", "REG3.TXT"):
            g[n] = f[n].replace(b"machine; RdcUsbVendorConfig=4:1 RdcUsbForceBulkOnly=4:0", b"machine; nokey")
        self.assertIn(name, self.failed(g, "osr2"))
        for key, data in bad:
            g = dict(f)
            g[key] = data
            self.assertIn(name, self.failed(g, "osr2"), (key, data))
        # a controller line given twice, a wrong one first; a value twice in
        # a line; the machine line twice
        for bad2 in (b"key 0010 desc=USB Open Host Controller (RDC); RdcUsbVendorConfig=4:1 RdcUsbForceBulkOnly=4:0\r\n" + f["REG2.TXT"],
                     f["REG2.TXT"].replace(b"key 0010 desc=USB Open Host Controller (RDC); RdcUsbVendorConfig=4:0",
                                           b"key 0010 desc=USB Open Host Controller (RDC); RdcUsbVendorConfig=4:1 RdcUsbVendorConfig=4:0"),
                     f["REG2.TXT"].replace(b"machine;", b"machine; RdcUsbVendorConfig=4:0 RdcUsbForceBulkOnly=4:0\r\nmachine;")):
            g = dict(f)
            g["REG2.TXT"] = bad2
            self.assertNotEqual(bad2, f["REG2.TXT"])
            self.assertIn(name, self.failed(g, "osr2"), bad2[:80])
        g = dict(f)
        g["REG2.TXT"] = f["REG2.TXT"].replace(b"key 0001 desc=USB Root Hub (RDC); RdcUsbVendorConfig=- RdcUsbForceBulkOnly=-",
                                              b"key 0001 desc=USB Root Hub (RDC); RdcUsbVendorConfig=- RdcUsbForceBulkOnly=4:1")
        self.assertNotEqual(g["REG2.TXT"], f["REG2.TXT"])
        self.assertIn(name, self.failed(g, "osr2"))
        g = dict(f)
        del g["REG3.TXT"]
        self.assertIn(name, self.failed(g, "osr2"))
        # every listing is held to the list's form, not only the first
        g = dict(f)
        g["TSET3.TXT"] = f["TSET3.TXT"][:-2]
        self.assertIn("rdcuehci settings tab", self.failed(g, "osr2"))
        # a controller's line contradicting its row
        g = dict(f)
        g["TSET2.TXT"] = f["TSET2.TXT"].replace(b"\r\n    RdcUsbBulkOnlyOwnId",
                                                b"\r\n      USB Open Host Controller (RDC): 0 (UAS where supported)\r\n    RdcUsbBulkOnlyOwnId", 1)
        self.assertNotEqual(g["TSET2.TXT"], f["TSET2.TXT"])
        self.assertIn("rdcuehci settings tab", self.failed(g, "osr2"))
        # the right leading number, text saying another value is in force
        g = dict(f)
        g["TSET4.TXT"] = f["TSET4.TXT"].replace(b"0 (keep the first configuration)", b"0 (the driver uses 1)")
        self.assertNotEqual(g["TSET4.TXT"], f["TSET4.TXT"])
        self.assertIn("rdcuehci settings tab", self.failed(g, "osr2"))
        # a USB-tab row under the rdcuehci tab's heading
        g = dict(f)
        g["TSET2.TXT"] = f["TSET2.TXT"] + b"    RdcUsbDeviceIsolation (advanced): 0; default 0\r\n"
        self.assertIn("rdcuehci settings tab", self.failed(g, "osr2"))
        self.assertNotIn(name, [w for w, _, _ in T.checks("nt40", "ich9", fixture())])
        # design record 0255: the scoped write by the shared name
        on = "rdcuehci scoped write by the shared name"
        for leg in ("ich9", "ohci"):
            self.assertIn(T.PASS, [v for w, v, _ in T.checks("osr2", leg, fixture("osr2", leg)) if w == on])
        f = fixture("osr2")
        r6 = f["REG6.TXT"]
        other = r6.replace(b"key 0011 desc=USB Open Host Controller (RDC); RdcUsbVendorConfig=4:0 RdcUsbForceBulkOnly=4:0",
                           b"key 0011 desc=USB Open Host Controller (RDC); RdcUsbVendorConfig=4:0 RdcUsbForceBulkOnly=4:1")
        self.assertNotEqual(other, r6)
        bad = [("REG6.TXT", f["REG5.TXT"]),                       # nothing written
               ("REG6.TXT", other),                               # another controller written too
               ("REG6.TXT", r6.replace(b"RdcUsbForceBulkOnly=4:1", b"RdcUsbForceBulkOnly=3:1")),
               ("REG6.TXT", r6.replace(b"key 0010 desc=USB Open Host Controller (RDC); RdcUsbVendorConfig=4:0",
                                       b"key 0010 desc=USB Open Host Controller (RDC); RdcUsbVendorConfig=4:1")),
               ("REG6.TXT", r6.replace(b"machine; RdcUsbVendorConfig=4:0", b"machine; RdcUsbVendorConfig=4:1")),
               ("REG6.TXT", r6.replace(b"end\r\n", b"")),
               ("REG6.TXT", r6.replace(b"machine;", b"error open 0002 5\r\nmachine;")),
               ("ON.TXT", b"on failed 2\r\n"),
               ("REG6.TXT", r6.replace(b"key 0001 desc=USB Root Hub (RDC); RdcUsbVendorConfig=- RdcUsbForceBulkOnly=-",
                                       b"key 0001 desc=USB Root Hub (RDC); RdcUsbVendorConfig=- RdcUsbForceBulkOnly=4:1")),
               ("ON.TXT", f["ON.TXT"].replace(b"on 0010", b"on 0001")),
               ("ON.TXT", f["ON.TXT"].replace(b"on 0010 PCI\\VEN_8086&DEV_293A&SUBSYS_11001AF4&REV_03\\BUS_00&DEV_1D&FUNC_00",
                                              b"on 0010 PCI\\VEN_8086&DEV_7020\\BUS_00&DEV_01&FUNC_02")),
               ("ON.TXT", f["ON.TXT"].replace(b"map 0011 ", b"map 0999 ")),
               ("ON.TXT", f["ON.TXT"].replace(b"map 0011 ", b"map 0010 ")),
               ("ON.TXT", f["ON.TXT"].replace(b"map 0011 ", b"mop 0011 ")),
               ("SETON.TXT", f["SETON.TXT"].replace(b"ehci:RdcUsbForceBulkOnly set", b"RdcUsbForceBulkOnly set")),
               ("SETON.TXT", f["SETON.TXT"].replace(b" for USB Open Host Controller (RDC).", b".")),
               ("SETON.TXT", f["SETON.TXT"].replace(b"1 (Bulk-Only)", b"1 (UAS where supported)")),
               ("SETON.TXT", f["SETON.TXT"].replace(b" for USB Open Host Controller (RDC).", b" for USB 2.0 Enhanced Host Controller (RDC).")),
               ("EXITS.TXT", f["EXITS.TXT"].replace(b"seton 3", b"seton 1"))]
        for key, data in bad:
            g = dict(f)
            g[key] = data
            self.assertIn(on, self.failed(g, "osr2"), (key, data))
        g = dict(f)
        del g["REG6.TXT"]
        self.assertIn(on, self.failed(g, "osr2"))
        # the Tree's 79-column wrap: the result goes on on the next line,
        # for each of the three descriptions the rdcuehci INF gives
        for desc in (b"USB Open Host Controller (RDC)", b"USB Universal Host Controller (RDC)",
                     b"USB 2.0 Enhanced Host Controller (RDC)"):
            g = dict(f)
            for n in ("REG5.TXT", "REG6.TXT"):
                g[n] = f[n].replace(b"key 0010 desc=USB Open Host Controller (RDC);", b"key 0010 desc=" + desc + b";")
            line = b"ehci:RdcUsbForceBulkOnly set to 1 (Bulk-Only) for " + desc + b"."
            cut = line.rfind(b" ", 0, 79)
            g["SETON.TXT"] = line[:cut] + b"\r\n    " + line[cut + 1:] + b"\r\nRestart Windows for this to take effect:\r\n    ehci:RdcUsbForceBulkOnly.\r\n"
            self.assertNotIn(on, self.failed(g, "osr2"), desc)
            h = dict(g)
            h["SETON.TXT"] = g["SETON.TXT"].replace(b"ehci:RdcUsbForceBulkOnly set", b"RdcUsbForceBulkOnly set")
            self.assertIn(on, self.failed(h, "osr2"), desc)
            # the scoped line whole, and the USB tab's row set beside it
            h["SETON.TXT"] = g["SETON.TXT"] + b"RdcUsbForceBulkOnly set to 1 (Bulk-Only).\r\n"
            self.assertIn(on, self.failed(h, "osr2"), desc)
            self.assertEqual("the scoped write's result names the USB tab's row",
                             T.ehci_on_faults(g["ON.TXT"].decode(), g["REG5.TXT"].decode(), g["REG6.TXT"].decode(),
                                              h["SETON.TXT"].decode(), "3", 4))

    def test_runner_source_counts_records_and_checks_its_writes(self):
        src = open(os.path.join(R.I.HERE, "oldtree.c"), encoding="ascii").read()
        self.assertIn('run("setehci", "/set RdcUsbVendorConfig=0 RdcUsbForceBulkOnly=1"', src)
        for out in ("A:\\\\TSET2.TXT", "A:\\\\TSET3.TXT", "A:\\\\REG1.TXT", "A:\\\\REG2.TXT", "A:\\\\REG3.TXT"):
            self.assertIn(out, src)
        # each output an 8.3 name, as the FAT12 reader looks them up
        for name in T.OUTPUTS:
            stem, _, ext = name.partition(".")
            self.assertTrue(len(stem) <= 8 and len(ext) <= 3, name)
        self.assertIn("if (put(exits, line)) ++records;", src)
        self.assertIn("FlushFileBuffers(h)", src)
        self.assertIn("wsprintfA(line, \"DONE %d\\r\\n\", records)", src)
        # Windows 95 has no wide window-text message: that leg reads ANSI
        self.assertIn("SendMessageTimeoutA", src)

    def test_controller_section_ignores_other_controllers_in_the_log(self):
        f = fixture()
        extra = "".join("          | " + R.O.CTL[c]["pci"] + "\n" for c in R.O.LEGS["ich9"]["ctl"])
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(b"      Driver log (rdcuehci)", b("      Driver log (rdcuehci)\n" + extra), 1)
        self.assertEqual([], self.failed(f))

    def test_incomplete_list_does_not_claim_missing_stick_read(self):
        f = fixture()
        f["DEVICES.TXT"] = b(T.C.HEAD_USB + "\n" + T.C.INCOMPLETE + "\n" + T.C.END_NONE + "\n")
        checks = T.checks("nt40", "ich9", f)
        self.assertTrue(any(w == "stick listed with removal reason" and v == T.FAIL for w, v, _ in checks))
        del f["DONE.TXT"]
        checks = T.checks("nt40", "ich9", f)
        self.assertTrue(any(w == "stick listed with removal reason" and v == T.NOT_READ for w, v, _ in checks))

    def test_duplicate_exit_is_refused(self):
        f = fixture()
        f["EXITS.TXT"] += b("report 0\n")
        self.assertTrue(self.failed(f))


class RunnerDoneChecks(unittest.TestCase):
    def test_port_overflow_line_ends_eject_text_and_screen(self):
        f = fixture()
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(b"[Port 2]", b"[Port 99999999999999999999]", 1)
        self.assertTrue(self.failed(f))
        f = fixture()
        f["EXITS.TXT"] = f["EXITS.TXT"].replace(b"\r\n", b"\n", 1)
        self.assertIn("exit log format", self.failed(f))
        f = fixture()
        f["EXITS.TXT"] += b"eject 99\r\n"
        f["DONE.TXT"] = b"DONE 5\r\n"
        self.assertTrue(self.failed(f))
        g = fixture("osr2", offered=True)
        g.update({"EJECT.TXT": b"\x01\x02\x03", "EJECT.ID": b("USB\\" + T.STICK + "\\1"), "AFTER.TXT": b(T.C.HEAD_USB + "\n" + T.C.END_NONE + "\n")})
        g["EXITS.TXT"] = g["EXITS.TXT"].replace(b"gui1 0", b"eject 0\r\nafter 0\r\ngui1 0")
        g["DONE.TXT"] = b"DONE 13\r\n"
        self.assertIn("eject output written", self.failed(g, "osr2"))
        g["EJECT.TXT"] = b"Windows has stopped QEMU USB stick.\r\n"
        self.assertEqual([], self.failed(g, "osr2"))
        self.assertIn("eject confirmation screen", self.failed(g, "osr2", screens=("gui1",)))
        f = fixture()
        del f["DEVICES.TXT"]
        self.assertIn("stick listed with removal reason", self.failed(f))

    def test_every_required_row_is_fail_not_not_read_after_done(self):
        for name in ("SETTINGS.TXT", "DEVICES.TXT", "REPORT.TXT", "EXITS.TXT"):
            f = fixture()
            del f[name]
            rows = T.checks("nt40", "ich9", f, ("gui1",))
            stuck = [w for w, v, _ in rows if v == T.NOT_READ and w not in T.KNOWN_LIMITS]
            self.assertEqual([], stuck, name)
        f = fixture()
        f["EXITS.TXT"] = f["EXITS.TXT"].replace(b"settings 0", b"bogus 0")
        self.assertIn("exit log format", [w for w, v, _ in T.checks("nt40", "ich9", f, ("gui1",)) if v == T.FAIL])
        self.assertFalse(T.caption_records(captions("T|x") + b"\x00" * 65536)[1])
        g = fixture("osr2", offered=True)
        g.update({"EJECT.TXT": b"\0\0", "EJECT.ID": b("USB\\" + T.STICK + "\\1"), "AFTER.TXT": b(T.C.HEAD_USB + "\n" + T.C.END_NONE + "\n")})
        g["EXITS.TXT"] = g["EXITS.TXT"].replace(b"gui1 0", b"eject 0\r\nafter 0\r\ngui1 0")
        g["DONE.TXT"] = b"DONE 13\r\n"
        self.assertIn("eject output written", self.failed(g, "osr2"))

    def test_window_footer_and_eject_evidence_are_required_after_done(self):
        f = fixture()
        f["GUI1.TXT"] = b"\xff\xfe"
        self.assertIn("gui1 window contents", self.failed(f))
        f = fixture()
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(b"\r\nend of device report", b"\r\ninvalid end of device report")
        self.assertIn("report complete", self.failed(f))
        g = fixture("osr2", offered=True)
        g.update({"EJECT.TXT": b"", "EJECT.ID": b("USB\\" + T.STICK + "\\1"), "AFTER.TXT": b(T.C.HEAD_USB + "\n" + T.C.END_NONE + "\n")})
        g["EXITS.TXT"] = g["EXITS.TXT"].replace(b"gui1 0", b"eject 0\r\nafter 0\r\ngui1 0")
        g["DONE.TXT"] = b"DONE 13\r\n"
        self.assertIn("eject output written", self.failed(g, "osr2"))
        f = fixture()
        f["DONE.TXT"] = b"DONE 99999999999999999999999\r\n"
        self.assertIn("runner complete", self.failed(f))
        self.assertFalse(T.caption_records(captions("T|x") + b"\x00" * 70000)[1])
        row = "Settings\n\n  USB (rdcuxhci)\n    RdcUsbLogDebugView: 0; default 0\n  Changed by this RDC USB Tree and waiting for a restart: RdcUsbA\n      RDCUEHC0: 1\n"
        self.assertNotEqual("", T.settings_faults(row.replace("\n", "\r\n"), False))

    def failed(self, files, system="nt40", leg="ich9", screens=("gui1", "gui2", "eject")):
        return [w for w, v, _ in T.checks(system, leg, files, screens) if v == T.FAIL]

    def test_settings_structure(self):
        for bad in ("Settings\n\n    RdcUsbLogDebugView: 0; default 0\n",
                    "Settings\n\n  USB (rdcuxhci)\n      RDCUEHC0: 1\n"):
            self.assertNotEqual("", T.settings_faults(bad.replace("\n", "\r\n"), False), bad)

    def test_incomplete_or_empty_evidence_after_done_fails(self):
        f = fixture()
        f["GUI1.TXT"] = b""
        self.assertIn("gui1 captions written", self.failed(f))
        f = fixture()
        f["DEVICES.TXT"] = b(T.C.HEAD_USB + "\n" + T.C.INCOMPLETE + "\n" + T.C.END_NONE + "\n")
        self.assertIn("devices whole", self.failed(f))
        f = fixture()
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(b"end of device report", b"end of dev")
        self.assertIn("report complete", self.failed(f))
        g = fixture("osr2", offered=True)
        g.update({"EJECT.ID": b("USB\\" + T.STICK + "\\1"), "AFTER.TXT": b(T.C.HEAD_USB + "\n" + T.C.INCOMPLETE + "\n" + T.C.END_NONE + "\n")})
        g["EXITS.TXT"] = g["EXITS.TXT"].replace(b"gui1 0", b"eject 0\r\nafter 0\r\ngui1 0")
        g["DONE.TXT"] = b"DONE 13\r\n"
        self.assertIn("stick after eject", self.failed(g, "osr2"))
        self.assertIn("eject output written", self.failed(g, "osr2"))

    def test_caption_lengths_count_utf16_units_and_odd_files_are_malformed(self):
        raw = b"\xff\xfe" + "T|0004|a\U0001F600b\r\n".encode("utf-16-le")
        self.assertEqual(([("T", "a??b")], True), T.caption_records(raw))
        self.assertFalse(T.caption_records(captions("T|x") + b"\x00")[1])

    def test_completion_records_are_exact(self):
        f = fixture()
        for done in (b"DONE 4\r\n\n", b"DONE 4\n"):
            g = dict(f, **{"DONE.TXT": done})
            self.assertIn("runner complete", self.failed(g))
        for runok in (b"RUNOK\x0b\r\n", b"RUNOK \r\n\r\n"):
            g = dict(f, **{"RUNOK.TXT": runok})
            self.assertIn("runner complete", self.failed(g))
        self.assertNotIn("runner complete", self.failed(dict(f, **{"RUNOK.TXT": b"RUNOK \r\n"})))

    def test_a_friendly_name_with_error_in_it_is_a_valid_port(self):
        f = fixture()
        stick = port_block("ehci", 2, "46F4:0001").replace("\n", "\r\n").encode()
        named = port_block("ehci", 2, "46F4:0001", label="Error Correction USB Stick  High Speed").replace("\n", "\r\n").encode()
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(stick, named, 1)
        self.assertEqual([], self.failed(f))


class RunnerDoneChecksMore(unittest.TestCase):
    """Findings of the rig's checker once the runner is done: each test fails
    on the code before the change."""

    def failed(self, files, system="nt40", leg="ich9", screens=("gui1", "gui2", "eject")):
        return [w for w, v, _ in T.checks(system, leg, files, screens) if v == T.FAIL]

    def verdict(self, files, what, system="nt40", leg="ich9", screens=("gui1", "gui2", "eject")):
        return dict((w, v) for w, v, _ in T.checks(system, leg, files, screens))[what]

    # a control's text cannot forge the main window's title record
    def test_control_text_with_a_forged_title_line_is_not_the_main_window(self):
        f = fixture("nt35")
        f["GUI1.TXT"] = captions("T|A different error", "C|x\r\nT|RDC USB Tree 0.1.4.0")
        self.assertEqual([T.FAIL], [v for w, v, _ in T.checks("nt35", "ich9", f, ("gui1",))
                                        if w == "old NT window not refused"])
        # the records are read by their length, whatever the text holds
        recs, formed = T.caption_records(f["GUI1.TXT"])
        self.assertTrue(formed)
        self.assertEqual(2, len(recs))

    def test_cut_or_wrong_length_records_are_malformed(self):
        raw = captions("T|RDC USB Tree 0.1.4.0")
        self.assertEqual(([], False), T.caption_records(raw[:-4]))
        bad = b"\xff\xfe" + "T|0003|RDC USB Tree 0.1.4.0\r\n".encode("utf-16-le")
        self.assertFalse(T.caption_records(bad)[1])
        old = b"\xff\xfe" + "T|RDC USB Tree 0.1.4.0\r\n".encode("utf-16-le")
        self.assertFalse(T.caption_records(old)[1])
        f = fixture("nt40")
        f["GUI1.TXT"] = bad
        self.assertIn("gui1 captions well formed", self.failed(f))

    # each root port's details are read; labels do not matter
    def test_unreadable_port_in_its_details_fails_whatever_its_label(self):
        f = fixture()
        empty = port_block("uhci2", 1).replace("\n", "\r\n").encode()
        for body in (b"            | USB port 1 on PCI\\VEN_8086&DEV_2935\r\n            |   Connection:    the device failed enumeration\r\n\r\n",
                     b"            | The hub did not report this port.\r\n\r\n"):
            g = dict(f)
            g["REPORT.TXT"] = f["REPORT.TXT"].replace(empty, b"        [Port 1] (empty)\r\n" + body, 1)
            self.assertIn("uhci2 service and root hub", self.failed(g), body)

    def test_blank_root_hub_name_does_not_pass_on_the_next_line(self):
        f = fixture()
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(b"Root hub:      RDCUEHRH1", b"Root hub:      \r\n        |   Next:  x", 1)
        self.assertTrue(self.failed(f))

    def test_tagged_and_named_port_headings_are_read(self):
        f = fixture()
        stick = port_block("ehci", 2, "46F4:0001").replace("\n", "\r\n").encode()
        named = port_block("ehci", 2, "46F4:0001", label="USB Mass Storage (F:)  High Speed").replace(
            "[Port 2]", "[Port 2, USB 2]").replace("\n", "\r\n").encode()
        self.assertIn(stick, f["REPORT.TXT"])
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(stick, named, 1)
        self.assertEqual([], self.failed(f))
        # its driver key is still held to the NT limit, under the other heading
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(b"Driver key:    (not reported)", b"Driver key:    {abc}\\0001", 1)
        self.assertIn("device blocks hold the NT driver-key limit", self.failed(f))

    # whole lines only
    def test_settings_notes_must_be_whole_lines(self):
        ok = 'Settings\n\n  Changed by this RDC USB Tree and waiting for a restart: RdcUsbA, RdcUsbB\n'
        self.assertEqual("", T.settings_faults(ok.replace("\n", "\r\n"), True))
        for bad in ('Settings\n  Changed by this RDC USB Tree CORRUPT\n',
                    'Settings\n  Changed by this RDC USB Tree and waiting for a restart:\n',
                    'Settings\n  No setting matches x.\n',
                    'Settings\n  No setting matches "x". trailing\n'):
            self.assertNotEqual("", T.settings_faults(bad.replace("\n", "\r\n"), True), bad)

    # once the runner says it is done, its outputs must be there
    def test_missing_outputs_after_done_fail(self):
        for system, names in (("nt40", ("REPORT.TXT", "DEVICES.TXT", "SETTINGS.TXT", "GUI1.TXT")),
                              ("nt351", ("GUI2.TXT",)), ("nt35", ("REPORT.TXT", "GUI1.TXT"))):
            for name in names:
                f = fixture(system)
                del f[name]
                self.assertIn("output files written", self.failed(f, system), (system, name))
        f = fixture()
        del f["DONE.TXT"]
        del f["REPORT.TXT"]
        self.assertNotIn("output files written", [w for w, _, _ in T.checks("nt40", "ich9", f)])

    def test_no_tree_before_the_tree_fails_after_done(self):
        for done, want in ((True, 1), (False, 2)):
            with scratch() as work:
                a = types.SimpleNamespace(run=work, system="nt40", op="nt", leg="ich9", name="rdcuehci",
                                          monitor=types.SimpleNamespace(screens=[], lost=[]), inf_text="unused")
                files = fixture()
                if not done:
                    del files["DONE.TXT"]
                with patch.object(R, "get_files", return_value=files), patch.object(R.I, "nt_texts", return_value={"tree": ""}), \
                        patch.object(R.O, "model_checks", return_value=[]), patch.object(R.W, "say"):
                    self.assertEqual(want, R.finish(a, 0, {}))

    # the rig's stick and keyboard must be where the machine put them
    def test_the_rigs_devices_must_be_on_their_ports(self):
        for leg in ("ich9", "ohci"):
            f = fixture("nt40", leg)
            self.assertEqual("PASS", self.verdict(f, "rig devices on their ports", "nt40", leg))
            for ctl, port in [(c, p) for c, d in T.EXPECT[leg].items() for p, _ in d]:
                g = dict(f)
                g["REPORT.TXT"] = b(report_text(leg, drop=((ctl, port),)))
                self.assertIn("rig devices on their ports", self.failed(g, "nt40", leg), (leg, ctl, port))
        # an '(empty)' heading over the stick's port, with a stick's details, is a fault in itself
        f = fixture("nt40", "ohci")
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(b"[Port 2] USB device 46F4:0001  Full Speed", b"[Port 2] (empty)", 1)
        self.assertTrue(self.failed(f, "nt40", "ohci"))

    # an offered eject is part of the run
    def test_offered_eject_is_mandatory_after_done(self):
        f = fixture("osr2", offered=True)
        f["EXITS.TXT"] = f["EXITS.TXT"].replace(b"gui1 0", b"eject 0\r\nafter 0\r\ngui1 0")
        f["DONE.TXT"] = b"DONE 13\r\n"
        self.assertEqual([], self.failed(dict(f, **{"EJECT.TXT": b"Windows has stopped QEMU USB stick.\r\n", "EJECT.ID": b("USB\\" + T.STICK + "\\1"),
                                                    "AFTER.TXT": b(T.C.HEAD_USB + "\n" + T.C.END_NONE + "\n")}), "osr2"))
        g = dict(f)
        self.assertIn("eject uses list id", self.failed(g, "osr2"))
        self.assertIn("stick after eject", self.failed(g, "osr2"))
        g = dict(f, **{"EJECT.ID": b("USB\\" + T.STICK + "\\1"), "AFTER.TXT": b(T.C.HEAD_USB + "\n" + T.C.END_NONE + "\n")})
        g["EXITS.TXT"] = b("report 0\ndevices 0\nsettings 0\ngui1 0\n")
        g["DONE.TXT"] = b"DONE 4\r\n"
        self.assertIn("eject exit", self.failed(g, "osr2"))

    # the runner's own status and a verified marker
    def test_runner_exit_status_is_part_of_completion(self):
        f = fixture("nt40")
        self.assertEqual("PASS", self.verdict(f, "runner complete"))
        for runok in (None, b"FAILED run \r\n", b""):
            g = dict(f)
            if runok is None:
                del g["RUNOK.TXT"]
            else:
                g["RUNOK.TXT"] = runok
            self.assertIn("runner complete", self.failed(g), runok)

    def test_runner_source_verifies_its_marker_and_prefixes_captions(self):
        src = open(os.path.join(R.I.HERE, "oldtree.c"), encoding="ascii").read()
        self.assertIn("static int verify(const char *name, const char *want)", src)
        self.assertIn('verify("A:\\\\DONE.TXT", line)', src)
        self.assertIn('wsprintfA(head, "%c|%04d|", kind, len)', src)

    # separate accounting of the two captures on NT 3.1 and 3.5
    def test_nt35_screen_counts_only_with_both_captures(self):
        for only, want in (("after-enter", []), ("-40s.png", []), ("nothing", ["gui1"])):
            with scratch() as work:
                a = types.SimpleNamespace(run=work, system="nt35", op="nt")
                m = R.Monitor(a)
                calls = []
                g = types.SimpleNamespace(q=types.SimpleNamespace(key=lambda k: None, shot=shooter(calls, "raise", only="zzz" if only == "nothing" else only)))
                if only == "-40s.png":
                    g.q.shot = shooter(calls, "raise", only="40s.png")
                with patch.object(R.I.floppy, "get", return_value=b"gui1"), patch.object(R.time, "monotonic", side_effect=[0, 0, 41]), patch.object(R.time, "sleep"):
                    m.poll(g, "unused")
                    m.poll(g, "unused")
                self.assertEqual(want, m.screens, only)

    def test_gui2_refusal_and_title_are_read_like_gui1(self):
        f = fixture("nt351")
        self.assertEqual("PASS", self.verdict(f, "gui2 window contents", "nt351"))
        f["GUI2.TXT"] = captions("T|" + T.REFUSAL)
        self.assertIn("gui2 window contents", self.failed(f, "nt351"))
        f["GUI2.TXT"] = captions("T|RDC USB Tree")
        self.assertEqual("FAIL", self.verdict(f, "gui2 window contents", "nt351"))
        self.assertEqual("FAIL", self.verdict(fixture("nt351"), "gui2 window contents", "nt351", screens=("gui1",)))


def shooter(calls, fail=None, only=None):
    """A QMP shot stand-in: writes a file, or fails, or writes nothing. With
    ONLY, it fails just for a file whose name contains it."""
    def shot(path):
        calls.append(os.path.basename(path))
        if only is not None and only not in os.path.basename(path):
            with open(path, "wb") as f:
                f.write(b"\x89PNG")
            return
        if fail == "raise":
            raise OSError("qmp down")
        if fail == "none":
            return
        with open(path, "wb") as f:
            f.write(b"" if fail == "empty" else b"\x89PNG")
    return shot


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
                    # the package's INF, with the OUT packet budget on the
                    # older systems' OHCI leg (run_oldinf.nt_inf_bytes)
                    self.assertEqual(R.I.nt_inf_bytes(inf, system, leg), R.I.floppy.get(image, "RDCUEHCW.INF"))
                    if leg == "ohci" and system != "nt40":
                        self.assertIn(b"HKR,,RdcUsbOhciOutPackets,0x00010003,32", R.I.floppy.get(image, "RDCUEHCW.INF"))
                    self.assertEqual(open(a.tree, "rb").read(), R.I.floppy.get(image, "RDCUTR32.EXE"))
                    cmd = R.I.floppy.get(image, "RUN.CMD").decode()
                    # the Tree leaves the full medium before any answer is written
                    self.assertLess(cmd.index("copy a:"+chr(92)+"rdcutr32.exe"), cmd.index("del a:"+chr(92)+"rdcutr32.exe"))
                    self.assertLess(cmd.index("del a:"+chr(92)+"rdcutr32.exe"), cmd.index("hostctl install"))
                    self.assertIn("hostctl start", cmd)
                    self.assertNotIn("hostctl restart", cmd)
                    self.assertNotIn("hostctl eject", cmd)
                    self.assertIn("rdcutrun.exe " + R.guest_system(system), cmd)
                    self.assertIn("echo RUNOK > a:" + chr(92) + "RUNOK.TXT", cmd)
                    self.assertNotIn("\n", cmd.replace("\r\n", ""))

    def test_nt_disk_media_two_floppies(self):
        """Disk mode: the Tree and the hosted drivers on two media, the
        harness swapping them; the data floppy holds both drivers and RUN2."""
        root = os.path.normpath(os.path.join(R.I.HERE, "..", "..", ".."))
        bs = chr(92)
        with scratch() as work:
            pkg = os.path.join(work, "pkg")
            os.mkdir(pkg)
            for name in R.I.HOST_FILES + ["rdcuehci.sys", "rdcumsc.sys", "rdcumscw.inf", "RDCUTR32.EXE", "RDCUTRUN.EXE"]:
                with open(os.path.join(pkg, name), "wb") as f:
                    f.write(b"synthetic payload " + name.encode())
            inf = open(os.path.join(root, "src", "wdm", "ehci", "rdcuehcw.inf"), "rb").read()
            with open(os.path.join(pkg, "rdcuehcw.inf"), "wb") as f:
                f.write(inf)
            a = types.SimpleNamespace(tree=os.path.join(pkg, "RDCUTR32.EXE"), mode="disk",
                                      runner=os.path.join(pkg, "RDCUTRUN.EXE"), leg="ohci")
            media = R.Media(a)
            for system in ("nt40", "nt351", "nt35", "nt31"):
                run = os.path.join(work, system)
                os.mkdir(run)
                image = os.path.join(run, "floppy.img")
                media.nt(pkg, system, "ohci", "rdcuehcw.inf", "rdcuehci", "rdcuehci.sys", image, run)
                first = os.path.join(run, R.FIRST)
                names1 = {n.upper() for n, _, _, _ in R.I.floppy.entries(first)[1]}
                self.assertEqual({"RUN.CMD", "TREEGO.CMD", "RDCUTR32.EXE", "RDCUTRUN.EXE", "HOSTCTL.EXE"}, names1)
                names2 = {n.upper() for n, _, _, _ in R.I.floppy.entries(image)[1]}
                for n in ("RUN2.CMD", "RDCUMSC.SYS", "RDCUMSCW.INF", "RDCUEHCI.SYS", "RDCUEHCW.INF", "WDMHOST.SYS", "HOSTCTL.EXE"):
                    self.assertIn(n, names2)
                self.assertNotIn("RDCUTR32.EXE", names2)
                self.assertEqual(open(a.tree, "rb").read(), R.I.floppy.get(first, "RDCUTR32.EXE"))
                stub = R.I.floppy.get(first, "RUN.CMD").decode()
                run1 = R.I.floppy.get(first, "TREEGO.CMD").decode()
                # the script that waits for the swap runs from C:, never from the medium that changes
                self.assertIn("copy a:" + bs + "treego.cmd c:", stub)
                self.assertIn("c:" + bs + "treego.cmd", stub.split("copy")[1])
                self.assertNotIn("wait", stub)
                self.assertNotIn("RUN.CMD", names2)
                run2 = R.I.floppy.get(image, "RUN2.CMD").decode()
                # both files are byte-compared on C: before the swap marker; the swap waits for RUN2.CMD
                self.assertLess(run1.index("fc /b a:" + bs + "rdcutr32.exe"), run1.index("SWAP.TXT"))
                self.assertLess(run1.index("fc /b a:" + bs + "rdcutrun.exe"), run1.index("SWAP.TXT"))
                self.assertIn("if not exist a:" + bs + "run2.cmd goto wait", run1)
                self.assertIn("call a:" + bs + "run2.cmd", run1)
                # the controller driver then the disk driver are installed before the host starts
                i1 = run2.index("hostctl install rdcuehci")
                i2 = run2.index("hostctl install rdcumsc a:" + bs + "rdcumsc.sys /inf a:" + bs + "rdcumscw.inf")
                self.assertLess(i1, i2)
                self.assertLess(i2, run2.index("hostctl start"))
                self.assertIn("c:" + bs + "rdcutrun.exe " + R.guest_system(system) + " disk", run2)
                self.assertIn("echo RUNOK > a:" + bs + "RUNOK.TXT", run2)
                self.assertNotIn("hostctl restart", run2)
                self.assertNotIn(chr(10), run2.replace(chr(13) + chr(10), ""))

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
            self.assertIn(b"IF NOT EXIST A:\\TREEGO.TXT GOTO nogo", cmd)
            self.assertIn(b"A:\\RDCUTRUN.EXE osr2", cmd)
            self.assertIn(b"IF ERRORLEVEL 1 GOTO runbad", cmd)
            self.assertIn(b"echo RUNOK > A:\\RUNOK.TXT", cmd)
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
            g = types.SimpleNamespace(q=types.SimpleNamespace(key=lambda k: calls.append(k), shot=shooter(calls)))
            with patch.object(R.I.floppy, "get", return_value=b"gui2"), patch.object(R.time, "monotonic", side_effect=[0, 0, 39, 40, 80]):
                for _ in range(4):
                    m.poll(g, "unused")
            self.assertEqual(1, calls.count("alt-f4"))
            self.assertIn("tree-gui2-40s.png", calls)
            self.assertEqual(["gui2"], m.screens)

    def test_screens_are_recorded_only_when_the_capture_is_confirmed(self):
        for fail in ("raise", "empty", "none"):
            with scratch() as work:
                a = types.SimpleNamespace(run=work, system="nt40", op="nt")
                m = R.Monitor(a)
                # a stale, non-empty file from an earlier capture must not confirm this one
                with open(os.path.join(work, "tree-gui1-40s.png"), "wb") as old:
                    old.write(b"\x89PNG stale")
                g = types.SimpleNamespace(q=types.SimpleNamespace(key=lambda k: None, shot=shooter([], fail)))
                with patch.object(R.I.floppy, "get", return_value=b"gui1"), patch.object(R.time, "monotonic", side_effect=[0, 0, 41]):
                    m.poll(g, "unused")
                    m.poll(g, "unused")
                self.assertEqual([], m.screens, fail)
                self.assertTrue(m.lost)
                checks = T.checks("nt40", "ich9", fixture(), m.screens)
                # the runner is done and the screen was not retained: a failure
                self.assertIn(T.FAIL, [v for w, v, _ in checks if w == "gui1 screen after 40 seconds"])

    def test_nt31_and_nt35_default_to_the_early_tree_image(self):
        for system in ("nt31", "nt35", "nt31-report", "nt35-report"):
            self.assertTrue(R.default_tree("p", system).endswith("RDCUTR31.EXE"), system)
        for system in ("nt351", "nt40", "osr2"):
            self.assertTrue(R.default_tree("p", system).endswith("RDCUTR32.EXE"), system)

    def test_run_cmd_launches_only_after_a_verified_copy(self):
        cmd = R.run_cmd("@echo off\na:\\hostctl install x\n", "nt35")
        bs = chr(92)
        order = ["del c:" + bs + "rdcutr32.exe", "copy a:" + bs + "rdcutr32.exe", "fc /b a:", "if errorlevel 1 goto nocopy",
                 "del a:" + bs + "rdcutr32.exe", "hostctl install", "rdcutrun.exe nt35-report", "goto end", ":nocopy", "echo FAILED copy", ":end"]
        pos = [cmd.index(x) for x in order]
        self.assertEqual(sorted(pos), pos)
        self.assertEqual(1, cmd.count("@echo off"))
        self.assertEqual(1, cmd.count("rdcutrun.exe"))
        self.assertIn("fc /b a:" + bs + "rdcutr32.exe c:" + bs + "rdcutr32.exe", cmd)
        # a delete that fails stops the run before the copy and before the launch
        self.assertIn("if exist c:" + bs + "rdcutr32.exe goto nocopy", cmd)
        self.assertIn("if exist a:" + bs + "rdcutr32.exe goto nocopy", cmd)
        self.assertLess(cmd.index("if exist a:" + bs + "rdcutr32.exe"), cmd.index("hostctl install"))
        self.assertLess(cmd.index("goto end"), cmd.index(":nocopy"))
        self.assertNotIn("rdcutrun", cmd[cmd.index(":nocopy"):])

    def test_monitor_old_nt_dismisses_start_up_box_then_closes_window(self):
        with scratch() as work:
            a = types.SimpleNamespace(run=work, system="nt35", op="nt")
            m = R.Monitor(a)
            keys = []
            g = types.SimpleNamespace(q=types.SimpleNamespace(key=keys.append, shot=shooter([])))
            with patch.object(R.I.floppy, "get", return_value=b"gui1"), patch.object(R.time, "monotonic", side_effect=[0, 0, 41]), patch.object(R.time, "sleep"):
                m.poll(g, "unused")
                m.poll(g, "unused")
            self.assertEqual(["ret", "alt-f4"], keys)

    def test_monitor_confirms_eject_once(self):
        with scratch() as work:
            a = types.SimpleNamespace(run=work, system="osr2", op="nt")
            m = R.Monitor(a)
            keys, shots = [], []
            g = types.SimpleNamespace(q=types.SimpleNamespace(key=keys.append, shot=shooter(shots)))
            with patch.object(R.I.floppy, "get", return_value=b"eject"), patch.object(R.time, "monotonic", side_effect=[0, 0, 41]), patch.object(R.time, "sleep"):
                for _ in range(3):
                    m.poll(g, "unused")
            self.assertEqual(["ret"], keys)
            self.assertIn("tree-eject-confirm.png", shots)

    def test_result_exit_contract(self):
        for initial, broken, done, want in ((0, False, True, 0), (0, True, True, 1),
                                            (0, False, False, 2), (2, True, True, 2), (3, True, True, 3)):
            with scratch() as work:
                a = types.SimpleNamespace(run=work, system="nt40", op="nt", leg="ich9", name="rdcuehci",
                                          monitor=types.SimpleNamespace(screens=["gui1"], lost=[]), inf_text="unused")
                files = fixture()
                if broken:
                    files["EXITS.TXT"] = b("report 9\n")
                if not done:
                    del files["DONE.TXT"]
                with patch.object(R, "get_files", return_value=files), patch.object(R.I, "nt_texts", return_value={"tree": started_tree("ich9")}), \
                        patch.object(R.O, "model_checks", return_value=[]), patch.object(R.W, "say"):
                    self.assertEqual(want, R.finish(a, initial, {}))
                with open(os.path.join(work, "result.json")) as f:
                    self.assertEqual(want, json.load(f)["exit"])


class DiskChecks(unittest.TestCase):
    """The step d run: a hosted disk class driver (rdcumsc) beside the controller driver."""
    TREE = ("0 started rdcuehci PCI\\VEN_106B&DEV_003F [0] \\Device\\WdmPdo0\n"
            "  1 started rdcuehci USB\\RDCUOHCI_ROOT_HUB [0] \\Device\\RDCUEHRH1\n"
            "    2 started rdcumsc USB\\VID_46F4&PID_0001 [1-0000:00:05.0-2] \\Device\\RDCUEHD2\n")
    DEBUG = ("rdcumsnp: SCSI port 2 created, 4 slot(s)\nrdcumsnp: Harddisk1 Partition0 appeared after disk rescan\n"
             "rdcumsnp: DOS letter E: assigned to Harddisk1 Partition0\n")
    # the driver's lines of the refusal and the removal (FD record 0097, section 6)
    EJECT = ("rdcumsnp: eject slot 0 open E: Harddisk1 Partition1 status 0\n"
             "host: node 4 query remove -> c0000022\n"
             "rdcumsnp: eject slot 0 lock E: tries 20 status c0000022\n"
             "rdcumsnp: eject slot 0 refused at E: status c0000022\n"
             "rdcumsnp: eject slot 0 close 1 volume(s)\n"
             "rdcumsnp: eject slot 0 close 0 volume(s)\n"
             "rdcumsnp: eject slot 0 open E: Harddisk1 Partition1 status 0\n"
             "rdcumsnp: eject slot 0 lock E: tries 1 status 0\n"
             "rdcumsnp: eject slot 0 dismount E: status 0\n"
             "rdcumsnp: eject slot 0 cache flush SRB status 1\n"
             "host: node 4 remove -> 0\n"
             "rdcumsnp: eject slot 0 remove SRB status 1\n"
             "rdcumsnp: eject slot 0 close 1 volume(s)\n")

    def files(self, stick_key="USB#VID_46F4&PID_0001#1-0000:00:05.0-2", safe="not offered - no disk on it"):
        f = fixture("nt40", "ohci")
        rep = report_text("ohci", extra={("ohci", 2): ("46F4:0001", stick_key)})
        rep = rep.replace("            |   Driver key:    " + stick_key + "\n",
                          "            |   Driver key:    " + stick_key + "\n            |   Safely Remove: " + safe +
                          "\n            | \n            | Device Manager entry\n            |   Driver:        rdcumsc\n")
        f["REPORT.TXT"] = b(rep)
        f["DEVICES.TXT"] = b("No device to stop.\n")
        f["REPORT2.TXT"] = f["REPORT.TXT"]
        f["HANDLES.TXT"] = b("PhysicalDrive1 2\nPhysicalDrive2 2\nSTICK E:\nEFILE 0\n")
        f["INST2.TXT"] = b("INF settings: 12 value(s) for 4 hardware ID(s) of a:\\rdcumscw.inf; Function 1 for 4, Function 0 for 0\n"
                           "installed rdcumsc: \\SystemRoot\\System32\\drivers\\rdcumsc.sys\n")
        f["EXITS.TXT"] = b("report 0\ndevices 0\nsettings 0\nreport2 0\ngui1 0\n")
        f["DONE.TXT"] = b"DONE 5\r\n"
        return f

    REPLUG = ("device_del stk1 -> \ninfo usb -> Port 1\ngone yes\ninfo block -> ide0\nclosed yes\ntag 0badc0de\n"
              "drive_add 0 if=none,id=st0r -> OK\ndevice_add usb-storage,id=stk1r,drive=st0r,bus=oh.0,port=2 -> \ninfo usb -> Port 2 QEMU USB MSD\nback yes\n")

    def rows(self, f, tree=None, debug=None, system="nt40", replug=None, readonly=False):
        return {w: v for w, v, _ in T.checks(system, "ohci", f, ("gui1",), TREE_ if tree is None else tree,
                                              disk=True, debug=self.DEBUG + self.EJECT if debug is None else debug,
                                              replug=self.REPLUG if replug is None else replug, readonly=readonly)}

    def test_stick_hosted_but_not_offered_fails_with_its_reason_read(self):
        r = self.rows(self.files(), self.TREE)
        self.assertEqual(T.PASS, r["stick hosted by rdcumsc"])
        self.assertEqual(T.PASS, r["hosted disk driver made a disk"])
        self.assertEqual(T.PASS, r["stick's report block"])
        # record 0246: with the disk node the stick is offered; a finished run without the offer fails
        self.assertEqual(["stick removal offered"], [w for w, v in r.items() if v == T.FAIL])
        self.assertEqual(T.NOT_READ, r["driver veto"])

    def test_a_stick_with_no_hosted_driver_or_no_disk_fails(self):
        self.assertEqual(T.FAIL, self.rows(self.files(), self.TREE.replace("started rdcumsc", "no-driver -"))["stick hosted by rdcumsc"])
        self.assertEqual(T.FAIL, self.rows(self.files(), self.TREE, debug="")["hosted disk driver made a disk"])

    def test_an_unreported_driver_key_fails(self):
        r = self.rows(self.files(stick_key="(not reported)"), self.TREE)
        self.assertEqual(T.FAIL, r["stick's report block"])

    def test_steps_that_ran_without_an_offer_fail(self):
        f = self.files()
        f["EXITS.TXT"] = b("report 0\ndevices 0\nsettings 0\neject 0\nafter 0\nreport2 0\ngui1 0\n")
        f["DONE.TXT"] = b"DONE 7\r\n"
        f["EJECT.TXT"] = b"Windows has stopped x.\r\n"
        r = self.rows(f, self.TREE)
        self.assertEqual(T.FAIL, r["eject not run"])

    def test_steps_and_texts_the_review_found(self):
        base = self.files()
        # an install that did not install, a disk the driver reported as failed, a key of another device,
        # a bare "not offered", a second report cut short: each fails
        f = dict(base)
        f["INST2.TXT"] = b("INF settings: x\n")
        self.assertEqual(T.FAIL, self.rows(f, self.TREE)["hosted disk driver installed"])
        self.assertEqual(T.FAIL, self.rows(base, self.TREE, debug=self.DEBUG + "rdcumsnp: disk rescan failed\n")["hosted disk driver made a disk"])
        f = dict(base)
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(b"USB#VID_46F4&PID_0001#", b"USB#VID_0627&PID_0001#")
        self.assertEqual(T.FAIL, self.rows(f, self.TREE)["stick's report block"])
        f = dict(base)
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(b"not offered - no disk on it", b"not offered")
        self.assertEqual(T.FAIL, self.rows(f, self.TREE)["stick's report block"])
        f = dict(base)
        f["REPORT2.TXT"] = b""
        self.assertEqual(T.FAIL, self.rows(f, self.TREE)["second report written"])

    def offered(self):
        """A finished run whose list offers the stick: the refusal with a file
        open on E:, then the removal, the second report and the replug."""
        g = self.files(safe="can be stopped here (Action > Safely Remove)")
        g["DEVICES.TXT"] = b(T.C.HEAD_USB + "\n  QEMU USB stick\n    id=USB\\" + T.STICK + "\\1\n    can be stopped now\n\n" + T.C.END_STOP + "\n")
        g["EXITS.TXT"] = b("report 0\ndevices 0\nsettings 0\neject-veto 4\ndevices2 0\neject 0\nafter 0\nreport2 0\nreplug 0\ngui1 0\n")
        g["DONE.TXT"] = b"DONE 10\r\n"
        g["REPLUGF.TXT"] = b"TAG E: rdc nteject replug 0badc0de\r\n"
        g["VETO.ID"] = b("USB\\" + T.STICK + "\\1").replace(b"\r\n", b"")
        g["VETO.TXT"] = b("Windows refused: the device is in use.\n")
        g["HANDLES.TXT"] = b("PhysicalDrive1 0\nPhysicalDrive2 2\nSTICK E:\nEFILE 0\n")
        g["HOLD.TXT"] = b"HOLD E: same tag\r\n"
        g["GONE.TXT"] = b"GONE E: yes\r\n"
        g["EJECT.TXT"] = b("Windows has stopped QEMU USB stick.\n")
        g["AFTER.TXT"] = b("No device to stop.\n")
        g["VETOCAP.TXT"] = captions("T|RDC USB Tree", "C|Stop it?")
        g["EJCAP.TXT"] = captions("T|RDC USB Tree", "C|Stop it?")
        g["VETODEV.TXT"] = g["DEVICES.TXT"]
        g["EJECT.ID"] = g["VETO.ID"]
        g["REPLUG.TXT"] = g["DEVICES.TXT"]
        return g

    def test_hyphenated_steps_are_read_and_a_not_now_entry_is_not_an_offer(self):
        f = self.files(safe="not now - no disk on it")
        f["DEVICES.TXT"] = b(T.C.HEAD_USB + "\n  QEMU USB stick\n    id=USB\\" + T.STICK + "\\1\n    not now: no disk on it\n\n" + T.C.END_STOP + "\n")
        r = self.rows(f, self.TREE)
        # record 0246: a finished run must offer the stick; nothing after it ran
        self.assertEqual(T.FAIL, r["stick removal offered"])
        self.assertEqual([], [w for w, v in r.items() if v == T.FAIL and w != "stick removal offered"], r)
        # an offered stick: the refusal run and the removal run read in order
        g = self.offered()
        rr = self.rows(g, self.TREE)
        self.assertEqual([], [w for w, v in rr.items() if v == T.FAIL], rr)
        for row in ("stick removal offered", "driver veto", "held file intact after the veto", "stick after eject",
                    "stick's volume gone after eject", "eject-veto exit", "a file held open on the stick for the veto",
                    "driver locked and dismounted the stick's volume"):
            self.assertEqual(T.PASS, rr[row], row)
        self.driver_line_cases(g)
        self.replug_cases(g)
        bad = dict(g)
        bad["AFTER.TXT"] = b"garbage"
        self.assertEqual(T.FAIL, self.rows(bad, self.TREE)["stick after eject"])
        # the list after the removal must not list the removed stick at all
        bad["AFTER.TXT"] = b(T.C.HEAD_USB + "\n  QEMU USB stick\n    id=USB\\" + T.STICK + "\\1\n    not now: no disk on it\n\n" + T.C.END_STOP + "\n")
        self.assertEqual(T.FAIL, self.rows(bad, self.TREE)["stick after eject"])
        nocap = dict(g)
        nocap["VETOCAP.TXT"] = captions("T|Other")
        self.assertEqual(T.FAIL, self.rows(nocap, self.TREE)["eject-veto confirmation captions"])
        # the removal went through with the file open on the stick: the driver did not refuse it
        went = dict(g)
        went["EXITS.TXT"] = b("report 0\ndevices 0\nsettings 0\neject-veto 0\ndevices2 0\nreport2 0\ngui1 0\n")
        went["DONE.TXT"] = b"DONE 7\r\n"
        went["VETO.TXT"] = b("Windows has stopped QEMU USB stick.\n")
        for n in ("EJECT.TXT", "AFTER.TXT", "EJCAP.TXT", "GONE.TXT", "REPLUG.TXT", "REPLUGF.TXT"):
            del went[n]
        went["VETODEV.TXT"] = b("No device to stop.\n")
        self.assertEqual(T.FAIL, self.rows(went, self.TREE)["driver veto"])
        # with no file held, such a run reads no veto either way
        went["HANDLES.TXT"] = b("PhysicalDrive1 0\nPhysicalDrive2 2\nSTICK -:\nEFILE 2\n")
        del went["HOLD.TXT"]
        wr = self.rows(went, self.TREE)
        self.assertEqual(T.NOT_READ, wr["driver veto"])
        self.assertEqual(T.FAIL, wr["a file held open on the stick for the veto"])
        # a refusal with no file held, a held file that changed, the stick gone from the list,
        # or a refusal answer without exit 4 is not a veto
        for key, val in (("HANDLES.TXT", b("PhysicalDrive1 2\nPhysicalDrive2 2\nSTICK E:\nEFILE 5\n")),
                         ("HOLD.TXT", b"HOLD E: differs tag\r\n"), ("HOLD.TXT", b"HOLD E: same notag\r\n"),
                         ("HOLD.TXT", b"HOLD F: same tag\r\n"),
                         ("VETODEV.TXT", b("No device to stop.\n")),
                         ("EXITS.TXT", g["EXITS.TXT"].replace(b"eject-veto 4", b"eject-veto 1"))):
            h = dict(g)
            h[key] = val
            self.assertEqual(T.FAIL, self.rows(h, self.TREE)["driver veto"], (key, val))
        # the stick's volume still read after the removal; then no replug may follow
        h = dict(g)
        h["GONE.TXT"] = b"GONE E: no\r\n"
        h["EXITS.TXT"] = g["EXITS.TXT"].replace(b"replug 0\r\n", b"")
        h["DONE.TXT"] = b"DONE 9\r\n"
        for n in ("REPLUG.TXT", "REPLUGF.TXT"):
            del h[n]
        hr = self.rows(h, self.TREE, replug="")
        self.assertEqual(T.FAIL, hr["stick's volume gone after eject"])
        self.assertEqual(T.PASS, hr["replug not run"])
        self.assertEqual(T.PASS, hr["exit log format"])
        # the report and the list must agree
        h = dict(g)
        h["REPORT.TXT"] = self.files(safe="not offered - no disk on it")["REPORT.TXT"]
        self.assertEqual(T.FAIL, self.rows(h, self.TREE)["stick's report block"])

    def driver_line_cases(self, g):
        """The refusal and the removal are the driver's own (FD record 0097):
        each of its lines is needed, for the stick's letter, on one slot, in order."""
        veto_row, rem_row = "driver veto", "driver locked and dismounted the stick's volume"
        good = self.DEBUG + self.EJECT
        # a refusal from anything but the driver's lock: no refused line, another letter or status
        r = self.rows(g, self.TREE, debug=good.replace("rdcumsnp: eject slot 0 refused at E: status c0000022\n", ""))
        self.assertEqual(T.FAIL, r[veto_row])
        self.assertEqual(T.FAIL, r[rem_row])
        for old, new in (("refused at E:", "refused at F:"), ("refused at E: status c0000022", "refused at E: status c0000043")):
            self.assertEqual(T.FAIL, self.rows(g, self.TREE, debug=good.replace(old, new))[veto_row], new)
        # the removal without the lock, the dismount, the cache flush or request 3, or any of them failing
        for line in ("rdcumsnp: eject slot 0 lock E: tries 1 status 0\n", "rdcumsnp: eject slot 0 dismount E: status 0\n",
                     "rdcumsnp: eject slot 0 cache flush SRB status 1\n", "rdcumsnp: eject slot 0 remove SRB status 1\n"):
            r = self.rows(g, self.TREE, debug=good.replace(line, ""))
            self.assertEqual(T.PASS, r[veto_row], line)
            self.assertEqual(T.FAIL, r[rem_row], line)
        for old, new in (("tries 1 status 0", "tries 1 status c0000022"), ("tries 1 status 0", "tries 21 status 0"),
                         ("dismount E: status 0", "dismount E: status c0000001"),
                         ("cache flush SRB status 1", "cache flush SRB status 4"),
                         ("remove SRB status 1", "remove SRB status 4"), ("remove SRB status 1", "remove SRB status 10"),
                         ("lock E: tries 1", "lock F: tries 1"), ("slot 0 dismount", "slot 1 dismount")):
            self.assertEqual(T.FAIL, self.rows(g, self.TREE, debug=good.replace(old, new))[rem_row], new)
        # a failed cache flush refuses (unlock, refusal, close): request 3 after it is not a removal
        failed = good.replace("rdcumsnp: eject slot 0 cache flush SRB status 1\n",
                              "rdcumsnp: eject slot 0 cache flush SRB status 4\n"
                              "rdcumsnp: eject slot 0 unlock E: status 0\n"
                              "rdcumsnp: eject slot 0 refused: cache flush SRB status 4\n"
                              "rdcumsnp: eject slot 0 close 1 volume(s)\n")
        self.assertEqual(T.FAIL, self.rows(g, self.TREE, debug=failed)[rem_row])
        unlocked = good.replace("rdcumsnp: eject slot 0 cache flush SRB status 1\n",
                                "rdcumsnp: eject slot 0 cache flush SRB status 1\nrdcumsnp: eject slot 0 unlock E: status 0\n")
        self.assertEqual(T.FAIL, self.rows(g, self.TREE, debug=unlocked)[rem_row])
        # the flush before the dismount is not the order the driver keeps
        early = good.replace("rdcumsnp: eject slot 0 dismount E: status 0\nrdcumsnp: eject slot 0 cache flush SRB status 1\n",
                             "rdcumsnp: eject slot 0 cache flush SRB status 1\nrdcumsnp: eject slot 0 dismount E: status 0\n")
        self.assertEqual(T.FAIL, self.rows(g, self.TREE, debug=early)[rem_row])
        # another open of the letter between the cache flush and request 3 starts another attempt
        reopen = good.replace("rdcumsnp: eject slot 0 cache flush SRB status 1\n",
                              "rdcumsnp: eject slot 0 cache flush SRB status 1\nrdcumsnp: eject slot 0 open E: Harddisk1 Partition1 status 0\n")
        self.assertEqual(T.FAIL, self.rows(g, self.TREE, debug=reopen)[rem_row])
        # a failed lock ends the open: a later lock with no open of its own is not a removal
        relock = good.replace("rdcumsnp: eject slot 0 lock E: tries 1 status 0\n",
                              "rdcumsnp: eject slot 0 lock E: tries 20 status c0000022\n"
                              "rdcumsnp: eject slot 0 lock E: tries 1 status 0\n")
        self.assertEqual(T.FAIL, self.rows(g, self.TREE, debug=relock)[rem_row])
        # a lock that took a few tries still counts
        self.assertEqual(T.PASS, self.rows(g, self.TREE, debug=good.replace("tries 1 status 0", "tries 3 status 0"))[rem_row])
        # the removal's lines before the refusal do not count
        cut = good.index("rdcumsnp: eject slot 0 open E: Harddisk1 Partition1 status 0\nrdcumsnp: eject slot 0 lock E: tries 1")
        r = self.rows(g, self.TREE, debug=self.DEBUG + good[cut:] + good[len(self.DEBUG):cut])
        self.assertEqual(T.PASS, r[veto_row])
        self.assertEqual(T.FAIL, r[rem_row])
        # lines of separate attempts do not add up: a lock, then a failed dismount and the close,
        # then a dismount and request 3 with no lock of their own
        split = good.replace("rdcumsnp: eject slot 0 dismount E: status 0\n",
                             "rdcumsnp: eject slot 0 dismount E: status c0000001\nhost: node 4 remove -> 0\n"
                             "rdcumsnp: eject slot 0 close 1 volume(s)\nrdcumsnp: eject slot 0 open E: Harddisk1 Partition1 status 0\n"
                             "rdcumsnp: eject slot 0 dismount E: status 0\n")
        self.assertEqual(T.FAIL, self.rows(g, self.TREE, debug=split)[rem_row])
        # a lock and dismount closed before request 3, then request 3 alone
        closed = good.replace("rdcumsnp: eject slot 0 remove SRB status 1\n",
                              "rdcumsnp: eject slot 0 close 1 volume(s)\nrdcumsnp: eject slot 0 remove SRB status 1\n")
        self.assertEqual(T.FAIL, self.rows(g, self.TREE, debug=closed)[rem_row])
        # unrelated lines and another slot's lines between do not break one attempt
        mixed = good.replace("rdcumsnp: eject slot 0 dismount E: status 0\n",
                             "host: node 7 query remove -> 0\nrdcumsnp: eject slot 1 lock F: tries 1 status 0\n"
                             "rdcumsnp: eject slot 1 close 1 volume(s)\nrdcumsnp: eject slot 0 dismount E: status 0\n")
        self.assertEqual(T.PASS, self.rows(g, self.TREE, debug=mixed)[rem_row])
        # a stale refusal on another slot for the same letter: the last refusal is the one read
        stale = self.DEBUG + "rdcumsnp: eject slot 1 refused at E: status c0000022\n" + self.EJECT
        r = self.rows(g, self.TREE, debug=stale)
        self.assertEqual(T.PASS, r[veto_row])
        self.assertEqual(T.PASS, r[rem_row])
        # a refusal after the removal starts again: no removal follows it
        late = good + "rdcumsnp: eject slot 0 refused at E: status c0000022\n"
        self.assertEqual(T.FAIL, self.rows(g, self.TREE, debug=late)[rem_row])
        # a console with CR LF line ends and trailing blanks reads the same
        crlf = self.rows(g, self.TREE, debug=good.replace("\n", " \r\n"))
        self.assertEqual(T.PASS, crlf[veto_row])
        self.assertEqual(T.PASS, crlf[rem_row])
        # no debug console at all in a finished run
        self.assertEqual(T.FAIL, self.rows(g, self.TREE, debug="")[veto_row])

    def test_write_protected_stick(self):
        """The read-only leg (record 0246): the write refused by the system
        (WPROT 19), the stick's own tag file held, the removal's open either
        granted for writing (NT 4.0's FAT was read so) or refused and retried
        read-only on the same partition in the removal's own attempt, the
        stick put back write-protected as well."""
        g = self.offered()
        g["HANDLES.TXT"] = b("PhysicalDrive1 0\nPhysicalDrive2 2\nSTICK E:\nEFILE 0\nWPROT 19\n")
        ro = ("rdcumsnp: eject slot 0 open E: Harddisk1 Partition1 status c00000a2\n"
              "rdcumsnp: eject slot 0 open E read-only: Harddisk1 Partition1 status 0\n")
        debug = self.DEBUG + self.EJECT.replace("rdcumsnp: eject slot 0 open E: Harddisk1 Partition1 status 0\n", ro)
        replug = self.REPLUG.replace("drive_add 0 if=none,id=st0r -> OK",
                                     "drive_add 0 if=none,id=st0r,format=raw,file=x/stick.img,readonly=on -> OK")
        wrow, rem = "write to the write-protected stick refused", "driver locked and dismounted the stick's volume"

        def rows(f=g, d=debug, rp=replug, readonly=True):
            return self.rows(f, self.TREE, debug=d, replug=rp, readonly=readonly)
        r = rows()
        self.assertEqual([], [w for w, v in r.items() if v == T.FAIL], r)
        for row in (wrow, rem, "driver veto", "physical drive handles read", "stick taken out and put back"):
            self.assertEqual(T.PASS, r[row], row)
        # the ordinary run has no write row, and a WPROT line there is malformed
        n = rows(readonly=False)
        self.assertNotIn(wrow, n)
        self.assertEqual(T.FAIL, n["physical drive handles read"])
        # the write-access open granted (what NT 4.0's FAT gave) is a removal too
        self.assertEqual(T.PASS, rows(d=self.DEBUG + self.EJECT)[rem])
        # the write-protected run needs the WPROT line, and the error must be the write protection
        h = dict(g)
        h["HANDLES.TXT"] = b("PhysicalDrive1 0\nPhysicalDrive2 2\nSTICK E:\nEFILE 0\n")
        self.assertEqual(T.FAIL, rows(h)["physical drive handles read"])
        for err in ("0", "5", "21"):
            h["HANDLES.TXT"] = b("PhysicalDrive1 0\nPhysicalDrive2 2\nSTICK E:\nEFILE 0\nWPROT %s\n" % err)
            self.assertEqual(T.FAIL, rows(h)[wrow], err)
        # the removal's own open: the read-only open failed, of another partition, another
        # slot or letter, or the write-access open refused for another reason
        for old, new in (("read-only: Harddisk1 Partition1 status 0", "read-only: Harddisk1 Partition1 status c0000022"),
                         ("read-only: Harddisk1 Partition1 status 0", "read-only: Harddisk1 Partition2 status 0"),
                         ("slot 0 open E read-only", "slot 1 open E read-only"),
                         ("open E read-only", "open F read-only"),
                         ("Partition1 status c00000a2", "Partition1 status c0000043")):
            self.assertEqual(T.FAIL, rows(d=debug.replace(old, new))[rem], new)
        # a read-only open in the veto's attempt does not stand for the removal's
        cut = debug.rindex("rdcumsnp: eject slot 0 open E: Harddisk1 Partition1 status c00000a2\n")
        late = debug[:cut] + debug[cut:].replace(ro, ro.splitlines()[0] + chr(10))
        self.assertEqual(T.FAIL, rows(d=late)[rem])
        # nor across a close, nor across another open of the letter before the request
        across = debug.replace(ro, ro + "rdcumsnp: eject slot 0 close 0 volume(s)\n")
        self.assertEqual(T.FAIL, rows(d=debug[:cut] + across[cut:])[rem])
        again = debug.replace("rdcumsnp: eject slot 0 cache flush SRB status 1\n",
                              "rdcumsnp: eject slot 0 cache flush SRB status 1\n"
                              "rdcumsnp: eject slot 0 open E: Harddisk1 Partition1 status c00000a2\n")
        self.assertEqual(T.FAIL, rows(d=again)[rem])
        # an access-denied write open retried read-only counts as well
        self.assertEqual(T.PASS, rows(d=debug.replace("status c00000a2", "status c0000022"))[rem])
        # the stick put back writable, or two sticks in the list
        self.assertEqual(T.FAIL, rows(rp=self.REPLUG)["stick taken out and put back"])
        two = dict(g)
        entry = "\n  QEMU USB stick\n    id=USB\\" + T.STICK + "\\1\n    can be stopped now\n"
        two["DEVICES.TXT"] = b(T.C.HEAD_USB + entry + entry.replace("\\1\n", "\\2\n") + "\n" + T.C.END_STOP + "\n")
        self.assertEqual(T.FAIL, rows(two)["one stick in the write-protected run"])

    def replug_cases(self, g):
        """The stick put back (record 0246): each part of the evidence is needed."""
        rr = self.rows(g, self.TREE)
        for row in ("stick taken out and put back", "stick read after it was put back", "stick offered after it was put back"):
            self.assertEqual(T.PASS, rr[row], row)
        # a finished run with no host replug record, a stick that never left, a drive still
        # open, a failed tag, one that never came back, an aborted replug or the lines out of order
        for text in ("", self.REPLUG.replace("gone yes", "gone no"), self.REPLUG.replace("closed yes", "closed no"),
                     self.REPLUG.replace("back yes", "back no"), self.REPLUG.replace("tag 0badc0de\n", "tag error x\n"),
                     self.REPLUG + "abort info usb unreadable\n",
                     self.REPLUG.replace("gone yes\n", "").replace("back yes\n", "back yes\ngone yes\n")):
            self.assertEqual(T.FAIL, self.rows(g, self.TREE, replug=text)["stick taken out and put back"], text)
            self.assertEqual(T.FAIL, self.rows(g, self.TREE, replug=text)["stick offered after it was put back"], text)
        # the tag read is the host's nonce, from a letter D: to H:, a whole line
        for got in (b"TAG none\r\n", b"TAG E: rdc nteject replug 00000000\r\n", b"TAG C: rdc nteject replug 0badc0de\r\n",
                    b"TAG E: rdc nteject stick\r\n", b"TAG E: rdc nteject replug 0badc0de"):
            h = dict(g)
            h["REPLUGF.TXT"] = got
            hr = self.rows(h, self.TREE)
            self.assertEqual(T.FAIL, hr["stick read after it was put back"], got)
            self.assertEqual(T.FAIL, hr["stick offered after it was put back"], got)
        h = dict(g)
        del h["REPLUGF.TXT"]
        self.assertEqual(T.FAIL, self.rows(h, self.TREE)["stick read after it was put back"])
        # the list after it must offer the stick again, with exit 0
        h = dict(g)
        h["REPLUG.TXT"] = b("No device to stop.\n")
        self.assertEqual(T.FAIL, self.rows(h, self.TREE)["stick offered after it was put back"])
        h = dict(g)
        h["EXITS.TXT"] = h["EXITS.TXT"].replace(b"replug 0", b"replug 1")
        self.assertEqual(T.FAIL, self.rows(h, self.TREE)["stick offered after it was put back"])
        # a removal that ended 0 with the volume gone must be followed by the replug
        h = dict(g)
        h["EXITS.TXT"] = h["EXITS.TXT"].replace(b"replug 0\r\n", b"")
        h["DONE.TXT"] = b"DONE 9\r\n"
        del h["REPLUG.TXT"]
        del h["REPLUGF.TXT"]
        hr = self.rows(h, self.TREE, replug="")
        self.assertEqual(T.FAIL, hr["stick read after it was put back"])
        self.assertEqual(T.FAIL, hr["stick taken out and put back"])
        # before DONE, a missing replug is not read rather than failed
        h = dict(g)
        del h["DONE.TXT"]
        del h["REPLUGF.TXT"]
        self.assertEqual(T.NOT_READ, self.rows(h, self.TREE, replug="")["stick read after it was put back"])

    def test_disk_stick_is_a_fat16_volume_with_its_tag(self):
        ntboot = R.ntboot()
        with scratch() as work:
            path = R.make_disk_stick(work)
            self.assertEqual(40 * 1024 * 1024, os.path.getsize(path))
            fs = ntboot.Fat16(path, write=False)
            try:
                self.assertEqual(b"rdc nteject stick\r\n", fs.read_file("STICK.TAG"))
            finally:
                fs.close()
            R.add_replug_tag(path, "0badc0de")
            fs = ntboot.Fat16(path, write=False)
            try:
                self.assertEqual(b"rdc nteject replug 0badc0de\r\n", fs.read_file("REPLUG.TAG"))
                self.assertEqual(b"rdc nteject stick\r\n", fs.read_file("STICK.TAG"))
            finally:
                fs.close()

    def fake_qemu(self, keep_drive=False, second=False, fail=None, comes_back=True, empty_block=False):
        """A QEMU monitor for the replug: the USB list with ids, the block list,
        device_del/drive_del/drive_add/device_add. FAIL names a command that
        raises."""
        st = {"devs": {"stk1": ("2", "st0")}, "drives": {"ide0-hd0", "floppy0", "st0"}}
        if second:
            st["devs"]["stk2"] = ("3", "st1")
            st["drives"].add("st1")
        asked = []

        def hmp(cmd):
            asked.append(cmd)
            if fail and cmd.startswith(fail):
                raise RuntimeError("monitor gone")
            word = cmd.split()[0]
            if word == "device_del":
                port, drive = st["devs"].pop(cmd.split()[1])
                if not keep_drive:
                    st["drives"].discard(drive)
            elif word == "drive_del":
                st["drives"].discard(cmd.split()[1])
            elif word == "drive_add":
                st["drives"].add("st0r")
                return "OK\r\n"
            elif word == "device_add":
                if comes_back:
                    st["devs"]["stk1r"] = ("2", "st0r")
            elif cmd == "info usb":
                rows = ["  Device 0.0, Port 1, Speed 12 Mb/s, Product QEMU USB Keyboard"]
                rows += ["  Device 0.0, Port %s, Speed 12 Mb/s, Product QEMU USB MSD, ID: %s" % (p, i) for i, (p, _) in st["devs"].items()]
                return "\r\n".join(rows) + "\r\n"
            elif cmd.startswith("info block"):
                if empty_block:
                    return ""
                want = cmd.split()[2:]
                return "".join("%s (#block1): C:/run/%s (raw)\r\n    Attached to: x\r\n" % (d, "stick.img" if d.startswith("st0") else d)
                               for d in sorted(st["drives"]) if not want or d == want[0])
            return ""
        return hmp, asked

    def replug_run(self, **kw):
        with scratch() as work:
            a = types.SimpleNamespace(run=work, system="nt351", op="nt", mode="disk", leg=kw.pop("leg", "ohci"),
                                      sticks=kw.pop("sticks", 1), readonly=kw.pop("readonly", False))
            m = R.Monitor(a)
            m.swapped = True
            R.make_disk_stick(work)
            hmp, asked = self.fake_qemu(**kw)
            g = types.SimpleNamespace(q=types.SimpleNamespace(key=lambda k: None, shot=shooter([]), hmp=hmp))
            with patch.object(R.I.floppy, "get", return_value=b"unplug"), patch.object(R.time, "sleep"):
                m.poll(g, "unused")
                m.poll(g, "unused")
            text = open(os.path.join(work, "replug.txt")).read()
            fs = R.ntboot().Fat16(os.path.join(work, "stick.img"), write=False)
            try:
                tag = fs.read_file("REPLUG.TAG")
            except KeyError:
                tag = None
            finally:
                fs.close()
            return text, asked, tag

    def test_monitor_replugs_once_on_unplug(self):
        text, asked, tag = self.replug_run()
        self.assertEqual(1, sum(1 for c in asked if c.startswith("device_del")))
        lines = text.splitlines()
        for x in ("gone yes", "closed yes", "back yes"):
            self.assertIn(x, lines)
        nonce = [ln for ln in lines if ln.startswith("tag ")][0].split()[1]
        order = [c.split()[0] for c in asked if c.split()[0] in ("device_del", "drive_add", "device_add")]
        self.assertEqual(["device_del", "drive_add", "device_add"], order)
        self.assertIn("port=2", [c for c in asked if c.startswith("device_add")][0])
        self.assertEqual(("rdc nteject replug %s\r\n" % nonce).encode(), tag)
        # the host's record is what the judge passes
        r = {w: v for w, v, _ in T.checks("nt351", "ohci", self.offered(), ("gui1", "gui2"), self.TREE, disk=True,
                                         debug=self.DEBUG, replug=text)}
        self.assertEqual(T.PASS, r["stick taken out and put back"])

    def test_write_protected_stick_attached_read_only(self):
        """--readonly: the stick put back is attached write-protected as well,
        and the runner is told so ("disk ro")."""
        text, asked, tag = self.replug_run(readonly=True)
        self.assertIn("back yes", text.splitlines())
        self.assertTrue([c for c in asked if c.startswith("drive_add") and c.endswith(",readonly=on")], asked)
        text, asked, tag = self.replug_run()
        self.assertFalse([c for c in asked if "readonly" in c], asked)
        cmd = "@echo off\na:\\hostctl install rdcuehci a:\\rdcuehci.sys\n"
        self.assertIn("c:\\rdcutrun.exe nt40 disk ro", R.disk_run2(cmd, "nt40", True))
        self.assertIn("c:\\rdcutrun.exe nt40 disk\n", R.disk_run2(cmd, "nt40") + "\n")
        self.assertNotIn(" ro", R.disk_run2(cmd, "nt40"))

    def test_monitor_replug_guards(self):
        # a drive QEMU kept is dropped before the image is written
        text, asked, tag = self.replug_run(keep_drive=True)
        self.assertIn("drive_del st0", asked)
        self.assertIn("closed yes", text.splitlines())
        self.assertLess(asked.index("drive_del st0"), [i for i, c in enumerate(asked) if c.startswith("drive_add")][0])
        # a second stick stays on the list: stk1 is still seen as gone, and back by its own id
        text, asked, tag = self.replug_run(second=True)
        self.assertIn("gone yes", text.splitlines())
        self.assertIn("back yes", text.splitlines())
        # a monitor that fails ends the replug: nothing written, nothing added, the judge fails it
        for cmd in ("device_del", "info usb", "info block", "drive_add"):
            text, asked, tag = self.replug_run(fail=cmd)
            self.assertTrue(any(ln.startswith("abort") for ln in text.splitlines()), (cmd, text))
            self.assertNotIn("back yes", text.splitlines())
            if cmd != "drive_add":
                self.assertIsNone(tag, cmd)
                self.assertFalse(any(c.startswith("drive_add") for c in asked), cmd)
            r = {w: v for w, v, _ in T.checks("nt351", "ohci", self.offered(), ("gui1", "gui2"), self.TREE, disk=True,
                                             debug=self.DEBUG, replug=text)}
            self.assertEqual(T.FAIL, r["stick taken out and put back"], cmd)
        # a stick that does not come back is "back no"
        text, asked, tag = self.replug_run(comes_back=False)
        self.assertIn("back no", text.splitlines())
        # an empty block inventory is not proof that the image is closed
        text, asked, tag = self.replug_run(empty_block=True)
        self.assertIn("abort info block unreadable", text.splitlines())
        self.assertIsNone(tag)
        # only the OHCI leg with one stick is replugged
        for kw in (dict(leg="ich9"), dict(sticks=2)):
            text, asked, tag = self.replug_run(**kw)
            self.assertIn("abort the replug is for the OHCI leg with one stick", text.splitlines())
            self.assertEqual([], [c for c in asked if not c.startswith("info")])

    def test_replug_read_row_needs_the_host_record(self):
        g = self.offered()
        for text in (self.REPLUG + "abort x\n", self.REPLUG.replace("back yes", "back no")):
            self.assertEqual(T.FAIL, self.rows(g, self.TREE, replug=text)["stick read after it was put back"], text)

    def test_two_sticks_of_one_make_ask_no_removal(self):
        f = self.files(safe="can be stopped here")
        entry = "  QEMU USB stick\n    id=USB\\" + T.STICK + "\%d\n    can be stopped now\n\n"
        f["DEVICES.TXT"] = b(T.C.HEAD_USB + "\n" + entry % 1 + entry % 2 + T.C.END_STOP + "\n")
        r = self.rows(f, self.TREE)
        self.assertEqual(T.PASS, r["eject-veto not run"])
        self.assertNotIn("stick removal offered", r)
        g = dict(f)
        g["EXITS.TXT"] = b("report 0\ndevices 0\nsettings 0\neject-veto 4\ndevices2 0\nreport2 0\ngui1 0\n")
        g["DONE.TXT"] = b"DONE 7\r\n"
        self.assertEqual(T.FAIL, self.rows(g, self.TREE)["eject-veto not run"])

    def test_floppy_names_the_whole_path(self):
        img = os.path.abspath("run/floppy.img")
        self.assertTrue(R.floppy_names("floppy0 (#block12): %s (raw)\r\n    Attached to: x\r\n" % img, img))
        self.assertTrue(R.floppy_names("floppy0: %s (raw)" % img.replace(chr(92), "/").upper(), img))
        for other in ("other/floppy.img", "run/stale-floppy.img"):
            self.assertFalse(R.floppy_names("floppy0 (#block12): %s (raw)" % os.path.abspath(other), img))
        self.assertFalse(R.floppy_names("floppy0: [not inserted]", img))

    def test_replug_monitor_errors_on_drop_and_add(self):
        # a drop the monitor refuses: nothing is written and nothing added
        text, asked, tag = self.replug_run(keep_drive=True, fail="drive_del")
        self.assertTrue(any(ln.startswith("abort") for ln in text.splitlines()), text)
        self.assertIsNone(tag)
        self.assertFalse(any(c.startswith("drive_add") for c in asked))
        # an add the monitor refuses is never "back yes"
        text, asked, tag = self.replug_run(fail="device_add")
        self.assertNotIn("back yes", text.splitlines())
        # without a kept drive no drop is asked
        text, asked, tag = self.replug_run()
        self.assertNotIn("drive_del st0", asked)
        # the drop comes before the "closed" line and the tag
        text, asked, tag = self.replug_run(keep_drive=True)
        lines = text.splitlines()
        drop = [i for i, ln in enumerate(lines) if ln.startswith("drive_del st0")][0]
        self.assertLess(drop, lines.index("closed yes"))
        self.assertLess(lines.index("closed yes"), [i for i, ln in enumerate(lines) if ln.startswith("tag ")][0])

    def test_replug_rows_need_one_stick_and_a_removal_after_the_veto(self):
        g = self.offered()
        self.assertEqual(T.FAIL, self.rows(g, self.TREE, replug="")["stick read after it was put back"])
        h = dict(g)
        entry = "  QEMU USB stick\n    id=USB\\" + T.STICK + "\\%d\n    can be stopped now\n\n"
        h["REPLUG.TXT"] = b(T.C.HEAD_USB + "\n" + entry % 1 + entry % 7 + T.C.END_STOP + "\n")
        self.assertEqual(T.FAIL, self.rows(h, self.TREE)["stick offered after it was put back"])
        # a refusal not followed by the removal with nothing open is a failure in a finished run
        k = dict(g)
        k["EXITS.TXT"] = b("report 0\ndevices 0\nsettings 0\neject-veto 4\ndevices2 0\nreport2 0\ngui1 0\n")
        k["DONE.TXT"] = b"DONE 7\r\n"
        k["VETODEV.TXT"] = b("No device to stop.\n")
        for n in ("EJECT.TXT", "AFTER.TXT", "EJCAP.TXT", "GONE.TXT", "REPLUG.TXT", "REPLUGF.TXT", "EJECT.ID"):
            del k[n]
        self.assertEqual(T.FAIL, self.rows(k, self.TREE, replug="")["removal with nothing open run"])

    def test_removal_evidence_is_held_to_its_sources(self):
        g = self.offered()
        # no EJECT.ID: the list after the removal cannot be held to the removed stick
        h = dict(g)
        del h["EJECT.ID"]
        self.assertEqual(T.FAIL, self.rows(h, self.TREE)["stick after eject"])
        # GONE.TXT says yes, but the list after the removal still names the stick or did not end 0
        h = dict(g)
        h["AFTER.TXT"] = g["DEVICES.TXT"]
        self.assertEqual(T.FAIL, self.rows(h, self.TREE)["stick's volume gone after eject"])
        h = dict(g)
        h["EXITS.TXT"] = g["EXITS.TXT"].replace(b"after 0", b"after 1")
        self.assertEqual(T.FAIL, self.rows(h, self.TREE)["stick's volume gone after eject"])
        # a host record not of this stick (no stk1 taken out, or stk1r on another port)
        for text in (self.REPLUG.replace("device_del stk1 ->", "device_del stk2 ->"),
                     self.REPLUG.replace("port=2 ->", "port=3 ->")):
            self.assertEqual(T.FAIL, self.rows(g, self.TREE, replug=text)["stick taken out and put back"], text)

    def test_swap_is_confirmed_by_the_drive(self):
        with scratch() as work:
            a = types.SimpleNamespace(run=work, system="nt40", op="nt", mode="disk")
            m = R.Monitor(a)
            calls = {"change": 0, "query": []}

            def floppy(img):
                calls["change"] += 1
                if calls["change"] == 1:
                    raise RuntimeError("rejected")

            def hmp(cmd):
                ans = calls["query"].pop(0)
                if isinstance(ans, Exception):
                    raise ans
                return ans
            g = types.SimpleNamespace(q=types.SimpleNamespace(floppy=floppy, hmp=hmp, shot=shooter([])))
            first = os.path.join(work, R.FIRST)
            R.I.floppy.make(first, [], label="TREEDISK")
            R.update(first, {"SWAP.TXT": b"SWAP\r\n"})
            image = os.path.join(work, "floppy.img")
            with patch.object(R.time, "sleep"):
                m.swap(g, image)                       # the change is rejected
                self.assertFalse(m.swapped)
                calls["query"] = [RuntimeError("no answer")]
                m.swap(g, image)                       # changed, the query fails: not confirmed
                self.assertFalse(m.swapped)
                calls["query"] = ["floppy0: other.img (raw)"]
                m.swap(g, image)                       # asked again: another medium, so changed again
                self.assertFalse(m.swapped)
                self.assertEqual(2, calls["change"])
                calls["query"] = ["floppy0: " + image + " (raw)"]
                m.swap(g, image)
                self.assertTrue(m.swapped)
                self.assertEqual(3, calls["change"])

    def test_two_sticks_requested_but_one_reported_fails(self):
        r = {w: v for w, v, _ in T.checks("nt351", "ohci", self.files(), ("gui1", "gui2"), self.TREE,
                                         disk=True, debug=self.DEBUG, sticks=2)}
        self.assertEqual(T.FAIL, r["identical devices listed apart"])

    def test_shared_driver_log_in_the_other_controllers(self):
        own = ["      Driver log (rdcuehci)", "          | rdcuehci driver log",
               "          |   The driver's lines, oldest first:", "          | usbnt: x"]
        shared = ["      Driver log (rdcuehci)", "          | rdcuehci driver log", "          |   Text ring:   16384 bytes",
                  "          |   The driver's lines are one log for all its controllers: they are"]
        self.assertEqual((True, True), T.driver_log_ok(own))
        self.assertEqual((True, False), T.driver_log_ok(shared))
        self.assertFalse(T.driver_log_ok(["      Driver log (rdcuehci)", "          | rdcuehci driver log"])[0])

    def test_key_must_belong_to_the_hosted_node_and_not_now_is_a_reason(self):
        f = self.files(stick_key="USB#VID_46F4&PID_0001#9-elsewhere")
        self.assertEqual(T.FAIL, self.rows(f, self.TREE)["stick's report block"])
        g = self.files(safe="not now - it is not running")
        r = self.rows(g, self.TREE)
        self.assertEqual(T.PASS, r["stick's report block"])
        self.assertEqual(T.FAIL, r["stick removal offered"])

    def test_report2_is_required(self):
        f = self.files()
        del f["REPORT2.TXT"]
        self.assertEqual(T.FAIL, self.rows(f, self.TREE)["output files written"])

    def test_driver_log_rows(self):
        f = self.files()
        self.assertEqual(T.PASS, self.rows(f, self.TREE)["driver log"])
        f["REPORT.TXT"] = f["REPORT.TXT"].replace(b"usbnt: rdcuehci.sys loaded", b"nothing")
        self.assertEqual(T.FAIL, self.rows(f, self.TREE)["driver log"])

    def test_unified_reports_use_controller_logs_and_new_footer(self):
        f = self.files()
        for name in ("REPORT.TXT", "REPORT2.TXT"):
            f[name] = b(unified_report(f[name].decode("ascii").replace("\r\n", "\n"), "ohci"))
        rows = self.rows(f, self.TREE)
        for row in ("driver log", "report complete", "second report written"):
            self.assertEqual(T.PASS, rows[row], row)
        report = f["REPORT.TXT"]
        f["REPORT.TXT"] = report.replace(b"usbnt: rdcuehci.sys loaded\r\n", b"").replace(
            b"Setup's log\r\n", b"Setup's log\r\nusbnt: rdcuehci.sys loaded\r\n")
        self.assertEqual(T.FAIL, self.rows(f, self.TREE)["driver log"])
        f["REPORT.TXT"] = report.replace(b"End of the report.", b"End of the report. Incomplete: device tree.")
        self.assertEqual(T.FAIL, self.rows(f, self.TREE)["report complete"])
        f["REPORT.TXT"] = report + b"extra text\r\nend of device report\r\n"
        self.assertEqual(T.FAIL, self.rows(f, self.TREE)["report complete"])
        f["REPORT2.TXT"] += b"extra text\r\n"
        self.assertEqual(T.FAIL, self.rows(f, self.TREE)["second report written"])

    def test_unified_shared_log_is_matched_to_each_controller(self):
        report = unified_report(report_text("ich9"), "ich9")
        files = {"REPORT.TXT": b(report)}
        rows = {w: v for w, v, _ in T.checks("nt351", "ich9", files)}
        self.assertEqual(T.PASS, rows["driver log"])
        files["REPORT.TXT"] = b(report.replace("one log for all its controllers", "the log could not be read"))
        rows = {w: v for w, v, _ in T.checks("nt351", "ich9", files)}
        self.assertEqual(T.FAIL, rows["driver log"])

    def test_identical_devices_need_two_distinct_blocks(self):
        f = self.files()
        self.assertEqual(T.NOT_READ, self.rows(f, self.TREE)["identical devices listed apart"])
        twin = report_text("ohci", extra={("ohci", 1): ("46F4:0001", "USB#VID_46F4&PID_0001#1-0000:00:05.0-3"),
                                         ("ohci", 2): ("46F4:0001", "USB#VID_46F4&PID_0001#1-0000:00:05.0-2")})
        faults, n = T.identical_faults(twin)
        self.assertEqual(2, n)
        same = report_text("ohci", extra={("ohci", 1): ("46F4:0001", "USB#VID_46F4&PID_0001#1-0000:00:05.0-2"),
                                         ("ohci", 2): ("46F4:0001", "USB#VID_46F4&PID_0001#1-0000:00:05.0-2")})
        self.assertTrue(T.identical_faults(same)[0])


TREE_ = DiskChecks.TREE


if __name__ == "__main__":
    unittest.main()
