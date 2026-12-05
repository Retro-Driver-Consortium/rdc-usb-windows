"""The installer on Windows NT 3.1 and NT 3.5 under rdc-winwdm: the early dialog host's
window (RDCUWZ31.EXE) and the console, one reading (one leg) of design record 0232,
section 9 (route 3) and task 19.2-R, on QEMU.

  inst_ntwin31.py leg LEG --mode window|console --base IMG --pkg DIR --wwdm-setup FILE
                  --wwdm-host DIR --run DIR [--qemu EXE] [--port N] [--timeout S]
                  [--keys N] [--keys-at S] [--keys-gap S] [--popup-keys N]
  inst_ntwin31.py selftest --work DIR

LEG is j3 (NT 3.5) or j4 (NT 3.1); j1 and j2 stay inst_ntw.py's. The reading is
inst_ntwin.py's (window mode: RDCUWZ31.EXE started from the medium's package and
the host pressing Return, the default button, --keys times, a screen kept after each
press) or inst_ntw.py's own (console mode: /list, /yes, /uninstall /yes), on the same
medium, the same state checks and the same restart start. The package must carry
REGDMP31.EXE in tools/rdcuinst for both modes. --popup-keys presses Escape
that many times after the logon, for the Service Control Manager popup that is up on
the NT 3.5 base from its first logon (docs/testing/older-systems-front-ends.md).
The exit code: 0 every check passed, 1 a check failed, 2 the run did not finish,
3 the guest stopped.
"""
import argparse
import os
import re
import sys
import time
import uuid

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import inst_ntw as N  # noqa: E402
import inst_ntwin as NW  # noqa: E402

W = N.W

# the xHCI leg's controller and keyboard, as inst_ntw.py's j1 and j2 have
_DEVS = N.LEGS["j2"]["devices"]
LEGS31 = {
    "j3": {"system": "nt35", "devices": list(_DEVS)},
    "j4": {"system": "nt31", "devices": list(_DEVS)},
}
N.LEGS.update(LEGS31)

WIZ31 = "%M%\\PKG\\TOOLS\\RDCUINST\\RDCUWZ31.EXE"

REGDMP31 = "%M%\\PKG\\TOOLS\\RDCUINST\\REGDMP31.EXE"

_REGEDIT_EXPORT = re.compile(r'^start /w regedit /e (a:\\[^"\s]+\.TXT|C:\\S2\.REG) ("[^"\n]+")$',
                             re.IGNORECASE | re.MULTILINE)


# legs outside LEGS31 that also use the registry reader (inst_ntwin.py --regdmp31: NT 3.51's REGEDIT has no /E)
EXTRA_LEGS = set()


def nt3_exports(fn):
    """Use the console registry reader for exports on these two legs."""
    def wrapped(leg, start):
        script = fn(leg, start)
        if leg in LEGS31 or leg in EXTRA_LEGS:
            script = _REGEDIT_EXPORT.sub(
                lambda m: "%s %s %s >> a:\\RDERR.TXT 2>&1" % (REGDMP31, m[2], m[1]), script)
        return script
    return wrapped


def require_regdump(pkg):
    path = os.path.join(pkg, "tools", "rdcuinst", "REGDMP31.EXE")
    if not os.path.isfile(path):
        raise SystemExit("NT 3.1 and 3.5 registry exports require %s (build_regdmp31.cmd)" % path)


_MD = r"if not exist %SystemRoot%\winwdm\HOST\nul md %SystemRoot%\winwdm\HOST"


def nt3_dirs(fn):
    """fn's RUN.CMD with the host folder made one level at a time: NT 3.1 and 3.5's CMD does
    not make the missing parent of a path (the first reading on NT 3.5: HOSTCTL.EXE never
    copied, 'path not found'; the kit's silent setup made no folder there)."""
    def wrapped(leg, start):
        t = fn(leg, start)
        return t.replace(_MD, r"if not exist %SystemRoot%\winwdm\nul md %SystemRoot%\winwdm" + "\n" + _MD)
    return wrapped


