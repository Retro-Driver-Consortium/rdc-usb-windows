"""The first NT image's guest reading: an installed NT 3.x / 4.0 guest, one
USB host controller with devices, the driver installed as a service and
started, and its log read from COM1 (docs/testing/rdcu-nt-first-image.md).

  firstimage.py floppy --build DIR --image RDCUUSB.SYS
                       [--reg FILE.reg] [--regset FILE.reg]
                       [--set NAME=VALUE ...] OUT.img
      the floppy: RDCUUSB.SYS, NTSVC.EXE (from DIR, build.cmd's output) and
      RUN.CMD; with --reg the .reg file as RDCUUSB.REG, which RUN.CMD merges
      with "regedit /s" (NT 4.0: NT 3.x's registry editor imports no .reg
      file); with --regset REGSET.CMD, one "ntsvc dword" line for each value
      the .reg file writes under the service's Parameters key, the same
      values written on NT 3.x; with --set SET.CMD, those values written
      after either, one line each
  firstimage.py read --system S --disk RUN.qcow2 --port N --floppy F.img
                     --stick STICK.img --hot HOT.img --hc HC[,HC...]
                     --work DIR [--ss-stick SS.img] [--mice] [--bridge]
                     [--props]
                     [--shell progman|explorer] [--cdrom ISO]
                     [--time-scale F]

The guest disk is a qcow2 overlay on an installed disk, never the installed
disk itself. HC is uhci (piix3-usb-uhci), ohci (pci-ohci), ehci
(usb-ehci, alone), xhci (qemu-xhci) or nxhci (nec-usb-xhci), each xHCI with
QEMU's default 4 USB 2.0 and 4 USB 3.0 ports; a list gives one controller of
each, the devices on the first, the others with none, or with --mice a
usb-mouse each on root port 1. --bridge puts the first behind a PCI-to-PCI
bridge (pci-bridge), on the bus the firmware numbers behind it. At start: on uhci and ohci a usb-kbd on root port 1 and
a usb-hub on root port 2 with a usb-mouse (2.1) and STICK.img as a
usb-storage (2.2) behind it; on ehci, where QEMU's full-speed hub cannot
attach, the keyboard, the mouse and the stick on root ports 1, 2 and 3; on
xhci and nxhci SS.img as a usb-storage on QEMU port 1, which a SuperSpeed
device takes as a USB 3.0 root port, the keyboard on port 2, and the hub on
port 3 with the mouse (3.1) and STICK.img (3.2) behind it (QEMU's hub is a
full-speed hub, on a USB 2.0 root port).
The USB keyboard is bound to a second display head (secondary-vga, vga1),
so that the monitor's sendkey reaches the PS/2 keyboard the guest is
driven with; no class driver reads the USB one.

The steps: wait for the logon screen, log on (Ctrl+Alt+Del, Alt+U, the
user name, Enter: a blank password), open a command prompt and type
"a:\\run 1" (RUN.CMD: install, settings, net start); wait for A:\\R1.TXT's
DONE line; plug HOT.img in as a usb-storage (device_add) behind the hub on
port 2.3, or on root port 4 on ehci, or on QEMU port 4 on xhci and nxhci (a
USB 3.0 root port, so at SuperSpeed); unplug it (device_del); unplug the
keyboard from its root port; type "a:\\run 2" (net stop) and wait for
A:\\R2.TXT; with --props (NT 4.0), the driver file's properties opened from
Explorer and their Version tab shown. COM1 goes to DIR\\com1.log
(-serial file:), which is where the driver writes its log (RdcUsbDebugPort
0x3F8). Every step's screen is saved
under DIR, and the VGA text memory when the guest has stopped or shows a
text screen (a STOP). QEMU is started detached, its process id written to
DIR\\pids.txt, quit at the end and its process waited for.

Paths come from the arguments; nothing is fixed here.
"""
import argparse
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import floppy  # noqa: E402
import ntvm  # noqa: E402

HCS = {
    "uhci": ["-device", "piix3-usb-uhci,id=hc"],
    "ohci": ["-device", "pci-ohci,id=hc"],
    "ehci": ["-device", "usb-ehci,id=hc"],
    "xhci": ["-device", "qemu-xhci,id=hc"],
    "nxhci": ["-device", "nec-usb-xhci,id=hc"],
}


def is_xhci(hc):
    return hc.split(",")[0] in ("xhci", "nxhci")


def has_hub(hc):
    return hc.split(",")[0] != "ehci"


