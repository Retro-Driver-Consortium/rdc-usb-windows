"""Host self-test of oldinf.py and of run_oldinf.py's media (no QEMU, no guest).

  python test_oldinf.py

Exit 0 when every check passes, 1 otherwise. Python 3, standard library only.
The INFs it reads are the repository's own (src/wdm/rdcuxhcw.inf and
src/wdm/ehci/rdcuehcw.inf); each altered copy of one, or of a made-up reading,
is a case the checks must fail.
"""

import hashlib
import os
import sys
import tempfile
import unittest
from pathlib import Path

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import oldinf as O   # noqa: E402

ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))


def read(*parts):
    with open(os.path.join(ROOT, *parts), "rb") as f:
        return f.read().decode("latin-1").replace("\r\n", "\n")


XHCI = read("src", "wdm", "rdcuxhcw.inf").replace("@DRIVERVER_DATE@", "01/01/2000")
EHCI = read("src", "wdm", "ehci", "rdcuehcw.inf").replace("@DRIVERVER_DATE@", "01/01/2000")
INF_OF = {"xhci": XHCI, "ich9": EHCI, "ohci": EHCI, "uhci": EHCI}


def reg_text(name, ident, values):
    out = ["REGEDIT4", "", "[%s]" % ("HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\WDMHOST\\Drivers\\"
                                    "%s\\AddReg\\%s\\Driver" % (name, ident.replace("\\", "#")))]
    for n, (k, v) in values.items():
        if k == "dword":
            out.append('"%s"=dword:%08x' % (n, v))
        elif k == "binary":
            out.append('"%s"=hex:%s' % (n, ",".join("%02x" % b for b in v)))
        else:
            out.append('"%s"="%s"' % (n, v))
    return "\r\n".join(out) + "\r\n"


def ohci_start_lines(spec):
    """The core's lines of one OHCI start, before the host's "start device"
    line: the banner, then the budget when the leg has one (hcohci.c)."""
    out = ["rdcuehci: usbnt: controller start: registers at fffbff00, 256 bytes of memory",
           "rdcuehci: usbnt: ohci: 3 ports, revision 10"]
    if spec.get("outpackets"):
        out.append("rdcuehci: usbnt: ohci: OUT transfers in parts of at most %d packets" % spec["outpackets"])
    return out


def fake_nt(leg, inf_text, system="nt40"):
    """What a good reading of LEG leaves: the texts nt_checks reads."""
    spec = O.LEGS[leg]
    name, image = O.inf_service(inf_text)
    exp = O.inf_import(inf_text, name)
    ids = O.hostctl_id_list(inf_text)
    inst = ["INF settings: %d value(s) for %d hardware ID(s) of a:\\%s; Function 1 for %d, Function 0 for 0"
            % (exp["values"], len(set(i for i, _ in exp["ids"])), spec["inf"], len(exp["ids"])),
            "installed %s: \\SystemRoot\\System32\\drivers\\%s" % (name, image)]
    inst += ["  hardware ID %s" % i for i in ids]
    tree, log, n = [], ["host: %s DriverEntry -> 0" % name], 0
    for k, c in enumerate(spec["ctl"]):
        ctl = O.CTL[c]
        tree.append("%d started %s %s&SUBSYS_11001AF4&REV_01 [%d] \\Device\\WdmPdo%d" % (n, name, ctl["pci"], k, n))
        log.append("host: %s matches PCI 0:%x.%d %s&SUBSYS_11001AF4&REV_01" % (name, 3 + k, k, ctl["pci"]))
        # WDMHOST's own wording (its testing records' debug consoles): a
        # function node names its role before AddDevice
        log.append("host: node %d function %s AddDevice -> 0" % (n, name))
        if c == "ohci":
            log += ohci_start_lines(spec)
        log.append("host: node %d %s start device -> 0" % (n, name))
        n += 1
        tree.append("  %d started %s %s [0] \\Device\\RDCURH%d" % (n, name, ctl["hub"], k))
        n += 1
        for what in spec["behind"].get(c, []):
            tree.append("    %d started (none) USB\\VID_0627&PID_0001\\1 [0] \\Device\\WdmPdo%d" % (n, n))
            n += 1
    # RUN.CMD's restart and eject of node 0, as the host logs them
    log += ["host: node 0 stop -> 0"]
    if spec["ctl"][0] == "ohci":
        log += ohci_start_lines(spec)
    log += ["host: node 0 start device -> 0", "host: node 0 remove -> 0"]
    t = {"inst": "\n".join(inst) + "\n", "tree": "\n".join(tree) + "\n", "log": "\n".join(log) + "\n",
         "reg2": None}
    if system == "nt40":
        regs = {}
        for cls_id in O.leg_cls_ids(leg):
            key_id = [i for i, _ in exp["ids"] if i == cls_id][0]
            regs[cls_id] = reg_text(name, key_id, exp["per_id"][key_id]["driver"])
        t["reg"] = regs
        if spec.get("outpackets"):
            key_id = [i for i, _ in exp["ids"] if i == O.CTL["ohci"]["cls"]][0]
            v2 = dict(exp["per_id"][key_id]["driver"])
            v2["RdcUsbOhciOutPackets"] = ("dword", spec["outpackets"])
            t["reg2"] = reg_text(name, key_id, v2)
    else:
        t["reg"] = None
    return t


def reg_value_text(v):
    kind, val = v
    if kind == "dword":
        return "dword:%08x" % val
    if kind == "binary":
        return "hex:" + ",".join("%02x" % b for b in val)
    if kind == "expand":
        return "hex(2):" + ",".join("%02x" % b for b in val.encode("utf-16-le") + b"\0\0")
    if kind == "multi":
        return "hex(7):" + ",".join("%02x" % b for s in val for b in s.encode("utf-16-le") + b"\0\0") + ",00,00"
    return '"%s"' % val.replace("\\", "\\\\").replace('"', '\\"')


def w95_reg(keyvals):
    """REGEDIT4 text of [(key, {name: (kind, value)})] as REGEDIT /E writes
    it; the key's own value is '@'."""
    out = ["REGEDIT4", ""]
    for key, vals in keyvals:
        out.append("[%s]" % key)
        for n, v in vals.items():
            name = "@" if n == "@" else '"%s"' % n
            out.append("%s=%s" % (name, reg_value_text(v)))
        out.append("")
    return "\r\n".join(out) + "\r\n"


def good_serial():
    """The first start from the disk's COM1 text when the import worked."""
    return ("RD REG import\r\n"
            "RD LOG-BEGIN 0-reg-wdmkit\r\n"
            "REGEDIT4\r\n\r\n"
            "[HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\VxD\\WDMKIT]\r\n"
            "\"StaticVxD\"=\"C:\\\\WINDOWS\\\\WINWDM\\\\WINWDM.386\"\r\n"
            "RD LOG-END 0-reg-wdmkit\r\n"
            "RD REG end\r\n")


def fake_w95(leg, inf_text, system="osr2"):
    """What a good Windows 95 reading of LEG leaves: the debug console and
    the collector's exports."""
    spec = O.LEGS[leg]
    name, image = O.inf_service(inf_text)
    cls = [O.CLASS_KEY, {"@": ("sz", O.Inf(inf_text).strings.get("classname", ""))}]
    subs, pci_keys, usb_keys = [cls], [], []
    n = 0
    # each software key holds what the INF's undecorated install section writes
    # for its id, DevLoader and NTMPDriver included, and nothing put in by the
    # fixture but DriverDesc: an INF that does not register the loader gives a
    # reading without it
    for c in spec["ctl"]:
        ctl = O.CTL[c]
        subs.append([O.CLASS_KEY + "\\%04d" % n, dict(O.w95_values(inf_text, ctl["cls"]),
                                                     **{"DriverDesc": ("sz", "controller (RDC)")})])
        pci_keys.append([O.ENUM_KEY + "%s\\BUS_00&DEV_05&FUNC_00" % ctl["pci"],
                         {"Class": ("sz", "USB"), "Driver": ("sz", "USB\\%04d" % n), "HardwareID": ("sz", ctl["pci"])}])
        n += 1
    for c in spec["ctl"]:
        ctl = O.CTL[c]
        subs.append([O.CLASS_KEY + "\\%04d" % n,
                     dict(O.w95_values(inf_text, ctl["hub"]), **{"DriverDesc": ("sz", "hub (RDC)")})])
        usb_keys.append([O.ENUM_KEY + "%s\\BUS_00&DEV_05&FUNC_00&%04d" % (ctl["hub"], n),
                         {"Class": ("sz", "USB"), "Driver": ("sz", "USB\\%04d" % n), "HardwareID": ("sz", ctl["hub"])}])
        n += 1
    log = "WINWDM: stage 2 started\n"
    for c in spec["ctl"]:
        log += ("WINWDM PnP: %s\\BUS_00&DEV_05&FUNC_00: %s, PCI, Register_Device_Driver 0\n"
                "WINWDM PnP: %s\\BUS_00&DEV_05&FUNC_00: START_DEVICE 00000000\n"
                % (O.CTL[c]["pci"], image, O.CTL[c]["pci"]))
    log += "WINWDM loader: library %s read from C:\\WINDOWS\\SYSTEM32\\DRIVERS\\%s\n" % (image, image)
    return {"log": log,
            "serial": good_serial(),
            "class": O.parse_regfile(w95_reg(subs)),
            "enum_pci": O.parse_regfile(w95_reg(pci_keys)),
            "enum_usb": O.parse_regfile(w95_reg(usb_keys)),
            "drivers": "IO.SYS\r\n%s\r\nUSBHUB.SYS\r\n" % image.upper()}


def verdicts(res):
    return dict((n, v) for n, v, _ in res)


def failed(res):
    return [n for n, v, _ in res if v == O.FAIL]


class Strtoul(unittest.TestCase):
    def test_bases(self):
        self.assertEqual(O.strtoul("0x00010003"), 0x10003)
        self.assertEqual(O.strtoul("2"), 2)
        self.assertEqual(O.strtoul("010"), 8)
        self.assertEqual(O.strtoul("01", 16), 1)
        self.assertEqual(O.strtoul("ff", 16), 255)
        self.assertEqual(O.strtoul(""), 0)
        self.assertEqual(O.strtoul("x"), 0)


class DeviceIds(unittest.TestCase):
    def test_hub_behind_root_counts(self):
        # The external hub's node carries this project's prefix on NT 4.0
        # under WDMHOST (rdcuehci.sys's UHCI core): it is a device node too.
        self.assertTrue(O.USB_DEV_ID.match("USB\\VID_0627&PID_0001"))
        self.assertTrue(O.USB_DEV_ID.match("USB\\RDCUEHCI_HUB&VID_0409&PID_55AA"))
        self.assertFalse(O.USB_DEV_ID.match("USB\\RDCUUHCI_ROOT_HUB"))
        self.assertFalse(O.USB_DEV_ID.match("PCI\\VEN_8086&DEV_7020"))


