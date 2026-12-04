"""The installer's window on Windows NT 3.51 and 4.0 under rdc-winwdm: one reading
(one leg) of design record 0232, section 9 (route 1), on QEMU. With --no-window
it is inst_ntw.py's console leg with the keys pressed for rdc-winwdm's own
wizard, which the NT3 kit's setup shows whatever its switches.

  inst_ntwin.py leg LEG --base IMG --pkg DIR --wwdm-setup FILE --wwdm-host DIR --run DIR
                  [--qemu EXE] [--port N] [--timeout S] [--keys-at S] [--keys-gap S] [--keys N]
  inst_ntwin.py selftest --pkg DIR --wwdm-setup FILE --work DIR

LEG is j1 (NT 4.0 SP1) or j2 (NT 3.51), the machines of inst_ntw.py. This is
inst_ntw.py's leg with the console's /list and /yes replaced by the window:
start 1 installs rdc-winwdm and registers its host as inst_ntw.py does, then
starts RDCUWIZ.EXE from the medium's package and waits for it to end while the
host presses Return (the default button: Next, Install, Finish) --keys times,
the first --keys-at seconds after A:\\RUN was typed and then every --keys-gap
seconds, with a screen kept after each press; the screens are read by eye (a
reading of them says so). When the window has ended the guest answers what the
install left (the drivers, the host's keys, the install folder, the host
started with its tree), the console's /uninstall /yes removes it as in
inst_ntw.py, and start 2 reads the restart as there. The checks are
inst_ntw.py's without the /list and /yes lines. The exit code is the same as
inst_ntw.py's: 0 every check passed, 1 a check failed, 2 the run did not
finish, 3 the guest stopped.
"""
import argparse
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import inst_ntw as N  # noqa: E402

W, floppy = N.W, N.floppy
ORIG_CHECKS = N.checks
NOREG = False
_RUN_CMD = N.run_cmd


def ORIG_RUN_CMD(leg, start):
    """inst_ntw's RUN.CMD, with no REGEDIT line when the leg has no exports."""
    text = _RUN_CMD(leg, start)
    if NOREG:
        lines = [l for l in text.split(chr(10)) if "regedit" not in l.lower() and "K2.TXT" not in l]
        text = chr(10).join(lines)
    return text

WIZ = "%M%\\PKG\\TOOLS\\RDCUINST\\RDCUWIZ.EXE"


def run_cmd_win(leg, start):
    """inst_ntw's RUN.CMD with the /list and /yes steps replaced by the window."""
    base = ORIG_RUN_CMD(leg, start)
    if start != 1:
        return base
    drop = set(N.tool_lines("LIST", "/list") + N.tool_lines("INST", "/yes") +
               N.export("R1HOST", N.SVC + "\\WDMHOST") + N.drivers("D1"))
    lines = [l for l in base.split("\n") if l not in drop]
    # after D0, the drivers' listing taken before the first step of the old console path
    at = lines.index(N.drivers("D0")[0]) + 1
    wiz = (["echo wizard > a:\\WIZSTART.TXT", "start /w %s > a:\\WIZ.TXT" % WIZ] + N.exit_lines("WIZ"))
    return "\n".join(lines[:at] + wiz + lines[at:])


class WinRun(N.NtwRun):
    """NtwRun with the keys of the window's pages pressed while A:\\RUN works."""

    def steps(self):
        a, q = self.a, self.g.q
        self.settle("boot", 60, 420)
        r = self.dead("boot")
        if r:
            W.say(self.run, "FAILED at boot: " + r)
            return 3
        q.key("ctrl-alt-delete", 3)
        q.key("alt-u", 1)
        q.type("Administrator")
        q.key("ret")
        self.settle("logon", 30, 300)
        if self.shell == "explorer":
            q.key("ret", 3)
            q.key("ctrl-esc", 2)
            q.key("r", 2)
        else:
            q.key("alt-f", 1)
            q.key("r", 2)
        q.type("cmd\n")
        self.settle("cmd", 5, 60, 3)
        r = self.dead("cmd")
        if r:
            W.say(self.run, "FAILED before the command: " + r)
            return 3
        q.type("a:\\run\n")
        self.shot("typed")
        t0 = time.time()
        fl = os.path.join(self.run, "floppy.img")
        pressed = 0
        # start 2 has no window: no key is pressed there
        keys = a.keys if getattr(self, "start_no", 1) == 1 else 0
        while time.time() - t0 < a.timeout * self.scale:
            try:
                floppy.get(fl, "DONE.TXT")
                break
            except (KeyError, OSError, ValueError):
                pass
            r = self.dead("wait")
            if r:
                W.say(self.run, "GUEST STOPPED during the command: " + r)
                return 3
            due = a.keys_at + pressed * a.keys_gap
            if pressed < keys and time.time() - t0 >= due * self.scale:
                self.shot("before-key%d" % (pressed + 1))
                q.key("ret", 1)
                pressed += 1
                W.say(self.run, "key %d (ret) at %d s" % (pressed, int(time.time() - t0)))
                continue
            time.sleep(2)
        else:
            W.say(self.run, "TIMEOUT: no DONE.TXT after %d s" % a.timeout)
            self.shot("timeout")
            return 2
        W.say(self.run, "DONE.TXT arrived after %d key(s)" % pressed)
        time.sleep(5)
        r = self.dead("after")
        if r:
            W.say(self.run, "GUEST STOPPED after DONE: " + r)
            return 3
        q.key("ctrl-alt-delete", 3)
        q.key("alt-s", 3)
        q.key("ret", 2)
        self.settle("shutdown-end", 30, 240, 10)
        r = self.dead("shutdown-end")
        if r and not r.startswith("guest status shutdown"):
            W.say(self.run, "GUEST STOPPED in shutdown: " + r)
            return 3
        return 0

    def go(self):
        # NtwRun.go runs two starts; tell steps which one this is
        self.start_no = 1
        orig = N.make_floppy

        def counting(leg, start, run):
            self.start_no = start
            return orig(leg, start, run)
        N.make_floppy = counting
        try:
            return super().go()
        finally:
            N.make_floppy = orig


