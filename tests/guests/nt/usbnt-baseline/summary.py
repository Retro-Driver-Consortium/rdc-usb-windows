"""Reads the results of baseline.py check runs and prints one line per run.

  summary.py RUNDIR...

RUNDIR is a run folder (its run.log, and the floppy files baseline.py copied
into RUNDIR\\out). Each field is what the files say, nothing more:

  drv    usbinst /status in C1.TXT: "running" or "not running"
  hc     the controllers usbtree listed in T1.TXT
  mode   "irq" if the driver's log in T1.TXT reports an interrupt connected
         ("irq N connected"), "poll (irq failed)" if it reports falling back
         to polling, "poll" if it says neither: the driver connects an
         interrupt only when UseInterrupts is set (USBNT's src/ntmain.c)
  mouse  the screen changed after mouse_move on the USB mouse
  kbd    K1.TXT, typed on the USB keyboard only, arrived
  stick  the stick's letter in C1.TXT; KNOWN.BIN copied off and the same
         as the floppy's copy (fc)
  write  WRITE.BIN and BIGCOPY.BIN read on the host after boot 1 equal to
         the reference files
  rst    after the restart: WRITE.BIN compared in C2.TXT, and the host read
         after boot 2
  hub    a device listed behind a hub in T1.TXT
  audio  an audio device listed in T1.TXT
  hot    H1.TXT names the hot-plugged stick's letter and its text; H2.TXT,
         after device_del, names none
  restart  the restart from boot 1 reached the guest's reset (QEMU stopped)
  off    boot 2's shutdown screen settled (its screendump shows what)
"""
import os
import re
import sys


def read(path):
    try:
        return open(path, "rb").read().decode("ascii", "replace")
    except OSError:
        return None


def row(run):
    out = os.path.join(run, "out")
    log = read(os.path.join(run, "run.log")) or ""
    c1 = read(os.path.join(out, "C1.TXT"))
    c2 = read(os.path.join(out, "C2.TXT"))
    t1 = read(os.path.join(out, "T1.TXT")) or read(os.path.join(out, "T2.TXT"))
    h1 = read(os.path.join(out, "H1.TXT"))
    h2 = read(os.path.join(out, "H2.TXT"))
    k1 = read(os.path.join(out, "K1.TXT"))
    r = {}
    r["drv"] = ("running" if "usbnt: running" in c1 else "not running" if "not running" in c1
                else "?") if c1 else "-"
    if t1:
        hcs = re.findall(r"^([UOEx]HCI) \(", t1, re.M)
        r["hc"] = "+".join(hcs) if hcs else "none"
        logpart = t1.split("usbnt.sys log", 1)[-1]
        if re.search(r"irq \d+ connected", logpart):
            r["mode"] = "irq"
        elif re.search(r"polling", logpart):
            r["mode"] = "poll (irq failed)"
        else:
            r["mode"] = "poll"
        r["hub"] = "yes" if re.search(r"Hub - .*\n\s+Port \d+ \[", t1) else "no"
        r["audio"] = "yes" if re.search(r": Audio - ", t1) else "no"
    else:
        r["hc"] = r["mode"] = r["hub"] = r["audio"] = "-"
    r["mouse"] = "yes" if "screen changed after mouse_move" in log else \
        "no" if "screen unchanged" in log else "-"
    r["kbd"] = "yes" if k1 and "KEYS" in k1 else "no"
    if c1:
        m = re.search(r"STICK (\S*)", c1)
        letter = m.group(1) if m and m.group(1) != "" else ""
        same = c1.count("no differences encountered")
        r["stick"] = ("%s fc=%d" % (letter, same)) if letter else "no letter"
    else:
        r["stick"] = "-"
    b1 = re.findall(r"after boot 1: (WRITE|BIGCOPY)\.BIN: .*?(equal|DIFFERS|absent)", log)
    b1 += re.findall(r"after boot 1: (WRITE|BIGCOPY)\.BIN: (absent)", log)
    r["write"] = ",".join("%s %s" % x for x in b1) or "-"
    b2 = re.findall(r"after boot 2: (WRITE)\.BIN: .*?(equal|DIFFERS)", log)
    r["rst"] = ("C2 fc=%d host %s" % (c2.count("no differences encountered"),
                                      b2[0][1] if b2 else "?")) if c2 else "-"
    if h1:
        m = re.search(r"HOTSTICK (\S*)", h1)
        r["hot"] = "in %s%s" % (m.group(1) if m and m.group(1) else "none",
                                " text" if "HOT PLUG STICK" in h1 else "")
        if h2:
            m2 = re.search(r"HOTSTICK (\S*)", h2)
            r["hot"] += ", out %s" % (m2.group(1) if m2 and m2.group(1) else "gone")
    else:
        r["hot"] = "-"
    m = re.search(r"restart ended with status (\w+)", log)
    r["restart"] = ("reached" if m.group(1) == "shutdown" else "not reached") if m else "-"
    m = re.findall(r"shutdown: status (\w+), screen settled", log)
    r["off"] = "settled" if m else "-"
    return r


def main():
    keys = ["drv", "hc", "mode", "mouse", "kbd", "stick", "write", "rst", "hub", "audio", "hot",
            "restart", "off"]
    print("run | " + " | ".join(keys))
    for run in sys.argv[1:]:
        r = row(run)
        print("%s | %s" % (run, " | ".join(r[k] for k in keys)))


if __name__ == "__main__":
    main()
