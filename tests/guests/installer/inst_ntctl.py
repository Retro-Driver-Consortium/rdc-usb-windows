"""More legs of the console installer on Windows NT 3.51 and 4.0 under rdc-winwdm
(task 19.2-R; design record 0232, section 10, step 1), on QEMU: other controllers
and the two stops.

  inst_ntctl.py leg LEG [the arguments of inst_ntwin.py leg, --no-window --regdmp31 as needed]
  inst_ntctl.py selftest --work DIR

LEG is one of:
  c1  NT 4.0, the ICH9 set (an EHCI and its three UHCI companions) and a keyboard
  c2  NT 4.0, an OHCI controller and a keyboard
  c3  NT 3.51, the ICH9 set and a keyboard
  s0  NT 4.0, rdc-winwdm not installed: `/list` and `/yes` stop with the message that
      names where to get it, and change nothing (the drivers folder and the host's key)
  s1  NT 4.0, rdc-winwdm installed and registered and WINUSB's NT driver present (a
      `winusbnt` service key with Start 3): `/list` and `/yes` stop, and change nothing

The c legs are inst_ntw.py's j1 and j2 with the controllers of their machine: each
must be started on rdcuehci in HOSTCTL's tree with a root hub, and a device
(the keyboard) under one root hub; the xHCI-only checks of inst_ntw.py (the AddReg ids, the
node on rdcuxhci) are left out. The s legs have checks of their own below. They run on
inst_ntwin.py's machinery, so the options are its (the keys that answer the NT3 kit's
wizard on NT 3.51, --regdmp31 for NT 3.51's registry exports).
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import inst_ntw as N  # noqa: E402
import inst_ntwin as NW  # noqa: E402

O = N.O
W = N.W

_DEVS = lambda kind: [d for d in O.LEGS[kind]["devices"]  # noqa: E731
                      if not d.startswith("-drive:") and not d.startswith("usb-storage")]

# the controllers that must be served, from oldinf's table
KINDS = {
    "c1": ["ehci", "uhci1", "uhci2", "uhci3"],
    "c2": ["ohci"],
    "c3": ["ehci", "uhci1", "uhci2", "uhci3"],
}
N.LEGS["c1"] = {"system": "nt40", "devices": _DEVS("ich9")}
N.LEGS["c2"] = {"system": "nt40", "devices": _DEVS("ohci")}
N.LEGS["c3"] = {"system": "nt351", "devices": _DEVS("ich9")}
N.LEGS["s0"] = {"system": "nt40", "devices": _DEVS("xhci")}
N.LEGS["s1"] = {"system": "nt40", "devices": _DEVS("xhci")}

XHCI_ONLY = ("rdcuxhci's AddReg", "HOSTCTL tree:", "after the restart no node on rdcuxhci")

WUSB_REG = ("REGEDIT4\n\n[HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services\\winusbnt]\n"
            "\"Type\"=dword:00000001\n\"Start\"=dword:00000003\n\"ErrorControl\"=dword:00000001\n")


def controller_checks(leg, t):
    """Each controller of KINDS[leg] started on rdcuehci in HOSTCTL's tree with its root hub, a
    device under one root hub."""
    s1 = t[1]
    nodes = O.parse_tree(s1.get("TREE") or "")
    c = []
    behind = False
    for name in KINDS[leg]:
        ctl = O.CTL[name]
        idx = [i for i, n in enumerate(nodes) if n[4].upper().startswith(ctl["pci"])]
        c.append(("HOSTCTL tree: the controller %s started on rdcuehci" % ctl["pci"],
                  bool(idx) and nodes[idx[0]][2] == "started" and nodes[idx[0]][3] == "rdcuehci"))
        below = O.tree_under(nodes, idx[0]) if idx else []
        hubs = [(j, n) for j, n in enumerate(below) if n[4].upper() == ctl["hub"]]
        c.append(("HOSTCTL tree: its root hub %s started on rdcuehci" % ctl["hub"],
                  bool(hubs) and hubs[0][1][2] == "started" and hubs[0][1][3] == "rdcuehci"))
        if hubs:
            dev = [n for n in below[hubs[0][0] + 1:] if n[0] > hubs[0][1][0] and
                   n[4].upper().startswith("USB\\VID_")]
            behind = behind or bool(dev)
    c.append(("HOSTCTL tree: a device (the keyboard) behind a root hub given its node", behind))
    tree4 = O.parse_tree(t[2].get("TREE4") or "")
    c.append(("after the restart no node on rdcuehci", t[2].get("TREE4") is not None and
              N.code(t[2], "TREE4") == 0 and not any(n[3] == "rdcuehci" for n in tree4)))
    return c


def controller_leg_checks(leg, run):
    c, t = ORIG_CHECKS(leg, run)
    c = [(w, p) for w, p in c if not w.startswith(XHCI_ONLY)]
    return c + controller_checks(leg, t), t


def stop_run_cmd(leg, start):
    """RUN.CMD of an s leg: start 1 runs /list and /yes (with or without rdc-winwdm), reads what they
    left; start 2 is the restart's reading of inst_ntw.py with nothing to find."""
    if start != 1:
        return "\n".join(["@echo off", "echo start > a:\\STARTED.TXT", "set M=",
                          ] + ["if \"%%M%%\"==\"\" if exist %s:\\RDCMED.TAG set M=%s:" % (d, d) for d in "DEFGHIJC"] +
                         ["echo %M%> a:\\MEDIUM.TXT", "echo DONE > a:\\DONE.TXT"]) + "\n"
    lines = ["@echo off", "echo start > a:\\STARTED.TXT", "set M="]
    lines += ["if \"%%M%%\"==\"\" if exist %s:\\RDCMED.TAG set M=%s:" % (d, d) for d in "DEFGHIJC"]
    lines += ["echo %M%> a:\\MEDIUM.TXT", "if \"%M%\"==\"\" goto end",
              "echo %SystemRoot%> a:\\SYSROOT.TXT"]
    if leg == "s1":
        lines += ["start /w %M%\\WWDM\\SETUP.EXE /S"] + N.exit_lines("WWSET")
        lines += ["if not exist %SystemRoot%\\winwdm\\HOST\\nul md %SystemRoot%\\winwdm\\HOST",
                  "copy %M%\\WWDM\\HOST\\HOSTCTL.EXE %SystemRoot%\\winwdm\\HOST\\ > nul",
                  "copy %M%\\WWDM\\HOST\\WDMHOST.SYS %SystemRoot%\\winwdm\\HOST\\ > nul",
                  "%SystemRoot%\\winwdm\\HOST\\HOSTCTL.EXE host register > a:\\HREG.TXT 2>&1"] + N.exit_lines("HREG")
        lines += ["start /w regedit /s %M%\\WUSB.REG"] + N.exit_lines("WUREG")
    lines += N.drivers("D0") + N.export("R0HOST", N.SVC + "\\WDMHOST")
    lines += N.tool_lines("LIST", "/list")
    lines += N.tool_lines("INST", "/yes")
    lines += N.drivers("D2") + N.export("R2HOST", N.SVC + "\\WDMHOST")
    lines += N.export("R2SW", N.SW)
    lines += [":end", "echo DONE > a:\\DONE.TXT"]
    return "\n".join(lines) + "\n"