class InfRead(unittest.TestCase):
    def test_xhci_models_and_values(self):
        name, image = O.inf_service(XHCI)
        self.assertEqual((name, image), ("rdcuxhci", "rdcuxhci.sys"))
        e = O.inf_import(XHCI, name)
        # an independent count of the models section's ids
        sec = XHCI.split("[XhciModels]")[1].split("[")[0]
        n = sum(len(l.split("=", 1)[1].split(",")) - 1 for l in sec.split("\n") if "=" in l and not l.startswith(";"))
        self.assertEqual(len(e["ids"]), n)
        self.assertEqual(e["function"], {1: n, 0: 0})
        ctl = e["per_id"]["PCI\\CC_0C0330"]["driver"]
        self.assertEqual(ctl["RdcUsbLogVerbosity"], ("dword", 1))
        self.assertEqual(ctl["RdcUsbResumeKeepBot"], ("dword", 1))
        self.assertEqual(ctl["Controller"], ("binary", b"\x01"))
        # the children's .NT sections write nothing
        self.assertEqual(e["per_id"]["USB\\RDCUXHCI_ROOT_HUB"]["driver"], {})
        # the count HOSTCTL prints is the sum of the values of the install sections of the ids
        self.assertEqual(e["values"], sum(len(v["driver"]) for v in e["per_id"].values()))

    def test_ehci_models(self):
        name, image = O.inf_service(EHCI)
        self.assertEqual((name, image), ("rdcuehci", "rdcuehci.sys"))
        e = O.inf_import(EHCI, name)
        self.assertEqual([i for i, _ in e["ids"]][:3], ["PCI\\CC_0C0300", "PCI\\CC_0C0310", "PCI\\CC_0C0320"])
        self.assertEqual(e["per_id"]["PCI\\CC_0C0310"]["driver"]["RdcUsbOhciOutPackets"], ("dword", 0))
        self.assertIn("USB\\RDCUOHCI_ROOT_HUB", e["per_id"])

    def test_raw_scan_reads_comments(self):
        text = XHCI + "; PCI\\VEN_DEAD&DEV_BEEF is a comment's id\n"
        self.assertIn("PCI\\VEN_DEAD&DEV_BEEF", O.raw_scan_ids(text))
        self.assertNotIn("PCI\\VEN_DEAD&DEV_BEEF", O.raw_scan_ids(XHCI))

    def test_id_list_order(self):
        ids = O.hostctl_id_list(EHCI)
        # the raw scan's VEN_ ids come first (the INF names some EHCI
        # controllers by vendor and device), then the models' in their order
        rest = [i for i in ids if "VEN_" not in i]
        self.assertTrue(all("VEN_" in i for i in ids[:len(ids) - len(rest)]))
        self.assertEqual(rest[0], "PCI\\CC_0C0300")
        self.assertEqual(len(ids), len(set(ids)))

    def test_regfile_and_tree(self):
        r = O.parse_regfile(reg_text("rdcuxhci", "PCI\\CC_0C0330", {"A": ("dword", 5), "Controller": ("binary", b"\x01"),
                                                                    "S": ("sz", "x")}))
        v = r[O.host_driver_key("rdcuxhci", "PCI\\CC_0C0330", "Driver")]
        self.assertEqual(v, {"A": ("dword", 5), "Controller": ("binary", b"\x01"), "S": ("sz", "x")})
        t = O.parse_tree("0 started rdcuxhci PCI\\VEN_1B36&DEV_000D [0] \\Device\\WdmPdo0\n"
                         "  2 started rdcuxhci USB\\RDCUXHCI_ROOT_HUB [0] \\Device\\RDCURH1\n"
                         "1 started rdcuusbt PCI\\VEN_1B36&DEV_0005 [1] \\Device\\WdmPdo1\n")
        self.assertEqual([x[:2] for x in t], [(0, 0), (2, 2), (0, 1)])
        self.assertEqual(len(O.tree_under(t, 0)), 1)


