"""Feeds the floppies GUI-mode Setup of Windows NT 3.1 asks for.

  guifloppies.py --port N --work DIR --floppies D9.img,D10.img,...
                 --box X0,Y0,X1,Y1 --ref REF.ppm [--quiet S]

GUI-mode Setup asks for each floppy in a "Setup Message" box. The screen
is not text, so the box is found by its pixels: the rectangle BOX of the
screen (its title bar) is compared with the same rectangle of REF.ppm, a
screendump taken while Setup showed the box. Each time the box is on the
screen, the next floppy of the list is put in drive A: and Enter pressed;
the screen is saved first as prompt-NN.png under DIR, so that which disk
Setup asked for can be read afterwards. The disks are given in the order
Setup asks for them. Stops when the list is used up and no box has been
seen for S seconds (default 300), or when the guest stops.
"""
import argparse
import os
import sys
import time

import ntvm


def ppm(path):
    d = open(path, "rb").read()
    parts = d.split(b"\n", 3)
    w, h = map(int, parts[1].split())
    return w, h, parts[3]


def crop(img, box):
    w, h, px = img
    x0, y0, x1, y1 = box
    out = bytearray()
    for y in range(y0, y1):
        out += px[(y * w + x0) * 3:(y * w + x1) * 3]
    return bytes(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--work", required=True)
    ap.add_argument("--floppies", required=True)
    ap.add_argument("--box", required=True)
    ap.add_argument("--ref", required=True)
    ap.add_argument("--quiet", type=int, default=300)
    a = ap.parse_args()
    os.makedirs(a.work, exist_ok=True)
    floppies = [f for f in a.floppies.split(",") if f]
    box = tuple(int(v) for v in a.box.split(","))
    ref = crop(ppm(a.ref), box)
    scratch = os.path.abspath(os.path.join(a.work, "screen.ppm"))
    i, last_seen, q = 0, time.time(), None
    while True:
        shown = False
        try:
            if q is None:
                q = ntvm.Qmp(a.port, timeout=180)
            if q.cmd("query-status").get("status") != "running":
                print("guest stopped")
                return 0
            q.cmd("screendump", filename=scratch)
            time.sleep(0.3)
            shown = crop(ppm(scratch), box) == ref
            if shown:
                last_seen = time.time()
                q.shot(os.path.join(a.work, "prompt-%02d.png" % (i + 1)))
                if i >= len(floppies):
                    print("Setup asks for a floppy beyond the list")
                    return 1
                q.floppy(floppies[i])
                q.key("ret")
                print("prompt %d: %s" % (i + 1, os.path.basename(floppies[i])))
                i += 1
        except (OSError, RuntimeError, ValueError) as e:
            print("retry:", e)
            q = None
        if i >= len(floppies) and time.time() - last_seen > a.quiet:
            print("list used up, no box for %d s" % a.quiet)
            return 0
        time.sleep(10 if shown else 3)


if __name__ == "__main__":
    sys.exit(main())