def hc_args(hcs, bridge):
    a = []
    if bridge:
        a += ["-device", "pci-bridge,id=br1,chassis_nr=1"]
    for i, h in enumerate(hcs.split(",")):
        d = HCS[h][1]
        if i:
            d = d.replace("id=hc", "id=hc%d" % i)
        elif bridge:
            d += ",bus=br1,addr=0x1"
        a += ["-device", d]
    return a


def usb_args(hc, stick_img, bridge=False, ss_img=None, mice=False):
    a = hc_args(hc, bridge)
    a += ["-device", "secondary-vga,id=vga1"]
    a += ["-drive", "file=%s,format=raw,if=none,id=stick" % stick_img]
    if is_xhci(hc):
        a += ["-drive", "file=%s,format=raw,if=none,id=ssstick" % ss_img,
              "-device", "usb-storage,bus=hc.0,port=1,drive=ssstick,removable=on,id=ssdev",
              "-device", "usb-kbd,bus=hc.0,port=2,id=kbd,display=vga1",
              "-device", "usb-hub,bus=hc.0,port=3,id=hub",
              "-device", "usb-mouse,bus=hc.0,port=3.1,id=mouse",
              "-device", "usb-storage,bus=hc.0,port=3.2,drive=stick,removable=on,id=stickdev"]
    elif has_hub(hc):
        a += ["-device", "usb-kbd,bus=hc.0,port=1,id=kbd,display=vga1",
              "-device", "usb-hub,bus=hc.0,port=2,id=hub",
              "-device", "usb-mouse,bus=hc.0,port=2.1,id=mouse",
              "-device", "usb-storage,bus=hc.0,port=2.2,drive=stick,removable=on,id=stickdev"]
    else:
        a += ["-device", "usb-kbd,bus=hc.0,port=1,id=kbd,display=vga1",
              "-device", "usb-mouse,bus=hc.0,port=2,id=mouse",
              "-device", "usb-storage,bus=hc.0,port=3,drive=stick,removable=on,id=stickdev"]
    if mice:
        for i in range(1, len(hc.split(","))):
            a += ["-device", "usb-mouse,bus=hc%d.0,port=1,id=mouse%d" % (i, i)]
    return a


def hot_port(hc):
    if is_xhci(hc):
        return "4"
    return "2.3" if has_hub(hc) else "4"