class NtChecks(unittest.TestCase):
    def good(self, leg, system="nt40", inf=None):
        inf = inf or INF_OF[leg]
        return fake_nt(leg, inf, system), inf

    def test_good_readings_pass(self):
        for leg in ("xhci", "ich9", "ohci", "uhci"):
            t, inf = self.good(leg)
            res = O.nt_checks(leg, inf, t, "nt40")
            self.assertEqual(failed(res), [], leg)
            self.assertEqual(O.verdict(res), O.PASS, leg)

    def test_nt351_registry_not_read(self):
        t, inf = self.good("xhci", "nt351")
        res = O.nt_checks("xhci", inf, t, "nt351")
        self.assertEqual(failed(res), [])
        self.assertEqual(O.verdict(res), O.NOT_READ)

    def test_altered_stop_or_remove_failed(self):
        for line in ("host: node 0 stop -> 0", "host: node 0 remove -> 0"):
            t, inf = self.good("uhci")
            t["log"] = t["log"].replace(line, line[:-1] + "c0000001")
            self.assertTrue(failed(O.nt_checks("uhci", inf, t, "nt40")), line)

    def test_stop_or_remove_failure_not_hidden_by_success(self):
        # a failure after a success of the same node 0 operation must fail:
        # RUN.CMD runs each once, so a success does not mask a later failure
        t, inf = self.good("uhci")
        for op in ("stop", "remove"):
            t2 = dict(t, log=t["log"] + "host: node 0 %s -> c0000001\n" % op)
            self.assertTrue(failed(O.nt_checks("uhci", inf, t2, "nt40")), op)

    def test_stop_remove_order_reversed_fails(self):
        # the remove is to come after the stop: the same two lines the other
        # way round must fail though each says 0
        t, inf = self.good("uhci")
        good = ("host: node 0 stop -> 0\nhost: node 0 start device -> 0\nhost: node 0 remove -> 0\n")
        self.assertIn(good, t["log"])
        bad = ("host: node 0 remove -> 0\nhost: node 0 start device -> 0\nhost: node 0 stop -> 0\n")
        t2 = dict(t, log=t["log"].replace(good, bad))
        self.assertTrue(failed(O.nt_checks("uhci", inf, t2, "nt40")))

    def test_nt_run_cmd_stops_and_removes_node_0(self):
        import run_oldinf as R
        text = R.nt_run_cmd("nt40", "ohci", "rdcuehcw.inf", "rdcuehci", "rdcuehci.sys")
        self.assertLess(text.index("hostctl tree > a:\\tree.txt"), text.index("hostctl restart 0"))
        self.assertLess(text.index("hostctl restart 0"), text.index("hostctl eject 0"))

    def test_altered_xhci_stick_missing(self):
        # the xhci leg has a keyboard and a stick: one device node under the
        # root hub is not two
        t, inf = self.good("xhci")
        rows = t["tree"].split("\n")
        last = max(i for i, r in enumerate(rows) if "USB\\VID_" in r)
        t["tree"] = "\n".join(rows[:last] + rows[last + 1:])
        self.assertTrue(failed(O.nt_checks("xhci", inf, t, "nt40")))

    def test_nt31_registry_not_read(self):
        t, inf = self.good("xhci", "nt31")
        res = O.nt_checks("xhci", inf, t, "nt31")
        self.assertEqual(failed(res), [])
        self.assertEqual(O.verdict(res), O.NOT_READ)

    def test_nt31_run_cmd_has_no_regedit(self):
        import run_oldinf as R
        text = R.nt_run_cmd("nt31", "xhci", "rdcuxhcw.inf", "rdcuxhci", "rdcuxhci.sys")
        self.assertNotIn("regedit", text.lower())
        self.assertIn("hostctl install rdcuxhci", text)

    # --- altered copies: each must fail

    def test_altered_inf_flag_not_function(self):
        t, inf = self.good("xhci")
        bad = inf.replace("[RootHub.Dev.NT.Services]\nAddService=rdcuxhci,0x00000002", "[RootHub.Dev.NT.Services]\nAddService=rdcuxhci,0x00000000")
        self.assertNotEqual(bad, inf)
        # the reading was of the unaltered INF (Function 1 for all), the INF now says 0 for the root hub
        self.assertTrue(failed(O.nt_checks("xhci", bad, t, "nt40")))

    def test_altered_inf_stray_id(self):
        t, inf = self.good("xhci")
        bad = inf + "; PCI\\VEN_DEAD&DEV_BEEF\n"
        t = fake_nt("xhci", bad)
        f = failed(O.nt_checks("xhci", bad, t, "nt40"))
        self.assertEqual(f, ["no id in the list that is not on a models line (the raw scan finds none)"])

    def test_altered_inf_models_id_in_comment_only_is_fine(self):
        # an id that is on a models line may also be spelled in a comment
        t, inf = self.good("xhci")
        ok = inf + "; PCI\\VEN_1022&DEV_145C again\n"
        self.assertEqual(failed(O.nt_checks("xhci", ok, fake_nt("xhci", ok), "nt40")), [])

    def test_altered_reading_missing_id_line(self):
        t, inf = self.good("xhci")
        t["inst"] = t["inst"].replace("  hardware ID PCI\\CC_0C0330\n", "")
        self.assertTrue(failed(O.nt_checks("xhci", inf, t, "nt40")))

    def test_altered_reading_settings_line(self):
        t, inf = self.good("xhci")
        for old, new in (("Function 1 for 157", "Function 1 for 156"), ("Function 0 for 0", "Function 0 for 1")):
            self.assertIn(old, t["inst"])
            t2 = dict(t, inst=t["inst"].replace(old, new))
            self.assertTrue(failed(O.nt_checks("xhci", inf, t2, "nt40")), old)
        t3 = dict(t, inst=t["inst"].replace("INF settings:", "INF setting:"))
        self.assertTrue(failed(O.nt_checks("xhci", inf, t3, "nt40")))

    def test_altered_reading_value(self):
        t, inf = self.good("xhci")
        t["reg"] = {k: v.replace('"RdcUsbLogVerbosity"=dword:00000001', '"RdcUsbLogVerbosity"=dword:00000003')
                    for k, v in t["reg"].items()}
        self.assertTrue(failed(O.nt_checks("xhci", inf, t, "nt40")))

    def test_altered_reading_value_gone(self):
        t, inf = self.good("xhci")
        t["reg"] = {k: "\r\n".join(l for l in v.split("\r\n") if "RdcUsbResumeKeepBot" not in l)
                    for k, v in t["reg"].items()}
        self.assertTrue(failed(O.nt_checks("xhci", inf, t, "nt40")))

    def test_altered_reading_no_export(self):
        t, inf = self.good("xhci")
        t["reg"] = {k: "" for k in t["reg"]}
        self.assertTrue(failed(O.nt_checks("xhci", inf, t, "nt40")))

    def test_altered_tree(self):
        t, inf = self.good("xhci")
        for old, new in (("started rdcuxhci USB\\RDCUXHCI_ROOT_HUB", "stopped rdcuxhci USB\\RDCUXHCI_ROOT_HUB"),
                         ("started rdcuxhci USB\\RDCUXHCI_ROOT_HUB", "started rdcuusbt USB\\RDCUXHCI_ROOT_HUB"),
                         ("USB\\RDCUXHCI_ROOT_HUB", "USB\\RDCUEHCI_ROOT_HUB"),
                         ("0 started rdcuxhci PCI", "0 started rdcuehci PCI")):
            self.assertIn(old, t["tree"])
            self.assertTrue(failed(O.nt_checks("xhci", inf, dict(t, tree=t["tree"].replace(old, new)), "nt40")), old)
        no_dev = "\n".join(l for l in t["tree"].split("\n") if "USB\\VID_" not in l)
        self.assertTrue(failed(O.nt_checks("xhci", inf, dict(t, tree=no_dev), "nt40")))
        # a device not under the root hub
        flat = "\n".join(l.lstrip() if "USB\\VID_" in l else l for l in t["tree"].split("\n"))
        self.assertTrue(failed(O.nt_checks("xhci", inf, dict(t, tree=flat), "nt40")))

    def test_altered_log(self):
        t, inf = self.good("xhci")
        self.assertTrue(failed(O.nt_checks("xhci", inf, dict(t, log=t["log"] + "host: node 2 rdcuxhci start device -> c0000001\n"), "nt40")))
        self.assertTrue(failed(O.nt_checks("xhci", inf, dict(t, log=t["log"].replace("DriverEntry -> 0", "DriverEntry -> c0000001")), "nt40")))
        self.assertTrue(failed(O.nt_checks("xhci", inf, dict(t, log=""), "nt40")))

    def test_altered_log_other_node_wordings(self):
        # a failure is read after whatever the host writes before the step
        t, inf = self.good("xhci")
        for bad in ("host: node 0 function rdcuxhci AddDevice -> c0000001\n",
                    "host: node 1 upper filter rdcuxhci AddDevice -> 5\n",
                    "host: node 1 (raw) start device -> c0000001\n",
                    "host: node 3 function rdcuxhci start device -> c0000001\n"):
            self.assertTrue(failed(O.nt_checks("xhci", inf, dict(t, log=t["log"] + bad), "nt40")), bad)
        # and the same wordings with 0 pass
        good = t["log"] + "host: node 7 upper filter rdcuxhci AddDevice -> 0\nhost: node 8 (raw) start device -> 0\n"
        self.assertEqual(failed(O.nt_checks("xhci", inf, dict(t, log=good), "nt40")), [])

    def test_ich9_needs_four_controllers_and_each_hub(self):
        t, inf = self.good("ich9")
        lines = t["tree"].split("\n")
        # the UHCI2 controller and its hub taken away
        drop = [i for i, l in enumerate(lines) if "DEV_2935" in l]
        self.assertTrue(drop)
        cut = [l for i, l in enumerate(lines) if i not in (drop[0], drop[0] + 1)]
        self.assertTrue(failed(O.nt_checks("ich9", inf, dict(t, tree="\n".join(cut)), "nt40")))
        # the keyboard handed to no UHCI: it sits under the EHCI's hub
        kbd = [l for l in lines if "USB\\VID_" in l]
        self.assertEqual(len(kbd), 2)
        moved = [l for l in lines if "USB\\VID_" not in l]
        eh = [i for i, l in enumerate(moved) if "RDCUEHCI_ROOT_HUB" in l][0]
        moved[eh + 1:eh + 1] = kbd
        # the stick and the keyboard both under the EHCI: the UHCI keyboard is missing
        self.assertTrue(failed(O.nt_checks("ich9", inf, dict(t, tree="\n".join(moved)), "nt40")))

    def test_ich9_uhci_settings_missing_or_corrupt(self):
        # the ICH9 leg uses two class id keys (EHCI and the shared UHCI id);
        # a reading whose UHCI key is gone or wrong must fail even with the
        # EHCI key intact
        t, inf = self.good("ich9")
        uhci = O.CTL["uhci1"]["cls"]
        self.assertIn(uhci, t["reg"])
        gone = dict(t, reg=dict(t["reg"]))
        gone["reg"][uhci] = ""
        self.assertTrue(failed(O.nt_checks("ich9", inf, gone, "nt40")))
        bad = dict(t, reg=dict(t["reg"]))
        bad["reg"][uhci] = t["reg"][uhci].replace('"RdcUsbVendorConfig"=dword:00000001',
                                                  '"RdcUsbVendorConfig"=dword:00000000')
        self.assertTrue(failed(O.nt_checks("ich9", inf, bad, "nt40")))

    def test_ohci_packets(self):
        t, inf = self.good("ohci")
        reg = t["reg"][O.CTL["ohci"]["cls"]]
        self.assertIn("RdcUsbOhciOutPackets", reg)
        self.assertTrue(failed(O.nt_checks("ohci", inf, dict(t, reg2=reg), "nt40")))   # still 0
        self.assertTrue(failed(O.nt_checks("ohci", inf, dict(t, reg2=""), "nt40")))
        self.assertEqual(O.verdict(O.nt_checks("ohci", inf, dict(t, reg2=None), "nt40")), O.NOT_READ)

    def test_ohci_budget_logged_at_every_start(self):
        # QEMU's OHCI stops the controller at the first write of more than 33
        # packets without the budget (rdc-usb-core record 0009): every start
        # of the OHCI node the host logs, the first and RUN.CMD's restart,
        # has the core's banner and the budget line before it
        what = "every OHCI start with the OUT packet budget 32 (RdcUsbOhciOutPackets)"
        banner = "rdcuehci: usbnt: ohci: 3 ports, revision 10\n"
        line = "rdcuehci: usbnt: ohci: OUT transfers in parts of at most 32 packets\n"
        restart = "host: node 0 stop -> 0\n"
        for system in ("nt40", "nt351", "nt35", "nt31"):
            t, inf = self.good("ohci", system)
            self.assertEqual(t["log"].count(line), 2)
            res = O.nt_checks("ohci", inf, t, system)
            self.assertNotIn(what, failed(res))
            self.assertIn("node 0 start: 1 banner(s), budget ['32']; node 0 start: 1 banner(s), budget ['32']",
                          [d for w, v, d in res if w == what][0])
            head, tail = t["log"].split(restart)
            # the restart with neither its banner nor its budget (a start the
            # judge used to pass on NT 4.0)
            bare = dict(t, log=head + restart + tail.replace(banner, "").replace(line, ""))
            self.assertIn(what, failed(O.nt_checks("ohci", inf, bare, system)))
            # the restart with its banner and no budget; the first start with none
            self.assertIn(what, failed(O.nt_checks("ohci", inf, dict(t, log=head + restart + tail.replace(line, "")),
                                                   system)))
            self.assertIn(what, failed(O.nt_checks("ohci", inf, dict(t, log=head.replace(line, "") + restart + tail),
                                                   system)))
            # every budget line of another value
            other = dict(t, log=t["log"].replace(line, line.replace(" 32 ", " 16 ")))
            self.assertIn(what, failed(O.nt_checks("ohci", inf, other, system)))
            # two budget lines for one banner at the first start
            dup = dict(t, log=head.replace(line, line + line) + restart + tail)
            self.assertIn(what, failed(O.nt_checks("ohci", inf, dup, system)))
            # a console that carries each core line twice ("usbnt: ..." and
            # "rdcuehci: usbnt: ...", as some readings' debug consoles do)
            twice = "".join(ln + "\n" + (ln.replace("rdcuehci: usbnt:", "usbnt:") + "\n"
                                         if ln.startswith("rdcuehci: usbnt:") else "")
                            for ln in t["log"].split("\n")[:-1])
            self.assertNotIn(what, failed(O.nt_checks("ohci", inf, dict(t, log=twice), system)))
            # CR LF lines read the same
            crlf = dict(t, log=t["log"].replace("\n", "\r\n"))
            self.assertNotIn(what, failed(O.nt_checks("ohci", inf, crlf, system)))
            # no OHCI controller node in the tree
            notree = dict(t, tree="")
            self.assertIn(what, failed(O.nt_checks("ohci", inf, notree, system)))
        # a leg with no budget has no such check
        t, inf = self.good("uhci", "nt351")
        self.assertFalse([r for r in O.nt_checks("uhci", inf, t, "nt351") if "OUT packet budget" in r[0]])

    def test_nt_inf_bytes_sets_the_budget_on_older_systems(self):
        import run_oldinf as R
        raw = read("src", "wdm", "ehci", "rdcuehcw.inf").encode("latin-1")
        for crlf in (False, True):
            data = raw.replace(b"\n", b"\r\n") if crlf else raw
            eol = b"\r\n" if crlf else b"\n"
            zero = b"HKR,,RdcUsbOhciOutPackets,0x00010003,0" + eol
            self.assertEqual(data.count(zero), 1)
            for system in ("nt351", "nt35", "nt31"):
                got = R.nt_inf_bytes(data, system, "ohci")
                self.assertEqual(got, data.replace(zero, b"HKR,,RdcUsbOhciOutPackets,0x00010003,32" + eol))
            # NT 4.0 keeps the package's INF (SETPKT.REG sets the budget)
            self.assertEqual(R.nt_inf_bytes(data, "nt40", "ohci"), data)
            # legs with no budget keep it on every system, and so does any
            # system name that is not one of the older NT systems
            for leg in ("ich9", "uhci"):
                for system in R.NT_SYSTEMS:
                    self.assertEqual(R.nt_inf_bytes(data, system, leg), data)
            for system in ("osr2", "rtm", ""):
                self.assertEqual(R.nt_inf_bytes(data, system, "ohci"), data)
        # a value set by --inf-value (set_inf_values, a 0x00010001 line) is kept
        for v in ("16", "0"):
            given = R.set_inf_values(raw.decode("latin-1"), {"RdcUsbOhciOutPackets": v}).encode("latin-1")
            self.assertEqual(len(R.OUTPACKETS_ANY.findall(given)), 1)
            self.assertIn(b"HKR,,RdcUsbOhciOutPackets,0x00010001," + v.encode(), given)
            self.assertEqual(R.nt_inf_bytes(given, "nt351", "ohci"), given)
        # no line, or two, refuses the floppy
        with self.assertRaises(SystemExit):
            R.nt_inf_bytes(raw.replace(b"HKR,,RdcUsbOhciOutPackets,0x00010003,0\n", b""), "nt351", "ohci")
        with self.assertRaises(SystemExit):
            R.nt_inf_bytes(raw + b"HKR,,RdcUsbOhciOutPackets,0x00010003,0\n", "nt351", "ohci")
        # a --inf-value line with no decimal value
        with self.assertRaises(SystemExit):
            R.nt_inf_bytes(raw.replace(b"HKR,,RdcUsbOhciOutPackets,0x00010003,0\n",
                                       b"HKR,,RdcUsbOhciOutPackets,0x00010001,123junk\n"), "nt351", "ohci")
        # one line in neither form (the default form not at 0, or another flag)
        for other in (b"HKR,,RdcUsbOhciOutPackets,0x00010003,7\n", b"HKR,,RdcUsbOhciOutPackets,0x00010002,0\n"):
            with self.assertRaises(SystemExit):
                R.nt_inf_bytes(raw.replace(b"HKR,,RdcUsbOhciOutPackets,0x00010003,0\n", other), "nt351", "ohci")

    def test_nt_inf_bytes_refuses_other_definitions(self):
        # HOSTCTL applies the last row it reads: any other row that names the
        # setting where it reads it refuses the floppy before it is made
        import run_oldinf as R
        raw = read("src", "wdm", "ehci", "rdcuehcw.inf").encode("latin-1")
        row = b"HKR,,RdcUsbOhciOutPackets,0x00010003,0\n"
        self.assertEqual(raw.count(row), 1)
        R.outpackets_rows(raw, "ohci")      # the package's own INF is accepted
        bad = {
            "indented second row": row + b"   HKR,,RdcUsbOhciOutPackets,0x00010001,0\n",
            "spaced second row": row + b"HKR, ,RdcUsbOhciOutPackets, 0x00010001, 0\n",
            "lower-case second row": row + b"hkr,,rdcusbohcioutpackets,0x00010001,0\n",
            "second canonical row": row + row,
            "the one row indented": b"  " + row,
            "the one row in other case": row.replace(b"RdcUsbOhciOutPackets", b"RDCUSBOHCIOUTPACKETS"),
            "a 95 binary row in an NT section": row + b"HKR,,RdcUsbOhciOutPackets,3,00,00,00,00\n",
            "a row after a comment-free tab": row + b"\tHKR,,RdcUsbOhciOutPackets,0x00010003,0\n",
        }
        for why, rep in bad.items():
            data = raw.replace(row, rep)
            self.assertNotEqual(data, raw, why)
            with self.assertRaises(SystemExit, msg=why):
                R.nt_inf_bytes(data, "nt351", "ohci")
        # the same INF with CR LF lines is accepted and rewritten
        crlf = raw.replace(b"\n", b"\r\n")
        self.assertIn(b"HKR,,RdcUsbOhciOutPackets,0x00010003,32\r\n", R.nt_inf_bytes(crlf, "nt31", "ohci"))
        # a comment naming the setting is no row, nor is a comment after the row
        R.outpackets_rows(raw + b"; RdcUsbOhciOutPackets is a test setting\n", "ohci")
        R.outpackets_rows(raw.replace(row, b"HKR,,RdcUsbOhciOutPackets,0x00010003,0 ; test setting\n"), "ohci")
        # NT 4.0 (budget by SETPKT.REG) refuses the same forms and keeps its INF otherwise
        with self.assertRaises(SystemExit):
            R.nt_inf_bytes(raw.replace(row, row + row), "nt40", "ohci")
        self.assertEqual(R.nt_inf_bytes(raw, "nt40", "ohci"), raw)

    def test_floppy_inf_unavailable_without_the_image(self):
        # a floppy that was not built (its files did not fit) is not reported
        # by the staged copy's hash
        import run_oldinf as R
        inf = read("src", "wdm", "ehci", "rdcuehcw.inf").replace("\n", "\r\n").encode("latin-1")
        with tempfile.TemporaryDirectory() as d:
            pkg = os.path.join(d, "pkg")
            os.makedirs(pkg)
            for n, data in (("WDMHOST.SYS", os.urandom(1600 * 1024)), ("HOSTCTL.EXE", b"ctl"),
                            ("rdcuehci.sys", b"img"), ("rdcuehcw.inf", inf)):
                with open(os.path.join(pkg, n), "wb") as f:
                    f.write(data)
            work = os.path.join(d, "run")
            os.makedirs(work)
            with self.assertRaisesRegex(ValueError, "files do not fit"):
                R.nt_floppy(pkg, "nt351", "ohci", "rdcuehcw.inf", "rdcuehci", "rdcuehci.sys",
                            os.path.join(work, "floppy.img"), work)
            self.assertTrue(os.path.isfile(os.path.join(work, "floppy-files", "RDCUEHCW.INF")))
            self.assertFalse(os.path.isfile(os.path.join(work, "floppy.img")))
            self.assertEqual(R.floppy_inf(work, "rdcuehcw.inf"), {"name": "RDCUEHCW.INF", "sha256": "unavailable"})
            # an image without the INF
            R.floppy.make(os.path.join(work, "floppy.img"), [os.path.join(work, "floppy-files", "RUN.CMD")]
                          if os.path.isfile(os.path.join(work, "floppy-files", "RUN.CMD")) else [], label="OLDINF")
            self.assertEqual(R.floppy_inf(work, "rdcuehcw.inf")["sha256"], "unavailable")
            # an image cut short (4 KiB written, then the disk was full), and an empty one
            good = os.path.join(d, "good.img")
            R.floppy.make(good, [os.path.join(work, "floppy-files", "RDCUEHCW.INF")], label="OLDINF")
            with open(good, "rb") as f:
                whole = f.read()
            with open(os.path.join(work, "floppy-files", "RDCUEHCW.INF"), "rb") as f:
                staged = f.read()
            self.assertEqual(len(whole), 1474560)
            # cut short anywhere (in the boot sector, empty, one byte short, in the data area)
            for cut in (len(whole), 4096, 0, len(whole) - 1, 33 * 512 + 1024):
                with open(os.path.join(work, "floppy.img"), "wb") as f:
                    f.write(whole[:cut])
                want = hashlib.sha256(staged).hexdigest() if cut == len(whole) else "unavailable"
                self.assertEqual(R.floppy_inf(work, "rdcuehcw.inf"), {"name": "RDCUEHCW.INF", "sha256": want})
            # a whole-size image whose INF chain ends after its first cluster
            # (FAT12 entry 0xFFF): it reads back short, without an error
            first = [e[1] for e in R.floppy.entries(good)[1] if e[0].upper() == "RDCUEHCW.INF"][0]
            self.assertGreater(len(staged), 512)
            img = bytearray(whole)
            o = 512 + first * 3 // 2
            if first & 1:
                img[o] = (img[o] & 0x0F) | 0xF0
                img[o + 1] = 0xFF
            else:
                img[o] = 0xFF
                img[o + 1] = (img[o + 1] & 0xF0) | 0x0F
            with open(os.path.join(work, "floppy.img"), "wb") as f:
                f.write(bytes(img))
            self.assertLess(len(R.floppy.get(os.path.join(work, "floppy.img"), "RDCUEHCW.INF")), len(staged))
            self.assertEqual(R.floppy_inf(work, "rdcuehcw.inf"), {"name": "RDCUEHCW.INF", "sha256": "unavailable"})

    def test_nt_floppy_ohci_budget_per_system(self):
        import run_oldinf as R
        inf = read("src", "wdm", "ehci", "rdcuehcw.inf").replace("\n", "\r\n").encode("latin-1")
        with tempfile.TemporaryDirectory() as d:
            pkg = os.path.join(d, "pkg")
            os.makedirs(pkg)
            for n, data in (("WDMHOST.SYS", b"host"), ("HOSTCTL.EXE", b"ctl"), ("rdcuehci.sys", b"img"),
                            ("rdcuehcw.inf", inf)):
                with open(os.path.join(pkg, n), "wb") as f:
                    f.write(data)
            for system in R.NT_SYSTEMS:
                work = os.path.join(d, system)
                os.makedirs(work)
                fl = os.path.join(work, "floppy.img")
                R.nt_floppy(pkg, system, "ohci", "rdcuehcw.inf", "rdcuehci", "rdcuehci.sys", fl, work)
                on = R.floppy.get(fl, "RDCUEHCW.INF")
                # result.json's record of the INF the floppy held, read back
                # from the image
                self.assertEqual(R.floppy_inf(work, "rdcuehcw.inf"),
                                 {"name": "RDCUEHCW.INF", "sha256": hashlib.sha256(on).hexdigest()})
                names = sorted(n for n, _, _, _ in R.floppy.entries(fl)[1])
                if system == "nt40":
                    self.assertEqual(on, inf)
                    self.assertIn("SETPKT.REG", names)
                else:
                    self.assertIn(b"\r\nHKR,,RdcUsbOhciOutPackets,0x00010003,32\r\n", on)
                    self.assertNotIn(b"\r\nHKR,,RdcUsbOhciOutPackets,0x00010003,0\r\n", on)
                    self.assertNotIn("SETPKT.REG", names)
                # the package itself is not written
                with open(os.path.join(pkg, "rdcuehcw.inf"), "rb") as f:
                    self.assertEqual(f.read(), inf)

    def test_ohci_installed_default_corrupt(self):
        # the initial export is before the override, so it must hold the INF's
        # installed default (0); a later value of 32 does not mask a bad one
        t, inf = self.good("ohci")
        cls = O.CTL["ohci"]["cls"]
        reg = t["reg"][cls].replace('"RdcUsbOhciOutPackets"=dword:00000000',
                                    '"RdcUsbOhciOutPackets"=dword:ffffffff')
        self.assertNotEqual(reg, t["reg"][cls])
        self.assertTrue(failed(O.nt_checks("ohci", inf, dict(t, reg={cls: reg}), "nt40")))

    def test_wrong_inf_for_the_leg(self):
        t, inf = self.good("xhci")
        self.assertTrue(failed(O.nt_checks("ich9", EHCI, t, "nt40")))


