"""USBNT 1.3 baseline: drives an NT 3.x / 4.0 guest with USBNT installed.

  baseline.py floppy --release DIR --media DIR OUT.img
      the check floppy: check.cmd, hot.cmd, remove.cmd, KNOWN.BIN, WRITE.BIN
  baseline.py install --system S --disk LAYER.qcow2 --port N --floppy INST.img
                      --work DIR [--shell progman|explorer]
      logs on, runs A:\\inst (inst.cmd), shuts down
  baseline.py check --system S --disk RUN.qcow2 --port N --floppy CHECK.img
                    --stick STICK.img --hot HOT.img --hc HC --work DIR
                    [--shell ...] [--no-ps2] [--irq] [--time-scale F]
      the two boots described below
  baseline.py remove --system S --disk RUN.qcow2 --port N --floppy CHECK.img
                     --hc HC --stick STICK.img --work DIR [--shell ...]
      usbinst /remove, restart, what is left

The guest disk is a qcow2 overlay on an installed disk (never the installed
disk itself). HC is one of uhci, ohci, ehci (alone), ehcic (EHCI with three
UHCI companions, ICH9 style), xhci (qemu-xhci), nxhci (nec-usb-xhci). Each
machine gets, at boot: STICK.img as a usb-storage stick on root port 1; and
on the others a usb-hub with usb-kbd, usb-mouse and usb-audio behind it,
except on EHCI alone, where QEMU attaches no full-speed hub, and the keyboard
and mouse (high speed in QEMU) are on root ports 2 and 3. The PS/2 keyboard
and mouse stay: without the 8042 (-machine pc,i8042=off) NTDETECT of NT 3.1
and 3.5 stopped at "Checking Hardware" (the record). So that what is typed
on the USB keyboard is told apart from the PS/2 keyboard, the USB keyboard is
bound to a second display head (secondary-vga, id vga1) and gets its keys
through QMP input-send-event to vga1; the monitor's sendkey goes to the PS/2
keyboard. The pointer test selects the USB mouse with the monitor's
mouse_set (its index read from "info mice") before mouse_move.

check, boot 1: waits for the logon screen; logs on; moves the mouse and
saves the screens before and after; opens a command prompt and runs
"a:\\check 1 W" (the stick read, compared, written) and "usbtree /dump
A:\\T1.TXT" (the tree and the driver's log); plugs HOT.img in through the
monitor (device_add) behind the hub, or on a root port, runs "a:\\hot 1" and
a dump; unplugs it (device_del) and runs "a:\\hot 2" and a dump; restarts the
guest from the Shutdown dialog with "restart" checked. With -action
reboot=shutdown the restart stops QEMU; boot 2 starts it again with the same
disk and stick: logs on, runs "a:\\check 2" and a dump, and shuts down. The
stick image is then read on the host: WRITE.BIN and BIGCOPY.BIN against the
reference files. Every screen is saved under DIR, with the VGA text memory
when the guest stops; every floppy file is copied into DIR. QEMU is started
detached and its process id written to DIR\\pids.txt; it is quit at the end
and the process waited for.

Paths come from the arguments; nothing is fixed here.
"""
import argparse
import hashlib
import os
import shutil
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
sys.path.insert(0, HERE)
import floppy  # noqa: E402
import ntvm  # noqa: E402
import stick  # noqa: E402

HCS = {
    "uhci": ["-device", "piix3-usb-uhci,id=hc"],
    "ohci": ["-device", "pci-ohci,id=hc"],
    "ehci": ["-device", "usb-ehci,id=hc"],
    "ehcic": ["-device", "ich9-usb-ehci1,id=hc,addr=1d.7,multifunction=on",
              "-device", "ich9-usb-uhci1,masterbus=hc.0,firstport=0,addr=1d.0,multifunction=on",
              "-device", "ich9-usb-uhci2,masterbus=hc.0,firstport=2,addr=1d.1,multifunction=on",
              "-device", "ich9-usb-uhci3,masterbus=hc.0,firstport=4,addr=1d.2,multifunction=on"],
    "xhci": ["-device", "qemu-xhci,id=hc"],
    "nxhci": ["-device", "nec-usb-xhci,id=hc"],
}


def has_hub(hc):
    return hc != "ehci"