# What only a registry export shows: NT 3.51's REGEDIT has no /E (it reads its argument as a file to import and
# raises a box), so a leg without exports leaves these unchecked and says so in its result.
REGISTRY_CHECKS = ("rdc-winwdm's setup made Services", "/list wrote nothing: WDMHOST", "Drivers\\", "rdcuxhci's AddReg",
                   "nothing under Services", "Software\\RdcUsb", "WDMHOST's key exported", "the three Drivers keys gone",
                   "after the restart no Drivers key")


def noreg_checks(leg, run):
    c, t = ORIG_CHECKS(leg, run)
    return [(w, p) for w, p in c if not w.startswith(REGISTRY_CHECKS)], t


def window_checks(leg, run):
    """inst_ntw's checks without what only the console's /list and /yes show."""
    c, t = ORIG_CHECKS(leg, run)
    skip = ("/list", "/yes exit", "the demand-start note")
    if NOREG:
        c = [(w, p) for w, p in c if not w.startswith(REGISTRY_CHECKS)]
    return [(w, p) for w, p in c if not w.startswith(skip)], t


def selftest(a):
    """Host only: the RUN.CMD of both starts, the keys' schedule."""
    run = os.path.abspath(a.work)
    os.makedirs(run, exist_ok=True)
    fails = 0

    def check(what, ok):
        nonlocal fails
        print("%s  %s" % ("PASS" if ok else "FAIL", what))
        if not ok:
            fails += 1
    t1 = run_cmd_win("j1", 1)
    check("start 1 starts the window after rdc-winwdm's setup and before the uninstall",
          t1.index("SETUP.EXE /S") < t1.index("RDCUWIZ.EXE") < t1.index("/uninstall"))
    check("start 1 no longer runs /list or /yes",
          "RDCUINST.EXE /list" not in t1 and "RDCUINST.EXE /yes" not in t1)
    check("start 1 still reads the install's state after the window",
          t1.index("RDCUWIZ.EXE") < t1.index("R2HOST") < t1.index("HOSTCTL.EXE start"))
    check("start 2 is inst_ntw's", run_cmd_win("j1", 2) == ORIG_RUN_CMD("j1", 2))
    check("the window's exit code is read", "WIZX.TXT" in t1)
    print("selftest: %d failure(s)" % fails)
    return 1 if fails else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    s = sub.add_parser("leg")
    s.add_argument("leg", choices=sorted(N.LEGS))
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
    s.add_argument("--hash-base", action="store_true")
    s.add_argument("--regdmp31", action="store_true",
                   help="export registry keys with REGDMP31.EXE (in the package's tools\rdcuinst) instead of REGEDIT /E, "
                        "and keep every registry check")
    s.add_argument("--no-regedit", action="store_true",
                   help="no REGEDIT /E exports and no check that needs one (NT 3.51's REGEDIT has no /E)")
    s.add_argument("--no-window", action="store_true",
                   help="keep inst_ntw's console steps; the keys then only answer rdc-winwdm's own wizard "
                        "(the NT3 kit's setup ignores /S)")
    s = sub.add_parser("selftest")
    s.add_argument("--pkg")
    s.add_argument("--wwdm-setup")
    s.add_argument("--work", required=True)
    a = ap.parse_args()
    if a.cmd == "selftest":
        return selftest(a)
    run = os.path.abspath(a.run)
    if os.path.exists(run) and os.listdir(run):
        raise SystemExit("%s is not empty: a reading starts from a new folder" % run)
    global NOREG
    NOREG = a.no_regedit
    if a.no_regedit:
        N.export = lambda name, key: []
    N.run_cmd = run_cmd_win if not a.no_window else ORIG_RUN_CMD
    if a.regdmp31:
        import inst_ntwin31 as N31
        N31.require_regdump(a.pkg)
        N31.EXTRA_LEGS.add(a.leg)
        N.run_cmd = N31.nt3_exports(N.run_cmd)
    N.HOST_OVERLAY = True
    a.system = N.LEGS[a.leg]["system"]
    r = WinRun(a)
    rc = 2
    try:
        rc = r.go()
    except Exception as e:
        W.say(run, "harness error: %r" % e)
        rc = 2
    if not a.no_window:
        N.checks = window_checks
    elif a.no_regedit:
        N.checks = noreg_checks
    return N.finish(a, rc, getattr(r, "hashes", {}))


if __name__ == "__main__":
    sys.exit(main())