class W95Checks(unittest.TestCase):
    def good(self, leg, system="osr2"):
        return fake_w95(leg, INF_OF[leg], system), INF_OF[leg]

    def test_95_binary_value_read_whole(self):
        # 95's setup reads every field of an HKR line: four bytes of binary are four bytes (HOSTCTL's six fields
        # would keep two)
        inf = EHCI.replace("HKR,,RdcUsbOhciOutPackets,3,00,00,00,00\n", "HKR,,RdcUsbOhciOutPackets,3,20,00,00,00\n")
        self.assertNotEqual(inf, EHCI)
        vals = O.w95_values(inf, O.CTL["ohci"]["cls"])
        self.assertEqual(vals.get("RdcUsbOhciOutPackets"), ("binary", b"\x20\x00\x00\x00"))

    def test_verbosity_as_four_bytes_of_binary(self):
        # 95's setup writes the value as 4 bytes of REG_BINARY: taken as the DWORD; one byte is not
        t, inf = self.good("xhci")
        key = O.CLASS_KEY + "\\0000"
        for value, ok in ((("binary", b"\x01\x00\x00\x00"), True), (("binary", b"\x01"), False)):
            t2 = dict(t)
            t2["class"] = {k: dict(v) for k, v in t["class"].items()}
            t2["class"][key]["RdcUsbLogVerbosity"] = value
            what = [v for w, v, _ in O.w95_checks("xhci", inf, t2, "osr2") if "has RdcUsbLogVerbosity" in w]
            self.assertEqual(what, [O.PASS if ok else O.FAIL], value)

    def test_image_read_in_either_wording(self):
        t, inf = self.good("uhci")
        old = "WINWDM loader: library rdcuehci.sys read from C:\\WINDOWS\\SYSTEM32\\DRIVERS\\rdcuehci.sys"
        self.assertIn(old, t["log"])
        for new, ok in (("WINWDM PnP: loading C:\\WINDOWS\\SYSTEM32\\DRIVERS\\rdcuehci.sys", True),
                        ("WINWDM PnP: loading C:\\WINDOWS\\SYSTEM\\rdcuehci.sys", False)):
            t2 = dict(t, log=t["log"].replace(old, new))
            what = [v for w, v, _ in O.w95_checks("uhci", inf, t2, "osr2") if w.startswith("the image")]
            self.assertEqual(what, [O.PASS if ok else O.FAIL], new)

    def test_good_readings_pass(self):
        for leg in ("xhci", "ich9", "ohci", "uhci"):
            t, inf = self.good(leg)
            res = O.w95_checks(leg, inf, t, "osr2")
            self.assertEqual(failed(res), [], leg)
            self.assertEqual(O.verdict(res), O.PASS, leg)

    def test_rtm_class_name_from_the_inf(self):
        t, inf = self.good("xhci", "rtm")
        self.assertEqual(failed(O.w95_checks("xhci", inf, t, "rtm")), [])
        t["class"][O.CLASS_KEY]["@"] = ("sz", "Universal serial bus controller")
        self.assertTrue(failed(O.w95_checks("xhci", inf, t, "rtm")))
        # the OSR 2.1 key existed already: its own name is allowed there
        self.assertEqual(failed(O.w95_checks("xhci", inf, t, "osr2")), [])

    def test_not_read_without_the_exports(self):
        t, inf = self.good("xhci")
        res = O.w95_checks("xhci", inf, dict(t, **{"class": None, "enum_pci": None, "enum_usb": None, "drivers": None}), "osr2")
        self.assertEqual(failed(res), [])
        self.assertEqual(O.verdict(res), O.NOT_READ)

    # --- altered copies: each must fail

    def test_altered_class_key(self):
        t, inf = self.good("xhci")
        del t["class"][O.CLASS_KEY]
        self.assertTrue(failed(O.w95_checks("xhci", inf, t, "osr2")))

    def test_altered_controller_driver(self):
        t, inf = self.good("xhci")
        key = O.ENUM_KEY + "PCI\\VEN_1B36&DEV_000D\\BUS_00&DEV_05&FUNC_00"
        for v in (lambda k: k.__setitem__("Driver", ("sz", "USB\\0009")),
                  lambda k: k.__setitem__("Driver", ("sz", "USB\\0007"))):
            t2 = dict(t)
            t2["enum_pci"] = {k: dict(v2) for k, v2 in t["enum_pci"].items()}
            v(t2["enum_pci"][key])
            self.assertTrue(failed(O.w95_checks("xhci", inf, t2, "osr2")))

    def test_altered_software_key(self):
        t, inf = self.good("xhci")
        for name, value in (("DevLoader", ("sz", "*NTKERN")), ("NTMPDriver", ("sz", "other.sys")),
                            ("RdcUsbLogVerbosity", ("dword", 3))):
            t2 = dict(t)
            t2["class"] = {k: dict(v) for k, v in t["class"].items()}
            t2["class"][O.CLASS_KEY + "\\0000"][name] = value
            self.assertTrue(failed(O.w95_checks("xhci", inf, t2, "osr2")), name)
        t3 = dict(t)
        t3["class"] = {k: dict(v) for k, v in t["class"].items()}
        del t3["class"][O.CLASS_KEY + "\\0000"]["RdcUsbFirstEnumWaitMs"]
        self.assertTrue(failed(O.w95_checks("xhci", inf, t3, "osr2")))

    def test_altered_root_hub(self):
        t, inf = self.good("xhci")
        hub = [k for k in t["enum_usb"] if "RDCUXHCI_ROOT_HUB" in k]
        self.assertTrue(hub)
        t2 = dict(t)
        t2["enum_usb"] = {k: v for k, v in t["enum_usb"].items() if k != hub[0]}
        self.assertTrue(failed(O.w95_checks("xhci", inf, t2, "osr2")))
        t3 = dict(t)
        t3["class"] = {k: dict(v) for k, v in t["class"].items()}
        t3["class"][O.CLASS_KEY + "\\0001"]["NTMPDriver"] = ("sz", "other.sys")
        self.assertTrue(failed(O.w95_checks("xhci", inf, t3, "osr2")))

    def test_ich9_each_uhci_companion_needs_its_own_hub(self):
        # the three UHCI controllers share one root hub id, so each must have
        # its own Enum\USB instance; take each away in turn
        t, inf = self.good("ich9")
        hubs = [k for k in t["enum_usb"] if "RDCUUHCI_ROOT_HUB" in k]
        self.assertEqual(len(hubs), 3)
        for hub in hubs:
            t2 = dict(t)
            t2["enum_usb"] = {k: v for k, v in t["enum_usb"].items() if k != hub}
            self.assertTrue(failed(O.w95_checks("ich9", inf, t2, "osr2")), hub)

    def test_ich9_uhci_settings_checked(self):
        # a companion's own software key is checked, not just the first
        # controller's: a corrupt or missing UHCI value fails the reading
        t, inf = self.good("ich9")
        for mut in (lambda k: k.__setitem__("RdcUsbVendorConfig", ("dword", 0)),
                    lambda k: k.pop("RdcUsbVendorConfig")):
            t2 = dict(t)
            t2["class"] = {k: dict(v) for k, v in t["class"].items()}
            mut(t2["class"][O.CLASS_KEY + "\\0002"])
            self.assertTrue(failed(O.w95_checks("ich9", inf, t2, "osr2")))

    def test_altered_image_location(self):
        t, inf = self.good("xhci")
        self.assertTrue(failed(O.w95_checks("xhci", inf, dict(t, log=t["log"].replace(
            "from C:\\WINDOWS\\SYSTEM32\\DRIVERS\\", "from C:\\WINDOWS\\SYSTEM\\")), "osr2")))
        self.assertTrue(failed(O.w95_checks("xhci", inf, dict(t, drivers="IO.SYS\r\nUSBHUB.SYS\r\n"), "osr2")))

    def test_altered_controller_not_started(self):
        t, inf = self.good("xhci")
        self.assertTrue(failed(O.w95_checks("xhci", inf, dict(t, log=t["log"].replace(
            "START_DEVICE 00000000", "not started (no image)")), "osr2")))

    def test_wrong_inf_for_the_leg(self):
        t, inf = self.good("xhci")
        self.assertTrue(failed(O.w95_checks("xhci", EHCI, t, "osr2")))


