"""Drives the text-mode part of Windows NT 3.x and 4.0 Setup.

  textsetup.py --port N --work DIR --floppies D1.img,D2.img,... [--start]
               --system nt31|nt35|nt351|nt40 --disk DISK.img [--cdrom CD.iso]
               [--boot a|d] [--cdbus ide|lsi53c810] [--cpu MODEL]
               [--timeout S]

With --start, QEMU is started first (boot from the first floppy, the disk
on IDE 0); without it the script attaches to a guest already running on
port N. --boot d boots from the CD instead (NT 4.0, whose CD is
bootable), and then --floppies may be left out. It reads the screen from VGA text memory and answers each screen
as listed in ANSWERS: Custom Setup, no extra SCSI adapter, the hardware
list as detected, the whole disk as one FAT partition, \\WINNT, and each
floppy as Setup asks for it by number. It stops when the screen leaves text
mode (GUI-mode Setup starts after the restart), when Setup asks for a
restart (the guest is then let reboot from the disk), or at a screen it has
no answer for, and saves every new screen as text and PNG under DIR.
"""
import argparse
import os
import re
import sys
import time

import ntvm

# (words that all appear on the screen, keys to send). The first match wins.
ANSWERS = [
    (["Welcome to Setup", "To set up Windows NT now, press ENTER"], ["ret"]),
    # NT 4.0: the licence agreement, paged to its end, where F8 is offered.
    (["F8=I agree"], ["f8"]),
    (["Licensing Agreement", "PAGE DOWN=Next Page"], ["pgdn"]),
    (["Express Setup", "Custom Setup", "C=Custom Setup"], ["c"]),
    (["Setup has recognized the following SCSI Adapters", "ENTER=Continue"], ["ret"]),
    (["Setup has recognized the following mass storage", "ENTER=Continue"], ["ret"]),
    (["No Changes:", "The above list matches my computer"], ["ret"]),
    (["non-standard operating system", "C=Continue"], ["c"]),
    (["startup hard disk is new", "C=Continue Setup"], ["c"]),
    (["To install Windows NT from CD-ROM, press ENTER", "ENTER=CD-ROM Drive"], ["ret"]),
    (["Unpartitioned Disk Space", "ENTER=Install Windows NT"], ["ret"]),
    (["Unpartitioned space", "ENTER=Install", "C=Create Partition"], ["ret"]),
    (["Format to FAT", "Format to NTFS"], ["down", "ret"]),
    (["Format the partition using the FAT file system", "ENTER=Continue"], ["ret"]),
    (["F=Format", "permanently erase"], ["f"]),
    (["Choose the location", "\\winnt"], ["ret"]),
    (["location", "\\WINNT", "ENTER=Continue"], ["ret"]),
    (["examine your hard disk", "ENTER=Continue"], ["ret"]),
    (["To skip mass storage device detection, press S", "ENTER=Continue"], ["ret"]),
    (["exhaustive secondary examination", "ENTER=Continue"], ["ret"]),
]


def has(rows, words):
    t = " ".join(rows)
    return all(w in t for w in words)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--work", required=True)
    ap.add_argument("--floppies", default="")
    ap.add_argument("--boot", default="a", choices=["a", "d"])
    ap.add_argument("--cdbus", default="ide", choices=["ide", "lsi53c810"])
    ap.add_argument("--cpu", help="in place of the system's CPU model")
    ap.add_argument("--system", default="nt31", choices=sorted(ntvm.SYSTEMS))
    ap.add_argument("--disk")
    ap.add_argument("--start", action="store_true")
    ap.add_argument("--cdrom", help="the install CD, for NT 3.5 and 3.51")
    ap.add_argument("--mem", type=int, help="memory in MB, in place of the default")
    ap.add_argument("--timeout", type=int, default=7200)
    a = ap.parse_args()
    floppies = [f for f in a.floppies.split(",") if f]
    os.makedirs(a.work, exist_ok=True)
    if a.start:
        p, cmd = ntvm.start(a.system, a.disk, a.port,
                            floppy=floppies[0] if floppies else None,
                            cdrom=a.cdrom, boot=a.boot, mem=a.mem,
                            cdbus=a.cdbus, cpu=a.cpu)
        print("started:", " ".join(cmd))
    vram = os.path.join(a.work, "vram.bin")
    last, n, same, t0 = None, 0, 0, time.time()
    restarting = False
    q = None
    while time.time() - t0 < a.timeout:
        # One connection for the whole run: QEMU on a Windows host can take
        # many seconds to notice a closed client before it greets the next.
        try:
            if q is None:
                q = ntvm.Qmp(a.port, timeout=180)
            st = q.cmd("query-status")
            if st.get("status") != "running":
                print("guest status:", st.get("status"))
                return 0 if restarting else 1
            rows = q.text(vram)
        except (RuntimeError, OSError) as e:
            print("guest gone:", e)
            return 1
        text = "\n".join(rows)
        if text != last:
            last, same = text, 0
            n += 1
            name = os.path.join(a.work, "txt-%03d" % n)
            open(name + ".txt", "w").write(text + "\n")
            q.shot(name + ".png")
            head = [r.strip() for r in rows if r.strip()][:3]
            print("screen %03d: %s" % (n, " | ".join(head)))
        else:
            same += 1
        if has(rows, ["STOP:"]):
            print("STOP screen")
            return 1
        m = re.search(r"insert the disk labeled\s+(.*?)\s+into drive A", " ".join(rows), re.S | re.I)
        if m:
            d = re.search(r"#\s*(\d+)", m.group(1))
            if not d:
                print("asks for an unknown disk:", m.group(1))
                return 1
            k = int(d.group(1))
            if k > len(floppies):
                print("asks for disk", k, "which was not given")
                return 1
            q.floppy(floppies[k - 1])
            print("  floppy %d: %s" % (k, os.path.basename(floppies[k - 1])))
            q.key("ret")
            time.sleep(5)
            continue
        restart = None
        if has(rows, ["ENTER=Restart Computer"]):
            restart = "ret"
        elif has(rows, ["must be restarted", "CTRL+ALT+DELETE"]):
            restart = "ctrl-alt-delete"
        if restart and not restarting:
            q.floppy(None)
            q.key(restart)
            print("text-mode Setup done; the guest restarts")
            restarting = True
            time.sleep(5)
            continue
        done = False
        for words, keys in ANSWERS:
            if has(rows, words):
                for k in keys:
                    q.key(k, 0.6)
                time.sleep(4)
                done = True
                break
        if done:
            continue
        # A screen of nothing but text-mode blanks: graphics mode (GUI Setup).
        if not any(r.strip() for r in rows) and same > 5:
            print("screen is not in text mode")
            return 0
        if same > 120 and not has(rows, ["%"]) and not has(rows, ["Please wait"]) \
                and not has(rows, ["copying"]):
            print("no answer for this screen:")
            print(text)
            return 2
        time.sleep(3)
    print("timeout")
    return 1


if __name__ == "__main__":
    sys.exit(main())
