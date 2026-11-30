"""Runs the load test in an installed Windows NT 3.x or 4.0 guest.

  runtest.py --system nt31 --disk DISK.img --port N --floppy TEST.img
             --work DIR [--user Administrator] [--boot-wait S]
             [--shell progman|explorer] [--cdrom ISO --cdbus ide|lsi53c810]
             SYS:EXE [SYS:EXE ...]

Starts QEMU from DISK with the test floppy TEST.img (made with floppy.py
from the images loadtest\\build.cmd writes, and loadtest\\run.cmd) in drive
A:, waits for the logon screen, logs on as USER with a blank password,
opens a command prompt from Program Manager (File, Run, cmd), and for each
SYS:EXE pair types "a:\\run SYS EXE". Screens are saved under DIR. QEMU is
stopped at the end and A:\\RESULT.TXT and A:\\NET.TXT are read back from the
image and printed.

--shell explorer is for NT 4.0: its logon dialog keeps the last user name
and starts in the password field, so only Enter is pressed there; the
Welcome box is closed with Enter and the command prompt opened from the
Start menu (Ctrl+Esc, Run, cmd). --cdrom and --cdbus give the guest the CD
drive it was installed with (NT 3.5's on the NCR 53C810 adapter).

The logon and the Run dialog are driven by keys and by waiting for the
screen to stop changing, not by reading it: look at the PNGs under DIR to
see what happened.
"""
import argparse
import os
import sys
import time

import floppy
import ntvm


def settle(q, work, name, least, most, step=10):
    """Waits at least LEAST seconds, then until two screens STEP apart are the
    same, at most MOST seconds; saves the last screen as NAME.png."""
    time.sleep(least)
    scratch = os.path.abspath(os.path.join(work, "settle.ppm"))
    prev, t0 = None, time.time()
    while time.time() - t0 < most:
        q.cmd("screendump", filename=scratch)
        time.sleep(0.3)
        cur = open(scratch, "rb").read()
        if cur == prev:
            break
        prev = cur
        time.sleep(step)
    q.shot(os.path.join(work, name + ".png"))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--system", required=True, choices=sorted(ntvm.SYSTEMS))
    ap.add_argument("--disk", required=True)
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--floppy", required=True)
    ap.add_argument("--work", required=True)
    ap.add_argument("--user", default="Administrator")
    ap.add_argument("--boot-wait", type=int, default=60)
    ap.add_argument("--mem", type=int)
    ap.add_argument("--shell", default="progman", choices=["progman", "explorer"])
    ap.add_argument("--cdrom")
    ap.add_argument("--cdbus", default="ide", choices=["ide", "lsi53c810"])
    ap.add_argument("pairs", nargs="+")
    a = ap.parse_args()
    os.makedirs(a.work, exist_ok=True)
    p, cmd = ntvm.start(a.system, a.disk, a.port, floppy=a.floppy, boot="c", mem=a.mem,
                        cdrom=a.cdrom, cdbus=a.cdbus)
    print("started:", " ".join(cmd))
    q = ntvm.Qmp(a.port, timeout=60)
    settle(q, a.work, "01-boot", a.boot_wait, 600)
    q.key("ctrl-alt-delete", 3)
    if a.shell == "explorer":
        q.key("ret")
        settle(q, a.work, "02-logon", 30, 300)
        q.key("ret", 3)
        q.key("ctrl-esc", 2)
        q.key("r", 2)
    else:
        q.type(a.user)
        q.key("ret")
        settle(q, a.work, "02-logon", 20, 300)
        q.key("alt-f", 1)
        q.key("r", 2)
    q.type("cmd\n")
    settle(q, a.work, "03-cmd", 5, 60, 3)
    n = 4
    for pair in a.pairs:
        sys_, _, exe = pair.partition(":")
        q.type("cls\n")
        q.type("a:\\run %s %s\n" % (sys_, exe))
        settle(q, a.work, "%02d-run-%s-%s" % (n, sys_, exe), 15, 180, 5)
        n += 1
    time.sleep(10)
    try:
        q.cmd("quit")
    except (RuntimeError, OSError):
        pass
    q.close()
    p.wait(30)
    for name in ("RESULT.TXT", "NET.TXT"):
        try:
            data = floppy.get(a.floppy, name)
        except KeyError:
            print("%s: not on the floppy" % name)
            continue
        open(os.path.join(a.work, name), "wb").write(data)
        print("==== %s" % name)
        print(data.decode("ascii", "replace"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