def usb_args(hc, stick_img, bind=True):
    """BIND: the USB keyboard on the second head (not without the PS/2
    keyboard, where the monitor's keys must reach it)."""
    a = list(HCS[hc])
    a += ["-device", "secondary-vga,id=vga1", "-audiodev", "none,id=snd0"]
    kb = ",display=vga1" if bind else ""
    a += ["-drive", "file=%s,format=raw,if=none,id=stick" % stick_img,
          "-device", "usb-storage,bus=hc.0,port=1,drive=stick,removable=on,id=stickdev"]
    if has_hub(hc):
        a += ["-device", "usb-hub,bus=hc.0,port=2,id=hub",
              "-device", "usb-kbd,bus=hc.0,port=2.1,id=kbd" + kb,
              "-device", "usb-mouse,bus=hc.0,port=2.2,id=mouse",
              "-device", "usb-audio,bus=hc.0,port=2.4,audiodev=snd0,id=audio"]
    else:
        a += ["-device", "usb-kbd,bus=hc.0,port=2,id=kbd" + kb,
              "-device", "usb-mouse,bus=hc.0,port=3,id=mouse"]
    return a


def hot_port(hc):
    return "2.3" if has_hub(hc) else "4"


class Guest:
    def __init__(self, a, name, extra, machine):
        self.a, self.name = a, name
        self.work = a.work
        os.makedirs(self.work, exist_ok=True)
        self.n = 0
        kw = {}
        if a.cdrom:
            # NT 3.5's CD is on the NCR 53C810, as it was installed; the
            # others' on IDE 2, in place of QEMU's empty default CD drive,
            # on which NT 3.51 stops a batch file's "if exist D:\..." with
            # a "No Disk" box.
            kw = dict(cdrom=a.cdrom, cdbus="lsi53c810" if a.system == "nt35" else "ide")
        self.p, cmd = ntvm.start(a.system, a.disk, a.port, floppy=a.floppy, boot="c",
                                 machine=machine, extra=extra,
                                 log=os.path.join(self.work, name + "-com1.log"), **kw)
        open(os.path.join(self.work, "pids.txt"), "a").write("%d %s\n" % (self.p.pid, name))
        self.log("started pid %d: %s" % (self.p.pid, " ".join(cmd)))
        self.q = ntvm.Qmp(a.port, timeout=60)

    def log(self, msg):
        line = "%s %s" % (time.strftime("%H:%M:%S"), msg)
        print(line)
        sys.stdout.flush()
        open(os.path.join(self.work, "session.log"), "a").write(line + "\n")

    def shot(self, label):
        self.n += 1
        path = os.path.join(self.work, "%s-%02d-%s.png" % (self.name, self.n, label))
        try:
            self.q.shot(path)
        except (RuntimeError, OSError) as e:
            self.log("screendump failed: %s" % e)
        return path

    def textdump(self, label):
        try:
            rows = self.q.text(os.path.join(self.work, "vram.bin"))
        except (RuntimeError, OSError):
            return ""
        t = "\n".join(r for r in rows).rstrip() + "\n"
        open(os.path.join(self.work, "%s-%s.txt" % (self.name, label)), "w").write(t)
        return t

    def status(self):
        return self.q.cmd("query-status")["status"]

    def settle(self, label, least, most, step=8):
        time.sleep(least)
        scratch = os.path.abspath(os.path.join(self.work, "settle.ppm"))
        prev, t0 = None, time.time()
        self.settled = False
        while time.time() - t0 < most:
            if self.status() != "running":
                break
            self.q.cmd("screendump", filename=scratch)
            time.sleep(0.3)
            cur = open(scratch, "rb").read()
            if cur == prev:
                self.settled = True
                break
            prev = cur
            time.sleep(step)
        return self.shot(label)

    def wait_file(self, name, marker, most):
        """Polls the floppy image (read on the host while the guest runs) for
        NAME holding MARKER; returns its text or None."""
        most *= self.a.time_scale
        t0 = time.time()
        while time.time() - t0 < most:
            try:
                d = floppy.get(self.a.floppy, name)
                if marker.encode() in d:
                    return d.decode("ascii", "replace")
            except (KeyError, OSError):
                pass
            if self.status() != "running":
                return None
            time.sleep(5)
        return None

    def logon(self):
        self.settle("boot", self.a.boot_wait, 420)
        st = self.status()
        if st != "running":
            self.log("status after boot: %s" % st)
            self.textdump("stopped")
            return False
        hdr = open(os.path.join(self.work, "settle.ppm"), "rb").read(20).split()
        if hdr[1:3] == [b"720", b"400"] and "NTDETECT" in self.textdump("boot"):
            # Still in text mode (QEMU's screendump of VGA text is 720x400)
            # at the hardware detection: no logon.
            self.log("boot: the screen still shows NTDETECT")
            return False
        # The logon dialog may keep the last user name and start in the
        # password field, or start empty: Alt+U selects the user name field
        # and its text, the name replaces it, Enter logs on (blank password).
        self.q.key("ctrl-alt-delete", 3)
        self.q.key("alt-u", 1)
        self.q.type(self.a.user)
        self.shot("logon-dialog")
        self.q.key("ret")
        self.settle("logon", 30, 300)
        if self.a.shell == "explorer":
            self.q.key("ret", 3)
        return True

    def mouse(self):
        mice = self.q.hmp("info mice")
        self.log("info mice: %r" % mice)
        idx = None
        for line in mice.splitlines():
            if "HID Mouse" in line and "#" in line:
                idx = line.split("#")[1].split(":")[0].strip()
        if idx is None:
            self.log("mouse: no USB mouse in info mice")
            return False
        self.q.hmp("mouse_set " + idx)
        self.log("info mice after mouse_set %s: %r" % (idx, self.q.hmp("info mice")))
        before = self.shot("mouse-before")
        self.q.hmp("mouse_move 80 60")
        time.sleep(3)
        after = self.shot("mouse-after")
        same = open(before, "rb").read() == open(after, "rb").read()
        self.log("mouse: screen %s after mouse_move 80 60 on the USB mouse"
                 % ("unchanged" if same else "changed"))
        return not same

    def usbtype(self, text):
        """Types TEXT on the USB keyboard only (input-send-event to vga1)."""
        if self.a.no_ps2:
            self.q.type(text)
            return
        for ch in text:
            if ch in ntvm.KEYMAP:
                k = ntvm.KEYMAP[ch]
            elif ch.isupper():
                k = "shift-" + ch.lower()
            else:
                k = ch
            codes = k.split("-")
            for down, seq in ((True, codes), (False, codes[::-1])):
                for c in seq:
                    self.q.cmd("input-send-event", device="vga1", events=[
                        {"type": "key", "data": {"down": down, "key": {"type": "qcode", "data": c}}}])
                    time.sleep(0.03)
            time.sleep(0.08)

    def cmd(self):
        if self.a.shell == "explorer":
            self.q.key("ctrl-esc", 2)
            self.q.key("r", 2)
        else:
            self.q.key("alt-f", 1)
            self.q.key("r", 2)
        self.q.type("cmd\n")
        self.settle("cmd", 5, 60, 3)

    def run(self, line, name, marker, most, label, usb=False):
        self.q.type("cls\n")
        if usb:
            self.usbtype(line + "\n")
        else:
            self.q.type(line + "\n")
        t = self.wait_file(name, marker, most)
        self.shot(label)
        self.log("%s: %s" % (line, "done" if t else "no %s in %s" % (marker, name)))
        return t

    def dump(self, name):
        self.q.type("usbtree /dump A:\\%s\n" % name)
        t = self.wait_file(name, "usbnt.sys log", 90)
        time.sleep(5)
        self.shot("dump-" + name)
        self.log("usbtree /dump %s: %s" % (name, "written" if t else "not seen"))

    def shutdown(self, restart, most=300):
        self.q.key("ctrl-alt-delete", 3)
        self.q.key("alt-s", 3)
        # NT 3.1's dialog has a "Restart" check box (Alt+R toggles it, off
        # when the dialog opens); NT 3.5 and later have two option buttons,
        # "Shutdown" (Alt+S) and "Shutdown and Restart" (Alt+R), and keep
        # the last choice: so the choice is always made.
        if restart:
            self.q.key("alt-r", 1)
        elif self.a.system != "nt31":
            self.q.key("alt-s", 1)
        self.shot("shutdown-dialog")
        self.q.key("ret", 1)
        if not restart:
            # A shutdown ends at "It is now safe to turn off your computer"
            # with the guest still running: wait for the screen to settle.
            self.settle("shutdown-end", 20, 240, 10)
            self.textdump("shutdown")
            st = self.status()
            self.log("shutdown: status %s, screen settled" % st)
            return st
        t0 = time.time()
        k = 0
        while time.time() - t0 < most:
            st = self.status()
            if st != "running":
                self.log("status %s after %d s" % (st, time.time() - t0))
                return st
            time.sleep(10)
            k += 1
            if k % 3 == 0:
                self.shot("shutting")
        self.textdump("shutdown")
        self.shot("shutdown-end")
        self.log("still running after %d s" % most)
        return "running"

    def quit(self):
        try:
            self.q.cmd("quit")
        except (RuntimeError, OSError):
            pass
        self.q.close()
        try:
            self.p.wait(60)
        except Exception:
            self.p.kill()
            self.p.wait(30)
        self.log("pid %d ended" % self.p.pid)