def stop_checks(leg, run):
    t = N.texts_of(run)
    s1 = t[1]
    c = [("the medium found by its tag", bool((s1.get("MEDIUM") or "").strip()))]
    if leg == "s1":
        c += [("rdc-winwdm's setup made Services\\WDMHOST",
               O.HOST_KEY in O.parse_regfile(s1.get("R0HOST") or "")),
              ("WINUSB's winusbnt key was imported", N.code(s1, "WUREG") == 0)]
    for what, name in (("/list", "LIST"), ("/yes", "INST")):
        text = (s1.get(name) or "") + "\n" + (s1.get(name + "LOG") or "")
        c.append(("%s exit 1 (stopped)" % what, N.code(s1, name) == 1))
        if leg == "s0":
            c.append(("%s says rdc-winwdm is needed and was not found, nothing changed" % what,
                      N._has(text, r"needs rdc-winwdm, installed first, and it was not found") and
                      N._has(text, r"Nothing has been changed")))
        else:
            c.append(("%s names WINUSB's NT driver and stops, nothing changed" % what,
                      N._has(text, r"winusb") and N._has(text, r"(no changes|nothing has been changed)")))
    c += [("the drivers folder's files the same before and after",
           bool(N.dir_entries(s1.get("D0"))) and N.dir_entries(s1.get("D0")) == N.dir_entries(s1.get("D2"))),
          ("no image of the package in System32\\drivers",
           s1.get("D2") is not None and not any(N.listed(s1.get("D2"), i) for _, i, _ in N.IMAGES) and
           not N.listed(s1.get("D2"), "usbd.sys")),
          ("the host's Drivers keys are not there",
           not any(n.upper() in N.driver_keys(s1.get("R2HOST"))[0] for n, _, _ in N.IMAGES)),
          ("start 2 ran to its end", "DONE" in (t[2].get("DONE") or ""))]
    return c, t


ORIG_CHECKS = N.checks
ORIG_MEDIA = N.media


def media_with_wusb(a, leg, run):
    """inst_ntw's medium, with WUSB.REG (WINUSB's NT driver's service key) beside the tag."""
    m, hashes = ORIG_MEDIA(a, leg, run)
    with open(os.path.join(m, "WUSB.REG"), "wb") as f:
        f.write(W.crlf(WUSB_REG))
    return m, hashes


def selftest(work):
    fails = 0

    def check(what, ok):
        nonlocal fails
        print("%s  %s" % ("PASS" if ok else "FAIL", what))
        if not ok:
            fails += 1
    s0 = stop_run_cmd("s0", 1)
    s1 = stop_run_cmd("s1", 1)
    check("s0 runs /list and /yes with no setup", "/list" in s0 and "RDCUINST.EXE /yes" in s0 and "SETUP.EXE" not in s0)
    check("s1 installs rdc-winwdm, imports WINUSB's key, then /list and /yes",
          s1.index("SETUP.EXE /S") < s1.index("WUSB.REG") < s1.index("/list") < s1.index("RDCUINST.EXE /yes"))
    check("s legs read the drivers folder before and after", "D0.TXT" in s0 and "D2.TXT" in s0)
    check("the ICH9 leg serves four controllers", len(KINDS["c1"]) == 4 and len(N.LEGS["c1"]["devices"]) == 5)
    check("the OHCI leg's machine has an OHCI and a keyboard", N.LEGS["c2"]["devices"][0].startswith("pci-ohci"))
    check("the stop texts are matched case free", N._has("This Windows NEEDS rdc-winwdm, installed first, and it was not found",
                                                         r"needs rdc-winwdm, installed first, and it was not found"))
    print("selftest: %d failure(s)" % fails)
    return 1 if fails else 0


def main():
    if len(sys.argv) > 1 and sys.argv[1] == "selftest":
        return selftest(None)
    leg = sys.argv[2] if len(sys.argv) > 2 and sys.argv[1] == "leg" else ""
    if leg in KINDS:
        N.checks = controller_leg_checks
    elif leg in ("s0", "s1"):
        N.checks = stop_checks
        N.media = media_with_wusb
        NW._RUN_CMD = stop_run_cmd
        N.run_cmd = stop_run_cmd
    return NW.main()


if __name__ == "__main__":
    sys.exit(main())