class W95Media(unittest.TestCase):
    """The collector's media: A:\\COLLECT.BAT and the Run value, and the
    reading of what it leaves on the INF disk (no QEMU)."""

    def test_collect_bat(self):
        import run_oldinf as R
        bat = R.w95_collect_bat("rdcuxhci.sys")
        self.assertIn("IF NOT EXIST C:\\WINDOWS\\SYSTEM32\\DRIVERS\\RDCUXHCI.SYS GOTO done", bat)
        self.assertIn('start /w regedit /e A:\\CLS.REG "HKEY_LOCAL_MACHINE\\System\\CurrentControlSet'
                      '\\Services\\Class\\USB"', bat)
        self.assertIn("A:\\ENUMUSB.REG", bat)
        self.assertIn("A:\\ENUMPCI.REG", bat)
        self.assertIn("echo DONE > A:\\DONE.TXT", bat)
        self.assertNotIn("CurrentVersion", bat)
        self.assertTrue(bat.rstrip().endswith("exit"))
        self.assertIn('"RdcuCollect"="A:\\\\COLLECT.BAT"', R.W95_SETUP_REG)

    def test_media_and_texts(self):
        import run_oldinf as R
        with tempfile.TemporaryDirectory() as d:
            pkg = os.path.join(d, "pkg")
            os.makedirs(pkg)
            for n, b in (("rdcuxhcw.inf", XHCI.encode("ascii")), ("rdcuxhci.sys", b"MZ" * 100),
                         ("rdcupg.dll", b"pages"), ("WINWDM.386", b"VXD")):
                with open(os.path.join(pkg, n), "wb") as f:
                    f.write(b)
            boot = os.path.join(d, "boot.img")
            R.floppy.make(boot, [], label="BOOT")
            a, b, c = R.w95_media(pkg, boot, "rdcuxhcw.inf", "rdcuxhci.sys", d)
            self.assertIn("COLLECT.BAT", [n for n, _, _, _ in R.floppy.entries(c)[1]])
            self.assertIn("RDCUXHCW.INF", [n for n, _, _, _ in R.floppy.entries(c)[1]])
            self.assertEqual(R.floppy.get(c, "RDCUPG.DLL"), b"pages")
            bat = R.floppy.get(c, "COLLECT.BAT").decode("ascii")
            self.assertIn("RDCUXHCI.SYS", bat)
            # what the collector leaves is what w95_texts reads
            with open(os.path.join(d, "CLS.REG"), "wb") as f:
                f.write(w95_reg([(O.CLASS_KEY, {"@": ("sz", "Universal Serial Bus controllers")})]).encode("latin-1"))
            R.floppy.make(c, [os.path.join(d, "CLS.REG")], label="RDCUINF")
            R.w95_collect_files(d)
            t = R.w95_texts(d)
            self.assertEqual(t["class"][O.CLASS_KEY]["@"], ("sz", "Universal Serial Bus controllers"))
            self.assertIsNone(t["enum_pci"])

    def test_ehci_media_follows_windows_95_copy_sources(self):
        import run_oldinf as R
        text = EHCI.replace("rdcupg.dll=1", "rdcupg.dll=1\nhelper.bin=1\nclass.dat=1\nntonly.sys=1\nunused.bin=1")
        text = text.replace("[ClassInstall]\n", "[ClassInstall]\nCopyFiles=@CLASS.DAT\n")
        text = text.replace("[Hub.Dev]\n", "[Hub.Dev]\ncOpYfIlEs=Files.Hub\nCopyFiles=@RDCUPG.DLL\n")
        text = text.replace("[Ehci.Dev.NT]\n", "[Ehci.Dev.NT]\nCopyFiles=@ntonly.sys\n")
        text += '\n[Files.Hub]\n"renamed.dll","%HelperSource%" ; the source has a different name\n'
        text = text.replace("[Strings]\n", '[Strings]\nHelperSource="helper.bin"\n')
        payload = {"rdcuehcw.inf": text.encode("ascii"), "rdcuehci.sys": b"controller",
                   "rdcupg.dll": b"property pages", "HELPER.BIN": b"hub helper", "class.dat": b"class data"}
        with tempfile.TemporaryDirectory() as d:
            pkg = Path(d) / "pkg"
            pkg.mkdir()
            host_files = {name: b"host" for name in R.HOST_FILES}
            for name, data in {**payload, **host_files}.items():
                (pkg / name).write_bytes(data)
            boot = os.path.join(d, "input.img")
            R.floppy.make(boot, [], label="BOOT")
            _, _, disk = R.w95_media(pkg, boot, "rdcuehcw.inf", "rdcuehci.sys", d)
            _, _, _, hashes = R.package(pkg, "rdcuehcw.inf", w95=True)
            self.assertEqual(hashes, {name: hashlib.sha256(data).hexdigest()
                                      for name, data in {**payload, **host_files}.items()})
            _, _, _, nt_hashes = R.package(pkg, "rdcuehcw.inf")
            self.assertCountEqual(nt_hashes, [*host_files, "rdcuehcw.inf", "rdcuehci.sys"])
            names = [name for name, _, _, _ in R.floppy.entries(disk)[1]]
            self.assertCountEqual(names, [name.upper() for name in payload] + ["COLLECT.BAT"])
            for name, data in payload.items():
                self.assertEqual(R.floppy.get(disk, name), data)

    def test_missing_copy_source_is_reported_before_making_media(self):
        import run_oldinf as R
        with tempfile.TemporaryDirectory() as d:
            pkg = Path(d) / "pkg"
            pkg.mkdir()
            (pkg / "rdcuehcw.inf").write_bytes(EHCI.encode("ascii"))
            (pkg / "rdcuehci.sys").write_bytes(b"controller")
            with self.assertRaisesRegex(FileNotFoundError, r"lacks rdcupg\.dll required by rdcuehcw\.inf"):
                R.w95_media(pkg, Path(d) / "missing-boot.img", "rdcuehcw.inf", "rdcuehci.sys", d)
            self.assertEqual(os.listdir(d), ["pkg"])

    def test_copy_source_needs_a_source_disk_entry(self):
        with self.assertRaisesRegex(ValueError, r"rdcupg\.dll is not in \[SourceDisksFiles\]"):
            O.w95_copy_sources(EHCI.replace("rdcupg.dll=1\n", ""))

    def test_clear_collected_before_recollection(self):
        """Finding: recollection deleted only DONE.TXT, so a later export's
        failure left the wizard start's export for the evaluator to read.
        Every collected output is cleared first: a second collection whose
        export failed is read as not read, not as the first one."""
        import run_oldinf as R
        with tempfile.TemporaryDirectory() as d:
            files = []
            for n in ("CLS.REG", "ENUMUSB.REG", "ENUMPCI.REG", "DRIVERS.TXT", "DONE.TXT", "COLLECT.BAT"):
                p = os.path.join(d, n)
                with open(p, "wb") as f:
                    f.write(b"first")
                files.append(p)
            fc = os.path.join(d, "inf-c.img")
            R.floppy.make(fc, files, label="RDCUINF")
            self.assertIn("CLS.REG", [n for n, _, _, _ in R.floppy.entries(fc)[1]])
            # the recollection clears every collected output, DONE.TXT included
            fs = R.W.Fat12(open(fc, "rb").read())
            R.w95_clear_collected(fs)
            with open(fc, "wb") as f:
                f.write(fs.img)
            kept = [n for n, _, _, _ in R.floppy.entries(fc)[1]]
            for n in R.W95_COLLECTED:
                self.assertNotIn(n, kept, n)
            self.assertIn("COLLECT.BAT", kept)
            # the second collection's exports failed: only its listing and
            # DONE made it back; the evaluator reads no registry export
            fs = R.W.Fat12(open(fc, "rb").read())
            fs.add("DRIVERS.TXT", b"second")
            fs.add("DONE.TXT", b"second")
            with open(fc, "wb") as f:
                f.write(fs.img)
            R.w95_collect_files(d)
            t = R.w95_texts(d)
            self.assertIsNone(t["class"])
            self.assertIsNone(t["enum_pci"])
            self.assertIsNone(t["enum_usb"])
            self.assertEqual(t["drivers"], "second")

    def test_recollect_clears_without_an_initial_done(self):
        """Finding: outputs were cleared only when the first collection had
        produced DONE.TXT, so a first collection that wrote exports and was
        interrupted before DONE left them for the recollection to keep.
        w95_recollect clears every collector output before every recollection,
        whether or not the first collection reached DONE."""
        import run_oldinf as R
        with tempfile.TemporaryDirectory() as d:
            def make(names):
                files = []
                for n in names:
                    p = os.path.join(d, n)
                    with open(p, "wb") as f:
                        f.write(b"first")
                    files.append(p)
                fc = os.path.join(d, "inf-c.img")
                R.floppy.make(fc, files, label="RDCUINF")
                return fc
            # a first collection interrupted before DONE: partial exports alone
            fc = make(["CLS.REG", "ENUMUSB.REG", "ENUMPCI.REG", "COLLECT.BAT"])
            self.assertFalse(R.w95_recollect(fc))
            kept = [n for n, _, _, _ in R.floppy.entries(fc)[1]]
            for n in R.W95_COLLECTED:
                self.assertNotIn(n, kept, n)
            self.assertIn("COLLECT.BAT", kept)
            # a full first collection: DONE read, and cleared the same
            fc = make(["CLS.REG", "DONE.TXT", "COLLECT.BAT"])
            self.assertTrue(R.w95_recollect(fc))
            kept = [n for n, _, _, _ in R.floppy.entries(fc)[1]]
            self.assertNotIn("DONE.TXT", kept)
            self.assertIn("COLLECT.BAT", kept)

    def test_fallback_start_log_is_read(self):
        """Finding: the collector's own start (the fallback) wrote its debug
        log to a file the texts did not read."""
        import run_oldinf as R
        with tempfile.TemporaryDirectory() as d:
            with open(os.path.join(d, "wizard-debugcon.log"), "w") as f:
                f.write("first start\n")
            with open(os.path.join(d, "collect-debugcon.log"), "w") as f:
                f.write("WINWDM PnP: PCI\\X: START_DEVICE\n")
            t = R.w95_texts(d)
            self.assertIn("first start", t["log"])
            self.assertIn("START_DEVICE", t["log"])

    def test_recheck_takes_the_saved_system(self):
        """Finding: check defaulted to nt40, also for a Windows 95 folder."""
        import io
        import json
        import run_oldinf as R
        with tempfile.TemporaryDirectory() as d:
            inf = os.path.join(d, "x.inf")
            with open(inf, "w") as f:
                f.write(XHCI)

            def run_check(kind, *extra):
                old = sys.argv
                sys.argv = ["run_oldinf.py", "check", kind, "--leg", "xhci", "--inf", inf] + list(extra) + [d]
                out, sys.stdout = sys.stdout, io.StringIO()
                try:
                    return R.main(), sys.stdout.getvalue()
                finally:
                    sys.stdout = out
                    sys.argv = old
            rc, said = run_check("w95")
            self.assertEqual(rc, 2, said)      # no result.json, no --system
            with open(os.path.join(d, "result.json"), "w") as f:
                json.dump({"system": "nt40"}, f)
            rc, said = run_check("w95")
            self.assertEqual(rc, 2, said)      # a system of the other kind
            rc, said = run_check("w95", "--system", "nt40")
            self.assertEqual(rc, 2, said)