def save_floppy(a, names):
    for n in names:
        try:
            d = floppy.get(a.floppy, n)
        except KeyError:
            continue
        open(os.path.join(a.work, n), "wb").write(d)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def stick_report(a):
    out = []
    names = [e[0] for e in stick.entries(a.stick)]
    out.append("stick root: " + " ".join(names))
    for n, ref in (("WRITE.BIN", "WRITE.BIN"), ("BIGCOPY.BIN", "BIG.BIN"), ("KNOWN.BIN", "KNOWN.BIN")):
        try:
            d = stick.get(a.stick, n)
        except KeyError:
            out.append("%s: absent" % n)
            continue
        r = open(os.path.join(a.media, ref), "rb").read()
        out.append("%s: %d bytes, %s %s" % (n, len(d), sha(d), "equal to " + ref if d == r else "DIFFERS from " + ref))
    return out


def machine_for(a):
    return "pc,i8042=off" if a.no_ps2 else "pc"


def do_check(a):
    extra = usb_args(a.hc, a.stick, bind=not a.no_ps2)
    if a.irq:
        # boot 0: the release's usbinst run again with /irq, which writes
        # UseInterrupts = 1, then a restart; boots 1 and 2 follow as usual.
        g = Guest(a, "boot0", extra, machine_for(a))
        try:
            if not g.logon():
                return 1
            g.cmd()
            g.run("a:\\irq", "IRQ.TXT", "IRQDONE", 300, "irq")
            g.shutdown(restart=True)
        finally:
            g.quit()
        save_floppy(a, ["IRQ.TXT"])
    g = Guest(a, "boot1", extra, machine_for(a))
    try:
        if not g.logon():
            return 1
        g.mouse()
        g.cmd()
        if not g.run("echo USB KEYS TYPED > A:\\K1.TXT", "K1.TXT", "KEYS", 90, "keys", usb=True):
            g.log("the line typed on the USB keyboard did not arrive")
        g.run("a:\\check 1 W", "C1.TXT", "CHECKDONE", 900, "check1")
        g.dump("T1.TXT")
        dev = "usb-storage,bus=hc.0,port=%s,drive=hot,removable=on,id=hotdev" % hot_port(a.hc)
        g.q.hmp("drive_add 0 file=%s,format=raw,if=none,id=hot" % a.hot.replace("\\", "/"))
        r = g.q.hmp("device_add " + dev)
        g.log("device_add %s: %r" % (dev, r))
        time.sleep(40 * a.time_scale)
        g.shot("hot-plugged")
        g.run("a:\\hot 1", "H1.TXT", "HOTDONE", 300, "hot1")
        g.dump("TH1.TXT")
        r = g.q.hmp("device_del hotdev")
        g.log("device_del hotdev: %r" % r)
        time.sleep(30 * a.time_scale)
        g.shot("hot-unplugged")
        g.run("a:\\hot 2", "H2.TXT", "HOTDONE", 300, "hot2")
        g.dump("TH2.TXT")
        st = g.shutdown(restart=True)
        g.textdump("after-restart")
    finally:
        g.quit()
    save_floppy(a, ["K1.TXT", "C1.TXT", "T1.TXT", "H1.TXT", "H2.TXT", "TH1.TXT", "TH2.TXT"])
    g.log("restart ended with status %s" % st)
    for line in stick_report(a):
        g.log("after boot 1: " + line)
    g = Guest(a, "boot2", extra, machine_for(a))
    try:
        if not g.logon():
            return 1
        g.cmd()
        g.run("a:\\check 2", "C2.TXT", "CHECKDONE", 600, "check2")
        g.dump("T2.TXT")
        st = g.shutdown(restart=False)
        g.shot("off")
        g.textdump("off")
    finally:
        g.quit()
    save_floppy(a, ["C2.TXT", "T2.TXT"])
    g.log("shutdown ended with status %s" % st)
    for line in stick_report(a):
        g.log("after boot 2: " + line)
    return 0


