"""A detection reading on Windows NT 3.51 or 4.0 (README.md): an installed
guest started from a qcow2 overlay with the USB host controllers of
detect_nt.py's ALL, logged on, and RDDET.EXE run from a floppy at a
command prompt; with --usbnt, USBNT's own usbtree /dump as well, its
runtime report of the controllers it holds. The report comes back on the
floppy image.

  python detect_ntold.py --system nt40|nt351 --disk RUN.qcow2 --port P
                         --rddet RDDET.EXE --work DIR [--usbnt]
                         [--shell explorer] [--time-scale N]

The logon, the command prompt and the waits are tests/guests/nt's
(firstimage.py's Guest, ntvm.py, floppy.py), imported.
"""

import argparse
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'nt'))
sys.path.insert(0, os.path.join(HERE, '..', 'nt', 'firstimage'))
import floppy        # noqa: E402
import ntvm          # noqa: E402
import firstimage    # noqa: E402
from detect_nt import ALL  # noqa: E402

RUN = (
    "@echo off\r\n"
    "rem RUNDET.CMD tag - RDDET's report to A:\\tag.TXT; with a second\r\n"
    "rem argument, USBNT's usbtree /dump to A:\\U-tag.TXT as well.\r\n"
    "A:\\RDDET.EXE A:\\%1.TXT\r\n"
    "if not \"%2\"==\"\" usbtree /dump A:\\U%1.TXT\r\n"
    "echo DONE %1 > A:\\D%1.TXT\r\n"
)


class Guest(firstimage.Guest):
    def __init__(self, a):
        self.a = a
        self.work = a.work
        os.makedirs(self.work, exist_ok=True)
        self.n = 0
        self.com1 = os.path.join(self.work, "com1.log")
        extra = []
        for _, d in ALL:
            extra += ["-device", d]
        self.p, cmd = ntvm.start(a.system, a.disk, a.port, floppy=a.floppy, boot="c", extra=extra, log=self.com1)
        with open(os.path.join(self.work, "pids.txt"), "a") as f:
            f.write("%d\n" % self.p.pid)
        self.log("started pid %d: %s" % (self.p.pid, " ".join(cmd)))
        self.q = ntvm.Qmp(a.port, timeout=60)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--system", required=True, choices=["nt40", "nt351"])
    ap.add_argument("--disk", required=True)
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--rddet", required=True)
    ap.add_argument("--work", required=True)
    ap.add_argument("--tag", default="DET1")
    ap.add_argument("--usbnt", action="store_true")
    ap.add_argument("--shell", default="progman", choices=["progman", "explorer"])
    ap.add_argument("--user", default="Administrator")
    ap.add_argument("--boot-wait", type=int, default=60)
    ap.add_argument("--time-scale", type=float, default=1.0)
    a = ap.parse_args()
    os.makedirs(a.work, exist_ok=True)
    run = os.path.join(a.work, "RUNDET.CMD")
    with open(run, "wb") as f:
        f.write(RUN.encode("ascii"))
    a.floppy = os.path.join(a.work, "det.img")
    floppy.make(a.floppy, [a.rddet, run], label="RDDET")
    g = Guest(a)
    rc = 1
    try:
        if g.logon():
            g.cmd()
            g.q.type("cls\n")
            g.q.type("a:\\rundet %s%s\n" % (a.tag, " u" if a.usbnt else ""))
            t = g.wait_file("D%s.TXT" % a.tag, "DONE", 600)
            g.shot("rundet")
            g.log("rundet: %s" % ("done" if t else "no DONE file"))
            rc = 0 if t else 1
            g.hmp("info pci")
    finally:
        g.quit()
    for n in (a.tag + ".TXT", "U" + a.tag + ".TXT"):
        try:
            d = floppy.get(a.floppy, n)
        except KeyError:
            continue
        with open(os.path.join(a.work, n), "wb") as f:
            f.write(d)
    return rc


if __name__ == "__main__":
    sys.exit(main())