class Guest:
    def __init__(self, a):
        self.a = a
        self.work = a.work
        os.makedirs(self.work, exist_ok=True)
        self.n = 0
        self.com1 = os.path.join(self.work, "com1.log")
        kw = {}
        if a.cdrom:
            kw = dict(cdrom=a.cdrom, cdbus="lsi53c810")
        self.p, cmd = ntvm.start(a.system, a.disk, a.port, floppy=a.floppy, boot="c",
                                 extra=usb_args(a.hc, a.stick, a.bridge, a.ss_stick, a.mice),
                                 log=self.com1, **kw)
        with open(os.path.join(self.work, "pids.txt"), "a") as f:
            f.write("%d\n" % self.p.pid)
        self.log("started pid %d: %s" % (self.p.pid, " ".join(cmd)))
        self.q = ntvm.Qmp(a.port, timeout=60)

    def log(self, msg):
        line = "%s %s" % (time.strftime("%H:%M:%S"), msg)
        print(line)
        sys.stdout.flush()
        with open(os.path.join(self.work, "session.log"), "a") as f:
            f.write(line + "\n")

    def shot(self, label):
        self.n += 1
        path = os.path.join(self.work, "%02d-%s.png" % (self.n, label))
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
        t = "\n".join(rows).rstrip() + "\n"
        with open(os.path.join(self.work, "text-%s.txt" % label), "w") as f:
            f.write(t)
        return t

    def status(self):
        return self.q.cmd("query-status")["status"]

    def settle(self, label, least, most, step=8):
        time.sleep(least * self.a.time_scale)
        scratch = os.path.abspath(os.path.join(self.work, "settle.ppm"))
        prev, t0 = None, time.time()
        while time.time() - t0 < most * self.a.time_scale:
            if self.status() != "running":
                break
            self.q.cmd("screendump", filename=scratch)
            time.sleep(0.3)
            with open(scratch, "rb") as f:
                cur = f.read()
            if cur == prev:
                break
            prev = cur
            time.sleep(step)
        return self.shot(label)

    def com1_text(self):
        try:
            with open(self.com1, "rb") as f:
                return f.read().decode("ascii", "replace")
        except OSError:
            return ""

    def wait_file(self, name, marker, most):
        most *= self.a.time_scale
        t0 = time.time()
        while time.time() - t0 < most:
            try:
                d = floppy.get(self.a.floppy, name)
                if marker.encode() in d:
                    return d.decode("ascii", "replace")
            except (KeyError, OSError, ValueError):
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
        self.q.key("ctrl-alt-delete", 3)
        self.q.key("alt-u", 1)
        self.q.type(self.a.user)
        self.shot("logon-dialog")
        self.q.key("ret")
        self.settle("logon", 30, 300)
        if self.a.shell == "explorer":
            self.q.key("ret", 3)
        return True

    def cmd(self):
        if self.a.shell == "explorer":
            self.q.key("ctrl-esc", 2)
            self.q.key("r", 2)
        else:
            self.q.key("alt-f", 1)
            self.q.key("r", 2)
        self.q.type("cmd\n")
        self.settle("cmd", 5, 60, 3)

    def run(self, n, most):
        self.q.type("cls\n")
        self.q.type("a:\\run %d\n" % n)
        t = self.wait_file("R%d.TXT" % n, "DONE %d" % n, most)
        self.shot("run%d" % n)
        self.log("a:\\run %d: %s" % (n, "done" if t else "no DONE line in R%d.TXT" % n))
        return t

    def props(self):
        """NT 4.0: the driver file's properties, from Explorer, and the
        Version tab with each of its items. Explorer hides .sys files
        until View, Options, View, "Show all files" is chosen."""
        self.q.type("explorer %SystemRoot%\\System32\\drivers\n")
        self.settle("explorer", 10, 60, 3)
        self.q.key("alt-v", 1)
        self.q.key("o", 3)
        self.q.key("ctrl-tab", 2)
        self.q.key("alt-s", 1)
        self.q.key("ret", 3)
        self.q.type("rdcuusb", 0.3)
        self.q.key("alt-f", 1)
        self.q.key("r", 4)
        self.q.key("ctrl-tab", 2)
        self.shot("version-tab")
        for k in ("tab", "tab", "tab"):
            self.q.key(k, 0.5)
        for i in range(5):
            self.q.key("down", 1.5)
            self.shot("version-item-%d" % (i + 2))

    def wait_log(self, marker, most):
        t0 = time.time()
        while time.time() - t0 < most * self.a.time_scale:
            if marker in self.com1_text():
                return True
            time.sleep(3)
        return False

    def hmp(self, line):
        r = self.q.hmp(line)
        self.log("%s: %r" % (line, r))
        return r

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


def do_read(a):
    g = Guest(a)
    try:
        if not g.logon():
            return 1
        g.cmd()
        r1 = g.run(1, 300)
        g.log("R1.TXT:\n%s" % (r1 or "(none)"))
        st = g.status()
        if st != "running":
            g.log("status after run 1: %s" % st)
            g.textdump("after-run1")
            return 1
        if not g.wait_log("initialization complete", 60):
            g.log("no 'initialization complete' in com1.log after run 1")
        g.textdump("after-run1")
        time.sleep(10 * a.time_scale)
        g.hmp("info usb")
        g.hmp("drive_add 0 file=%s,format=raw,if=none,id=hot" % a.hot.replace("\\", "/"))
        g.hmp("device_add usb-storage,bus=hc.0,port=%s,drive=hot,removable=on,id=hotdev" % hot_port(a.hc))
        time.sleep(30 * a.time_scale)
        g.shot("hot-plugged")
        g.hmp("info usb")
        g.hmp("device_del hotdev")
        time.sleep(20 * a.time_scale)
        g.shot("hot-unplugged")
        g.hmp("device_del kbd")
        time.sleep(20 * a.time_scale)
        g.shot("kbd-unplugged")
        g.hmp("info usb")
        st = g.status()
        if st != "running":
            g.log("status after the plugging: %s" % st)
            g.textdump("after-plugging")
            return 1
        r2 = g.run(2, 180)
        g.log("R2.TXT:\n%s" % (r2 or "(none)"))
        if a.props:
            g.props()
        time.sleep(15 * a.time_scale)
        g.shot("end")
        g.textdump("end")
        g.log("status at the end: %s" % g.status())
    finally:
        g.quit()
    for n in ("R1.TXT", "R2.TXT", "PARAMS.REG"):
        try:
            d = floppy.get(a.floppy, n)
        except KeyError:
            continue
        with open(os.path.join(a.work, n), "wb") as f:
            f.write(d)
    return 0