def wiz_diag(fn):
    r"""fn's RUN.CMD with the window's own log and its folder's listing brought back (the
    window's text goes to C:\RDCUINST.LOG, as its Welcome page says)."""
    start_line = r"echo wizard > a:\WIZSTART.TXT"
    marker = r"if errorlevel 9 echo 9 > a:\WIZX.TXT"

    def wrapped(leg, start):
        t = fn(leg, start)
        if start != 1 or start_line not in t or marker not in t:
            return t
        pre = r"dir %M%\PKG\TOOLS\RDCUINST > a:\WIZDIR.TXT"
        post = r"if exist C:\RDCUINST.LOG copy C:\RDCUINST.LOG a:\WIZLOG.TXT > nul"
        t1 = r"echo. | time > a:\T1.TXT"
        t2 = r"echo. | time > a:\T2.TXT"
        root = r"dir C:\ > a:\ROOT.TXT"
        again = r"if exist C:\RDCUINST.LOG copy C:\RDCUINST.LOG a:\WIZLOG2.TXT > nul"
        # NT 3.1 and 3.5: "start /w" of the window returned in 80 ms with no window and no
        # message (readings r4 and r5); the program is run by its name, as the console tools are
        t = t.replace("start /w " + WIZ31 + " > a:\\WIZ.TXT", WIZ31 + " > a:\\WIZ.TXT 2>&1", 1)
        t = t.replace(start_line, pre + "\n" + t1 + "\n" + start_line, 1)
        t = t.replace(marker, marker + "\n" + t2 + "\n" + post + "\n" + root, 1)
        # the log again at the end: the window may still have been starting
        return t.replace("\n:end\n", "\n" + again + "\n:end\n", 1)
    return wrapped


WAIT_LISTINGS = 2500