class ImportEvidence(unittest.TestCase):
    """Finding: the SETUP.REG import ran under the boot floppy's MS-DOS and
    the rig still ended with ##DONE##. It is now made by the disk's own DOS and
    held by its read-back."""

    def test_good_serial_passes(self):
        ok, why = O.import_evidence(good_serial())
        self.assertTrue(ok, why)

    def test_altered_serials_fail(self):
        good = good_serial()
        for what, bad in (
                ("none", None),
                ("empty", ""),
                ("version refusal, done line only",
                 "RD REG import\r\nIncorrect MS-DOS version\r\n##DONE##\r\nRD REG end\r\n"),
                ("version refusal among a good read-back", good + "Incorrect MS-DOS version\r\n"),
                ("no import line", good.replace("RD REG import\r\n", "")),
                ("no end line", good.replace("RD REG end\r\n", "")),
                ("no read-back block", good.replace("RD LOG-BEGIN 0-reg-wdmkit", "RD LOG-BEGIN 0-other")),
                ("value gone", good.replace('"StaticVxD"=', '"Other"=')),
                ("other path", good.replace("WINWDM.386", "OTHER.386")),
                ("other key", good.replace("VxD\\WDMKIT", "VxD\\OTHER")),
                ("empty block", "RD REG import\r\nRD LOG-BEGIN 0-reg-wdmkit\r\nRD LOG-END 0-reg-wdmkit\r\n"
                                "RD REG end\r\n")):
            ok, _ = O.import_evidence(bad)
            self.assertFalse(ok, what)

    def test_checks_use_it(self):
        for leg in O.LEGS:
            t = fake_w95(leg, INF_OF[leg])
            self.assertEqual(O.verdict(O.w95_checks(leg, INF_OF[leg], t)), O.PASS, leg)
            t["serial"] = t["serial"].replace("RD REG end\r\n", "")
            self.assertTrue(failed(O.w95_checks(leg, INF_OF[leg], t)), leg)
            t["serial"] = None
            res = O.w95_checks(leg, INF_OF[leg], t)
            self.assertFalse(failed(res))
            self.assertEqual(O.verdict(res), O.NOT_READ)

    def test_floppy_dos_does_not_import(self):
        import run_oldinf as R
        setup = R.w95_setup_autoexec()
        self.assertNotIn("REGEDIT", setup.upper())
        self.assertIn("COPY B:\\SETUP.REG C:\\SETUP.REG", setup)
        self.assertIn("COPY B:\\CAUTO.BAT C:\\AUTOEXEC.BAT", setup)
        # the import is the disk's own DOS's, before Windows, read back on COM1
        disk = R.w95_disk_autoexec()
        self.assertIn("REGEDIT.EXE /L:SYSTEM.DAT /R:USER.DAT C:\\SETUP.REG", disk)
        self.assertIn("/E WDMKIT.REG HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\VxD\\WDMKIT", disk)
        self.assertIn("TYPE WDMKIT.REG>COM1", disk)
        self.assertIn("IF EXIST C:\\REG.DON GOTO end", disk)
        # what it prints is what the evidence check reads
        for line in ("ECHO RD REG import>COM1", "ECHO RD LOG-BEGIN 0-reg-wdmkit>COM1", "ECHO RD REG end>COM1"):
            self.assertIn(line, disk)

    def test_dos_command_lines_fit(self):
        """The DOS of Windows 95 takes 127 characters of arguments; a longer
        export fails with the import done, and the rig then reads nothing."""
        import run_oldinf as R
        for what, text in (("disk", R.w95_disk_autoexec()), ("setup", R.w95_setup_autoexec())):
            for line in text.split("\n"):
                parts = line.split(" ", 1)
                if len(parts) == 2 and not line.upper().startswith("ECHO"):
                    self.assertLessEqual(len(parts[1]), R.DOS_ARGS_MAX, "%s: %s" % (what, line))
                self.assertLess(len(line), 127 + 20, line)
        # the check itself catches the old, full-path form (128 characters of arguments)
        old = ("C:\\WINDOWS\\REGEDIT.EXE /L:C:\\WINDOWS\\SYSTEM.DAT /R:C:\\WINDOWS\\USER.DAT /E C:\\RDC\\OUT\\WDMKIT.REG "
               "HKEY_LOCAL_MACHINE\\System\\CurrentControlSet\\Services\\VxD\\WDMKIT")
        self.assertGreater(len(old.split(" ", 1)[1]), R.DOS_ARGS_MAX)

    def test_a_stale_export_is_not_evidence(self):
        """An export a base disk holds must not stand for this run's: it is
        deleted at the set-up start and before the export, and is typed back
        only when the export made it again."""
        import run_oldinf as R
        disk = R.w95_disk_autoexec().split("\n")

        def at(text):
            return [i for i, l in enumerate(disk) if text in l]
        self.assertEqual(len(at("IF EXIST WDMKIT.REG DEL WDMKIT.REG")), 1)
        dele, imp, exp = at("IF EXIST WDMKIT.REG DEL")[0], at("C:\\SETUP.REG")[0], at("/E WDMKIT.REG")[0]
        guard, begin, typ = at("IF NOT EXIST WDMKIT.REG GOTO noexp")[0], at("LOG-BEGIN")[0], at("TYPE WDMKIT.REG")[0]
        self.assertLess(dele, imp)
        self.assertLess(imp, exp)
        self.assertLess(exp, guard)
        self.assertLess(guard, begin)
        self.assertLess(begin, typ)
        self.assertIn(":noexp", disk[typ:])
        self.assertIn("IF EXIST C:\\WINDOWS\\WDMKIT.REG DEL C:\\WINDOWS\\WDMKIT.REG", R.w95_setup_autoexec())
        self.assertIn("IF EXIST C:\\REG.DON DEL C:\\REG.DON", R.w95_setup_autoexec())
        # no block, then no evidence, whatever the rest of the text says
        ok, _ = O.import_evidence("RD REG import\r\nRD REG end\r\n")
        self.assertFalse(ok)
        # the working folder of the export is the one the TYPE reads
        self.assertIn("CD \\WINDOWS", disk)

    def test_media_carry_the_disk_autoexec(self):
        import run_oldinf as R
        with tempfile.TemporaryDirectory() as d:
            pkg = os.path.join(d, "pkg")
            os.makedirs(pkg)
            for n, b in (("rdcuxhcw.inf", XHCI.encode("ascii")), ("rdcuxhci.sys", b"MZ" * 100),
                         ("rdcupg.dll", b"pages"), ("WINWDM.386", b"VXD")):
                with open(os.path.join(pkg, n), "wb") as f:
                    f.write(b)
            boot = os.path.join(d, "boot.img")
            R.floppy.make(boot, [], label="BOOT")
            a, b, c = R.w95_media(pkg, boot, "rdcuxhcw.inf", "rdcuxhci.sys", d)
            self.assertEqual(sorted(n for n, _, _, _ in R.floppy.entries(b)[1]),
                             ["CAUTO.BAT", "SETUP.REG", "WINWDM.386"])
            self.assertEqual(R.floppy.get(b, "CAUTO.BAT").decode("ascii").replace("\r\n", "\n"),
                             R.w95_disk_autoexec())
            auto = R.floppy.get(a, "AUTOEXEC.BAT").decode("ascii")
            self.assertNotIn("REGEDIT", auto.upper())


class Keyboards(unittest.TestCase):
    """Finding: an unbound usb-kbd in every leg could take the keys the
    harness sends before its driver exists."""

    def test_every_keyboard_is_bound_to_the_vga(self):
        for leg in O.LEGS:
            kbds = [d for d in O.LEGS[leg]["devices"] if d.startswith("usb-kbd")]
            self.assertTrue(kbds, leg)
            self.assertEqual(O.unbound_keyboards(leg), [], leg)

    def test_altered_leg_with_a_free_keyboard_is_caught(self):
        for leg in O.LEGS:
            saved = O.LEGS[leg]["devices"]
            try:
                O.LEGS[leg]["devices"] = [d.replace(",display=rdvga", "") for d in saved]
                self.assertTrue(O.unbound_keyboards(leg), leg)
                O.LEGS[leg]["devices"] = [d.replace("display=rdvga", "display=other") for d in saved]
                self.assertTrue(O.unbound_keyboards(leg), leg)
            finally:
                O.LEGS[leg]["devices"] = saved

    def test_with_rdvga(self):
        out = O.with_rdvga(["-m", "64", "-vga", "std", "-net", "none"])
        self.assertEqual(out, ["-m", "64", "-vga", "none", "-device", O.RDVGA_DEVICE, "-net", "none"])
        self.assertEqual(O.with_rdvga(out), out)
        self.assertIn("id=rdvga", O.RDVGA_DEVICE)
        with self.assertRaises(ValueError):
            O.with_rdvga(["-m", "64"])
        with self.assertRaises(ValueError):
            O.with_rdvga(["-vga", "cirrus"])

    def test_machines_have_the_vga(self):
        import run_oldinf as R
        a = R.W.W95_ARGS
        self.assertIn(O.RDVGA_DEVICE, a)
        self.assertEqual(a[a.index("-vga") + 1], "none")
        with tempfile.TemporaryDirectory() as d:
            nt = R.nt_qemu_args("nt40", os.path.join(d, "disk.qcow2"), os.path.join(d, "f.img"), d, "xhci")
        self.assertIn(O.RDVGA_DEVICE, nt)
        self.assertEqual(nt[nt.index("-vga") + 1], "none")
        self.assertIn("usb-kbd,id=kbd1,bus=xh.0,port=1,display=rdvga", R.machine_args("xhci", "."))