def do_remove(a):
    extra = usb_args(a.hc, a.stick, bind=not a.no_ps2)
    g = Guest(a, "rem1", extra, machine_for(a))
    try:
        if not g.logon():
            return 1
        g.cmd()
        g.run("a:\\remove 1", "R1.TXT", "REMOVEDONE", 300, "remove1")
        st = g.shutdown(restart=True)
    finally:
        g.quit()
    g.log("restart ended with status %s" % st)
    g = Guest(a, "rem2", extra, machine_for(a))
    try:
        if not g.logon():
            return 1
        g.cmd()
        g.run("a:\\remove 2", "R2.TXT", "REMOVEDONE", 300, "remove2")
        g.run("a:\\check 3", "C3.TXT", "CHECKDONE", 300, "check3")
        st = g.shutdown(restart=False)
    finally:
        g.quit()
    save_floppy(a, ["R1.TXT", "R2.TXT", "C3.TXT"])
    return 0


def do_install(a):
    g = Guest(a, "inst", [], "pc")
    try:
        if not g.logon():
            return 1
        g.cmd()
        g.run("a:\\inst", "INST.TXT", "INSTDONE", 300, "inst")
        g.shutdown(restart=False)
    finally:
        g.quit()
    save_floppy(a, ["INST.TXT"])
    return 0