def via_setup(fn):
    r"""fn's RUN.CMD (window mode) with the window started through the package's SETUP.EXE, put at
    the package root (SETUP.EXE looks for tools\rdcuinst\ under its own folder): SETUP.EXE starts
    the window and ends at once, so the batch waits a fixed time (see below)."""
    def wrapped(leg, start):
        t = fn(leg, start)
        old = WIZ31 + r" > a:\WIZ.TXT 2>&1"
        if start != 1 or old not in t:
            return t
        # SETUP.EXE ends at once (it starts the window about a second later and does not wait), and
        # NT 3.1's FIND and RENAME give nothing the batch can wait on without keeping the console
        # window in front of the wizard (the keys then reach the console, readings r7 and r8), so the
        # batch waits by a fixed run of directory listings (about 0.06 s each, read from the
        # floppy a line at a time), a stamp every 500 of them.
        lines = [r"copy %M%\PKG\TOOLS\RDCUINST\SETUP.EXE %M%\PKG\SETUP.EXE > nul",
                 r"%M%\PKG\SETUP.EXE > a:\WIZ.TXT 2>&1"]
        for n in range(1, WAIT_LISTINGS + 1):
            lines.append(r"dir /s C:\ > nul")
            if n % 500 == 0:
                lines.append(r"echo. | time > a:\TW%d.TXT" % (n // 500))
        new = "\n".join(lines)
        return t.replace(old, new, 1)
    return wrapped


def mode_run_cmd(mode):
    """The RUN.CMD builder of the window modes: the window run by name, or through SETUP.EXE."""
    fn = nt3_exports(nt3_dirs(wiz_diag(NW.run_cmd_win)))
    return via_setup(fn) if mode == "setup" else fn


class Win31Run(NW.WinRun):
    """inst_ntwin.py's run, with Escape pressed after the logon for a popup."""

    popup_keys = 0

    def settle(self, label, least, most, step=8):
        super().settle(label, least, most, step)
        if label == "logon" and self.popup_keys:
            for i in range(self.popup_keys):
                self.g.q.key("esc", 2)
                W.say(self.run, "popup key %d (esc)" % (i + 1))
            time.sleep(3)
            self.shot("after-popup-keys")

    front_wizard = False

    def shot(self, label):
        """In setup mode the console window stays in front of the wizard SETUP.EXE started on
        NT 3.5 (reading s35-r9: the keys went to the console), so Alt+Esc puts it behind once,
        before the first key of the pages."""
        if self.front_wizard and label == "before-key1":
            self.g.q.key("alt-esc", 2)
            W.say(self.run, "alt-esc: the console behind the wizard")
        super().shot(label)


def keys_plan(a):
    """The presses of the window's pages: pure, for the selftest."""
    return [a.keys_at + i * a.keys_gap for i in range(a.keys)]


def selftest(a):
    run = os.path.abspath(a.work)
    os.makedirs(run, exist_ok=True)
    fails = 0

    def check(what, ok):
        nonlocal fails
        print("%s  %s" % ("PASS" if ok else "FAIL", what))
        if not ok:
            fails += 1
    check("legs j3 and j4 name NT 3.5 and NT 3.1",
          N.LEGS["j3"]["system"] == "nt35" and N.LEGS["j4"]["system"] == "nt31")
    N.HOST_OVERLAY = True
    t4 = nt3_dirs(N.run_cmd)("j4", 1)
    check("the host folder is made in two steps",
          t4.index("winwdm\\nul md") < t4.index(_MD))
    check("j1 and j2 are inst_ntw.py's", N.LEGS["j1"]["system"] == "nt40" and N.LEGS["j2"]["system"] == "nt351")
    NW.WIZ = WIZ31
    t1 = NW.run_cmd_win("j4", 1)
    check("start 1 starts RDCUWZ31.EXE, not RDCUWIZ.EXE", "RDCUWZ31.EXE" in t1 and "RDCUWIZ.EXE" not in t1)
    check("start 1 starts the window after rdc-winwdm's setup and before the uninstall",
          t1.index("SETUP.EXE /S") < t1.index("RDCUWZ31.EXE") < t1.index("/uninstall"))
    c1 = N.run_cmd("j3", 1)
    check("console mode keeps /list, /yes and /uninstall /yes", "/list" in c1 and "/yes" in c1 and "/uninstall" in c1)
    for fn in (N.run_cmd, NW.run_cmd_win):
        for leg in LEGS31:
            for start in (1, 2):
                original = fn(leg, start)
                actual = nt3_exports(fn)(leg, start)
                expected = []
                exports = 0
                for line in original.splitlines():
                    if line.startswith("start /w regedit /e "):
                        _, _, _, _, dest, key = line.split(" ", 5)
                        line = "%s %s %s >> a:\\RDERR.TXT 2>&1" % (REGDMP31, key, dest)
                        exports += 1
                    expected.append(line)
                check("%s %s start %d replaces every registry export" % (fn.__name__, leg, start),
                      exports > 0 and actual.splitlines() == expected)
    check("start 1 still exports Services to C:\\S2.REG",
          '%s "%s" C:\\S2.REG >> a:\\RDERR.TXT 2>&1' % (REGDMP31, N.SVC) in nt3_exports(N.run_cmd)("j4", 1))
    check("j2 keeps the original registry exports",
          nt3_exports(N.run_cmd)("j2", 1) == N.run_cmd("j2", 1))
    pkg = os.path.join(run, "missing-regdump-" + uuid.uuid4().hex)
    try:
        require_regdump(pkg)
    except SystemExit as e:
        check("missing registry reader names its package path",
              os.path.join(pkg, "tools", "rdcuinst", "REGDMP31.EXE") in str(e))
    else:
        check("missing registry reader refuses", False)
    check("the plan of keys is a fixed schedule", keys_plan(argparse.Namespace(keys=3, keys_at=100, keys_gap=20))
          == [100, 120, 140])
    NW.WIZ = WIZ31
    N.HOST_OVERLAY = True
    ts = mode_run_cmd("setup")("j4", 1)
    tw = mode_run_cmd("window")("j4", 1)
    check("setup mode starts the package root's SETUP.EXE and waits for the window's log",
          r"\PKG\SETUP.EXE > a:" in ts and "TW5.TXT" in ts and "RDCUWZ31.EXE > a:" not in ts)
    check("window mode starts RDCUWZ31.EXE by name", "RDCUWZ31.EXE > a:" in tw and r"\PKG\SETUP.EXE" not in tw)
    print("selftest: %d failure(s)" % fails)
    return 1 if fails else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("leg")
    s.add_argument("leg", choices=["j3", "j4"])
    s.add_argument("--mode", choices=["window", "setup", "console"], default="window")
    s.add_argument("--base", required=True)
    s.add_argument("--pkg", required=True)
    s.add_argument("--wwdm-setup", required=True)
    s.add_argument("--wwdm-host", required=True)
    s.add_argument("--run", required=True)
    s.add_argument("--qemu", default="qemu-system-i386")
    s.add_argument("--port", type=int, default=int(os.environ.get("GUESTQ_PORTBASE") or 4570))
    s.add_argument("--timeout", type=int, default=1500)
    s.add_argument("--keys", type=int, default=8)
    s.add_argument("--keys-at", type=int, default=100)
    s.add_argument("--keys-gap", type=int, default=20)
    s.add_argument("--popup-keys", type=int, default=0)
    s.add_argument("--hash-base", action="store_true")
    s = sub.add_parser("selftest")
    s.add_argument("--work", required=True)
    a = ap.parse_args()
    if a.cmd == "selftest":
        return selftest(a)
    require_regdump(a.pkg)
    run = os.path.abspath(a.run)
    if os.path.exists(run) and os.listdir(run):
        raise SystemExit("%s is not empty: a reading starts from a new folder" % run)
    N.HOST_OVERLAY = True
    a.system = N.LEGS[a.leg]["system"]
    if a.mode in ("window", "setup"):
        NW.WIZ = WIZ31
        N.run_cmd = mode_run_cmd(a.mode)
        r = Win31Run(a)
        r.popup_keys = a.popup_keys
        r.front_wizard = False  # SETUP.EXE brings the window forward
    else:
        # the console's own steps (inst_ntw.py): no key is pressed
        a.keys = 0
        N.run_cmd = nt3_exports(nt3_dirs(N.run_cmd))
        r = Win31Run(a)
        r.popup_keys = a.popup_keys
    rc = 2
    try:
        rc = r.go()
    except Exception as e:
        W.say(run, "harness error: %r" % e)
        rc = 2
    if a.mode in ("window", "setup"):
        N.checks = NW.window_checks
    return N.finish(a, rc, getattr(r, "hashes", {}))


if __name__ == "__main__":
    sys.exit(main())