class RegFile(unittest.TestCase):
    def test_default_value_strings_and_hex(self):
        r = O.parse_regfile('[HKEY_LOCAL_MACHINE\\X]\r\n@="Class name"\r\n"A"=dword:00000002\r\n'
                            '"B"=hex(2):25,00,53,00,00,00\r\n"C"=hex(7):61,00,00,00,62,00,00,00,00,00\r\n'
                            '"D"="s\\\\x"\r\n')
        k = r["HKEY_LOCAL_MACHINE\\X"]
        self.assertEqual(k["@"], ("sz", "Class name"))
        self.assertEqual(k["A"], ("dword", 2))
        self.assertEqual(k["B"], ("expand", "%S"))
        self.assertEqual(k["C"], ("multi", ["a", "b"]))
        self.assertEqual(k["D"], ("sz", "s\\x"))
        self.assertEqual(O.reg_value(k, "@"), ("sz", "Class name"))
        self.assertEqual(O.reg_value(k, "a"), ("dword", 2))


class PackageSemantics(unittest.TestCase):
    """The package selftest holds each leg's checks to the package's own INF
    (a package INF that only shares its file name must not pass)."""

    def test_good_package_infs_pass(self):
        res = dict((n, ok) for n, ok, _ in package_semantic_checks({
            "rdcuxhcw.inf": (XHCI, "rdcuxhci", "rdcuxhci.sys", {}),
            "rdcuehcw.inf": (EHCI, "rdcuehci", "rdcuehci.sys", {})}))
        for what, ok in res.items():
            self.assertTrue(ok, what)

    def test_broken_root_hub_addservice_fails(self):
        bad = EHCI.replace("[RootHub.Dev.NT.Services]\nAddService=rdcuehci,0x00000002",
                           "[RootHub.Dev.NT.Services]\nAddService=rdcuehci,0x00000000")
        self.assertNotEqual(bad, EHCI)
        res = dict((n, ok) for n, ok, _ in package_semantic_checks(
            {"rdcuehcw.inf": (bad, "rdcuehci", "rdcuehci.sys", {})}))
        self.assertFalse(res["NT ich9's own INF passes the checks"])
        self.assertFalse(res["NT ohci's own INF passes the checks"])

    # each required id's models line taken away, renamed, or given an install
    # section whose AddService is not the function's (flag 0) or absent: every
    # leg that needs the id fails, NT and 95 alike, though the fixtures make
    # the root hub nodes from CTL and the counts come from the altered INF
    BAD_SECTIONS = ("\n[Bad.Dev]\nAddReg=Child.Load\n\n[Bad.Dev.NT]\n\n[Bad.Dev.NT.Services]\n"
                    "AddService=%s,0x00000000,%s\n")
    NONE_SECTIONS = "\n[None.Dev]\nAddReg=Child.Load\n\n[None.Dev.NT]\n"

    def altered(self, text, ident, how, service, addsvc):
        lines = text.split("\n")
        at = [i for i, l in enumerate(lines) if "=" in l and not l.startswith(";")
              and l.split("=", 1)[1].split(",")[-1].strip().upper() == ident]
        self.assertEqual(len(at), 1, ident)
        line = lines[at[0]]
        if how == "gone":
            del lines[at[0]]
            return "\n".join(lines)
        if how == "renamed":
            lines[at[0]] = line[:line.upper().rindex(ident)] + ident.replace("RDCU", "RDCX").replace("CC_0C03", "CC_0C07")
            return "\n".join(lines)
        install = line.split("=", 1)[1].split(",")[0]
        new = "Bad.Dev" if how == "flag0" else "None.Dev"
        lines[at[0]] = line.replace("=%s," % install, "=%s," % new, 1)
        extra = self.BAD_SECTIONS % (service, addsvc) if how == "flag0" else self.NONE_SECTIONS
        return "\n".join(lines) + extra

    def test_all_root_hub_lines_removed_fails(self):
        # the three root hub models lines of rdcuehcw.inf gone: each of the six
        # NT and 95 checks of the legs that read it fails
        bad = "\n".join(l for l in EHCI.split("\n") if "_ROOT_HUB" not in l or l.startswith(";"))
        self.assertEqual(len(bad.split("\n")), len(EHCI.split("\n")) - 3)
        res = dict((n, ok) for n, ok, _ in package_semantic_checks(
            {"rdcuehcw.inf": (bad, "rdcuehci", "rdcuehci.sys", {})}))
        for leg in ("ich9", "ohci", "uhci"):
            for system in ("NT", "95"):
                self.assertFalse(res["%s %s's own INF passes the checks" % (system, leg)], (system, leg))

    def test_windows_95_loader_values_from_the_inf(self):
        # the 95 fixture's software keys come from the INF: each loader line
        # taken away, the root hub's Child.Load reference taken away, or the image
        # named wrongly, fails the 95 check of every leg that reads that INF;
        # the NT checks do not read these lines and are not asked to fail
        cases = (("rdcuxhcw.inf", XHCI, "rdcuxhci", ("[Xhci.Load]\nHKR,,DevLoader,,*WDMKIT\n", "[Xhci.Load]\n")),
                 ("rdcuxhcw.inf", XHCI, "rdcuxhci", ("HKR,,NTMPDriver,,rdcuxhci.sys\n\n; rdcuxhci.inf",
                                                     "\n; rdcuxhci.inf")),
                 ("rdcuxhcw.inf", XHCI, "rdcuxhci", ("[RootHub.Dev]\nAddReg=Child.Load,Hub.Page\n",
                                                     "[RootHub.Dev]\nAddReg=Hub.Page\n")),
                 ("rdcuxhcw.inf", XHCI, "rdcuxhci", ("[Child.Load]\nHKR,,DevLoader,,*WDMKIT\n", "[Child.Load]\n")),
                 ("rdcuxhcw.inf", XHCI, "rdcuxhci", ("[Child.Load]\nHKR,,DevLoader,,*WDMKIT\nHKR,,NTMPDriver,,rdcuxhci.sys",
                                                     "[Child.Load]\nHKR,,DevLoader,,*WDMKIT\nHKR,,NTMPDriver,,other.sys")),
                 ("rdcuehcw.inf", EHCI, "rdcuehci", ("[Ehci.Load]\nHKR,,DevLoader,,*WDMKIT\n", "[Ehci.Load]\n")),
                 ("rdcuehcw.inf", EHCI, "rdcuehci", ("HKR,,NTMPDriver,,rdcuehci.sys\n\n; rdcuehci.inf",
                                                     "\n; rdcuehci.inf")),
                 ("rdcuehcw.inf", EHCI, "rdcuehci", ("[RootHub.Dev]\nAddReg=Child.Load,Hub.Page\n",
                                                     "[RootHub.Dev]\nAddReg=Hub.Page\n")),
                 ("rdcuehcw.inf", EHCI, "rdcuehci", ("[Child.Load]\nHKR,,DevLoader,,*WDMKIT\n", "[Child.Load]\n")))
        for inf_name, text, service, (old, new) in cases:
            self.assertEqual(text.count(old), 1, (inf_name, old))
            bad = text.replace(old, new)
            res = dict((n, ok) for n, ok, _ in package_semantic_checks(
                {inf_name: (bad, service, service + ".sys", {})}))
            for leg in O.LEGS:
                if O.LEGS[leg]["inf"] == inf_name:
                    self.assertFalse(res["95 %s's own INF passes the checks" % leg], (inf_name, old, leg))
        # and the INFs as they are pass both
        res = dict((n, ok) for n, ok, _ in package_semantic_checks({
            "rdcuxhcw.inf": (XHCI, "rdcuxhci", "rdcuxhci.sys", {}),
            "rdcuehcw.inf": (EHCI, "rdcuehci", "rdcuehci.sys", {})}))
        self.assertTrue(all(res.values()), res)

    def test_windows_95_image_copy_from_the_inf(self):
        # what copies the image is read from the INF: the controller's copy section
        # taken out of CopyFiles, its section not listing the image, its destination
        # changed, or the image not in [SourceDisksFiles], fails the 95 check of
        # every leg that reads the INF, though the made-up reading has the image
        cases = (("rdcuxhcw.inf", XHCI, "rdcuxhci", ("CopyFiles=Xhci.CopyFiles,Pages.CopyFiles\n",
                                                     "CopyFiles=Pages.CopyFiles\n")),
                 ("rdcuxhcw.inf", XHCI, "rdcuxhci", ("[Xhci.CopyFiles]\nrdcuxhci.sys,,rdcuxhci.tmp\n",
                                                     "[Xhci.CopyFiles]\nother.sys,,other.tmp\n")),
                 ("rdcuxhcw.inf", XHCI, "rdcuxhci", ("Xhci.CopyFiles=10,System32\\Drivers", "Xhci.CopyFiles=11")),
                 ("rdcuxhcw.inf", XHCI, "rdcuxhci", ("[SourceDisksFiles]\nrdcuxhci.sys=1\n", "[SourceDisksFiles]\n")),
                 ("rdcuxhcw.inf", XHCI, "rdcuxhci", ("rdcuxhci.sys,,rdcuxhci.tmp", "rdcuxhci.sys,missing.sys,rdcuxhci.tmp")),
                 ("rdcuxhcw.inf", XHCI, "rdcuxhci", ("[SourceDisksFiles]\nrdcuxhci.sys=1\n",
                                                     "[SourceDisksFiles]\nrdcuxhci.sys=1,missing\n")),
                 ("rdcuxhcw.inf", XHCI, "rdcuxhci", ("[SourceDisksFiles]\nrdcuxhci.sys=1\n", "[SourceDisksFiles]\nrdcuxhci.sys=2\n")),
                 ("rdcuxhcw.inf", XHCI, "rdcuxhci", ("1=%DiskName%,rdcuxhci.sys,,\n", "1=%DiskName%,rdcuxhci.sys,,sub\n")),
                 ("rdcuehcw.inf", EHCI, "rdcuehci", ("CopyFiles=Ehci.CopyFiles,Pages.CopyFiles\n",
                                                     "CopyFiles=Pages.CopyFiles\n")),
                 ("rdcuehcw.inf", EHCI, "rdcuehci", ("[Ehci.CopyFiles]\nrdcuehci.sys,,rdcuehci.tmp\n",
                                                     "[Ehci.CopyFiles]\nother.sys,,other.tmp\n")),
                 ("rdcuehcw.inf", EHCI, "rdcuehci", ("Ehci.CopyFiles=10,System32\\Drivers", "Ehci.CopyFiles=10,System")),
                 ("rdcuehcw.inf", EHCI, "rdcuehci", ("[SourceDisksFiles]\nrdcuehci.sys=1\n", "[SourceDisksFiles]\n")),
                 ("rdcuehcw.inf", EHCI, "rdcuehci", ("rdcuehci.sys,,rdcuehci.tmp", "rdcuehci.sys,missing.sys,rdcuehci.tmp")),
                 ("rdcuehcw.inf", EHCI, "rdcuehci", ("[SourceDisksFiles]\nrdcuehci.sys=1\n",
                                                     "[SourceDisksFiles]\nrdcuehci.sys=1,missing\n")))
        for inf_name, text, service, (old, new) in cases:
            self.assertEqual(text.count(old), 1, (inf_name, old))
            bad = text.replace(old, new)
            res = dict((n, ok) for n, ok, _ in package_semantic_checks(
                {inf_name: (bad, service, service + ".sys", {})}))
            for leg in O.LEGS:
                if O.LEGS[leg]["inf"] == inf_name:
                    self.assertFalse(res["95 %s's own INF passes the checks" % leg], (inf_name, old, leg))
        for leg, inf in (("xhci", XHCI), ("ich9", EHCI), ("ohci", EHCI), ("uhci", EHCI)):
            self.assertEqual(failed(O.w95_copy_checks(leg, inf)), [], leg)

    def test_named_values_held_without_the_inf(self):
        # the values the record names are held whether or not the INF has them:
        # each taken out of its section fails the leg that reads it
        # (the NT section's line a DWORD, Windows 95's four bytes of binary, each once)
        lv = "HKR,,RdcUsbLogVerbosity,0x00010003,1\n"
        lv95 = "HKR,,RdcUsbLogVerbosity,3,01,00,00,00\n"
        self.assertEqual(XHCI.count(lv), 1)
        self.assertEqual(XHCI.count(lv95), 1)
        cases = (("rdcuxhcw.inf", XHCI.replace(lv, ""), "rdcuxhci", "NT xhci"),
                 ("rdcuxhcw.inf", XHCI.replace("HKR,,RdcUsbResumeKeepBot,0x00010003,1\n", ""), "rdcuxhci", "NT xhci"),
                 ("rdcuxhcw.inf", XHCI.replace(lv95, ""), "rdcuxhci", "95 xhci"),
                 ("rdcuehcw.inf", EHCI.replace("HKR,,RdcUsbOhciOutPackets,0x00010003,0\n", ""), "rdcuehci", "NT ohci"))
        for inf_name, bad, service, what in cases:
            self.assertNotEqual(bad, XHCI if inf_name == "rdcuxhcw.inf" else EHCI)
            res = dict((n, ok) for n, ok, _ in package_semantic_checks(
                {inf_name: (bad, service, service + ".sys", {})}))
            self.assertFalse(res["%s's own INF passes the checks" % what], what)

    def test_required_ids_from_ctl(self):
        self.assertEqual(O.required_ids("xhci"), ["PCI\\CC_0C0330", "USB\\RDCUXHCI_ROOT_HUB"])
        self.assertEqual(O.required_ids("ich9"), ["PCI\\CC_0C0320", "USB\\RDCUEHCI_ROOT_HUB",
                                                  "PCI\\CC_0C0300", "USB\\RDCUUHCI_ROOT_HUB"])
        self.assertEqual(O.required_ids("ohci"), ["PCI\\CC_0C0310", "USB\\RDCUOHCI_ROOT_HUB"])
        self.assertEqual(O.required_ids("uhci"), ["PCI\\CC_0C0300", "USB\\RDCUUHCI_ROOT_HUB"])
        for leg, inf in (("xhci", XHCI), ("ich9", EHCI), ("ohci", EHCI), ("uhci", EHCI)):
            self.assertEqual(failed(O.model_checks(leg, inf)), [], leg)

    def test_each_required_id_altered_fails(self):
        for inf_name, text, service, addsvc in (("rdcuxhcw.inf", XHCI, "rdcuxhci", "Xhci.AddService"),
                                                ("rdcuehcw.inf", EHCI, "rdcuehci", "Ehci.AddService")):
            legs = [leg for leg in O.LEGS if O.LEGS[leg]["inf"] == inf_name]
            ids = []
            for leg in legs:
                ids += [i for i in O.required_ids(leg) if i not in ids]
            for ident in ids:
                for how in ("gone", "renamed", "flag0", "none"):
                    bad = self.altered(text, ident, how, service, addsvc)
                    self.assertNotEqual(bad, text)
                    res = dict((n, ok) for n, ok, _ in package_semantic_checks(
                        {inf_name: (bad, service, service + ".sys", {})}))
                    for leg in legs:
                        need = ident in O.required_ids(leg)
                        for system in ("NT", "95"):
                            what = "%s %s's own INF passes the checks" % (system, leg)
                            if need:
                                self.assertFalse(res[what], "%s %s %s" % (ident, how, what))
                        self.assertEqual(bool(failed(O.model_checks(leg, bad))), need, "%s %s %s" % (ident, how, leg))