def reg_values(path):
    """The DWORD values a REGEDIT4 file writes under the service rdcuusb's
    Parameters key, in its order. Another service's Parameters key (the
    class drivers' ConnectMultiplePorts, design record 0006) is not the
    driver's and is left out."""
    out, here = [], False
    for line in open(path, "rb").read().decode("ascii").splitlines():
        line = line.strip()
        if line.startswith("["):
            here = line.rstrip("]").lower().endswith("\\services\\rdcuusb\\parameters")
        elif here and line.startswith('"') and "=dword:" in line:
            n, v = line.split("=dword:", 1)
            out.append((n.strip('"'), int(v, 16)))
    return out


def write_cmd(path, values):
    """A batch file of "ntsvc dword" lines, the service rdcuusb."""
    with open(path, "wb") as f:
        f.write(b"@echo off\r\n")
        for n, v in values:
            f.write(("A:\\NTSVC dword rdcuusb %s %d\r\n" % (n, v)).encode("ascii"))
    return path


def main():
    if len(sys.argv) >= 2 and sys.argv[1] == "floppy":
        ap = argparse.ArgumentParser(prog="firstimage.py floppy")
        ap.add_argument("--build", required=True, help="build.cmd's output (ntsvc.exe)")
        ap.add_argument("--image", required=True, help="the driver image")
        ap.add_argument("--reg", help="a .reg file, merged by regedit (NT 4.0)")
        ap.add_argument("--regset", help="a .reg file, its Parameters values written by ntsvc")
        ap.add_argument("--set", action="append", default=[], metavar="NAME=VALUE",
                        help="a DWORD written under Parameters after the .reg file")
        ap.add_argument("out")
        a = ap.parse_args(sys.argv[2:])
        files = [a.image, os.path.join(a.build, "ntsvc.exe"), os.path.join(HERE, "run.cmd")]
        gen = os.path.splitext(os.path.abspath(a.out))[0] + "-files"
        os.makedirs(gen, exist_ok=True)
        if a.reg:
            p = os.path.join(gen, "RDCUUSB.REG")
            with open(a.reg, "rb") as fi, open(p, "wb") as fo:
                fo.write(fi.read())
            files.append(p)
        if a.regset:
            files.append(write_cmd(os.path.join(gen, "REGSET.CMD"), reg_values(a.regset)))
        if a.set:
            files.append(write_cmd(os.path.join(gen, "SET.CMD"),
                                   [(n, int(v, 0)) for n, v in (s.split("=", 1) for s in a.set)]))
        floppy.make(a.out, files, label="RDCUUSB")
        return 0
    ap = argparse.ArgumentParser()
    ap.add_argument("op", choices=["read"])
    ap.add_argument("--system", required=True, choices=sorted(ntvm.SYSTEMS))
    ap.add_argument("--disk", required=True)
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--floppy", required=True)
    ap.add_argument("--work", required=True)
    ap.add_argument("--stick", required=True)
    ap.add_argument("--hot", required=True)
    ap.add_argument("--hc", required=True,
                    help="uhci, ohci, ehci, xhci or nxhci, or a comma-separated list of them")
    ap.add_argument("--ss-stick", help="xhci, nxhci: the stick on a USB 3.0 root port")
    ap.add_argument("--mice", action="store_true",
                    help="a usb-mouse on root port 1 of each controller of the list but the first")
    ap.add_argument("--bridge", action="store_true",
                    help="the first controller behind a PCI-to-PCI bridge")
    ap.add_argument("--props", action="store_true",
                    help="NT 4.0: show the driver file's Version tab at the end")
    ap.add_argument("--shell", default="progman", choices=["progman", "explorer"])
    ap.add_argument("--user", default="Administrator")
    ap.add_argument("--boot-wait", type=int, default=60)
    ap.add_argument("--time-scale", type=float, default=1.0,
                    help="multiplies the waits (NT 3.51 runs with -icount and is slower)")
    ap.add_argument("--cdrom", help="NT 3.5: its CD on the NCR 53C810, as installed")
    a = ap.parse_args()
    for h in a.hc.split(","):
        if h not in HCS:
            ap.error("--hc: %s is not one of %s" % (h, ", ".join(sorted(HCS))))
    if is_xhci(a.hc) and not a.ss_stick:
        ap.error("--hc %s: --ss-stick is needed" % a.hc.split(",")[0])
    return do_read(a)


if __name__ == "__main__":
    sys.exit(main())
