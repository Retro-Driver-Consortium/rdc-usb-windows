"""Pure checks for design record 0065's older-system Tree readings.

The missing NT driver keys are expected (section 4, What is not there).
They do not excuse a controller whose service is 'driver not read'.
"""
import os
import re
import sys

import oldinf as O

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "cmdline"))
import cl_check as C

PASS, FAIL, NOT_READ = O.PASS, O.FAIL, O.NOT_READ
STICK = C.STICK_HW
REFUSAL = "The RDC USB Tree's window needs Windows NT 3.51 or later."
OUTPUTS = ("REPORT.TXT", "DEVICES.TXT", "SETTINGS.TXT", "EXITS.TXT",
           "GUI1.TXT", "GUI2.TXT", "EJECT.ID", "EJECT.TXT", "AFTER.TXT", "DONE.TXT", "PHASE.TXT", "REPLOG.TXT")


def checks(system, leg, files, screens=()):
    """Files are bytes from this run's medium; screens are host observations.
    Missing evidence is NOT READ. A supplied but wrong answer is FAIL.
    """
    out = []
    nt = system.startswith("nt")
    report_only = system in ("nt31", "nt35")

    def add(what, ok, detail=""):
        out.append((what, NOT_READ if ok is None else PASS if ok else FAIL, detail))

    def txt(name):
        return files.get(name, b"").decode("latin-1")

    codes = dict(re.findall(r"^(\w+) (-?\d+)\s*$", txt("EXITS.TXT"), re.M))
    lines = txt("EXITS.TXT").splitlines()
    add("exit log format", None if "EXITS.TXT" not in files else
        bool(lines) and len(lines) == len(codes), "one numeric exit per step")
    steps = ("report",) if report_only else ("report", "devices", "settings")
    for step in steps:
        add(step + " exit", None if step not in codes else codes[step] == "0", codes.get(step, "missing"))
    r = txt("REPORT.TXT")
    add("report written", None if "REPORT.TXT" not in files else "RDC USB Tree" in r and "report" in r)
    # Each controller detail starts here and ends before the next one. Hold
    # root hub names and PCI ids within that block, not anywhere in the file.
    blocks = re.split(r"USB host controller \(", r)[1:]
    for ctl in O.LEGS[leg]["ctl"]:
        pci = O.CTL[ctl]["pci"]
        hits = [b for b in blocks if pci.upper() in b.upper()]
        add(ctl + " service and root hub", None if not r else
            len(hits) == 1 and hits[0].startswith("rdcuehci)") and
            re.search(r"Root hub:\s+(?!\(not reported\))\S+", hits[0]) is not None,
            pci)
    if nt:
        add("NT driver key limitation stated", None if not r else
            "Driver key: not read on this version of Windows." in r,
            "0065 section 4: keys, settings rows and driver levels are unavailable")
        add("NT driver settings rows", None, "the host gives no driver keys; /setlevel is not run")
    if not report_only:
        s = txt("SETTINGS.TXT")
        # The Tree's /set /show lists "Settings", a group name and, indented,
        # "<name>: <now>; default <default>" (set_block_raw), not the script
        # installer's "Name: meaning. Allowed: ..." lines.
        rows = re.findall(r"^[ \t]+(RdcUsb\w+): [^;\r\n]*; default [^\r\n]*\r?$", s, re.M)
        add("settings list", None if "SETTINGS.TXT" not in files else
            s.startswith("Settings") and bool(rows), "%d settings" % len(rows))
        d = files.get("DEVICES.TXT")
        lst = C.devices_list(d)
        faults = C.list_faults(lst, ("stop", "none"))
        add("devices format", None if d is None else not faults, "; ".join(faults))
        add("devices whole", None if d is None or lst["incomplete"] else True,
            "the Tree says the walk may be incomplete" if lst["incomplete"] else "")
        stick = C.find_entry(lst, STICK)
        add("stick listed with removal reason", None if d is None or (stick is None and lst["incomplete"]) else
            stick is not None and stick["stop"] is not None and (stick["stop"] or bool(stick["why"])))
        if stick and not stick["stop"]:
            add("stick removal", None, "not offered: " + (stick["why"] or "reason missing"))
            if nt:
                add("NT stick without hosted disk", "no disk on it" in (stick["why"] or ""),
                    "0065 section 5; this rig installs no disk class driver")
        elif stick and not nt:
            ident = txt("EJECT.ID").strip()
            add("eject uses list id", None if not ident else ident == stick["id"], ident)
            add("eject exit", None if "eject" not in codes else codes["eject"] == "0", codes.get("eject", "missing"))
            after = files.get("AFTER.TXT")
            alist = C.devices_list(after)
            again = C.find_entry(alist, STICK)
            add("stick after eject", None if after is None or alist["incomplete"] else
                codes.get("after") == "0" and not C.list_faults(alist, ("stop", "none")) and
                (again is None or not again["stop"]))
        elif stick and nt:
            add("NT unexpected offered stick", False, "no disk class driver installed by this rig")
    gui = ("gui1", "gui2") if system == "nt351" else ("gui1",)
    for step in gui:
        add(step + " screen after 40 seconds", None if step not in screens else True,
            "screen retained; window contents require a visual reading")
        add(step + " window contents", None, "read the retained screen")
        if report_only:
            text = txt(step.upper() + ".TXT")
            add("old NT window refusal", None if not text else REFUSAL in text, text.strip())
        add(step + " process ended", None if step not in codes else codes[step] == ("1" if report_only else "0"),
            codes.get(step, "missing"))
    for what in ("identical devices listed apart", "driver log", "icon removal", "driver veto"):
        add(what, None, "a separate reading of 0065 section 8")
    return out