def package_semantic_checks(packages):
    """(name, ok, detail) for each leg whose package INF is in PACKAGES
    {inf: (text, name, image, hashes)}: the checks the leg's readings are held
    to (nt_checks and w95_checks), run over the package's own INF text against
    a synthetic good reading. The media checks alone can miss a broken model
    binding or AddService flag."""
    out = []
    for leg in O.LEGS:
        inf = O.LEGS[leg]["inf"]
        if inf not in packages:
            continue
        text, name, image, _ = packages[inf]
        if name != O.LEGS[leg]["service"]:
            out.append(("%s names the leg's service %s" % (inf, O.LEGS[leg]["service"]), False,
                        "names %r" % name))
            continue
        for system, fixture, check in (("NT", fake_nt, O.nt_checks), ("95", fake_w95, O.w95_checks)):
            what = "%s %s's own INF passes the checks" % (system, leg)
            try:
                res = check(leg, text, fixture(leg, text), "nt40" if system == "NT" else "osr2")
                bad = [n for n, v, _ in res if v == O.FAIL]
                out.append((what, not bad, "; ".join(bad)))
            except Exception as e:
                out.append((what, False, "harness error: %r" % e))
    return out


def selftest_package(a, R):
    """run_oldinf.py's selftest: the package folder held to each leg's INF
    (its files present, one missing refused), each leg's media made over the
    package's own INF and binaries and read back, and the unit tests. No
    guest."""
    import shutil
    import tempfile
    fails = []

    def ok(what, cond):
        print("%s  %s" % ("PASS" if cond else "FAIL", what))
        if not cond:
            fails.append(what)

    pkg = os.path.abspath(a.pkg)
    work = os.path.abspath(a.work)
    os.makedirs(work, exist_ok=True)
    packages = {}
    wizard_files = {}
    for inf in sorted(set(O.LEGS[leg]["inf"] for leg in O.LEGS)):
        try:
            packages[inf] = R.package(pkg, inf)
        except SystemExit as e:
            ok("package holds %s, its image and the host files" % inf, False)
            print("  %s" % e)
        else:
            ok("package holds %s, its image and the host files" % inf, True)
        try:
            wizard_files[inf] = R.w95_inf_files(pkg, inf)
        except (OSError, ValueError) as e:
            ok("package holds %s and its Windows 95 copy sources" % inf, False)
            print("  %s" % e)
        else:
            ok("package holds %s and its Windows 95 copy sources" % inf, True)
    for what, cond, detail in package_semantic_checks(packages):
        ok(what, cond)
        if detail:
            print("  %s" % detail)
    for leg in O.LEGS:
        inf = O.LEGS[leg]["inf"]
        if inf not in packages:
            continue
        text, name, image, _ = packages[inf]
        for system in R.NT_SYSTEMS:
            d = os.path.join(work, "nt-%s-%s" % (leg, system))
            os.makedirs(d, exist_ok=True)
            fl = os.path.join(d, "floppy.img")
            R.nt_floppy(pkg, system, leg, inf, name, image, fl, d)
            names = sorted(n for n, _, _, _ in R.floppy.entries(fl)[1])
            want = sorted(["WDMHOST.SYS", "HOSTCTL.EXE", image.upper(), inf.upper(), "RUN.CMD"] +
                          (["SETPKT.REG"] if O.LEGS[leg].get("outpackets") and system == "nt40" else []))
            ok("NT %s %s floppy holds its files" % (leg, system), names == want)
            # the INF as nt_floppy stages it: the OUT packet budget on the
            # older systems' OHCI leg, else the package's own bytes
            def pkg_bytes(src):
                with open(os.path.join(pkg, src), "rb") as f:
                    return f.read()
            want_inf = pkg_bytes(inf)
            if O.LEGS[leg].get("outpackets") and system in R.OUTPACKETS_SYSTEMS:
                want_inf = R.OUTPACKETS_LINE.sub(lambda m: m.group(1) + b"%d" % O.LEGS[leg]["outpackets"] + m.group(2),
                                                 want_inf)
                ok("NT %s %s floppy's INF writes the OUT packet budget" % (leg, system), want_inf != pkg_bytes(inf))
            same = all(R.floppy.get(fl, n) == (want_inf if n == inf.upper() else pkg_bytes(src))
                       for n, src in (("WDMHOST.SYS", "WDMHOST.SYS"), ("HOSTCTL.EXE", "HOSTCTL.EXE"),
                                      (image.upper(), image), (inf.upper(), inf)))
            ok("NT %s %s floppy's files read back equal" % (leg, system), same)
            if system == "nt40":
                keys = [cls.replace("\\", "#") for cls in O.leg_cls_ids(leg)]
                cmd = R.floppy.get(fl, "RUN.CMD").decode("ascii")
                exported = all(("regedit /e a:\\reg%d.txt" % i) in cmd and ("AddReg\\%s\\Driver" % k) in cmd
                               for i, k in enumerate(keys))
                ok("NT %s %s RUN.CMD exports each controller class id" % (leg, system), exported)
    if a.boot:
        for leg in O.LEGS:
            inf = O.LEGS[leg]["inf"]
            if inf not in packages or inf not in wizard_files:
                continue
            text, name, image, _ = packages[inf]
            d = os.path.join(work, "w95-%s" % leg)
            os.makedirs(d, exist_ok=True)
            fa, fb, fc = R.w95_media(pkg, a.boot, inf, image, d)
            names = sorted(n for n, _, _, _ in R.floppy.entries(fc)[1])
            sources = [(os.path.basename(path).upper(), Path(path)) for path in wizard_files[inf]]
            want = sorted([n for n, _ in sources] + ["COLLECT.BAT"])
            ok("95 %s INF disk holds its files" % leg, names == want)
            same = names == want and all(R.floppy.get(fc, n) == src.read_bytes() for n, src in sources)
            ok("95 %s INF disk's files read back equal" % leg, same)
            ok("95 %s data floppy holds the VxD, SETUP.REG and the disk's AUTOEXEC.BAT" % leg,
               sorted(n for n, _, _, _ in R.floppy.entries(fb)[1]) == ["CAUTO.BAT", "SETUP.REG", "WINWDM.386"])
            ok("95 %s set-up start makes no registry import under the floppy's DOS" % leg,
               "REGEDIT" not in R.floppy.get(fa, "AUTOEXEC.BAT").decode("ascii").upper())
            ok("95 %s every keyboard is bound to the VGA" % leg, not O.unbound_keyboards(leg))
    with tempfile.TemporaryDirectory() as tmp:
        for inf, (_t, _n, image, _h) in packages.items():
            for miss in R.HOST_FILES + [inf, image]:
                sub = os.path.join(tmp, "miss")
                os.makedirs(sub, exist_ok=True)
                for n in R.HOST_FILES + [inf, image]:
                    shutil.copyfile(os.path.join(pkg, n), os.path.join(sub, n))
                os.remove(os.path.join(sub, miss))
                try:
                    R.package(sub, inf)
                    ok("%s: a package without %s is refused" % (inf, miss), False)
                except SystemExit:
                    ok("%s: a package without %s is refused" % (inf, miss), True)
    suite = unittest.defaultTestLoader.loadTestsFromModule(sys.modules[__name__])
    r = unittest.TextTestRunner(verbosity=1).run(suite)
    ok("the unit tests pass", r.wasSuccessful())
    print("selftest: %d failed" % len(fails))
    return 1 if fails else 0


if __name__ == "__main__":
    unittest.main()