def main():
    if len(sys.argv) >= 2 and sys.argv[1] == "floppy":
        ap = argparse.ArgumentParser(prog="baseline.py floppy")
        ap.add_argument("--media", required=True)
        ap.add_argument("out")
        a = ap.parse_args(sys.argv[2:])
        floppy.make(a.out, [os.path.join(HERE, n) for n in ("check.cmd", "hot.cmd", "remove.cmd", "irq.cmd")]
                    + [os.path.join(a.media, n) for n in ("KNOWN.BIN", "WRITE.BIN")], label="USBNTCHK")
        return 0
    ap = argparse.ArgumentParser()
    ap.add_argument("op", choices=["install", "check", "remove"])
    ap.add_argument("--system", required=True, choices=sorted(ntvm.SYSTEMS))
    ap.add_argument("--disk", required=True)
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--floppy", required=True)
    ap.add_argument("--work", required=True)
    ap.add_argument("--stick")
    ap.add_argument("--hot")
    ap.add_argument("--media", help="the reference files the stick was made from")
    ap.add_argument("--hc", choices=sorted(HCS))
    ap.add_argument("--shell", default="progman", choices=["progman", "explorer"])
    ap.add_argument("--user", default="Administrator")
    ap.add_argument("--boot-wait", type=int, default=60)
    ap.add_argument("--time-scale", type=float, default=1.0,
                    help="multiplies the waits for the guest's files (NT 3.51 runs"
                         " with -icount and is slower)")
    ap.add_argument("--no-ps2", action="store_true",
                    help="no 8042 (NTDETECT of NT 3.1 and 3.5 stopped without it)")
    ap.add_argument("--cdrom", help="a CD image: NT 3.5's on the NCR 53C810, as installed;"
                    " the others' on IDE 2")
    ap.add_argument("--irq", action="store_true",
                    help="check: first run usbinst /install /irq (irq.cmd) and restart")
    a = ap.parse_args()
    return {"install": do_install, "check": do_check, "remove": do_remove}[a.op](a)


if __name__ == "__main__":
    sys.exit(main())
